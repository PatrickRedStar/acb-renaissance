#!/bin/bash
# roam.sh МИНУТ ЗЕРНО: долгая прогулка по случайному, но повторяемому пути без кнопки действия; снимок каждые ~25 с в shots/roam_N, память и травинки в roam.log.
# Висит или сидит на столбе (подсказка «Спуститься»): жмёт Shift. Трава 0 четыре раза подряд: зашли в помещение или сцену задания, выход с кодом 3
L=$(dirname "$(readlink -f "$0")"); G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; export KBD=1; RANDOM=$2; t1=$(( $(date +%s) + $1*60 )); n=${3:-0}; z=0; echo "ЗЕРНО $2 $(date +%T)" >> $L/roam.log
while [ $(date +%s) -lt $t1 ] && pgrep -x ACBSP.exe >/dev/null; do a=()
for k in 1 2 3 4 5; do s=$((RANDOM%2)); [ $s = 0 ] && s=-1; a+=("cam:$s:0:0.$((RANDOM%8+1))" "st:0:1:$((RANDOM%4+3))"); done
P=pad bash $L/k.sh roam_$n "${a[@]}" >/dev/null 2>&1; p=$(pgrep -x ACBSP.exe); python3 -I - $L/shots/roam_$n.png $L/gfx/hint.png <<'P' && P=pad bash $L/k.sh roam_u st:0:1:.3 btn:B:.2 wait:1 btn:B:.2 wait:1 >/dev/null 2>&1 && echo "спрыгнул" >> $L/roam.log
import sys; from PIL import Image; import numpy as np
b=(1850,150,2460,200); a=np.asarray(Image.open(sys.argv[2]).convert('L'))>200; c=np.asarray(Image.open(sys.argv[1]).convert('L').crop(b))>200; sys.exit(0 if (a&c).sum()/max((a|c).sum(),1)>.7 else 1)
P
g=$(grep -aoE 'травинок [0-9]+ в кадре' "$G/gfx_log.txt" | tail -1 | cut -d' ' -f2)
echo "$(date +%T) $n rss=$(awk '/VmRSS/{print int($2/1024)}' /proc/$p/status 2>/dev/null) трава=$g FAULT=$(grep -ac FAULT "$G/gfx_log.txt")" >> $L/roam.log; n=$((n+1)); [ "$g" = 0 ] && z=$((z+1)) || z=0; [ $z -ge 4 ] && { echo "ВНУТРИ" >> $L/roam.log; exit 3; }; done
pgrep -x ACBSP.exe >/dev/null && echo "КОНЕЦ $(date +%T) игра жива" >> $L/roam.log || { echo "ЗАКРЫЛАСЬ $(date +%T)" >> $L/roam.log; exit 4; }
