#!/bin/bash
# Считает кадры с зеленью и среди них кадры с чёрными клочьями в зелени. greenwatch.sh <сколько зелёных кадров> ; при находке: слепок S/black.txt
export LC_ALL=C; S=${ACB_TMP:-/tmp/acb-lab}; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; L="$G/gfx_log.txt"; g=0; n=0
for i in $(seq 1400); do pgrep -x ACBSP.exe >/dev/null || { echo "игра закрыта: кадров $n, с зеленью $g, клякс нет"; exit 0; }
 bash $S/shot.sh gw >/dev/null 2>&1; n=$((n+1)); r=$(python3 -I - "$S/gw.png" <<'P' 2>/dev/null
import sys,numpy as np
from PIL import Image
a=np.asarray(Image.open(sys.argv[1]).convert("RGB").resize((1280,720),Image.NEAREST)).astype(int)[190:660,60:1220]; m=a.max(-1); r,g,b=a[...,0],a[...,1],a[...,2]; H,W=m.shape; T=lambda q:q[:H//20*20,:W//20*20].reshape(H//20,20,W//20,20).mean((1,3))
gr=T((g>b*1.18)&(g>r*.92)&(g>35)); bk=T(m<7); G=np.pad(gr,2,mode="edge"); nb=np.max([np.roll(np.roll(G,i,0),j,1) for i in (-2,-1,0,1,2) for j in (-2,-1,0,1,2)],0)[2:-2,2:-2]
print(int(gr.mean()*1000), int(((bk>.12)&(bk<.98)&(nb>.6)).sum()))
P
); set -- ${1:-40} $r; [ "${2:-0}" -gt 120 ] && { g=$((g+1)); cp $S/gw.png $S/green_$((g%6)).png; [ "${3:-0}" -ge 4 ] && { cp $S/gw.png $S/black_0.png; c=$(grep -ac "^=== конец" "$L"); touch "$G/gfx_dump"; for k in $(seq 40); do sleep .1; [ $(grep -ac "^=== конец" "$L") -gt $c ] && break; done; cp "$L" $S/black.txt; echo "КЛЯКСЫ: клеток $3, зелёных кадров до этого $g"; exit 1; }; }
 [ $g -ge $1 ] && { echo "зелёных кадров $g из $n, чёрных клочьев ни в одном"; exit 0; }; sleep 2; done; echo "время вышло: кадров $n, с зеленью $g, клякс нет"
