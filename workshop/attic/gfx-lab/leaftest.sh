#!/bin/bash
# leaftest.sh <ключ текстуры> [-DREF=128] — таблица: доля под листом и мигание по режимам, на четырёх размерах.
S=${S:-${ACB_TMP:-/tmp/acb-lab}}; K=$1; shift; cd "$(dirname "$0")"; mkdir -p $S/dts/gfx_hd; cp -u hd/$K.tex $S/dts/gfx_hd/; SRC=leaftest KEYB=0x$K bash strandtest.sh "$@" 2>&1 | grep -aE "дожили|error|нет |цели [^0]|КОД [^0]"
python3 -I - $S/dts/s.raw <<'P'
import numpy as np, sys
a=np.fromfile(sys.argv[1],np.uint8).reshape(-1,512,512,4)[...,1].astype(np.float32)/255; n=16
M=[a[:80:5],a[80:96],a[96:112],a[112:128]]; ref=np.stack([a[i*5+1:i*5+5].mean(0) for i in range(n)]); names=["как сейчас","A2C сырой","A2C крутой край","A2C прежний порог"]
print("размер листа, px:      ", "   ".join(f"{z:>11}" for z in (256,128,64,32)))
for nm,x in [("эталон",ref)]+list(zip(names,M)):
    o=[]
    for q in range(4):
        r=x[:,8+(q>>1)*256:240+(q>>1)*256,8+(q&1)*256:240+(q&1)*256]; f=np.abs(r[1:-1]-(r[:-2]+r[2:])/2).mean(); o.append(f"{r.mean()*100:4.0f}% / {f*1000:4.0f}")
    print(f"{nm:20}", "   ".join(f"{s:>11}" for s in o))
P
