#!/bin/bash
# usage for example: bash tools/local_training.sh pgm/BVI-classB/ dat/train_BVI-classB/ 8
MAX_JOBS=10
#===== command line arguments =====
if (($# < 2))
then
    echo "Usage:"
    echo "$0 (image folder) (data folder) (number of modes)"
    exit 0
else
    IMG_DIR="$1"
    DAT_DIR="$2"
    NUMMODES="$3"
fi


#===== loop over images =====
BASE=$(dirname $(dirname $(readlink -e $0)))
BINDIR="$BASE/bin"
TESTBIN="$BINDIR/imco"
mkdir -p "$DAT_DIR"
for IMG in $(find "$IMG_DIR" -mindepth 1 -maxdepth 1 -type f -readable \( -name "*.pgm" -o -name "*.y" \))
do
    DAT=${IMG##*/}
    DAT="$DAT_DIR/${DAT%.*}.csv"
    # test the image and write results to data file, suppressing output
    $TESTBIN train -o $IMG -minQP 22 -maxQP 42 -deltaQP 2 -bs 8x8 -numModes $NUMMODES -prune 4 -path $DAT > /dev/null 2>/dev/null &
    echo tested "$IMG" and saved to "$DAT"
    while [ "$(jobs -rp | wc -l)" -ge "$MAX_JOBS" ]; do
        wait -n
    done
done

