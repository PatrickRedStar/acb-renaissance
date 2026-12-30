#!/bin/bash
# memwatch.sh: пока игра открыта, раз в 10 с пишет занятую память процесса (только чтение /proc). Сам завершается с игрой.
T=$(readlink -f "$(dirname "$0")/.."); mkdir -p $T/live/mem; while :; do p=$(pgrep -x ACBSP.exe | head -1); [ -z "$p" ] && { sleep 20; continue; }; python3 -IB $T/../next/vitals/space.py $p 10 > $T/live/mem/$(date +%m%d-%H%M%S)-$p.txt 2>&1; sleep 5; done
