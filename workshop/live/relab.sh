#!/bin/bash
# relab.sh МОДУЛЬ.dll : закрыть игру, поставить отладочный модуль, загрузить сохранение и отправить героя к стене под аркой (towall.sh, ответ в towall.log)
cd "$(dirname "$(readlink -f "$0")")"; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"
bash stop.sh | tail -1; sleep 1; cp "$1" "$G/gfx_roma01.dll"; bash lab.sh 0 0; python3 -I online.py || { echo "connect нет"; exit 1; }; rm -f towall.log
bash main.sh ln 2>&1 | tail -1; bash k.sh ln_s key:ENTER wait:24 >/dev/null; python3 -I gfx/focus.py; echo "фокус $?"; date +%T; setsid bash towall.sh > towall.log 2>&1 &
