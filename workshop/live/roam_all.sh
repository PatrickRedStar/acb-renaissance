#!/bin/bash
# roam_all.sh МИНУТ: чистый запуск и roam.sh; зашли в помещение - заново с другим зерном (до 8 раз)
L=$(dirname "$(readlink -f "$0")"); : > $L/roam.log; export KBD=1
for s in 11 12 13 14 15 16 17 18; do bash $L/stop.sh >/dev/null; bash $L/main.sh roam 2>&1 | grep -v '^('; bash $L/k.sh roam_load key:ENTER wait:31 >/dev/null; bash $L/roam.sh $1 $s; [ $? = 3 ] || break; done; tail -1 $L/roam.log
