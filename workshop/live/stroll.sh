#!/bin/bash
# stroll.sh МИНУТ ИМЯ : прогулка ходока по уже загруженной игре; журнал игры копируется в log-ИМЯ.txt
cd "$(dirname "$(readlink -f "$0")")"; export DISPLAY=:0 XAUTHORITY=$(ps -C Xwayland -o args= | grep -oE "/run/user/[^ ]*Xwaylandauth[^ ]*" | head -1)
exec 9>/tmp/acb-live.lock; flock -n 9 || { echo "уже идёт другой прогон"; exit 1; }
python3 -I walk.py $1 $2; r=$?; cp "${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}/gfx_log.txt" log-$2.txt; tail -2 walk-$2.tsv; exit $r
