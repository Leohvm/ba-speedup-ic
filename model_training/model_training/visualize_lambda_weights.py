import re
from pathlib import Path

import matplotlib.pyplot as plt
import numpy as np
import seaborn as sns
from matplotlib.colors import LinearSegmentedColormap, Normalize

NUM_MODES = 67
PLOT_QPS = (22, 24, 26, 28, 30, 32, 34, 36, 38, 40, 42)
LAMBDA_DIR = (
    Path(__file__).resolve().parents[1] / "dat" / "train" / "BVI-classB-8" / "Lambda"
)
WEIGHTS_FILE = LAMBDA_DIR / "lookup_tables_Lambda.txt"
FIGS_DIR = LAMBDA_DIR / "figs"
TABLE_PATTERN = re.compile(r"/\*\s*QP\s+(\d+)([^*]*)\*/\s*\{([^}]*)\}")


def load_learned_weights() -> dict[int, list[float]]:
    weights_by_qp = {}
    seen_qps = set()
    contents = WEIGHTS_FILE.read_text(encoding="utf-8")

    for match in TABLE_PATTERN.finditer(contents):
        qp_value = int(match.group(1))
        if qp_value in seen_qps:
            raise ValueError(f"Duplicate QP entry in {WEIGHTS_FILE}: {qp_value}")
        seen_qps.add(qp_value)
        if "Default" in match.group(2):
            continue

        weights = [
            float(value.strip().removesuffix("f"))
            for value in match.group(3).split(",")
            if value.strip()
        ]
        if len(weights) != NUM_MODES:
            raise ValueError(
                f"QP {qp_value} in {WEIGHTS_FILE} has {len(weights)} weights; "
                f"expected {NUM_MODES}."
            )
        weights_by_qp[qp_value] = weights

    if not weights_by_qp:
        raise ValueError(f"No learned QP weights found in {WEIGHTS_FILE}.")

    return weights_by_qp


def main() -> None:
    weights_by_qp = load_learned_weights()
    missing_qps = set(PLOT_QPS) - weights_by_qp.keys()
    if missing_qps:
        raise ValueError(
            f"Missing learned weights for QP values: {sorted(missing_qps)}"
        )

    qp_values = PLOT_QPS
    weight_matrix = np.asarray([weights_by_qp[qp] for qp in qp_values])
    weight_min = float(weight_matrix.min())
    weight_max = float(weight_matrix.max())

    weight_cmap = LinearSegmentedColormap.from_list(
        "lambda_weights",
        ["#cccccc", "#ffffbf", "#fff200", "#ffb300", "#bf0000"],
    )
    weight_norm = Normalize(vmin=weight_min, vmax=weight_max)
    colorbar_ticks = np.linspace(weight_min, weight_max, num=5)
    mean_weights = weight_matrix.mean(axis=1)
    std_weights = weight_matrix.std(axis=1)
    std_norm = Normalize(vmin=float(std_weights.min()), vmax=float(std_weights.max()))

    FIGS_DIR.mkdir(parents=True, exist_ok=True)
    fig, (ax, mean_ax, std_ax, colorbar_ax) = plt.subplots(
        1,
        4,
        figsize=(22, max(4, len(qp_values) * 0.7)),
        gridspec_kw={"width_ratios": [20, 2.4, 3.2, 0.6], "wspace": 0.25},
    )
    sns.heatmap(
        weight_matrix,
        ax=ax,
        cmap=weight_cmap,
        norm=weight_norm,
        xticklabels=5,
        yticklabels=qp_values,
        cbar_ax=colorbar_ax,
        cbar_kws={"label": "Lambda-Gewicht", "ticks": colorbar_ticks},
    )
    sns.heatmap(
        mean_weights[:, np.newaxis],
        ax=mean_ax,
        cmap=weight_cmap,
        norm=weight_norm,
        annot=True,
        fmt=".2f",
        xticklabels=["Ø"],
        yticklabels=False,
        cbar=False,
    )
    sns.heatmap(
        std_weights[:, np.newaxis],
        ax=std_ax,
        cmap=weight_cmap,
        norm=std_norm,
        annot=True,
        fmt=".3f",
        xticklabels=["σ"],
        yticklabels=False,
        cbar=False,
    )
    ax.set_title("Gelernte Lambda-Gewichte nach QP und Mode")
    ax.set_xlabel("Mode-Index")
    ax.set_ylabel("QP")
    mean_ax.set_title("Mittelwert")
    mean_ax.set_xlabel("")
    mean_ax.set_ylabel("")
    std_ax.set_title("Standardabweichung")
    std_ax.set_xlabel("")
    std_ax.set_ylabel("")
    fig.tight_layout()
    fig.savefig(FIGS_DIR / "lambda_weights_heatmap.png", dpi=150)
    plt.close(fig)


if __name__ == "__main__":
    main()
