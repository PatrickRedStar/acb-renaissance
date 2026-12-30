#!/bin/bash
# gisnap.sh ИМЯ — один кадр игры без отражённого света и с ним (модуль с -DAOAB) -> S/ИМЯ.jpg (сверху без, снизу с ним), S/ИМЯ_0.png, S/ИМЯ_1.png. Управление не трогает
S=${ACB_TMP:-/tmp/acb-lab}; G="${ACB_GAME:-$HOME/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood}"; rm -f "$G"/gi_[01].raw; : > "$G/gi_snap"; for i in $(seq 40); do sleep .1; [ "$(stat -c %s "$G/gi_1.raw" 2>/dev/null)" = 14745600 ] && break; done; rm -f "$G/gi_snap"
python3 -I - "$G" $S/$1 <<'P'
import sys; from PIL import Image
g,n=sys.argv[1:]; I=[Image.frombytes('RGB',(2560,1440),open(f'{g}/gi_{k}.raw','rb').read(),'raw','BGRX') for k in (0,1)]; [i.save(f'{n}_{k}.png') for k,i in enumerate(I)]; o=Image.new('RGB',(1280,1444),'white'); [o.paste(i.resize((1280,720),Image.LANCZOS),(0,724*k)) for k,i in enumerate(I)]; o.save(n+'.jpg',quality=92)
P
rm -f "$G"/gi_[01].raw
