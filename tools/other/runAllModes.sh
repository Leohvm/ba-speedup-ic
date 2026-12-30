#!/bin/bash
MAX_JOBS=10
#===== command line arguments =====
if (($# < 1))
then
    echo "Usage:"
    echo "$0 (img folder) (data folder)"
    exit 0
else
    IMG_DIR="$1"
    DAT_DIR="$2"
fi

# mode_list=(1 2 3 4 5 6 7 8 9 10 11 12 13 15 19 24 28 32 39 45 49 55 60 67)
mode_list = ($(seq 1  67 ))

for mode in "${mode_list[@]}"; do
  printf "Testing # modes %02d\n" "$mode"
  bash tools/runAllImages.sh \
    "$IMG_DIR" \
    "$DAT_DIR/num_modes_${mode}" \
    "$mode" \
    > /dev/null &

  while [ "$(jobs -rp | wc -l)" -ge "$MAX_JOBS" ]; do
    wait -n
  done
done
wait