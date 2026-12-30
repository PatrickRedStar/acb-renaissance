#!/bin/bash
# shot.sh ИМЯ: снимок окна игры в live/shots
L=$(dirname "$(readlink -f "$0")"); export DISPLAY=:0 XAUTHORITY=$(ps -C Xwayland -o args= | grep -oE "/run/user/[^ ]*Xwaylandauth[^ ]*" | head -1)
w=$(for w in $(xprop -root _NET_CLIENT_LIST | grep -oE '0x[0-9a-f]+'); do xprop -id $w WM_NAME | grep -q "Assassin" && echo $w; done | tail -1)
[ -z "$w" ] && { echo "нет окна игры"; exit 1; }
timeout 15 import -window $w $L/shots/$1.png && python3 -I -c "
from PIL import Image; import sys; p=sys.argv[1]; i=Image.open(p+'.png').convert('RGB'); print(i.size); i.thumbnail((1280,720)); i.save(p+'.jpg',quality=88)" $L/shots/$1
