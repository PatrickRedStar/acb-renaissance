#!/bin/bash
# route.sh ИМЯ: одинаковый маршрут от точки загрузки основного сохранения, снимок после каждого шага. Шаги в route.txt
L=$(dirname "$(readlink -f "$0")"); i=0; export KBD=1   # мышь и клавиатура: геймпад засыпает посреди маршрута
while read -r a; do [ -z "$a" ] && continue; P=pad bash $L/k.sh ${1}_r$i $a wait:.7 >/dev/null; i=$((i+1)); done < ${R:-$L/route.txt}
python3 -I - $L/shots/$1 $i <<'P'
import sys; from PIL import Image
n,k=sys.argv[1],int(sys.argv[2]); o=Image.new('RGB',(1930,365*((k+2)//3)))
for i in range(k): o.paste(Image.open(f'{n}_r{i}.png').convert('RGB').resize((640,360),Image.LANCZOS),(i%3*645,i//3*365))
o.save(n+'_r.jpg',quality=88)
P
