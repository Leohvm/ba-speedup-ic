import argparse as ap
import glob
import json
import os
import shutil
from collections.abc import Callable, Iterator

import numpy as np
import pandas as pd
import pyarrow as pa
import pyarrow.parquet as pq

TRAIN_SHUFFLE_SEED = 42
SPLIT_NAMES = ("train", "validation", "test")
NUM_MODES = 67

BINARY_RECORD_DTYPE = np.dtype(
    [
        ("x", "<i4"),
        ("y", "<i4"),
        ("qp", "<i4"),
        ("lambda", "<f8"),
        ("cost", "<f8", (NUM_MODES,)),
        ("satd_dist", "<f8", (NUM_MODES,)),
        ("satd_rate", "<f8", (NUM_MODES,)),
    ]
)


def create_directories(directory: str) -> None:
    """Remove an existing output directory and create a fresh replacement."""
    if os.path.exists(directory):
        shutil.rmtree(directory)
        print(f"Existing directory '{directory}' removed.")
    os.makedirs(directory)
    print(f"Created new directory '{directory}'.")


def get_split_name_for_row(row_index: int) -> str:
    """Map global row counts to train/validation/test split assignments."""
    remainder = row_index % 10
    if remainder == 0:
        return "validation"
    if remainder == 1:
        return "test"
    return "train"


def get_qp_shard_path(split_dir: str, split_name: str, qp_value: int) -> str:
    """Build the destination folder for one QP bucket in a split."""
    return os.path.join(split_dir, split_name, f"qp_{qp_value}")


def write_group_to_parquet(
    group: pd.DataFrame,
    split_dir: str,
    split_name: str,
    qp_value: int,
    chunk_size: int,
    writers: dict[tuple[str, int], pq.ParquetWriter],
    schemas: dict[tuple[str, int], pa.Schema],
    shard_indices: dict[tuple[str, int], int],
    shard_rows: dict[tuple[str, int], int],
) -> None:
    """Write a split/QP group across one or more Parquet shard files."""
    writer_key = (split_name, qp_value)
    qp_dir = get_qp_shard_path(split_dir, split_name, qp_value)
    os.makedirs(qp_dir, exist_ok=True)

    group_start = 0
    while group_start < len(group):
        if writer_key not in writers:
            shard_index = shard_indices.get(writer_key, 0)
            out_file = os.path.join(qp_dir, f"part-{shard_index:05d}.parquet")
            table = pa.Table.from_pandas(
                group.iloc[group_start : group_start + chunk_size],
                preserve_index=False,
            )
            schemas[writer_key] = table.schema
            writers[writer_key] = pq.ParquetWriter(
                out_file,
                table.schema,
                compression="snappy",
            )
            shard_rows[writer_key] = 0

        remaining = chunk_size - shard_rows[writer_key]
        part = group.iloc[group_start : group_start + remaining]
        table = pa.Table.from_pandas(part, preserve_index=False)
        if table.schema != schemas[writer_key]:
            table = table.cast(schemas[writer_key])

        writers[writer_key].write_table(table)
        written_rows = len(part)
        group_start += written_rows
        shard_rows[writer_key] += written_rows

        if shard_rows[writer_key] == chunk_size:
            writers[writer_key].close()
            del writers[writer_key]
            shard_indices[writer_key] = shard_indices.get(writer_key, 0) + 1


def process_input_chunks(
    input_files: list[str],
    split_dir: str,
    chunk_reader: Callable[[str, int], Iterator[pd.DataFrame]],
    chunk_size: int = 50000,
    input_format: str = "CSV",
) -> None:
    """Create deterministic train, validation, and test Parquet shards."""
    print(
        f"STUFE 1: Lese {len(input_files)} {input_format}-Datei(en) stückweise "
        "und erstelle Train/Val/Test-Parquet-Shards..."
    )

    writers: dict[tuple[str, int], pq.ParquetWriter] = {}
    schemas: dict[tuple[str, int], pa.Schema] = {}
    shard_indices: dict[tuple[str, int], int] = {}
    shard_rows: dict[tuple[str, int], int] = {}
    row_offset = 0

    try:
        for file_path in input_files:
            print(f"Verarbeite: {file_path}")
            for chunk in chunk_reader(file_path, chunk_size):
                split_names = pd.Series(
                    [
                        get_split_name_for_row(i)
                        for i in range(row_offset, row_offset + len(chunk))
                    ],
                    index=chunk.index,
                )
                row_offset += len(chunk)

                for (split_name, qp_value), group in chunk.groupby(
                    [split_names, chunk["qp"]],
                    sort=False,
                ):
                    qp_int_value = int(qp_value)
                    if split_name == "train":
                        group = group.sample(
                            frac=1,
                            random_state=TRAIN_SHUFFLE_SEED + row_offset + qp_int_value,
                        )
                    write_group_to_parquet(
                        group=group,
                        split_dir=split_dir,
                        split_name=str(split_name),
                        qp_value=qp_int_value,
                        chunk_size=chunk_size,
                        writers=writers,
                        schemas=schemas,
                        shard_indices=shard_indices,
                        shard_rows=shard_rows,
                    )
    finally:
        for writer in writers.values():
            writer.close()

    print("Aufteilung abgeschlossen! Train/Val/Test-Segmente wurden erstellt.")


def read_csv_chunks(file_path: str, chunk_size: int) -> Iterator[pd.DataFrame]:
    """Yield chunks from one CSV input file."""
    yield from pd.read_csv(file_path, chunksize=chunk_size)


def binary_record_to_dataframe(records: np.ndarray) -> pd.DataFrame:
    """Convert C++ binary records to the column layout used by training."""
    columns: dict[str, np.ndarray] = {
        "x": records["x"],
        "y": records["y"],
        "qp": records["qp"],
        "lambda": records["lambda"],
    }
    for field_name, column_prefix in (
        ("cost", "cost"),
        ("satd_dist", "satd_dist"),
        ("satd_rate", "satd_rate"),
    ):
        for mode in range(NUM_MODES):
            columns[f"{column_prefix}_{mode}"] = records[field_name][:, mode]
    return pd.DataFrame(columns)


def read_binary_chunks(file_path: str, chunk_size: int) -> Iterator[pd.DataFrame]:
    """Yield records written by Encoder::xSaveTrainCostInfoBin."""
    record_size = BINARY_RECORD_DTYPE.itemsize
    file_size = os.path.getsize(file_path)
    if file_size % record_size != 0:
        raise ValueError(
            f"Binary file has an incomplete record: {file_path} "
            f"({file_size} bytes, expected multiples of {record_size})."
        )

    with open(file_path, "rb") as binary_file:
        records = np.fromfile(
            binary_file,
            dtype=BINARY_RECORD_DTYPE,
            count=chunk_size,
        )
        while records.size:
            yield binary_record_to_dataframe(records)
            records = np.fromfile(
                binary_file,
                dtype=BINARY_RECORD_DTYPE,
                count=chunk_size,
            )


def split_csv_by_qp(
    source_dir: str,
    split_dir: str,
    chunk_size: int = 50000,
) -> None:
    """Read CSV files and create deterministic Parquet shards."""
    csv_files = sorted(glob.glob(os.path.join(source_dir, "*.csv")))
    process_input_chunks(csv_files, split_dir, read_csv_chunks, chunk_size)


def split_binary_by_qp(
    source_dir: str,
    split_dir: str,
    chunk_size: int = 50000,
) -> None:
    """Read C++ binary cost files and create deterministic Parquet shards."""
    binary_files = sorted(glob.glob(os.path.join(source_dir, "*.bin")))
    process_input_chunks(
        binary_files,
        split_dir,
        read_binary_chunks,
        chunk_size,
        input_format="binary",
    )


def get_qp_metadata(split_dir: str) -> list[dict]:
    """Gather QP values and file details from a split directory."""
    metadata: list[dict] = []

    for qp_dir in sorted(glob.glob(os.path.join(split_dir, "qp_*"))):
        qp_value = int(os.path.basename(qp_dir).replace("qp_", ""))
        parquet_paths = sorted(glob.glob(os.path.join(qp_dir, "part-*.parquet")))
        metadata.append(
            {
                "qp": qp_value,
                "file_name": os.path.basename(qp_dir),
                "file_path": os.path.abspath(parquet_paths[0]),
                "file_paths": [os.path.abspath(path) for path in parquet_paths],
            }
        )

    return sorted(metadata, key=lambda entry: entry["qp"])


def generate_config_file(
    output_dir: str,
    use_matrix: bool,
    metadata: list[dict],
    config_name: str = "config.json",
) -> str:
    """Create a JSON summary for one split or for the top-level output directory."""
    config_data = {
        "timestamp": pd.Timestamp.now().isoformat(),
        "matrix_learn": use_matrix,
        "num_files": len(metadata),
        "qp_values": [item["qp"] for item in metadata],
        "files": metadata,
    }

    config_path = os.path.join(output_dir, config_name)
    with open(config_path, "w", encoding="utf-8") as config_file:
        json.dump(config_data, config_file, indent=4)

    print(f"Konfigurationsdatei erstellt: {config_path}")
    return config_path


def build_split_metadata(output_dir: str, use_matrix: bool) -> dict[str, list[dict]]:
    """Collect metadata for all dataset splits and write matching config files."""
    split_metadata: dict[str, list[dict]] = {}
    for split_name in SPLIT_NAMES:
        split_path = os.path.join(output_dir, split_name)
        qp_metadata = get_qp_metadata(split_path)
        split_metadata[split_name] = qp_metadata
        generate_config_file(split_path, use_matrix, qp_metadata)

    generate_config_file(output_dir, use_matrix, split_metadata["train"])
    return split_metadata


def parse_args() -> ap.Namespace:
    """Parse command-line arguments for the preprocessing job."""
    parser = ap.ArgumentParser(description="Quantization Image Codec Preprocessor")
    parser.add_argument(
        "--input",
        type=str,
        help="Input Data Directory",
        default="dat/train/ver3/",
    )
    parser.add_argument(
        "--output",
        type=str,
        help="Output QP Split Directory",
        default="dat/train/qp_splits_parquet/",
    )
    parser.add_argument(
        "--matrix",
        action="store_true",
        help="Reads in Data for Block Matrix",
    )
    parser.add_argument(
        "--binary",
        action="store_true",
        help="Read binary cost files written by Encoder::xSaveTrainCostInfoBin",
    )
    args = parser.parse_args()
    if args.binary and args.matrix:
        parser.error("--binary cannot be combined with --matrix")
    return args


# Usage example: python model_training/data_pre_processing2.py --input ./dat/train/ver2/ --output ./dat/train/ver3/qp_splits_parquet/
# or: python model_training/data_pre_processing2.py --input ./dat/train/ver2/ --output ./dat/train/ver3/qp_splits_parquet/ --matrix
# or: python model_training/data_pre_processing2.py --input ./dat/train/ver3/bin/ --output ./dat/train/ver3/qp_splits_parquet/ --binary
if __name__ == "__main__":
    args = parse_args()
    file_input_dir = args.input
    file_output_dir = args.output
    use_matrix = args.matrix

    create_directories(file_output_dir)
    if args.binary:
        split_binary_by_qp(file_input_dir, file_output_dir)
    else:
        split_csv_by_qp(file_input_dir, file_output_dir)
    build_split_metadata(file_output_dir, use_matrix)

    print(
        "Datenvorverarbeitung abgeschlossen. Train/Val/Test-Konfigurationen wurden erstellt."
    )
