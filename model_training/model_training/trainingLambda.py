import json
import os
import numpy as np
import pandas as pd
import torch
import torch.optim as optim
from torch.utils.data import DataLoader
from pathlib import Path

from Dataset import QpLambdaIterableDataset, get_parquet_row_count

NUM_MODES = 67
COST_COLS = [f"cost_{i}" for i in range(NUM_MODES)]
C_DIST_COLS = [f"satd_dist_{i}" for i in range(NUM_MODES)]
C_RATE_COLS = [f"satd_rate_{i}" for i in range(NUM_MODES)]

WORKING_DIR = "dat/train/BVI-classB-8/Lambda"
CONFIG_PATH = os.path.join(WORKING_DIR, "qp_splits_parquet/config.json")
LEARNING_RATE = 0.001
EPOCHS = 100
MARGIN_SCALE = 0.0003
BATCH_SIZE = 1024
SEED = 42


def load_config(config_path: str) -> tuple[list[list[str]], list[int]]:
    """Load QP shard groups and values from a preprocessing config."""
    with Path(config_path).open(encoding="utf-8") as config_file:
        config = json.load(config_file)

    if config["matrix_learn"]:
        raise ValueError("matrix_learn must be False for lambda training.")

    qp_files = [item.get("file_paths", [item["file_path"]]) for item in config["files"]]
    qp_values = sorted(item["qp"] for item in config["files"])
    if len(qp_files) != len(qp_values):
        raise ValueError(f"Invalid QP configuration: {config_path}")
    return qp_files, qp_values


def get_qp_files(config_path: str, qp_value: int) -> list[str]:
    """Return all Parquet shards for one QP from a split config."""
    with Path(config_path).open(encoding="utf-8") as config_file:
        config = json.load(config_file)

    for item in config["files"]:
        if item["qp"] == qp_value:
            return item.get("file_paths", [item["file_path"]])
    raise ValueError(f"QP {qp_value} is missing from {config_path}.")


def get_lambda_value(parquet_file: str) -> float:
    """Read the constant lambda value associated with one QP."""
    data = pd.read_parquet(parquet_file, columns=["lambda"])
    if data.empty:
        raise ValueError(f"Lambda metadata is empty: {parquet_file}")
    return float(data["lambda"].iloc[0])


def create_dataloader(
    parquet_files: list[str],
    shuffle_shards: bool,
) -> DataLoader:
    """Create a streaming lambda-training DataLoader."""
    dataset = QpLambdaIterableDataset(
        parquet_files,
        get_parquet_row_count(parquet_files),
        COST_COLS,
        C_DIST_COLS,
        C_RATE_COLS,
        shuffle_shards,
        BATCH_SIZE,
        SEED,
    )
    return DataLoader(dataset, batch_size=BATCH_SIZE)


def create_split_dataloaders(
    dataset_root: str,
    qp_value: int,
) -> tuple[DataLoader, DataLoader, DataLoader]:
    """Create train, validation, and test loaders for one QP."""
    train_files = get_qp_files(
        os.path.join(dataset_root, "train", "config.json"),
        qp_value,
    )
    validation_files = get_qp_files(
        os.path.join(dataset_root, "validation", "config.json"),
        qp_value,
    )
    test_files = get_qp_files(
        os.path.join(dataset_root, "test", "config.json"),
        qp_value,
    )
    return (
        create_dataloader(train_files, True),
        create_dataloader(validation_files, False),
        create_dataloader(test_files, False),
    )


def calculate_loss(
    batch_j: torch.Tensor,
    batch_c_dist: torch.Tensor,
    batch_c_rate: torch.Tensor,
    weights: torch.Tensor,
    lambda_value: float,
) -> torch.Tensor:
    """Calculate the margin loss for one batch."""
    best_mode = torch.argmin(batch_j, dim=1)
    row_indices = torch.arange(batch_j.shape[0])
    corrected_cost = batch_c_dist + weights * np.sqrt(lambda_value) * batch_c_rate
    best_corrected_cost = corrected_cost[row_indices, best_mode].unsqueeze(1)
    best_j_cost = batch_j[row_indices, best_mode].unsqueeze(1)
    margin = MARGIN_SCALE * (batch_j - best_j_cost)
    return torch.clamp(
        margin + best_corrected_cost - corrected_cost,
        min=0.0,
    ).mean()


def train_epoch(
    dataloader: DataLoader,
    weights: torch.Tensor,
    optimizer: optim.Optimizer,
    lambda_value: float,
) -> float:
    """Train weights for one epoch and return the average batch loss."""
    total_loss = 0.0
    batch_count = 0
    for batch_j, batch_c_dist, batch_c_rate in dataloader:
        optimizer.zero_grad()
        loss = calculate_loss(
            batch_j,
            batch_c_dist,
            batch_c_rate,
            weights,
            lambda_value,
        )
        loss.backward()
        optimizer.step()
        total_loss += loss.item()
        batch_count += 1
    if batch_count == 0:
        raise ValueError("The training dataset is empty.")
    return total_loss / batch_count


def evaluate(
    dataloader: DataLoader,
    weights: torch.Tensor,
    lambda_value: float,
) -> float:
    """Evaluate weights and return the average batch loss."""
    total_loss = 0.0
    batch_count = 0
    with torch.no_grad():
        for batch_j, batch_c_dist, batch_c_rate in dataloader:
            total_loss += calculate_loss(
                batch_j,
                batch_c_dist,
                batch_c_rate,
                weights,
                lambda_value,
            ).item()
            batch_count += 1
    if batch_count == 0:
        raise ValueError("The evaluation dataset is empty.")
    return total_loss / batch_count


def train_qp(
    qp_value: int,
    dataset_root: str,
) -> np.ndarray:
    """Train one lambda-weight vector and return its NumPy representation."""
    train_loader, validation_loader, test_loader = create_split_dataloaders(
        dataset_root,
        qp_value,
    )
    lambda_files = get_qp_files(
        os.path.join(dataset_root, "train", "config.json"),
        qp_value,
    )
    lambda_value = get_lambda_value(lambda_files[0])
    weights = torch.ones(NUM_MODES, requires_grad=True)
    optimizer = optim.Adam([weights], lr=LEARNING_RATE)
    steps = 1
    previous_validation_loss = float("inf")

    print(f"\n--- Trainiere QP = {qp_value} mit gestreamten Parquet-Daten ---")
    for epoch in range(1, EPOCHS + 1):
        training_loss = train_epoch(
            train_loader,
            weights,
            optimizer,
            lambda_value,
        )
        validation_loss = evaluate(
            validation_loader,
            weights,
            lambda_value,
        )
        if epoch == 1 or epoch % steps == 0:
            print(
                f"  Epoch {epoch:3d}/{EPOCHS} | "
                f"Avg Loss: {training_loss:.6f} | "
                f"Val Loss: {validation_loss:.6f}"
            )
        if epoch > 1 and validation_loss > previous_validation_loss:
            print(f"  Validation loss increased. Stopping early at epoch {epoch}.")
            break
        previous_validation_loss = validation_loss

    test_loss = evaluate(test_loader, weights, lambda_value)
    print(f"  Test Loss: {test_loss:.6f}")
    return weights.detach().numpy().copy()


def export_weights(
    output_path: str,
    weights_by_qp: dict[int, np.ndarray],
    qp_values: list[int],
) -> None:
    """Write all lambda weights as a C++ lookup table."""
    max_qp = max(qp_values)
    with open(output_path, "w", encoding="utf-8") as output_file:
        output_file.write(f"// C++ Lookup-Table w_lambda_table (Index 0..{max_qp})\n")
        output_file.write(
            f"const float w_lambda_table[{max_qp + 1}][{NUM_MODES}] = {{\n"
        )
        for qp_value in range(max_qp + 1):
            values = weights_by_qp.get(
                qp_value,
                np.ones(NUM_MODES, dtype=np.float32),
            )
            formatted = ", ".join(f"{value:.5f}f" for value in values)
            suffix = "" if qp_value in weights_by_qp else " (Default)"
            output_file.write(f"  /* QP {qp_value:2d}{suffix} */ {{{formatted}}},\n")
        output_file.write("};\n")


def main() -> None:
    """Train all configured QPs and export the lambda lookup table."""
    qp_files, qp_values = load_config(CONFIG_PATH)
    print(f"Found {len(qp_files)} QP files in the configuration.")
    print(f"Found minQP = {min(qp_values)}, maxQP = {max(qp_values)}")
    dataset_root = os.path.dirname(CONFIG_PATH)
    weights_by_qp = {
        qp_value: train_qp(qp_value, dataset_root) for qp_value in qp_values
    }
    output_path = os.path.join(WORKING_DIR, "lookup_tables_Lambda.txt")
    export_weights(output_path, weights_by_qp, qp_values)
    print(f"\n[INFO] Fertig! Tabelle gespeichert in '{output_path}'.")


if __name__ == "__main__":
    main()
