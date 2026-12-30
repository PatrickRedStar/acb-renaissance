#!/bin/bash
# ждёт чёрных клякс (почти нулевой цвет в светлом кадре) и снимает слепок кадра: S/black.txt + S/black_N.png
export LC_ALL=C; S=${ACB_TMP:-/tmp/acb-lab}; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; L="$G/gfx_log.txt"
for i in $(seq 1500); do pgrep -x ACBSP.exe >/dev/null || { echo "игра закрыта"; exit 1; }; bash $S/shot.sh bw >/dev/null 2>&1
 a=$(python3 -I -c "
from PIL import Image; import numpy as np
q=np.asarray(Image.open('$S/bw.png').convert('RGB').resize((640,360),Image.NEAREST)).astype(int)[90:330,60:600]; print(int((q.max(-1)<7).mean()*10000) if 45<q.mean()<150 and (q.max(-1)<25).mean()<.12 else 0)" 2>/dev/null)
 [ "${a:-0}" -gt ${1:-25} ] && { cp $S/bw.png $S/black_0.png; n0=$(grep -ac "^=== кадр" "$L"); touch "$G/gfx_dump"; for k in $(seq 40); do sleep .1; [ $(grep -ac "^=== конец" "$L") -gt $n0 ] && break; done; bash $S/shot.sh black_1 >/dev/null 2>&1; sleep .5; cp "$L" $S/black.txt; echo "чёрного $a, рисований $(tac "$L" | sed '/^=== кадр/q' | grep -ac '^draw')"; exit 0; }
 sleep 2.5; done; echo "не дождался"; exit 2
