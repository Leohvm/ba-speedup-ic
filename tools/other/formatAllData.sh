# Formats this
# 22:	0.8459 bpp	43.2305 dB	inf dB  	3.694 s  	0.029 s
# 24:	0.7226 bpp	41.8339 dB	inf dB  	3.754 s  	0.038 s
# 26:	0.6033 bpp	40.3356 dB	inf dB  	3.304 s  	0.025 s
# 28:	0.5001 bpp	38.8650 dB	inf dB  	3.115 s  	0.025 s
# 30:	0.4131 bpp	37.3564 dB	inf dB  	2.931 s  	0.022 s

# into this
# # file.pgm

# 0.8459 bpp	43.2305 dB
# 0.7226 bpp	41.8339 dB
# 0.6033 bpp	40.3356 dB
# 0.5001 bpp	38.8650 dB
# 0.4131 bpp	37.3564 dB

#!/bin/bash
if (($# == 0))
then
    echo "Usage: (data file) [(data file) .. (data file)]"
    exit 0
else
    DAT_FOLDERS=($@)
    DAT_FOLDERS=("${DAT_FOLDERS[@]%/}")
fi
BASE=$(dirname $(dirname $(readlink -e $0)))
DAT_FILES=($(find "${DAT_FOLDERS[0]}" -mindepth 1 -maxdepth 1 -type f -readable -name "*.dat"))
DAT_FILES=("${DAT_FILES[@]##*/}")
DAT_NAMES=("${DAT_FILES[@]%.*}")
DAT_NAMES=($(printf "%s\n" "${DAT_NAMES[@]}" | sort)) # ensure same order
output_dir="$BASE/dat/formattedData/${DAT_FOLDERS[0]}/"
mkdir -p "$output_dir"
for dfile in "${DAT_NAMES[@]}"
do
    NAME=${dfile##*/} NAME=${NAME%.*}
    printf "# $NAME\n\n" > "$output_dir$dfile.dat"
    awk '{print $2, $3, $4, $5}' "${DAT_FOLDERS[@]/%//$dfile.dat}" >> "$output_dir$dfile.dat"
done


