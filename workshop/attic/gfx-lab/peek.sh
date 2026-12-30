#!/bin/bash
# peek.sh [штук] [пауза, с] — отдельные полные кадры, пока идёт игра, рядом список рисований. В отличие от frames.sh не ждёт наблюдателя acb-watch
D="${ACB_TMP:-/tmp/acb-lab}/frames"; L="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}/gfx_log.txt"; cd "$(dirname "$0")/.."; export DISPLAY=:0 LC_ALL=C.UTF-8; n=0
for _ in $(seq $((${1:-12}*3))); do [ $n -ge ${1:-12} ] && break; pgrep -x ACBSP.exe >/dev/null || { echo "игра закрыта"; break; }; sleep ${2:-20}
  export XAUTHORITY=$(ps -C Xwayland -o args= | grep ' :0 ' | grep -oE '/run/user/[^ ]*Xwaylandauth[^ ]*' | head -1); w=$(for w in $(xprop -root _NET_CLIENT_LIST | grep -oE '0x[0-9a-f]+'); do xprop -id $w WM_CLASS WM_NAME | grep -q Assassin && echo $w; done | tail -1); [ -n "$w" ] || continue
  f="$D/$(date +%m%d-%H%M%S).jpg"; nice -n 15 taskset -c 13-15 ffmpeg -nostdin -loglevel error -y -f x11grab -draw_mouse 0 -window_id $w -video_size 2560x1440 -i :0 -frames:v 1 -q:v 2 "$f" 2>/dev/null || continue
  nice -n 15 taskset -c 13-15 python3 -I gfx/drawlist.py "$f" >/dev/null 2>&1; n=$((n+1)); echo "$f"; done; echo "кадров: $n"
