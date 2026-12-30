#!/bin/bash
# towall.sh : от загрузки до прохода под аркой (-124,-207, z 6), где стена из двух материалов вплотную
cd "$(dirname "$(readlink -f "$0")")"; RUN=1 timeout 200 python3 -I walk.py goto wl -128 -205 3 > wl.log 2>&1
for t in "-127 -201" "-124 -203" "-129 -205" "-122 -206" "-129 -211" "-126 -203" "-131 -207" "-124 -209"; do
  z=$(python3 drop.py 1 | awk '{print $3}'); awk "BEGIN{exit !($z<8 && $z>4)}" && break
  RUN=1 timeout 12 python3 -I walk.py goto wl $t 1.2 > wl.log 2>&1
done; timeout 40 python3 -I walk.py goto wl -124.1 -206.9 1 6 > wl.log 2>&1; python3 look.py 0 0
