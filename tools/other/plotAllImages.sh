#!/bin/bash

prefix=""
if (($# == 0))
then
    echo "Usage: [maxBPS=value] (pdf file) (data file) [(data file) .. (data file)]"
    exit 0
else
    if [[ "$1" == "maxBPS="* ]]
    then
        prefix="$1"
        shift 1
    fi
    if (($# < 2))
    then
      echo "ERROR: Insufficient number of arguments."
      exit 1
    fi
    FINAL_PDF="$1"
    shift 1
    DAT_FOLDERS=($@)
    DAT_FOLDERS=("${DAT_FOLDERS[@]%/}")
fi

BASE=$(dirname $(dirname $(readlink -e $0)))
DAT_FILES=($(find "${DAT_FOLDERS[0]}" -mindepth 1 -maxdepth 1 -type f -readable -name "*.dat"))
DAT_FILES=("${DAT_FILES[@]##*/}")
DAT_NAMES=("${DAT_FILES[@]%.*}")
DAT_NAMES=($(printf "%s\n" "${DAT_NAMES[@]}" | sort)) # ensure same order
PDF_FILES=()
for name in "${DAT_NAMES[@]}"
do
    $BASE/tools/plotImage.sh $prefix $name.pdf "${DAT_FOLDERS[@]/%//$name.dat}"
    PDF_FILES+=("$name.pdf")
    echo plotted "$name.pdf"
done

pdfjam --fitpaper true --rotateoversize true -o "$FINAL_PDF" --landscape "${PDF_FILES[@]}" 2>/dev/null
rm "${PDF_FILES[@]}"

