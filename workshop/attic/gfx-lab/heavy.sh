#!/bin/bash
# heavy.sh КОМАНДА... — очередь тяжёлых проверок: по одной и только при закрытой игре. Игра запустилась — проверка снимается и ждёт следующего закрытия (до трёх попыток)
exec 9>/tmp/acb-heavy.lock; flock 9
sweep() { pkill -KILL -f '^mutter --headless .*--wayland-display=wl-(ft|ht|ld|sp|st|test)-'; }      # очередь наша, значит живая оболочка стенда — чужой остаток: 27.12 такая крутила целое ядро почти три часа
sweep
for try in 1 2 3; do while pgrep -x ACBSP.exe >/dev/null; do sleep 5; done; setsid nice -n 15 "$@" 9>&- & p=$!; cut=
  while kill -0 $p 2>/dev/null; do pgrep -x ACBSP.exe >/dev/null && { kill -- -$p 2>/dev/null; cut=1; echo "игра запустилась: проверка снята"; break; }; sleep 1; done; wait $p 2>/dev/null; r=$?; [ -n "$cut" ] && sleep 1; sweep; [ -z "$cut" ] && exit $r; done; exit 75
