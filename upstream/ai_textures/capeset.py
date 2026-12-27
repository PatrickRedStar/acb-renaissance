"""capeset.py [номер] — новый захват capes.bin в вход для capetest, швы и длины берутся готовые из gfx/cape_ezio.h -> S/horse.in"""
import sys,re,struct,numpy as np; sys.path.insert(0,'ai_textures'); import cloth_read as R
S='/tmp/acb-graphics-lab/'; h=open('gfx/cape_ezio.h').read(); nv=int(sys.argv[1]) if len(sys.argv)>1 else 275; A=lambda n:np.array([int(x) for x in re.search(n+r'\[\] = \{ (.*?) \}',h)[1].split(', ')]); ge,L=A('CG_%d'%nv),A('CL_%d'%nv)
M,F=R.read(); c=next(i for i in M if M[i]['nv']==nv); m=M[c]; P=np.stack([R.pos(m,x[3]) for x in F[c]]); fr=np.array([x[0] for x in F[c]]); ctr=P.mean(1); sp=np.linalg.norm(np.diff(ctr,axis=0),axis=1)*60; print('кадров',len(P),'скорость 50/90/99 %%: %s'%np.percentile(sp,[50,90,99]).round(1),'подряд %.3f'%(np.diff(fr)==1).mean())
open(S+'horse.in','wb').write(struct.pack('<4i',nv,m['n'],len(P),len(L))+m['ix'].astype('<u2').tobytes()+ge.astype(np.uint8).tobytes()+L.astype('<u2').tobytes()+P.astype('<f4').tobytes())
