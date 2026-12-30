#!/bin/bash
# big.sh КАДР... : до четырёх снимков из shots крупно в shots/sus.jpg (имя без расширения)
cd "$(dirname "$(readlink -f "$0")")"; python3 -I - "$@" <<'P'
import sys,os; from PIL import Image
o=Image.new('RGB',(2565,722 if len(sys.argv)<4 else 1445))
for i,p in enumerate(sys.argv[1:5]): f=next(f'shots/{p}{e}' for e in ('.png','.jpg') if os.path.exists(f'shots/{p}{e}')); o.paste(Image.open(f).convert('RGB').resize((1280,720),Image.LANCZOS),(i%2*1285,i//2*725))
o.save('shots/sus.jpg',quality=92)
P
