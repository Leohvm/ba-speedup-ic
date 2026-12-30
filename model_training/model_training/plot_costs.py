import argparse
import json
import os
import re
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
import pyarrow.parquet as pq
from matplotlib.colors import LogNorm
from pathlib import Path

from Dataset import (
    QpLambdaIterableDataset,
    QpStatsIterableDataset,
    get_parquet_row_count,
)

NUM_MODES = 67
COST_COLS = [f"cost_{i}" for i in range(NUM_MODES)]
C_DIST_COLS = [f"satd_dist_{i}" for i in range(NUM_MODES)]
C_RATE_COLS = [f"satd_rate_{i}" for i in range(NUM_MODES)]

WORKING_DIR = "dat/train/BVI-classB-8/Lambda"
CONFIG_PATH = os.path.join(WORKING_DIR, "qp_splits_parquet/config.json")
WEIGHTS_PATH = os.path.join(WORKING_DIR, "lookup_tables_Lambda.txt")
DATA_DIR = os.path.join(WORKING_DIR, "figs")
STATS_DATA_DIR = "dat/train/ver4"
SELECTED_QP: list[int] = [22, 24, 26, 28, 30, 32, 34, 36, 38, 40, 42]
STATS_SAMPLE_COUNT = 5
RANDOM_SEED: int = 42
DEFAULT_PLOT = "cost"
USE_DEFAULT_WEIGHTS = False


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


def load_weights(weights_path: str) -> dict[int, list[float]]:
    """Load Lambda weight vectors from the generated C++ lookup table."""
    table_pattern = re.compile(
        r"/\*\s*QP\s+(\d+)[^*]*\*/\s*\{([^}]*)\}",
        re.MULTILINE,
    )
    weights: dict[int, list[float]] = {}

    with Path(weights_path).open(encoding="utf-8") as weights_file:
        contents = weights_file.read()

    for match in table_pattern.finditer(contents):
        qp = int(match.group(1))
        if qp in weights:
            raise ValueError(f"Duplicate QP entry in {weights_path}: {qp}")

        values = [
            float(value.strip().removesuffix("f"))
            for value in match.group(2).split(",")
            if value.strip()
        ]
        if len(values) != NUM_MODES:
            raise ValueError(
                f"QP {qp} in {weights_path} has {len(values)} weights; "
                f"expected {NUM_MODES}."
            )
        if USE_DEFAULT_WEIGHTS:
            weights[qp] = [np.sqrt(2)] * NUM_MODES
        else:
            weights[qp] = values
        print(f"Loaded weights for QP {qp}: {weights[qp]}")

    if not weights:
        raise ValueError(f"No QP weight rows found in {weights_path}.")

    return weights


def generate_plot(
    qp_value: int,
    config_path: str = CONFIG_PATH,
    weights_path: str = WEIGHTS_PATH,
    data_dir: str = DATA_DIR,
) -> dict[str, float]:
    """Plots the real cost vs the predicted cost for a given QP value."""
    # Ensure output directory exists
    os.makedirs(data_dir, exist_ok=True)

    # Get files and metadata for this specific QP
    parquet_files = get_qp_files(config_path, qp_value)
    row_count = get_parquet_row_count(parquet_files)
    lambda_val = get_lambda_value(parquet_files[0])
    weights = load_weights(weights_path)
    if qp_value not in weights:
        raise ValueError(f"QP {qp_value} is missing from {weights_path}.")

    # Initialize your custom iterable dataset
    dataset = QpLambdaIterableDataset(
        parquet_files=parquet_files,
        row_count=row_count,
        cost_columns=COST_COLS,
        distortion_columns=C_DIST_COLS,
        rate_columns=C_RATE_COLS,
        shuffle_shards=False,
    )

    # Columns to stream: we want to compare actual cost (e.g., sum or mode 0)
    # against distortion + lambda * rate
    # For demonstration, we'll aggregate across the primary cost/distortion/rate columns
    bins = 150
    columns_to_load = [COST_COLS[0], C_DIST_COLS[0], C_RATE_COLS[0]]

    max_cost = 0.0
    max_predicted_cost = 0.0
    for batch in dataset._iter_batches(columns_to_load):
        costs = batch[COST_COLS[0]].to_numpy(dtype=np.float32)
        dist = batch[C_DIST_COLS[0]].to_numpy(dtype=np.float32)
        rate = batch[C_RATE_COLS[0]].to_numpy(dtype=np.float32)
        pred_costs = dist + (weights[qp_value][0] * np.sqrt(lambda_val) * rate)
        max_cost = max(max_cost, float(np.max(costs)))
        max_predicted_cost = max(max_predicted_cost, float(np.max(pred_costs)))

    x_range = (0.0, max_predicted_cost if max_predicted_cost > 0 else 1.0)
    y_range = (0.0, max_cost if max_cost > 0 else 1.0)
    H_accumulated = np.zeros((bins, bins))
    total_points = 0
    outlier_points = 0
    error_sum = 0.0

    for batch in dataset._iter_batches(columns_to_load):
        costs = batch[COST_COLS[0]].to_numpy(dtype=np.float32)
        dist = batch[C_DIST_COLS[0]].to_numpy(dtype=np.float32)
        rate = batch[C_RATE_COLS[0]].to_numpy(dtype=np.float32)

        # Match the model used by trainingLambda.calculate_loss.
        pred_costs = dist + (weights[qp_value][0] * np.sqrt(lambda_val) * rate)

        # Accumulate metrics
        error_sum += np.sum(np.abs(costs - pred_costs))
        total_points += len(costs)
        in_range = (
            (pred_costs >= x_range[0])
            & (pred_costs <= x_range[1])
            & (costs >= y_range[0])
            & (costs <= y_range[1])
        )
        outlier_points += int((~in_range).sum())

        # Compute chunk 2D histogram and add to running total
        hist, _, _ = np.histogram2d(
            pred_costs[in_range],
            costs[in_range],
            bins=bins,
            range=[x_range, y_range],
        )
        H_accumulated += hist

    # Plotting the 2D Histogram
    plt.figure(figsize=(8, 6))
    plt.imshow(
        H_accumulated.T,
        origin="lower",
        extent=[x_range[0], x_range[1], y_range[0], y_range[1]],
        cmap="YlOrBr",
        norm=LogNorm(vmin=1, vmax=max(2, H_accumulated.max())),
        aspect="auto",
    )
    plt.colorbar(label="Frequency (Number of Points) - Log Scale")
    if outlier_points:
        plt.plot(
            x_range[1],
            y_range[1],
            "rx",
            markersize=10,
            label=f"Number of Outliers ({outlier_points})",
        )
    plt.xlim(x_range)
    plt.ylim(y_range)

    plt.title(
        f"Real Cost vs Predicted Cost (QP={qp_value}, $\\lambda$={lambda_val:.4f})"
    )
    plt.xlabel("Predicted Cost (J)")
    plt.ylabel("Real Cost (J)")

    # Save the figure
    plot_path = os.path.join(data_dir, f"qp_{qp_value}_cost_comparison.png")
    plt.savefig(plot_path, dpi=300, bbox_inches="tight")
    plt.close()

    print(f"Successfully generated and saved plot for QP {qp_value} to {plot_path}")

    # Return useful aggregate statistics
    mean_mae = float(error_sum / max(total_points, 1))
    print(
        f"Finished plotting for QP {qp_value}: Total Points={total_points}, Outliers={outlier_points}, Mean MAE={mean_mae:.6f}"
    )
    return {
        "qp": float(qp_value),
        "lambda": lambda_val,
        "total_points": float(total_points),
        "mean_absolute_error": mean_mae,
    }


def normalize_pd(values: pd.DataFrame) -> pd.DataFrame:
    """Normalize each sampled series to the range 0..1."""
    value_range = values.max() - values.min()
    return (values - values.min()).div(value_range.mask(value_range == 0, 1))


def create_stats_dataset(
    config_path: str,
    qp_value: int,
    columns: list[str],
    seed: int = RANDOM_SEED,
) -> QpStatsIterableDataset:
    """Return a streaming IterableDataset for one QP from a Parquet config."""
    parquet_files = get_qp_files(config_path, qp_value)
    return QpStatsIterableDataset(
        parquet_files=parquet_files,
        row_count=get_parquet_row_count(parquet_files),
        columns=columns,
        shuffle_shards=False,
        seed=seed,
    )


def generate_stats_plots(
    data_dir: str,
    qp_value: int | list[int] | tuple[int, ...] | None = None,
    sample_count: int = 5,
    seed: int | None = None,
    config_path: str | None = None,
) -> None:
    """Create RDO/SATD statistics plots from streaming Parquet data."""
    if isinstance(qp_value, (list, tuple)):
        for current_qp in qp_value:
            generate_stats_plots(
                data_dir,
                current_qp,
                sample_count,
                seed,
                config_path,
            )
        return

    resolved_config = (
        Path(config_path)
        if config_path is not None
        else Path(data_dir, "qp_splits_parquet", "config.json")
    )
    if not resolved_config.is_file():
        raise FileNotFoundError(f"Parquet dataset config not found: {resolved_config}")

    rdo_dist_cols = [f"rdo_dist_{i}" for i in range(NUM_MODES)]
    rdo_rate_cols = [f"rdo_rate_{i}" for i in range(NUM_MODES)]
    satd_dist_cols = [f"satd_dist_{i}" for i in range(NUM_MODES)]
    satd_rate_cols = [f"satd_rate_{i}" for i in range(NUM_MODES)]
    cost_cols = [f"cost_{i}" for i in range(NUM_MODES)]

    _, available_qp_values = load_config(str(resolved_config))
    selected_qp = qp_value if qp_value is not None else available_qp_values[0]
    if selected_qp not in available_qp_values:
        raise ValueError(f"QP {selected_qp} is missing from {resolved_config}.")

    parquet_files = get_qp_files(str(resolved_config), selected_qp)
    parquet_columns = set(pq.ParquetFile(parquet_files[0]).schema.names)
    has_rdo_stats = set(rdo_dist_cols + rdo_rate_cols).issubset(parquet_columns)
    if has_rdo_stats:
        required_columns = (
            rdo_dist_cols
            + rdo_rate_cols
            + satd_dist_cols
            + satd_rate_cols
            + ["lambda"]
        )
    else:
        required_columns = cost_cols + satd_dist_cols + satd_rate_cols + ["lambda"]

    missing_columns = sorted(set(required_columns) - parquet_columns)
    if missing_columns:
        raise ValueError(
            f"Missing columns in Parquet statistics data: {', '.join(missing_columns)}"
        )

    dataset = create_stats_dataset(
        str(resolved_config),
        selected_qp,
        required_columns,
        RANDOM_SEED if seed is None else seed,
    )
    rng = np.random.default_rng(RANDOM_SEED if seed is None else seed)
    reservoir: list[pd.Series] = []
    total_rows = 0
    for batch in dataset:
        for _, row in batch.iterrows():
            total_rows += 1
            if len(reservoir) < sample_count:
                reservoir.append(row)
            else:
                replacement = int(rng.integers(total_rows))
                if replacement < sample_count:
                    reservoir[replacement] = row

    if not reservoir:
        raise ValueError(f"QP {selected_qp} has no rows in {resolved_config}.")
    if total_rows < sample_count:
        raise ValueError(
            f"QP {selected_qp} contains {total_rows} rows, "
            f"but {sample_count} samples were requested."
        )

    frame = pd.DataFrame(reservoir)
    lambda_value = float(frame["lambda"].iloc[0])
    figures_dir = Path(data_dir, "figs")
    figures_dir.mkdir(parents=True, exist_ok=True)

    if has_rdo_stats:
        for index in range(2):
            row = frame.iloc[index % len(frame)]
            dist_rdo = row[rdo_dist_cols].to_frame().T
            rate_rdo = row[rdo_rate_cols].to_frame().T
            dist_satd = row[satd_dist_cols].to_frame().T
            rate_satd = row[satd_rate_cols].to_frame().T

            figure, axes = plt.subplots(1, 2, figsize=(12, 5))
            axes[0].plot(normalize_pd(dist_rdo), label="RDO", marker="o")
            axes[0].plot(normalize_pd(dist_satd), label="SATD", marker="s")
            axes[0].set(xlabel="Mode", ylabel="Distortion (normalized)")
            axes[0].set_title("Distortion Comparison")
            axes[0].legend()
            axes[1].plot(normalize_pd(rate_rdo), label="RDO", marker="o")
            axes[1].plot(normalize_pd(rate_satd), label="SATD", marker="s")
            axes[1].set(xlabel="Mode", ylabel="Rate (normalized)")
            axes[1].set_title("Rate Comparison")
            axes[1].legend()
            figure.tight_layout()
            figure.savefig(figures_dir / f"dist_rate_comparison_{index}.png")
            plt.close(figure)

    for index in range(sample_count):
        row = frame.iloc[index]
        if has_rdo_stats:
            cost_rdo = row[rdo_dist_cols].to_numpy() + row[rdo_rate_cols].to_numpy()
        else:
            cost_rdo = row[cost_cols].to_numpy()
        cost_satd = row[satd_dist_cols].to_numpy() + (
            2 * np.sqrt(lambda_value) * row[satd_rate_cols].to_numpy()
        )

        figure, axis = plt.subplots(figsize=(10, 6))
        axis.plot(normalize_pd(pd.DataFrame(cost_rdo).T), label="RDO", marker="o")
        axis.plot(normalize_pd(pd.DataFrame(cost_satd).T), label="SATD", marker="s")
        axis.set(xlabel="Mode", ylabel="Cost (normalized)")
        axis.set_title(f"Cost Comparison (QP={selected_qp})")
        axis.legend()
        figure.tight_layout()
        figure.savefig(figures_dir / f"cost_comparison_{index}.png")
        plt.close(figure)

    print(f"Saved statistics plots for QP {selected_qp} to {figures_dir}")


"""
python model_training/plot_costs.py --plot stats
python model_training/plot_costs.py --plot cost
"""


def main() -> None:
    """Generate selected plots from Parquet-based data."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--plot",
        choices=("cost", "stats", "both"),
        default=DEFAULT_PLOT,
        help=f"Plot type to generate (default: {DEFAULT_PLOT}).",
    )
    args = parser.parse_args()

    if args.plot in ("cost", "both"):
        _, qp_values = load_config(CONFIG_PATH)
        qp_values = SELECTED_QP if SELECTED_QP is not None else qp_values
        for qp_value in qp_values:
            generate_plot(qp_value, CONFIG_PATH, WEIGHTS_PATH, DATA_DIR)

    if args.plot in ("stats", "both"):
        generate_stats_plots(
            STATS_DATA_DIR, SELECTED_QP, STATS_SAMPLE_COUNT, RANDOM_SEED, CONFIG_PATH
        )


if __name__ == "__main__":
    main()
