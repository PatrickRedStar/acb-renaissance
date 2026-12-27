import numpy as np,sys; from PIL import Image
a=Image.fromarray(np.load(f'ai_textures/work_v4/leaf_{sys.argv[1]}.npy')); B=[tuple(int(v) for v in x.split(',')) for x in sys.argv[2:]]; o=Image.new('RGB',(1800,900),(120,150,190)); x=0
for b in B: c=a.crop(b); s=min(900/c.height,1800/len(B)/c.width); c=c.resize((int(c.width*s),int(c.height*s)),Image.LANCZOS); o.paste(c.convert('RGB').point(lambda v:min(255,int(v*1.5))),(x,0),c.split()[3]); x+=1800//len(B)
o.save('/tmp/acb-graphics-lab/st.jpg',quality=90)
