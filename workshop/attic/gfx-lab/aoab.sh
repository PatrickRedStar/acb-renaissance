#!/bin/bash
# aoab.sh N — N пар снимков без теней и с тенями (модуль с -DAOAB) и загрузка видеокарты; S/on1.png, S/off1.png ... , лист S/ab.jpg с самой неподвижной парой
S=${ACB_TMP:-/tmp/acb-lab}; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"
load(){ local s=0; for i in 1 2 3 4 5; do s=$((s+$(nvidia-smi --query-gpu=utilization.gpu --format=csv,noheader,nounits))); sleep .25; done; echo $((s/5)); }
for k in $(seq ${1:-3}); do rm -f "$G/ao_off"; sleep .8; a=$(load); bash $S/shot.sh on$k >/dev/null 2>&1; touch "$G/ao_off"; sleep .6; bash $S/shot.sh off$k >/dev/null 2>&1; b=$(load); echo "пара $k: с тенями $a %, без $b %"; done; rm -f "$G/ao_off"
python3 -I - $S ${1:-3} <<'P'
import sys,numpy as np; from PIL import Image
S,n=sys.argv[1]+'/',int(sys.argv[2]); r=[]
for k in range(1,n+1):
    a,b=[np.asarray(Image.open(S+f'{q}{k}.png').convert('L').resize((320,180)),float) for q in('on','off')]; e=np.abs((a-a.mean())/a.std()-(b-b.mean())/b.std()).mean(); r.append((e,k)); print(k,'сдвиг кадра %.2f, яркость с тенями %.0f, без %.0f'%(e,a.mean(),b.mean()))
k=min(r)[1]; o=Image.new('RGB',(1280,1440)); [o.paste(Image.open(S+f'{q}{k}.png').convert('RGB').resize((1280,720),Image.LANCZOS),(0,720*i)) for i,q in enumerate(('off','on'))]; o.save(S+'ab.jpg',quality=90); print('лучшая пара',k)
P
