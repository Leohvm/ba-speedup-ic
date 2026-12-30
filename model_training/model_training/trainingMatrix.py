import os
import glob
import json
import gc
import numpy as np
import torch
import torch.optim as optim
from pathlib import Path
from torch.utils.data import DataLoader
from Dataset import QpBlockIterableDataset, get_parquet_row_count

BLOCK_SIZE = 8
BLOCK_COLS = [
    f"block_{row}_{column}" for row in range(BLOCK_SIZE) for column in range(BLOCK_SIZE)
]
SOURCE_DIR = "dat/train/BVI-classB-8/Matrix_ord"
CONFIG_PATH = os.path.join(SOURCE_DIR, "qp_splits_parquet/config.json")
SHUFFLE_SHARDS = True
CHUNK_SIZE = 50000
BATCH_SIZE = 1024
LEARNING_RATE = 0.01
EPOCHS = 50
PRINT_STEP = 1  # max(1, EPOCHS // 10)
EARLY_STOPPING_PATIENCE = 3
WEIGHT_COUNT = BLOCK_SIZE * BLOCK_SIZE
SEED = 42


def load_in_config(config_path):
    """Reads a JSON configuration file and returns its content as a dictionary."""
    path = Path(config_path)
    with path.open("r", encoding="utf-8") as file:
        config = json.load(file)
        qp_shards = [
            item.get("file_paths", [item["file_path"]]) for item in config["files"]
        ]
        print(f"Found {len(qp_shards)} QP shard groups in the configuration.")
        unique_qp_values = sorted({item["qp"] for item in config["files"]})
        print(f"Found minQP = {min(unique_qp_values)}, maxQP = {max(unique_qp_values)}")
        if config["matrix_learn"] == False:
            raise ValueError(
                "The Option 'matrix_learn' must be set to True in the config file for this script. Check your Data Pre-Processing step."
            )
        print("Importing configuration completed. Ready to start training.")
    return qp_shards, unique_qp_values


def validates_epoch(validation_dataloader, weights, criterion):
    """Validates the model on the validation dataset and returns the average loss."""
    total_validation_loss = 0.0
    total_samples = 0
    with torch.no_grad():
        for batch_cost, batch_block in validation_dataloader:
            predicted_cost = torch.sum(torch.abs(batch_block * weights), dim=1)
            loss = criterion(predicted_cost, batch_cost)
            batch_size = batch_cost.shape[0]
            total_validation_loss += loss.item() * batch_size
            total_samples += batch_size
    if total_samples == 0:
        raise ValueError("The validation dataset is empty.")
    average_validation_loss = total_validation_loss / total_samples
    return average_validation_loss


def evaluate_test(test_dataloader, weights, criterion):
    """Evaluates the model on the test dataset and returns the average loss."""
    total_test_loss = 0.0
    total_samples = 0
    with torch.no_grad():
        for batch_cost, batch_block in test_dataloader:
            predicted_cost = torch.sum(torch.abs(batch_block * weights), dim=1)
            loss = criterion(predicted_cost, batch_cost)
            batch_size = batch_cost.shape[0]
            total_test_loss += loss.item() * batch_size
            total_samples += batch_size
    if total_samples == 0:
        raise ValueError("The test dataset is empty.")
    average_test_loss = total_test_loss / total_samples
    return average_test_loss


def save_weights_tmp(weights, qp_value):
    """Saves the weight matrix for a specific QP value to a temporary file."""
    tmp_dir = os.path.join(SOURCE_DIR, "tmp_weights")
    os.makedirs(tmp_dir, exist_ok=True)
    tmp_file_path = os.path.join(tmp_dir, f"weights_qp{qp_value}.npy")
    np.save(tmp_file_path, weights.detach().numpy())
    print(f"Temporary weights saved for QP {qp_value} at: {tmp_file_path}")


def load_weights_tmp(qp_value):
    """Loads and Deletes the weight matrix for a specific QP value from a temporary file."""
    tmp_dir = os.path.join(SOURCE_DIR, "tmp_weights")
    tmp_file_path = os.path.join(tmp_dir, f"weights_qp{qp_value}.npy")
    if not os.path.exists(tmp_file_path):
        raise FileNotFoundError(
            f"No temporary weights found for QP {qp_value} at: {tmp_file_path}"
        )
    weights = np.load(tmp_file_path)
    os.remove(tmp_file_path)
    print(
        f"Temporary weights loaded and deleted for QP {qp_value} from: {tmp_file_path}"
    )
    return torch.from_numpy(weights)


def checks_tmp_dir():
    """Checks which weight matrices are already saved in the tmp_weights directory and returns a list of QP values. Also skips the training for those QP values."""
    tmp_dir = os.path.join(SOURCE_DIR, "tmp_weights")
    if not os.path.exists(tmp_dir):
        print("No temporary weights directory found. All QP values will be trained.")
        return []
    tmp_files = glob.glob(os.path.join(tmp_dir, "weights_qp*.npy"))
    trained_qp_values = [
        int(os.path.basename(f).replace("weights_qp", "").replace(".npy", ""))
        for f in tmp_files
    ]
    if trained_qp_values:
        print(
            f"Found temporary weights for QP values: {trained_qp_values}. These will be skipped during training."
        )
    else:
        print("No temporary weights found. All QP values will be trained.")
    return trained_qp_values


def train_qp(train_files, validation_files, test_files):
    """Trainiert eine 8x8-Gewichtsmatrix für eine QP-Datei."""
    qp_value = int(os.path.basename(os.path.dirname(train_files[0])).replace("qp_", ""))
    # Dataset und DataLoader Objekte erstellen
    train_dataset = QpBlockIterableDataset(
        train_files,
        get_parquet_row_count(train_files),
        BLOCK_COLS,
        SHUFFLE_SHARDS,
        CHUNK_SIZE,
        SEED,
    )
    validation_dataset = QpBlockIterableDataset(
        validation_files,
        get_parquet_row_count(validation_files),
        BLOCK_COLS,
        False,
        CHUNK_SIZE,
        SEED,
    )
    test_dataset = QpBlockIterableDataset(
        test_files,
        get_parquet_row_count(test_files),
        BLOCK_COLS,
        False,
        CHUNK_SIZE,
        SEED,
    )
    train_dataloader = DataLoader(train_dataset, batch_size=BATCH_SIZE)
    validation_dataloader = DataLoader(validation_dataset, batch_size=BATCH_SIZE)
    test_dataloader = DataLoader(test_dataset, batch_size=BATCH_SIZE)
    # Initialisierung von Variablen für das Training
    weights = torch.ones(BLOCK_SIZE * BLOCK_SIZE, requires_grad=True)
    optimizer = optim.Adam([weights], lr=LEARNING_RATE)
    criterion = torch.nn.MSELoss()
    best_validation_loss = float("inf")
    best_weights = weights.detach().clone()
    epochs_without_improvement = 0

    print(
        f"\n--- Trainiere QP = {qp_value} ({len(train_dataset)} Train-, {len(validation_dataset)} Val- und {len(test_dataset)} Test-Zeilen) ---"
    )
    # ------ Training Loop ------
    for epoch in range(1, EPOCHS + 1):
        total_loss = 0.0
        total_samples = 0

        for batch_cost, batch_block in train_dataloader:
            optimizer.zero_grad()
            predicted_cost = torch.sum(torch.abs(batch_block * weights), dim=1)
            loss = criterion(predicted_cost, batch_cost)
            loss.backward()
            optimizer.step()
            batch_size = batch_cost.shape[0]
            total_loss += loss.item() * batch_size
            total_samples += batch_size

        # ----- Validation -----
        validation_loss = validates_epoch(validation_dataloader, weights, criterion)

        if epoch == 1 or epoch % PRINT_STEP == 0:
            average_loss = total_loss / total_samples
            print(
                f"  Epoch {epoch:3d}/{EPOCHS} | Avg Loss: {average_loss:.6f} | Validation Loss: {validation_loss:.6f}"
            )

        if validation_loss < best_validation_loss:
            best_validation_loss = validation_loss
            best_weights = weights.detach().clone()
            epochs_without_improvement = 0
        else:
            epochs_without_improvement += 1
            if epochs_without_improvement >= EARLY_STOPPING_PATIENCE:
                print(
                    "  Validation loss did not improve for "
                    f"{EARLY_STOPPING_PATIENCE} epochs. Stopping early."
                )
                break

    weights.data.copy_(best_weights)

    # ----- Test -----
    test_loss = evaluate_test(test_dataloader, weights, criterion)
    print(f"  Test Loss: {test_loss:.6f}")

    # Ergebnisse für diesen QP speichern
    result = weights.detach().numpy().copy()

    print("  Gewichtsmatrix:")
    print(np.array2string(result, precision=4, suppress_small=True))
    return qp_value, result


def export_weights(output_path, weights_by_qp, qp_values, is_normalizing):
    """Exportiert alle Gewichtsmatrizen als flache C++-Arrays."""
    max_qp = max(qp_values)
    first_qp = qp_values[0]

    with open(output_path, "w") as output_file:
        output_file.write(f"// C++ Lookup-Table w_matrix_table (Index 0..{max_qp})\n")
        output_file.write(
            f"const float w_matrix_table[{max_qp + 1}][{WEIGHT_COUNT}] = {{\n"
        )
        for qp_value in range(max_qp + 1):
            if qp_value in weights_by_qp:
                if is_normalizing:
                    # Normalisiere die Gewichtsmatrix, sodass das größte Element 1 ist
                    max_value = np.max(weights_by_qp[qp_value])
                    if max_value > 0:
                        weights_by_qp[qp_value] /= max_value
                # Nimmt die absoluten Werte der Gewichtsmatrix, um negative Gewichte zu vermeiden
                weights_by_qp[qp_value] = np.abs(weights_by_qp[qp_value])
                values = weights_by_qp[qp_value].reshape(-1)

                formatted = ", ".join(f"{value:.5f}f" for value in values)
                output_file.write(f"  /* QP {qp_value:2d} */ {{{formatted}}},\n")
            else:
                defaults = ", ".join("1.00000f" for _ in range(WEIGHT_COUNT))
                output_file.write(
                    f"  /* QP {qp_value:2d} (Default) */ {{{defaults}}},\n"
                )
        output_file.write("};\n")

    first_weights = weights_by_qp[first_qp].reshape(-1)
    preview = ", ".join(f"{value:.5f}f" for value in first_weights)
    print(f"\n[INFO] Tabellen gespeichert: '{output_path}'")
    print(f"const float w_matrix_qp{first_qp}[{WEIGHT_COUNT}] = {{{preview}}};")


def main():
    dataset_root = os.path.dirname(CONFIG_PATH)
    train_files, qp_values = load_in_config(
        os.path.join(dataset_root, "train", "config.json")
    )
    validation_files, validation_qp_values = load_in_config(
        os.path.join(dataset_root, "validation", "config.json")
    )
    test_files, test_qp_values = load_in_config(
        os.path.join(dataset_root, "test", "config.json")
    )
    if qp_values != validation_qp_values or qp_values != test_qp_values:
        raise ValueError(
            "Train, validation, and test configs contain different QP values."
        )
    print(f"Starte Training für {len(train_files)} QP-Dateien...")
    weights_by_qp = {}
    for train_qp_files, validation_qp_files, test_qp_files, qp_value in zip(
        train_files, validation_files, test_files, qp_values
    ):
        already_trained_qp_values = checks_tmp_dir()
        if qp_value in already_trained_qp_values:
            print(f"Skipping QP {qp_value} as it is already trained.")
            weights_by_qp[qp_value] = load_weights_tmp(qp_value)
            continue
        qp_value, result = train_qp(
            train_qp_files,
            validation_qp_files,
            test_qp_files,
        )
        weights_by_qp[qp_value] = result
        save_weights_tmp(torch.from_numpy(result), qp_value)
        print(f"Training für QP {qp_value} abgeschlossen. Gewichtsmatrix gespeichert.")

    path1 = os.path.join(SOURCE_DIR, "lookup_tables_Matrix.txt")
    path2 = os.path.join(SOURCE_DIR, "lookup_tables_Matrix_normalized.txt")
    export_weights(path1, weights_by_qp, qp_values, is_normalizing=False)
    export_weights(path2, weights_by_qp, qp_values, is_normalizing=True)


if __name__ == "__main__":
    main()
