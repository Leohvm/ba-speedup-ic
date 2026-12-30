import pandas as pd
import torch
import torch.optim as optim
import numpy as np
import glob
from collections import defaultdict
# 1. Daten einlesen
csv_files = glob.glob("dat/train/data*.csv")
print(f"Gefundene CSV-Dateien: {len(csv_files)}")
qp_groups = defaultdict(list)
for file in csv_files:
    print(f"Verarbeite Datei: {file}")
    df_temp = pd.read_csv(file, header=0)
    for qp_val, group in df_temp.groupby('qp'):
        qp_groups[qp_val].append(group)
        

# Spaltennamen definieren: RDO-Kosten und SATD-Heuristik pro Mode.
NUM_MODES = 67
j_cols = [f"rdo_{i}" for i in range(NUM_MODES)]
c_cols = [f"satd_{i}" for i in range(NUM_MODES)]

# Unique QP-Werte in der CSV-Datei ermitteln
unique_qp_values = sorted(qp_groups.keys())
print(f"Gefundene QP-Werte: {unique_qp_values}")

# Dictonary für optimierte Gewichte und Bias pro QP-Wert
w_results = {}
b_results = {}

# Hyperparameter
LR = 0.01             # Lernrate
EPOCHS = 1000         # Anzahl der Trainingsdurchläufe
ALPHA = 0.0003        # Skalenanpassung für den Margin

# 3. Training für jeden QP-Wert durchführen
for qp in unique_qp_values:
    df_qp = pd.concat(qp_groups[qp], ignore_index=True)
    N = len(df_qp)
    print(f"\n--- Training für QP={qp} mit {N} Datensätzen ---")
    # Tensoren für J und C erstellen
    J = torch.tensor(df_qp[j_cols].values, dtype=torch.float32)
    C = torch.tensor(df_qp[c_cols].values, dtype=torch.float32)
    
    # Indizes der besten Ground-Truth-Modes pro Datensatz ermitteln
    k = torch.argmin(J, dim=1)
    row_indices = torch.arange(N)
    
    # Parameter initialisieren
    w = torch.ones(NUM_MODES, requires_grad=True)
    b = torch.zeros(NUM_MODES, requires_grad=True)
    optimizer = optim.Adam([w, b], lr=LR)
    
    # 4. Training
    for epoch in range(1, EPOCHS + 1):
        optimizer.zero_grad()

        # Korrigierte Heuristik berechnen (Broadcasting über N Datenpunkte)
        C_star = w * C + b

        # Werte des Ground-Truth-optimalen Modes herausgreifen
        c_k = C_star[row_indices, k].unsqueeze(1)  
        j_k = J[row_indices, k].unsqueeze(1)      
        # Dynamische Margin basierend auf der echten Kosten-Differenz
        margin = ALPHA * (J - j_k)

        # Soft-Margin Ranking Loss
        loss_matrix = torch.clamp(margin + c_k - C_star, min=0.0)
        loss = loss_matrix.mean()

        # Backpropagation
        loss.backward()
        optimizer.step()

        if epoch % 100 == 0 or epoch == 1:
            print(f"Epoch {epoch:4d}/{EPOCHS} | Loss: {loss.item():.6f}")
            
    # Ergebnisse speichern
    w_results[qp] = w.detach().numpy().copy()
    b_results[qp] = b.detach().numpy().copy()

# 3. Export: TXT-Datei erstellen und Konsole-Print nur für den 1. QP
max_qp = max(unique_qp_values)
first_qp = unique_qp_values[0]
txt_filename = "model_training/lookup_tables.txt"

# --- A) Speichern ALLER QPs in eine TXT-Datei ---
with open(txt_filename, "w") as f:
    # w_table schreiben
    f.write(f"// C++ Lookup-Table w_table (Index 0..{max_qp})\n")
    f.write(f"static const float w_table[{max_qp + 1}][67] = {{\n")
    for q in range(max_qp + 1):
        if q in w_results:
            vals = ", ".join(f"{v:.5f}f" for v in w_results[q])
            f.write(f"  /* QP {q:2d} */ {{{vals}}},\n")
        else:
            vals = ", ".join("1.00000f" for _ in range(67))
            f.write(f"  /* QP {q:2d} (Default) */ {{{vals}}},\n")
    f.write("};\n\n")

    # b_table schreiben
    f.write(f"// C++ Lookup-Table b_table (Index 0..{max_qp})\n")
    f.write(f"static const float b_table[{max_qp + 1}][67] = {{\n")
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

w_first = w_results[first_qp]
b_first = b_results[first_qp]

print(f"\n// C++ Array für w (QP {first_qp}):")
print(f"const float w_qp{first_qp}[67] = {{" + ", ".join(f"{v:.5f}f" for v in w_first) + "};")

print(f"\n// C++ Array für b (QP {first_qp}):")
print(f"const float b_qp{first_qp}[67] = {{" + ", ".join(f"{v:.5f}f" for v in b_first) + "};")