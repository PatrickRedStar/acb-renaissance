#!/bin/bash
# flick.sh ИМЯ [сек]: запись окна неподвижной камерой, карта мерцания (стандартное отклонение яркости по кадрам)
L=$(dirname "$(readlink -f "$0")"); for i in $(seq 1 8); do bash $L/shot.sh f_$1_$i >/dev/null; done
python3 -I - $L/shots/f_$1 <<'P'
import sys,numpy as np; from PIL import Image
a=np.stack([np.asarray(Image.open(f'{sys.argv[1]}_{i}.png').convert('L').resize((1280,720)),float) for i in range(1,9)]); s=np.median(abs(np.diff(a,axis=0)),0)  # медиана: прохожий в одном-двух кадрах не считается
print('медиана %.2f p99 %.2f'%(np.median(s),np.percentile(s,99))); Image.fromarray(np.clip(s*12,0,255).astype('uint8')).save(sys.argv[1]+'_map.png')
P
rm -f $L/shots/f_$1_?.jpg
