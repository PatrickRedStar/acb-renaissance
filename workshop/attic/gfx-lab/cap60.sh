#!/bin/bash
# cap60.sh ИМЯ СЕК действия_геймпада... — запись окна игры 60 к/с без потерь мелочи -> S/ИМЯ.mkv, во время неё действия pad.py
S=${ACB_TMP:-/tmp/acb-lab}; export LC_ALL=C DISPLAY=:0 XAUTHORITY=$(ps -C Xwayland -o args= | grep ' :0 ' | grep -oE '/run/user/[^ ]*Xwaylandauth[^ ]*' | head -1); n=$1; t=$2; shift 2; w=$(for w in $(xprop -root _NET_CLIENT_LIST | grep -oE '0x[0-9a-f]+'); do xprop -id $w WM_NAME | grep -q "Assassin" && echo $w; done | tail -1)
ffmpeg -hide_banner -nostats -loglevel error -y -f x11grab -draw_mouse 0 -framerate 60 -window_id $w -video_size 2560x1440 -i :0 -t $t -c:v h264_nvenc -preset p1 -rc constqp -qp 16 -g 30 $S/$n.mkv & sleep .6; python3 gfx/pad.py "$@"; wait
