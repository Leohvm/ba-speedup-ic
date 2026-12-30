import os
import json
import pandas as pd
import numpy as np
import torch
import torch.optim as optim
from pathlib import Path
from torch.utils.data import TensorDataset, DataLoader

NUM_MODES = 67

j_dist_cols = [f"rdo_dist_{i}" for i in range(NUM_MODES)]
j_rate_cols = [f"rdo_rate_{i}" for i in range(NUM_MODES)]
c_dist_cols = [f"satd_dist_{i}" for i in range(NUM_MODES)]
c_rate_cols = [f"satd_rate_{i}" for i in range(NUM_MODES)]


# Ordner für temporäre QP-Dateien auf der Festplatte
WORKING_DIR = "dat/train/ver3/"
CONFIG_PATH = os.path.join(WORKING_DIR, "qp_splits/config.json")

"""Reads a JSON configuration file and returns its content as a dictionary."""
path = Path(CONFIG_PATH)
with path.open("r", encoding="utf-8") as file:
    config = json.load(file)
    qp_files = [item["file_path"] for item in config["files"]]
    print(f"Found {len(qp_files)} QP files in the configuration.")
    unique_qp_values = sorted({item["qp"] for item in config["files"]})
    print(f"Found minQP = {min(unique_qp_values)}, maxQP = {max(unique_qp_values)}")
    if config["matrix_learn"] == True:
        raise ValueError("Matrix learning is not supported in this script. Please set 'matrix_learn' to False in the config file.")
    print("Importing configuration completed. Ready to start training.")

w1_results = {}
w2_results = {}
b_results = {}

LR = 0.01             # Lernrate
EPOCHS = 50           # Anzahl der Trainingsdurchläufe
steps = EPOCHS // 10  # Anzahl der Schritte für die Ausgabe des Trainingsfortschritts
ALPHA = 0.0003        # Skalenanpassung für den Margin
BATCH_SIZE = 1024     # Lädt im Training immer nur 1024 Zeilen gleichzeitig in die Berechnung

for qp_file in qp_files:
    qp_val = int(os.path.basename(qp_file).replace("qp_", "").replace(".csv", ""))
    
    # 1. Daten für diesen QP laden
    df_qp = pd.read_csv(qp_file)
    
    # Lambda-Wert für diesen QP extrahieren (alle Zeilen haben denselben Lambda-Wert)
    lambda_value = df_qp['lambda'].iloc[0]
    
    # Spalten für J und C definieren 
    J_cost = df_qp[j_dist_cols].to_numpy() + df_qp[j_rate_cols].to_numpy()
    J_tensor = torch.from_numpy(J_cost).float()
    C_dist_tensor = torch.from_numpy(df_qp[c_dist_cols].to_numpy()).float()
    C_rate_tensor = torch.from_numpy(df_qp[c_rate_cols].to_numpy()).float()
    
    # 2. PyTorch Dataset & DataLoader erstellen
    dataset = TensorDataset(J_tensor, C_dist_tensor, C_rate_tensor)
    dataloader = DataLoader(dataset, batch_size=BATCH_SIZE, shuffle=True)

    # 3. Modell-Parameter für diesen QP initialisieren
    w1 = torch.ones(NUM_MODES, requires_grad=True)
    w2 = torch.ones(NUM_MODES, requires_grad=True)
    b = torch.zeros(NUM_MODES, requires_grad=True)
    optimizer = optim.Adam([w1, w2, b], lr=LR)

    print(f"\n--- Trainiere QP = {qp_val} mit DataLoader ({len(dataset)} Zeilen) ---")

    # 4. Training mit Mini-Batches
    for epoch in range(1, EPOCHS + 1):
        total_loss = 0.0
        
        for batch_J, batch_C_dist, batch_C_rate in dataloader:
            optimizer.zero_grad()

            # Indizes des besten Modes PRO BATCH ermitteln
            k = torch.argmin(batch_J, dim=1)
            batch_size_curr = batch_J.shape[0]
            row_indices = torch.arange(batch_size_curr)

            # Korrigierte Heuristik berechnen
            C_star = w1 * batch_C_dist + w2 * np.sqrt(lambda_value) * batch_C_rate + b
            c_k = C_star[row_indices, k].unsqueeze(1)
            j_k = batch_J[row_indices, k].unsqueeze(1)

            # Dynamische Margin basierend auf der echten Kosten-Differenz
            margin = ALPHA * (batch_J - j_k)
    
            # Verlustmatrix berechnen
            loss_matrix = torch.clamp(margin + c_k - C_star, min=0.0)
            loss = loss_matrix.mean()

            loss.backward()
            optimizer.step()
            
            total_loss += loss.item()

        if epoch % steps == 0 or epoch == 1:
            avg_loss = total_loss / len(dataloader)
            print(f"  Epoch {epoch:3d}/{EPOCHS} | Avg Loss: {avg_loss:.6f}")

    w1_results[qp_val] = w1.detach().numpy().copy()
    w2_results[qp_val] = w2.detach().numpy().copy()
    b_results[qp_val] = b.detach().numpy().copy()
    
# 3.1 weights und biases normieren, so dass die Höchstwerte 1.0 sind
for qp in unique_qp_values:
    w1_max = np.max(w1_results[qp])
    w2_max = np.max(w2_results[qp])
    max_w = max(w1_max, w2_max)
    if max_w > 0:
        w1_results[qp] /= max_w
        w2_results[qp] /= max_w
        b_results[qp] /= max_w  # Normiere b mit demselben Faktor wie w, um die relative Skalierung beizubehalten
    
    
    
# 3.2 Export: TXT-Datei erstellen und Konsole-Print nur für den 1. QP
max_qp = max(unique_qp_values)
first_qp = unique_qp_values[0]
txt_filename = WORKING_DIR + "lookup_tables_Cross.txt"

# --- A) Speichern ALLER QPs in eine TXT-Datei ---
with open(txt_filename, "w") as f:
    # w1_table schreiben
    f.write(f"// C++ Lookup-Table w1_table (Index 0..{max_qp})\n")
    f.write(f"const float w1_table[{max_qp + 1}][67] = {{\n")
    for q in range(max_qp + 1):
        if q in w1_results:
            vals = ", ".join(f"{v:.5f}f" for v in w1_results[q])
            f.write(f"  /* QP {q:2d} */ {{{vals}}},\n")
        else:
            vals = ", ".join("1.00000f" for _ in range(67))
            f.write(f"  /* QP {q:2d} (Default) */ {{{vals}}},\n")
    f.write("};\n\n")

    # w2_table schreiben
    f.write(f"// C++ Lookup-Table w2_table (Index 0..{max_qp})\n")
    f.write(f"const float w2_table[{max_qp + 1}][67] = {{\n")
    for q in range(max_qp + 1):
        if q in w2_results:
            vals = ", ".join(f"{v:.5f}f" for v in w2_results[q])
            f.write(f"  /* QP {q:2d} */ {{{vals}}},\n")
        else:
            vals = ", ".join("1.00000f" for _ in range(67))
            f.write(f"  /* QP {q:2d} (Default) */ {{{vals}}},\n")
    f.write("};\n\n")

    # b_table schreiben
    f.write(f"// C++ Lookup-Table b_table (Index 0..{max_qp})\n")
    f.write(f"const float b_table[{max_qp + 1}][67] = {{\n")
    for q in range(max_qp + 1):
        if q in b_results:
            vals = ", ".join(f"{v:.5f}f" for v in b_results[q])
            f.write(f"  /* QP {q:2d} */ {{{vals}}},\n")
        else:
            vals = ", ".join("0.00000f" for _ in range(67))
            f.write(f"  /* QP {q:2d} (Default) */ {{{vals}}},\n")
    f.write("};\n")

print(f"\n[INFO] Fertig! Die vollständigen Tabellen wurden in '{txt_filename}' gespeichert.")

# --- B) Konsolen-Ausgabe NUR für den ERSTEN QP-Wert ---
print("\n" + "="*50)
print(f" VORSCHAU IM TERMINAL: NUR ERSTER QP-WERT (QP = {first_qp}) ")
print("="*50)

w1_first = w1_results[first_qp]
w2_first = w2_results[first_qp]
b_first = b_results[first_qp]

print(f"\n// C++ Array für w1 (QP {first_qp}):")
print(f"const float w1_qp{first_qp}[67] = {{" + ", ".join(f"{v:.5f}f" for v in w1_first) + "};")

print(f"\n// C++ Array für w2 (QP {first_qp}):")
print(f"const float w2_qp{first_qp}[67] = {{" + ", ".join(f"{v:.5f}f" for v in w2_first) + "};")

print(f"\n// C++ Array für b (QP {first_qp}):")
print(f"const float b_qp{first_qp}[67] = {{" + ", ".join(f"{v:.5f}f" for v in b_first) + "};")