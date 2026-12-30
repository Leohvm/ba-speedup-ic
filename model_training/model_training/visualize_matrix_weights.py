import os

import numpy as np
import matplotlib.pyplot as plt
from matplotlib.colors import LinearSegmentedColormap, Normalize
import seaborn as sns

DIR = "dat/train/BVI-classB-8/Matrix_ord/"
file = os.path.join(DIR, "lookup_tables_Matrix_normalized.txt")
figs_dir = os.path.join(DIR, "figs")
if not os.path.exists(figs_dir):
    os.makedirs(figs_dir)

weight_colors = ["#bf0000", "#ffb300", "#fff200", "#ffffbf", "#cccccc"]
weight_cmap = LinearSegmentedColormap.from_list(
    "matrix_weights",
    [
        (0, weight_colors[0]),
        (0.20, weight_colors[1]),
        (0.50, weight_colors[2]),
        (0.75, weight_colors[3]),
        (1, weight_colors[4]),
    ],
)
weight_ticks = [0, 0.20, 0.50, 0.75, 1]
weight_norm = Normalize(vmin=0, vmax=1, clip=True)

#   /* QP 22 */ {0.14654f, 0.39922f, 0.33831f, 0.33015f, 0.38801f, 0.28458f, 0.52113f, 0.03302f, 0.00012f, 0.00023f, 0.00170f, 0.00123f, 0.00008f, 0.00007f, 0.00107f, 0.00050f, 0.12638f, 0.00200f, 0.56012f, 0.17135f, 0.20399f, 0.74240f, 0.21909f, 0.19679f, 0.26552f, 0.01211f, 0.00556f, 0.37361f, 0.00104f, 0.05325f, 0.00137f, 0.00046f, 0.29335f, 1.00000f, 0.41891f, 0.40091f, 0.31241f, 0.66601f, 0.23412f, 0.58596f, 0.00237f, 0.00028f, 0.00136f, 0.00225f, 0.00174f, 0.00045f, 0.00108f, 0.00083f, 0.41439f, 0.73774f, 0.12819f, 0.26452f, 0.01544f, 0.18171f, 0.10722f, 0.54599f, 0.35829f, 0.00430f, 0.00517f, 0.00617f, 0.10999f, 0.00030f, 0.00781f, 0.00845f},
with open(file, "r") as f:
    lines = f.readlines()
    qp_lines = [line for line in lines if "QP" in line and "Default" not in line]
    comparison_qps = (22, 32, 42)
    comparison_matrices = {}
    for line in qp_lines:
        qp_value = int(line.split("QP")[1].split("*/")[0].strip())
        weights_str = line.split("{")[1].split("}")[0].strip()
        weights = [float(w.replace("f", "")) for w in weights_str.split(",")]
        print(f"QP {qp_value}: {weights}")
        # make 8x8 matrix
        matrix = np.array(weights).reshape(8, 8)
        if qp_value in comparison_qps:
            comparison_matrices[qp_value] = matrix
        # give Heatmap of the matrix
        plt.figure(figsize=(10, 8))
        sns.heatmap(
            matrix,
            annot=True,
            fmt=".2f",
            cmap=weight_cmap,
            norm=weight_norm,
            cbar_kws={"ticks": weight_ticks},
        )
        plt.title(f"QP {qp_value} Matrix Gewichte")
        plt.savefig(os.path.join(figs_dir, f"QP_{qp_value}_matrix_weights.png"))
        plt.close()

missing_qps = set(comparison_qps) - comparison_matrices.keys()
if missing_qps:
    raise ValueError(f"Missing matrix weights for QP values: {sorted(missing_qps)}")

fig, axes = plt.subplots(1, len(comparison_qps), figsize=(18, 6))
for ax, qp_value in zip(axes, comparison_qps):
    sns.heatmap(
        comparison_matrices[qp_value],
        annot=True,
        fmt=".2f",
        cmap=weight_cmap,
        norm=weight_norm,
        cbar_kws={"ticks": weight_ticks},
        ax=ax,
    )
    ax.set_title(f"QP {qp_value} Matrix Gewichte")

fig.tight_layout()
fig.savefig(os.path.join(figs_dir, "QP_22_32_42_comparison.png"))
plt.close(fig)
