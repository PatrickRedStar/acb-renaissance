#!/bin/bash
# run_orig.sh ИМЯ: игра без мода, основное сохранение из копии BK, тот же маршрут; в конце мод возвращается
L=$(dirname "$(readlink -f "$0")"); BK=${BK:-$L/../saves-pretest}
SV=$(find ${ACB_PREFIX:-$HOME/.local/share/Steam/steamapps/compatdata/48190/pfx}/drive_c/users/steamuser/"Saved Games" -name SAVES -type d)
bash $L/stop.sh; cp -p "$BK"/SAVES/* "$SV"/ && chmod u+w "$SV"/* || exit 1; bash $L/orig_on.sh on || exit 1; trap 'bash $L/stop.sh; bash $L/orig_on.sh off' EXIT
for k in 1 2 3; do C=$(pgrep -f 'system32.steam.exe .*ACBSP' | tail -1); pkill -x UbisoftGameLaun; sleep .7; setsid python3 $L/relaunch.py $C > $L/start.log 2>&1 < /dev/null &
for i in $(seq 14); do sleep 1; pgrep -x ACBSP.exe >/dev/null && bash $L/shot.sh ${1}_w >/dev/null 2>&1 && break; done; pgrep -x ACBSP.exe >/dev/null && [ -s $L/shots/${1}_w.png ] && break; done
sleep 14; bash $L/k.sh ${1}_t wait:.1; bash $L/k.sh ${1}_menu key:ENTER wait:5 key:ENTER wait:3
python3 -I - $L/shots/${1}_menu.jpg $L/shots/n13_menu.jpg <<'P' || { echo "не меню сохранений"; exit 1; }
import sys; from PIL import Image, ImageChops, ImageStat
a,b=[Image.open(p).convert('L').crop((306,475,540,512)) for p in sys.argv[1:]]; d=ImageStat.Stat(ImageChops.difference(a,b)).mean[0]; print('сверка меню %.1f'%d); sys.exit(d>12)
P
bash $L/k.sh ${1}_s key:ENTER wait:32; bash $L/route.sh $1; date +%T
