#!/bin/bash
# haybench.sh [флаги] — стог на стенде: слева стог, справа крупно -> S/abc.png
S=${ACB_TMP:-/tmp/acb-lab}; timeout 30 bash "$(dirname "$0")/strandtest.sh" -DHAYT -DDIST=4.f -DFS=1.2f "$@" 2>&1 | grep -E "error|соломин|дожили|провал"
python3 -I -c "
from PIL import Image,ImageEnhance
im=Image.open('$S/strand_test.jpg'); o=Image.new('RGB',(1500,1000)); o.paste(im.crop((0,0,500,500)),(0,0)); o.paste(im.crop((0,500,500,1000)),(0,500)); o.paste(im.crop((0,500,250,750)).resize((1000,1000),Image.LANCZOS),(500,0)); ImageEnhance.Brightness(o).enhance(1.6).save('$S/abc.png')"
