#!/bin/bash
# dbg.sh ИМЯ МОДУЛЬ.dll : подменить модуль в папке игры и снять улицу rim.sh; вернуть установленный модуль: dbg.sh off СБОРКА
L=$(dirname "$(readlink -f "$0")"); G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; bash $L/stop.sh >/dev/null
[ "$1" = off ] && { cp "$L/../$2/module/dist/gfx_roma01.dll" "$G/"; sha256sum "$G/gfx_roma01.dll" | cut -c1-12; exit; }
cp "$2" "$G/gfx_roma01.dll"; bash $L/rim.sh $1
