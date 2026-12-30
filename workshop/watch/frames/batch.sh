#!/bin/sh
# usage: batch.sh <last processed HHMMSS> <sheet name>  -> builds a sheet of the next up to 9 frames, prints their names
D=$(dirname "$0")
F=$(ls "$D"/frames/*.jpg | awk -F/ -v l="$1" '{n=$NF; sub(".jpg","",n); if (n>l) print $0}' | head -9)
[ -z "$F" ] && { echo "no new frames; now $(date +%H%M%S)"; exit 0; }
echo $F | tr ' ' '\n' | sed 's#.*/##; s#.jpg##' | tr '\n' ' '; echo "| now $(date +%H%M%S)"
taskset -c 12-15 nice -n 19 python3 -IB "$D/sheet.py" "$D/sheets/$2.jpg" $F
