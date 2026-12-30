#!/bin/bash
# night.sh ИМЯ [orig] : основное сохранение, 14,5 минут ждём ночи в саду, затем маршрут route.txt; orig - без мода
L=$(dirname "$(readlink -f "$0")"); G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; export KBD=1
exec 9>/tmp/acb-live.lock; flock -n 9 || { echo "уже идёт другой прогон"; exit 1; }
bash $L/stop.sh; [ "$2" = orig ] && { trap 'bash $L/stop.sh; bash $L/orig_on.sh off' EXIT; bash $L/orig_on.sh on; }
bash $L/main.sh $1 9>&- | tail -1; bash $L/k.sh ${1}_s key:ENTER wait:32 >/dev/null; sleep 838; bash $L/route.sh $1 | tail -1; [ "$2" = orig ] || cp "$G/gfx_log.txt" $L/log-$1.txt; echo "$1 готово $(date +%T)"
