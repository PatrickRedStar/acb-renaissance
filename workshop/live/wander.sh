#!/bin/bash
# wander.sh ЧЧММ ИМЯ : гулять до ЧЧММ. Ходок вышел (гибель, вход, сцена): если через 25 с координаты и трава снова идут, гулять дальше; иначе перезапуск игры с копией сохранения.
# Останов: за ПК человек (фокус ушёл), Connect без связи, три неудачных запуска подряд. Всё в wander.log
cd "$(dirname "$(readlink -f "$0")")"; export RUN=1 DISPLAY=:0 XAUTHORITY=$(ps -C Xwayland -o args= | grep -oE "/run/user/[^ ]*Xwaylandauth[^ ]*" | head -1)
G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; say(){ echo "$(date +%T) $*" >> wander.log; }; n=0; bad=0
live(){ a=$(grep -ac 'ГДЕ' "$G/gfx_log.txt"); sleep 3; b=$(grep -ac 'ГДЕ' "$G/gfx_log.txt"); [ $b -gt $a ] && [ "$(grep -aoE 'травинок [0-9]+ в кадре' "$G/gfx_log.txt" | tail -1 | cut -d' ' -f2)" != 0 ]; }
exec 8>/tmp/acb-live.lock; flock 8; flock -u 8
while [ $(date +%H%M) -lt $1 ]; do
  if ! pgrep -x ACBSP.exe >/dev/null || ! live; then
    say "запуск заново"; bash stop.sh >/dev/null; python3 -I online.py || { say "Connect без связи"; exit 5; }
    bash main.sh wd >/dev/null 2>&1; python3 -I gfx/focus.py || { say "нет фокуса"; bad=$((bad+1)); [ $bad -ge 3 ] && exit 2; continue; }
    bash k.sh wd_s key:ENTER wait:31 >/dev/null; live || { bad=$((bad+1)); say "не загрузилось ($bad)"; [ $bad -ge 3 ] && exit 6; continue; }; bad=0
  fi
  m=$(( ( $(date -d "${1:0:2}:${1:2:2}" +%s) - $(date +%s) )/60 )); [ $m -lt 1 ] && break
  bash stroll.sh $m $2$n >> wander.log 2>&1; r=$?; say "$2$n вышел $r"; n=$((n+1)); [ $r = 2 ] && { sleep 5; python3 -I gfx/focus.py || { say "фокус у человека, стоп"; exit 2; }; }; [ $r = 0 ] || sleep 25
done; say "конец"
