import os
import glob
import pandas as pd
import matplotlib.pyplot as plt
import numpy as np
from collections import defaultdict

# DIR + Figure Path
DIR = "dat/train/ver4/"
FIGS_DIR = os.path.join(DIR, "figs")
if not os.path.exists(FIGS_DIR):
    os.makedirs(FIGS_DIR)

# 1. Daten einlesen
csv_files = glob.glob(os.path.join(DIR, "qp_splits", "qp_*.csv"))
print(f"Gefundene CSV-Dateien: {len(csv_files)}")
qp_groups = defaultdict(list)
for file in csv_files:
    print(f"Verarbeite Datei: {file}")
    df_temp = pd.read_csv(file, header=0)
    for qp_val, group in df_temp.groupby("qp"):
        qp_groups[qp_val].append(group)


# Spaltennamen definieren: RDO-Kosten und SATD-Heuristik pro Mode.
NUM_MODES = 67
rdo_dist_cols = [f"rdo_dist_{i}" for i in range(NUM_MODES)]
rdo_rate_cols = [f"rdo_rate_{i}" for i in range(NUM_MODES)]
satd_dist_cols = [f"satd_dist_{i}" for i in range(NUM_MODES)]
satd_rate_cols = [f"satd_rate_{i}" for i in range(NUM_MODES)]

unique_qp_values = sorted(qp_groups.keys())


df_qp = pd.concat(qp_groups[unique_qp_values[0]], ignore_index=True)

lambda_value = df_qp["lambda"].iloc[0]
print(f"Lambda value: {lambda_value}")
# random 5 samples out of df_qp
sample_df = df_qp.sample(n=5)


# Mean distortion and rate for 5 random datapoints (RDO vs SATD)
avg_dist_rdo = sample_df[rdo_dist_cols].T.mean()
avg_rate_rdo = sample_df[rdo_rate_cols].T.mean()
avg_dist_satd = sample_df[satd_dist_cols].T.mean()
avg_rate_satd = sample_df[satd_rate_cols].T.mean()
avg_dist = pd.concat([avg_dist_rdo, avg_dist_satd], axis=1)
avg_rate = pd.concat([avg_rate_rdo, avg_rate_satd], axis=1)
# add column names
avg_dist.columns = ["RDO", "SATD"]
avg_rate.columns = ["RDO", "SATD"]
print("=== RDO vs SATD ===")
print(f"Average distortion:\n{avg_dist}")
print(f"Average rate:\n{avg_rate}")

# Std. Deviation of distortion and rate for 5 random datapoints (RDO vs SATD)
std_dist_rdo = sample_df[rdo_dist_cols].T.std()
std_rate_rdo = sample_df[rdo_rate_cols].T.std()
std_dist_satd = sample_df[satd_dist_cols].T.std()
std_rate_satd = sample_df[satd_rate_cols].T.std()
std_dist = pd.concat([std_dist_rdo, std_dist_satd], axis=1)
std_rate = pd.concat([std_rate_rdo, std_rate_satd], axis=1)
# add column names
std_dist.columns = ["RDO", "SATD"]
std_rate.columns = ["RDO", "SATD"]
print("=== RDO vs SATD ===")
print(f"Std. Deviation of distortion:\n{std_dist}")
print(f"Std. Deviation of rate:\n{std_rate}")

# Relative difference of distortion and rate for 5 random datapoints (RDO vs SATD)
rel_diff_dist = (avg_dist_rdo - avg_dist_satd) / avg_dist_satd
rel_diff_rate = (avg_rate_rdo - avg_rate_satd) / avg_rate_satd
rel_diff = pd.concat([rel_diff_dist, rel_diff_rate], axis=1)
# add column names
rel_diff.columns = ["Distortion", "Rate"]
print("=== RDO vs SATD ===")
print(f"Relative difference of distortion and rate:\n{rel_diff}")

# Plotting distribution of distortion and rate for 1 random datapoints (RDO vs SATD)
for i in range(2):
    sample_df = df_qp.sample(n=1)
    plt.figure(figsize=(12, 5))
    # Get distortion and rate for RDO and SATD
    df_dist_1 = sample_df[rdo_dist_cols].T
    df_rate_1 = sample_df[rdo_rate_cols].T
    df_dist_2 = sample_df[satd_dist_cols].T
    df_rate_2 = sample_df[satd_rate_cols].T
    # Normalize distortion and rate to 0-1
    df_dist_1 = (df_dist_1 - df_dist_1.min()) / (df_dist_1.max() - df_dist_1.min())
    df_rate_1 = (df_rate_1 - df_rate_1.min()) / (df_rate_1.max() - df_rate_1.min())
    df_dist_2 = (df_dist_2 - df_dist_2.min()) / (df_dist_2.max() - df_dist_2.min())
    df_rate_2 = (df_rate_2 - df_rate_2.min()) / (df_rate_2.max() - df_rate_2.min())

    # Tranform mode index to 0-66
    df_dist_1.index = range(NUM_MODES)
    df_dist_2.index = range(NUM_MODES)
    df_rate_1.index = range(NUM_MODES)
    df_rate_2.index = range(NUM_MODES)
    plt.subplot(1, 2, 1)
    plt.plot(df_dist_1, label="RDO", marker="o")
    plt.plot(df_dist_2, label="SATD", marker="s")
    plt.xlabel("Mode")
    plt.ylabel("Distortion (normalized)")
    plt.title("Distortion Comparison")
    plt.legend()

    plt.subplot(1, 2, 2)
    plt.plot(df_rate_1, label="RDO", marker="o")
    plt.plot(df_rate_2, label="SATD", marker="s")
    plt.xlabel("Mode")
    plt.ylabel("Rate (normalized)")
    plt.title("Rate Comparison")
    plt.legend()

    plt.tight_layout()
    plt.savefig(os.path.join(FIGS_DIR, f"dist_rate_comparison_{i}.png"))
    plt.close()

for i in range(5):
    sample_df = df_qp.sample(n=1)
    plt.figure(figsize=(10, 6))
    # RDO
    df_dist_1 = sample_df[rdo_dist_cols].T
    df_rate_1 = sample_df[rdo_rate_cols].T
    # Cost = Distortion + lambda * Rate (per mode)
    df_cost_1 = pd.DataFrame(
        df_dist_1.to_numpy() + df_rate_1.to_numpy(),
        index=df_dist_1.index,
        columns=df_dist_1.columns,
    )
    # Normalize cost to 0-1
    df_cost_1 = (df_cost_1 - df_cost_1.min()) / (df_cost_1.max() - df_cost_1.min())
    # SATD
    df_dist_2 = sample_df[satd_dist_cols].T
    df_rate_2 = sample_df[satd_rate_cols].T
    # Cost = Distortion + lambda * Rate (per mode)
    df_cost_2 = pd.DataFrame(
        df_dist_2.to_numpy() + 2 * np.sqrt(lambda_value) * df_rate_2.to_numpy(),
        index=df_dist_2.index,
        columns=df_dist_2.columns,
    )
    # Normalize cost to 0-1
    df_cost_2 = (df_cost_2 - df_cost_2.min()) / (df_cost_2.max() - df_cost_2.min())

    # Tranform mode index to 0-66
    df_cost_1.index = range(NUM_MODES)
    df_cost_2.index = range(NUM_MODES)

    plt.plot(df_cost_1, label="RDO", marker="o")
    plt.plot(df_cost_2, label="SATD", marker="s")
    plt.xlabel("Mode")
    plt.ylabel("Cost (normalized)")
    plt.title("Cost Comparison")
    plt.legend()

    plt.tight_layout()
    plt.savefig(os.path.join(FIGS_DIR, f"cost_comparison_{i}.png"))
    plt.close()
