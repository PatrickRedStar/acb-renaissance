#!/bin/bash
# rim.sh ИМЯ [ACB_X=0 ...]: чистый запуск с переключателями, взгляд на улицу (как шаг 2 маршрута), 6 снимков через 2 с
L=$(dirname "$(readlink -f "$0")"); n=$1; shift; [ -n "$1" ] && export "$@"; export KBD=1
exec 9>/tmp/acb-live.lock; flock -n 9 || { echo "уже идёт другой прогон"; exit 1; }
bash $L/stop.sh >/dev/null; R=relaunch_env.py bash $L/main.sh rim_$n 2>&1 9>&- | grep -v '^('; bash $L/k.sh rim_$n key:ENTER wait:31 >/dev/null
P=pad bash $L/k.sh rim_${n}_0 cam:1:0:1 wait:.3 cam:1:0:1 wait:.5 >/dev/null; for i in 1 2 3 4 5; do sleep 1.5; bash $L/shot.sh rim_${n}_$i >/dev/null; done; echo "$n готово $(date +%T)"
