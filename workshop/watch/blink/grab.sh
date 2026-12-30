#!/bin/bash
# grab.sh OUT.mkv SECONDS [FPS]: top left 1280x720 of the game window with wall-clock stamps
export DISPLAY=:0 XAUTHORITY=$(ps -C Xwayland -o args= | grep -oE "/run/user/[^ ]*Xwaylandauth[^ ]*" | head -1)
w=$(for w in $(xprop -root _NET_CLIENT_LIST | grep -oE '0x[0-9a-f]+'); do xprop -id $w WM_NAME | grep -q "Assassin" && echo $w; done | tail -1)
taskset -c 12-15 nice -n 19 timeout -s INT $2 ffmpeg -hide_banner -y -f x11grab -framerate ${3:-60} -window_id $w -video_size 1280x720 -grab_x ${4:-0} -grab_y ${5:-0} -draw_mouse 0 -i :0 -vf showinfo,setpts=N -fps_mode passthrough -c:v libx264 -preset ultrafast -qp 8 -pix_fmt yuv444p "$1" 2>"$1.log"
grep -oE 'start: [0-9.]+' "$1.log"; grep -oE 'pts_time:[0-9.]+' "$1.log" | cut -d: -f2 >"$1.pts"
