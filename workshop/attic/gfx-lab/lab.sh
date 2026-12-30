#!/bin/bash
# lab.sh "x0 y0 x1 y1 с кадров" ИМЯ "числа lab.txt" [действия камеры] — переключить эффекты в живой игре, записать проход и измерить мигание участка (track.py); лист -> S/lab_ИМЯ.jpg
S=${ACB_TMP:-/tmp/acb-lab}; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; r=$1 n=$2; echo -n "$3" > "$G/lab.txt"; shift 3; [ $# = 0 ] && set -- cam:.36:0:1.1 wait:.35 cam:-.36:0:1.1; sleep ${W:-1}; bash gfx/cap60.sh lab_$n ${T:-3.6} "$@"; echo -n "$n: "; python3 ai_textures/track.py $S/lab_$n.mkv $r; cp $S/track.jpg $S/lab_$n.jpg
