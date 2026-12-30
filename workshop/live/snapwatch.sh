#!/bin/bash
# snapwatch.sh: пока игра открыта, раз в 30 с кладёт кадр окна игры в live/watch/frames/ЧЧММСС.jpg (полный размер) и раз в 2 мин копию журнала. В игру ничего не шлёт.
T=$(readlink -f "$(dirname "$0")/.."); W=$T/live/watch; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; export DISPLAY=:0; n=0
while :; do if pgrep -x ACBSP.exe >/dev/null; then export XAUTHORITY=$(ps -C Xwayland -o args= | grep -oE "/run/user/[^ ]*Xwaylandauth[^ ]*" | head -1)
  w=$(for w in $(xprop -root _NET_CLIENT_LIST | grep -oE '0x[0-9a-f]+'); do xprop -id $w WM_NAME | grep -q "Assassin" && echo $w; done | tail -1)
  if [ -n "$w" ]; then t=$(date +%H%M%S); timeout 15 nice -n 15 import -window $w -quality 90 $W/frames/$t.jpg 2>/dev/null; fi
  mkdir -p $W/rings; [ -n "$t" ] && cp "$G/acbw.bin" $W/rings/$t.bin 2>/dev/null; ls $W/rings/*.bin 2>/dev/null | head -n -30 | xargs -r rm -f   # запись отрисовки того же мига, последние 30
  n=$((n+1)); [ $((n%4)) = 0 ] && cp "$G/gfx_log.txt" $W/gfx_log.txt 2>/dev/null; fi; sleep 30; done
