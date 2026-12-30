"""Общее для melt: какая карта сейчас в игре, имена, чтение уровня .tex, вырезы.
Игра читает gfx_r01 (наш набор build14m + 555 карт прежнего набора Rome-Trial), а чего там нет, из gfx_hd."""
import sys,os,io,struct,json,re
for v in('OPENBLAS_NUM_THREADS','OMP_NUM_THREADS'):os.environ.setdefault(v,'1')
from pathlib import Path
D=Path(__file__).resolve().parent;T=D.parents[1];sys.dont_write_bytecode=True;sys.path[:0]=[str(T/'textures/audit')]
import numpy as np;from PIL import Image,ImageDraw;from scan import levels,HD
OUR=T/'build14m/maps';R01=HD.parent/'gfx_r01';N=json.load(open(T/'night/names.json'))
def path(k):return next((d/f'{k}.tex' for d in(OUR,R01) if (d/f'{k}.tex').exists()),HD/f'{k}.tex')
def where(k):return 'наш' if (OUR/f'{k}.tex').exists() else 'r01' if (R01/f'{k}.tex').exists() else 'HD'
def lev(p,l=0):
    for i,a in enumerate(levels(Path(p).read_bytes())):
        if i==l:return a
def nm(k):return N[k][0].replace('_DiffuseMap','').replace('_NormalMap',' N') if k in N else '?'
def crop(a,x,y,s,z=1):
    q=a.take(range(y,y+s),0,mode='wrap').take(range(x,x+s),1,mode='wrap')[...,:3];i=Image.fromarray(q.clip(0,255).astype('u1'));return i.resize((s*z,s*z),0) if z>1 else i
def blur(a,s):y,x=np.fft.fftfreq(a.shape[0])[:,None],np.fft.rfftfreq(a.shape[1])[None];return np.fft.irfft2(np.fft.rfft2(a)*np.exp(-2*np.pi**2*s*s*(x*x+y*y)),a.shape).astype('f4')
