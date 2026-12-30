#!/bin/bash
# k.sh ИМЯ_СНИМКА действия... : keys.py с правильным доступом к экрану, затем снимок
L=$(dirname "$(readlink -f "$0")"); export DISPLAY=:0 XAUTHORITY=$(ps -C Xwayland -o args= | grep -oE "/run/user/[^ ]*Xwaylandauth[^ ]*" | head -1); n=$1; shift
P=${P:-keys}; python3 $L/gfx/$P.py "$@"; bash $L/shot.sh $n
