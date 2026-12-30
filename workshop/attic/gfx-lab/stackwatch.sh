#!/bin/bash
# stackwatch.sh [с, 7200] [порог, мс, 12] — ждёт игру, даёт ей 45 с загрузиться и ловит длинные паузы вместе со стеком (stackwho.c). Только чтение
until P=$(pgrep -x ACBSP.exe | head -1) && [ -n "$P" ]; do sleep 3; done; sleep 45; T=$(for t in /proc/$P/task/*; do awk -v t=${t##*/} '/TaskThread/{split($0,a,") "); split(a[2],b," "); print b[12]+b[13], t}' $t/stat; done | sort -rn | head -1 | cut -d' ' -f2); echo "pid $P поток $T"
sudo -n nice -n 5 taskset -c 14 timeout $((${1:-7200} + 60)) /tmp/acb-stackwho $P "${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}/acbw.bin" ${1:-7200} $T ${2:-12} & W=$!; while [ -d /proc/$P ] && kill -0 $W 2>/dev/null; do sleep 5; done; sudo -n pkill -P $W 2>/dev/null; echo "конец $(date +%T)"
