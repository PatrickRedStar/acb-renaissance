# запуск без пароля: первая попытка иногда виснет на UbisoftGameLauncher, тогда снимаем его и повторяем
S=$(dirname "$(readlink -f "$0")"); G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; pgrep -x ACBSP.exe && { echo "уже запущена"; exit; }
for i in $(seq 40); do python3 -I $S/online.py && break; [ $i = 1 ] && echo "жду связь Ubisoft Connect"; sleep 5; done; python3 -I $S/online.py || { echo "Connect без связи, не запускаю"; exit 1; }
for k in 1 2 3; do C=$(pgrep -f 'system32.steam.exe .*ACBSP' | tail -1); [ -z "$C" ] && { echo "контейнера нет"; exit 1; }; pkill -x UbisoftGameLaun; sleep .7; t0=$(date +%s); setsid python3 $S/${R:-relaunch.py} $C > $S/start.log 2>&1 < /dev/null &
for i in $(seq 17); do sleep 1; pgrep -x ACBSP.exe >/dev/null && [ $(stat -c %Y "$G/gfx_log.txt") -ge $((t0+5)) ] && grep -aq "^кадр 600" "$G/gfx_log.txt" && { echo "попытка $k: в меню через $i с"; exit; }; done; echo "попытка $k не удалась"; done
