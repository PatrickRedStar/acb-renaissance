#!/bin/bash
# toriver.sh МОДУЛЬ.dll : поставить отладочный модуль, загрузить сохранение и завести героя в реку у (92,-147); ответ в toriver.log
cd "$(dirname "$(readlink -f "$0")")"; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"
bash stop.sh | tail -1; sleep 1; cp "$1" "$G/gfx_roma01.dll"; bash lab.sh 0 0; python3 -I online.py || { echo "connect нет"; exit 1; }
bash main.sh ln 2>&1 | tail -1; bash k.sh ln_s key:ENTER wait:24 >/dev/null; python3 -I gfx/focus.py; echo "фокус $?"
RUN=1 timeout 150 python3 -I walk.py goto wl 108 -141 3 | tail -1; RUN=1 timeout 25 python3 -I walk.py goto wl 92 -147.2 2 | tail -1; python3 look.py 0 0; echo "готово $(date +%T)"
