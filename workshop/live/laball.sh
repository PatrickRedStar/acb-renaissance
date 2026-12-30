#!/bin/bash
# laball.sh ИМЯ X Y Ш В СЛОИ... : вырез кадра с каждым отключённым слоем; лист shots/ИМЯ_lab.jpg, первый — как в сборке
cd "$(dirname "$(readlink -f "$0")")"; n=$1 b="$2 $3 $4 $5"; shift 5
for i in 0 "$@" 0; do bash lab.sh $i 1; sleep .7; bash shot.sh ${n}_L$i >/dev/null; done; bash lab.sh 0 0
python3 -I - $n $b 0 "$@" <<'P'
import sys; from PIL import Image,ImageDraw
n,x,y,w,h=sys.argv[1],*map(int,sys.argv[2:6]); L=sys.argv[6:]; c=6; s=390/w; H=int(h*s); o=Image.new('RGB',(c*395,-(-len(L)//c)*(H+5)))
for i,k in enumerate(L):
    a=Image.open(f'shots/{n}_L{k}.png').convert('RGB').crop((x,y,x+w,y+h)).resize((390,H),Image.LANCZOS); ImageDraw.Draw(a).text((4,4),k,fill=(255,255,0)); o.paste(a,(i%c*395,i//c*(H+5)))
o.save(f'shots/{n}_lab.jpg',quality=92); print(o.size)
P
