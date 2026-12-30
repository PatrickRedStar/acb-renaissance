#!/bin/bash
# wait.sh: три редкие попытки запуска, только если за компьютером никого нет больше 5 минут и игра закрыта. Удача: код 0, игра в меню
L=$(dirname "$(readlink -f "$0")")
for p in 600 1200 2400; do sleep $p
 i=$(gdbus call --session -d org.gnome.Mutter.IdleMonitor -o /org/gnome/Mutter/IdleMonitor/Core -m org.gnome.Mutter.IdleMonitor.GetIdletime | grep -oE '[0-9]+' | tail -1)
 echo "$(date +%T) простой ${i} мс"; pgrep -x ACBSP.exe >/dev/null && { echo "игра уже открыта, не мешаю"; exit 2; }
 [ "${i:-0}" -gt 300000 ] || { echo "за компьютером кто-то есть, не мешаю"; continue; }
 timeout 80 bash $L/start.sh | tail -1; pgrep -x ACBSP.exe >/dev/null && { echo УДАЧА; exit 0; }
done; exit 1
