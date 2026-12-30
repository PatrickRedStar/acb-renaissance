#!/bin/bash
# ждёт стог рядом (отметка модуля в журнале) и снимает серию: S/hayr/NN.png + нагрузка видеокарты
export LC_ALL=C; S=${ACB_TMP:-/tmp/acb-lab}; L="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}/gfx_log.txt"; mkdir -p $S/hayr; k=0; n0=$(grep -ac "сено рядом.*стог" "$L")
for i in $(seq 5400); do pgrep -x ACBSP.exe >/dev/null || { echo "игра закрыта, снимков $k"; exit 0; }; t=$(tail -c 3000 "$L" | grep -a "сено рядом.*стог" | awk -v m=${2:-900} "{split(\$0,q,\" \"); if (q[3]+0 < m) x=\$0} END {print x}")
 [ -n "$t" ] && [ "$t" != "$o" ] && { o=$t; k=$((k+1)); bash $S/shot.sh hayr/n$(printf %02d $k) >/dev/null 2>&1; echo "$(date +%T) $k $t | видеокарта $(nvidia-smi --query-gpu=utilization.gpu --format=csv,noheader)"; [ $k -ge ${1:-14} ] && exit 0; }; sleep .4; done
