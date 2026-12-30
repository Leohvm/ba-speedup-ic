#!/usr/bin/env bash
set -euo pipefail

src=${1:?Usage: $0 SOURCE_DIR DEST_DIR}
dest=${2:?Usage: $0 SOURCE_DIR DEST_DIR}

mkdir -p -- "$dest"

shopt -s nullglob
files=("$src"/*)

for ((i = 1; i < ${#files[@]}; i += 2)); do
  [[ -f "${files[i]}" ]] && cp -- "${files[i]}" "$dest/"
done