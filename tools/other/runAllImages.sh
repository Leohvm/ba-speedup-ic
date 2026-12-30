#!/bin/bash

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
    DAT="$DAT_DIR/${DAT%.*}.dat"
    # test the image and write results to data file, suppressing output
    $TESTBIN test -o $IMG -minQP 22 -maxQP 42 -deltaQP 2 -bs 8x8 -numModes $NUMMODES -prune 2 > "$DAT" 2>/dev/null
    echo tested "$IMG"
done

