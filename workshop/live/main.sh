#!/bin/bash
# main.sh ИМЯ [сек]: вернуть первое сохранение из копии BK, запустить игру и дойти до выбора сохранения; загрузку делает load. Основное сохранение игрока трогать только с его разрешения; после тестов вернуть копию BK
L=$(dirname "$(readlink -f "$0")"); BK=${BK:-$L/../saves-pretest}
SV=$(find ${ACB_PREFIX:-$HOME/.local/share/Steam/steamapps/compatdata/48190/pfx}/drive_c/users/steamuser/"Saved Games" -name SAVES -type d)
pgrep -x ACBSP.exe >/dev/null && { echo "уже запущена"; exit 1; }
cp -p "$BK"/SAVES/* "$SV"/ && chmod u+w "$SV"/* || exit 1
for r in 1 2; do timeout 100 bash $L/start.sh | tail -1; pgrep -x ACBSP.exe >/dev/null && break; done
bash $L/k.sh $1_menu key:ENTER wait:5 key:ENTER wait:3
