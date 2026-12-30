#!/bin/bash
# lightbench.sh СНИМОК.png X Y [флаги] — лучи от солнца в точке X,Y (доли экрана) и свечение огня -> S/light.jpg: до и после
S=${ACB_TMP:-/tmp/acb-lab}; cd "$(dirname "$0")"; i=$1 x=$2 y=$3; shift 3
python3 -I - "$i" $S/dts <<'P'
import sys,numpy as np; from PIL import Image,ImageFilter
i=Image.open(sys.argv[1]).convert('RGB'); a=np.asarray(i,np.float32)/255; np.dstack([(a[...,::-1]*255).astype(np.uint8),np.full(a.shape[:2],255,np.uint8)]).tofile(sys.argv[2]+'/lt_c.raw')
m=(a.mean(2)>.42)&(a[...,0]>=a[...,1]-.01)&(np.arange(a.shape[0])[:,None]<a.shape[0]*.3); m=np.asarray(Image.fromarray((m*255).astype(np.uint8)).filter(ImageFilter.MedianFilter(5)))>127; np.where(m,1,.5).astype(np.float32).tofile(sys.argv[2]+'/lt_z.raw')
P
timeout 30 bash strandtest.sh "-DLIGHTT=(float)$x,(float)$y" -DLTK=1.f "$@" 2>&1 | grep -E "error|свет|дожили"; python3 -I - $S <<'P'
import sys,numpy as np; from PIL import Image
S=sys.argv[1]; o=Image.new('RGB',(1600,1800)); [o.paste(Image.fromarray(np.fromfile(f'{S}/dts/{n}.raw',np.uint8).reshape(1440,2560,4)[...,2::-1]).resize((1600,900),Image.LANCZOS),(0,900*k)) for k,n in enumerate(('lt_c','lt_o'))]; o.save(S+'/light.jpg',quality=90)
P
