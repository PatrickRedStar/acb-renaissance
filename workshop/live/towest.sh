#!/bin/bash
# towest.sh : после загрузки добежать до стены Анимуса на реке у (-486,-96); ответ в towest.log
cd "$(dirname "$(readlink -f "$0")")"; for i in 1 2 3; do RUN=1 timeout 200 python3 -I walk.py goto we -478 -94 10 | tail -1; p=$(python3 look.py 0 0); echo "$i $p"; [ $(echo $p | awk '{d=($1+486)^2+($2+96)^2; print (d<900)}') = 1 ] && break; done; echo "готово $(date +%T)"
