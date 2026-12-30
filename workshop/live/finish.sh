#!/bin/bash
# finish.sh ЧЧММ СБОРКА : дождаться ЧЧММ, остановить прогулку, закрыть игру, вернуть свой модуль сборки и сохранения пользователя, всё сверить. Если прогулка встала сама (за ПК человек), игру не трогает.
cd "$(dirname "$(readlink -f "$0")")"; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; V="${ACB_PREFIX:-$HOME/.local/share/Steam/steamapps/compatdata/48190/pfx}/drive_c/users/steamuser/Saved Games/Assassin's Creed Brotherhood/SAVES"; R=../saves-pretest/SAVES
while [ $(date +%H%M) -lt $1 ] && pgrep -f 'wander.sh [0-9]+ wz' >/dev/null; do sleep 5; done
tail -4 wander.log; echo "FAULT $(grep -ac FAULT "$G/gfx_log.txt")"; pid=$(pgrep -x ACBSP.exe); [ -n "$pid" ] && ps -o etime=,rss= -p $pid
if ! pgrep -f 'wander.sh [0-9]+ wz' >/dev/null && grep -q 'фокус у человека' wander.log; then echo "за ПК человек: игру не трогаю"; exit 3; fi
pkill -f 'wander.sh [0-9]+ wz'; pkill -TERM -f 'walk.py [0-9]+ wz'; sleep 2; bash stop.sh | tail -1; sleep 2; pgrep -x ACBSP.exe >/dev/null && { echo "игра не закрылась"; exit 4; }
rm -f "$G/lab.txt"; bash dbg.sh off $2; cmp "$G/gfx_roma01.dll" ../$2/module/dist/gfx_roma01.dll && echo "модуль свой"; [ -f "$G/d3d9.dll" ] && [ ! -e "$G/mod-off" ] && echo "мод включён"
cp -p $R/* "$V/" && chmod u+w "$V"/* && for f in $R/*; do cmp "$f" "$V/$(basename "$f")" || echo "РАЗНИЦА $f"; done; echo "сохранения сверены: $(ls $R | wc -l) файлов, в папке $(ls "$V" | wc -l)"
