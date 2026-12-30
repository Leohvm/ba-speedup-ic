import argparse as ap
import glob
import json
import os
import shutil
import pandas as pd



def create_directories(directory: str) -> None:
  """Removes directory if exists and creates a clean output directory."""
  if os.path.exists(directory):
    shutil.rmtree(directory)
    print(f"Existing directory '{directory}' removed.")
  os.makedirs(directory)
  print(f"Created new directory '{directory}'.")


def split_csv_by_qp(source_dir: str, split_dir: str, chunk_size: int = 50000) -> None:
  """Reads large CSV files in chunks and appends rows into QP-specific files."""
  csv_files = glob.glob(os.path.join(source_dir, "*.csv"))
  print(f"STUFE 1: Lese {len(csv_files)} Datei(en) stückweise (Chunksize = {chunk_size}) und verteile nach QP...")

  for file_path in csv_files:
    print(f"Verarbeite: {file_path}")
    for chunk in pd.read_csv(file_path, chunksize=chunk_size):
      for qp_val, group in chunk.groupby("qp"):
        out_file = os.path.join(split_dir, f"qp_{qp_val}.csv")
        write_header = not os.path.exists(out_file)
        group.to_csv(out_file, mode="a", index=False, header=write_header)

  print("Aufteilung abgeschlossen! Alle QP-Dateien wurden erstellt.")


def get_qp_metadata(split_dir: str) -> list[dict]:
  """Gathers QP values and file details from split directory."""
  qp_files = glob.glob(os.path.join(split_dir, "qp_*.csv"))
  metadata = []

  for path in sorted(qp_files):
    filename = os.path.basename(path)
    qp_val = int(filename.replace("qp_", "").replace(".csv", ""))

    metadata.append({
        "qp": qp_val,
        "file_name": filename,
        "file_path": os.path.abspath(path),
    })

  return sorted(metadata, key=lambda x: x["qp"])



def generate_config_file(output_dir: str,use_matrix: bool, metadata: list[dict], config_name: str = "config.json") -> str:
  """Creates a JSON config file listing file count, QP values, and file details."""
  qp_values = [item["qp"] for item in metadata]

  config_data = {
      "timestamp": pd.Timestamp.now().isoformat(),
      "matrix_learn": use_matrix,
      "num_files": len(metadata),
      "qp_values": qp_values,
      "files": metadata,
  }

  config_path = os.path.join(output_dir, config_name)
  with open(config_path, "w", encoding="utf-8") as f:
    json.dump(config_data, f, indent=4)

  print(f"Konfigurationsdatei erstellt: {config_path}")
  return config_path

# Usage example: python model_training/data_pre_processing.py --input ./dat/train/ver2/ --output ./dat/train/ver3/qp_splits/
# or: python model_training/data_pre_processing.py --input ./dat/train/ver2/ --output ./dat/train/ver3/qp_splits/ --matrix
if __name__ == "__main__":
  arg_parser = ap.ArgumentParser(description="Quantization Image Codec Preprocessor")
  arg_parser.add_argument(
      "--input",
      type=str,
      help="Input Data Directory",
      default="dat/train/ver3/",
  )
  arg_parser.add_argument(
      "--output",
      type=str,
      help="Output QP Split Directory",
      default="dat/train/qp_splits/",
  )
  arg_parser.add_argument(
      "--matrix",
      action="store_true",
      help="Reads in Data for Block Matrix",
  )
  args = arg_parser.parse_args()

  file_input_dir = args.input
  file_output_dir = args.output
  use_matrix: bool = args.matrix

  # Execute preprocessing pipeline
  create_directories(file_output_dir)
  split_csv_by_qp(file_input_dir, file_output_dir)

  # Collect metadata and write config file
  qp_metadata = get_qp_metadata(file_output_dir)
  generate_config_file(file_output_dir, use_matrix, qp_metadata)
  print("Datenvorverarbeitung abgeschlossen. Alle QP-Dateien und die Konfigurationsdatei wurden erstellt.")