#!/bin/bash
# run_main.sh ИМЯ: чистый запуск текущей сборки, основное сохранение из копии BK, маршрут route.txt
L=$(dirname "$(readlink -f "$0")"); G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"
bash $L/stop.sh; bash $L/main.sh $1 | tail -2; bash $L/k.sh $1_s key:ENTER wait:32; bash $L/route.sh $1; cp "$G/gfx_log.txt" $L/log-$1.txt 2>/dev/null; date +%T
