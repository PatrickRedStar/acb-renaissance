#!/bin/bash
# labmap.sh ИМЯ "числа lab.txt" "x0 y0 x1 y1" [действия] — проход камеры и карта мигания: по всему экрану и по участку. Лист -> S/map_ИМЯ.jpg
S=${ACB_TMP:-/tmp/acb-lab}; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; n=$1; echo -n "$2" > "$G/lab.txt"; r=$3; shift 3; [ $# = 0 ] && set -- cam:.36:0:1.1 wait:.35 cam:-.36:0:1.1; sleep ${W:-1}; bash gfx/cap60.sh m_$n ${T:-3.4} "$@"; echo "$n: $(python3 ai_textures/flmap.py $S/m_$n.mkv ${T0:-.8} ${N:-14})"; cp $S/flmap.jpg $S/map_$n.jpg; python3 - $r <<'P'
import sys,numpy as np; e,d=np.load('${ACB_TMP:-/tmp/acb-lab}/flmap.npy'); a=[int(v) for v in sys.argv[1:5]]
if a: s=np.s_[max(0,(a[1]-16)//32):(a[3]-48)//32+1,max(0,(a[0]-16)//32):(a[2]-48)//32+1]; print('   участок: мигание %.2f, детальность %.2f, доля %.3f'%(np.nanmean(e[s]),d[s].mean(),np.nanmean(e[s])/d[s].mean()))
P
