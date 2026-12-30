#!/bin/bash
# aosnap.sh ИМЯ — один кадр игры до и после теней (модуль с -DAOAB) -> S/ИМЯ_0.png, S/ИМЯ_1.png и лист S/ИМЯ.jpg (сверху до, снизу после)
S=${ACB_TMP:-/tmp/acb-lab}; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; rm -f "$G"/ao_[012].raw; : > "$G/ao_snap"; for i in $(seq 30); do sleep .15; [ -f "$G/ao_snap" ] || { [ "$(stat -c %s "$G/ao_2.raw" 2>/dev/null)" = 14745600 ] && break; }; done; rm -f "$G/ao_snap"
python3 -I - "$G" $S/$1 <<'P'
import sys; from PIL import Image
g,n=sys.argv[1:]; I=[Image.frombytes('RGB',(2560,1440),open(f'{g}/ao_{k}.raw','rb').read(),'raw','BGRX') for k in (0,1,2)]; [i.save(f'{n}_{k}.png') for k,i in enumerate(I)]; o=Image.new('RGB',(1280,1440)); [o.paste(i.resize((1280,720),Image.LANCZOS),(0,720*k)) for k,i in enumerate(I[:2])]; o.save(n+'.jpg',quality=90)
P
rm -f "$G"/ao_[012].raw
