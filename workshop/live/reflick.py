import sys,numpy as np; from PIL import Image
a=np.stack([np.asarray(Image.open(f'{sys.argv[1]}_{i}.png').convert('L').resize((1280,720)),float) for i in range(1,9)]); s=np.median(abs(np.diff(a,axis=0)),0); print('медиана %.2f p90 %.2f p99 %.2f'%(np.median(s),*np.percentile(s,[90,99])))
