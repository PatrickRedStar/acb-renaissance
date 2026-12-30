#!/bin/bash
# tour.sh ИМЯ "действия" ... : после каждого действия pad.py снимок ИМЯ_N, в конце лист ИМЯ.jpg
L=$(dirname "$(readlink -f "$0")"); n=$1; shift; i=0
for a in "$@"; do P=pad bash $L/k.sh ${n}_$i $a wait:.8 >/dev/null; i=$((i+1)); done
python3 -I - $L/shots/$n $i <<'P'
import sys; from PIL import Image
n,k=sys.argv[1],int(sys.argv[2]); o=Image.new('RGB',(1930,545*((k+1)//2)))
for i in range(k): o.paste(Image.open(f'{n}_{i}.png').convert('RGB').resize((960,540),Image.LANCZOS),(i%2*965,i//2*545))
o.save(n+'.jpg',quality=88)
P
