#!/bin/bash

maxBPS="*"
if (($# == 0))
then
    echo "Usage: [maxBPS=value] (pdf file) (data file) [(data file) .. (data file)]"
    exit 0
else
    if [[ "$1" == "maxBPS="* ]]
    then
        maxBPS=${1#maxBPS=}
        shift 1
    fi
    if (($# < 2))
    then
      echo "ERROR: Insufficient number of arguments."
      exit 1
    fi
    PDF="$1"
    shift 1
    DAT=($@)
fi

COLORS=("#000000" "#ff0000" "#0000ff" "#00a000" "#ff00ff" "#a0a0a0" "#ffa000" "#00a0ff" "#a08000" "#800080")

NAME=${DAT[0]##*/} NAME=${NAME%.*}
GP="$NAME.gp"
cat <<EOF > "$GP"
set terminal pdfcairo font "Arial,12" size 16cm,10cm
set output '$PDF'
set title '$NAME'
set ylabel 'PSNR [dB]'
set xlabel 'bit rate [bits per sample]'
set xrange [0:$maxBPS]
set key bottom right box
set grid xtics ytics lt 2 lc rgb '#cccccc' lw 0.5
EOF
printf "plot" >> "$GP"
for ((k=0; k<${#DAT[@]}; k++))
do
  dfile=${DAT[$k]}
  TITLE=${dfile%/*} TITLE=${TITLE##*/}
  color=${COLORS[$(($k % ${#COLORS[@]}))]}
  printf " '$dfile' using 1:3 w lp pt 7 ps 0.1 lc rgb '$color' title '$TITLE'," >> "$GP"
done
printf "\n" >> "$GP"
gnuplot "$GP"
rm "$GP"
