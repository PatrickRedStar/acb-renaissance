"""Shared tool for the repaint families. Run inside your own folder workshop/textures/<family>.
fan.py info KEY...    size, format, alpha, share, normal candidates, height, users of the normal
fan.py prep [KEY...]  old.png and prompt.txt from spec.json
fan.py paint [KEY...] Codex paintings, side by side, under the shared slot limit
fan.py build [KEY...] maps/*.tex and lit/*.jpg, then the exact alpha and mip check
fan.py sheet          old_new.jpg (old above new, holes blue) and tile3x3.jpg for tiling maps
spec.json: {"KEY":{"normal":"key or null","depth":8,"tone":0.6,"layout":0.75,"atlas":0,"hole":null,"text":"..."}}
hole: 0 or 255 = colour that fills the transparent area in the picture, "opaque" = black gaps in an opaque map, null = none."""
import csv,fcntl,io,json,re,struct,subprocess,sys,time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
sys.dont_write_bytecode=True
F=Path(__file__).resolve().parent;sys.path[:0]=[str(F),str(F.parent/'textures-first')]
from core import *
from prompts1 import TILE,ATLAS
from PIL import ImageDraw
W=T.parents[1]
HOLE=" The plain pure {0} areas are holes: keep every one of them plain pure {0}, with a hard edge in exactly the same place, because a cut-out mask lies on the picture. Paint no outline and no glow around the holes."
def cpu():   # at most 4 heavy local jobs in total: the owner is playing
    (F/'lock').mkdir(exist_ok=True)
    while 1:
        for i in range(4):
            f=(F/'lock'/f'cpu{i}').open('w')
            try:fcntl.flock(f,fcntl.LOCK_EX|fcntl.LOCK_NB);return f
            except OSError:f.close()
        time.sleep(1)
def info(ks):
    N=json.loads((T/'night/names.json').read_text());R_={r['key']:r for r in csv.DictReader((T/'textures-first/rank.tsv').open(),delimiter='\t')}
    by={}
    for k,v in N.items():by.setdefault(v[0],[]).append(k)
    for k in ks:
        p=G/(k+'.tex');w,h,c,n=head(p);cc=struct.pack('<I',c);cc=cc.decode() if cc.isalnum() else str(c);r=R_.get(k,{});name=N.get(k,['?'])[0]
        a,_=R.read(p);cut=(a[...,3]<96).mean()
        same=[x for x in by.get(re.sub('_DiffuseMap$','_NormalMap',name),[]) if (G/(x+'.tex')).exists()]
        print(k,name,f'{w}x{h}',cc,'mips',n,'share',r.get('share%','0'),f'holes {cut:.0%}','height',(G/('w_'+k+'.tex')).exists(),'normal by name',same,'in draws',r.get('normal','-'),r.get('normal_name','-'),'pair%',r.get('pair%','-'),flush=True)
def prep(ks):
    sys.path.insert(0,str(Path(__file__).resolve().parent/'twins'));from twins import real   # a key outside index.bin is never loaded
    bad={k:real(k) for k in ks or spec if real(k)!=k}
    if bad:sys.exit(f'the game does not load these keys, paint the second one instead: {bad}')
    for k in ks:
        v=spec[k];t,_=R.read(G/(k+'.tex'));c=t[...,:3].copy();b=(ATLAS if v.get('atlas') else TILE)+v['text']
        if v.get('hole') in (0,255):c[t[...,3]<96]=v['hole'];b+=HOLE.format('white' if v['hole'] else 'black')
        (D/k).mkdir(exist_ok=True);Image.fromarray(c).resize((1536,1536),3).save(D/k/'old.png');(D/k/'prompt.txt').write_text(b+'\n')
def paint_all(ks):
    with ThreadPoolExecutor(16) as e:r=list(e.map(lambda k:subprocess.run([str(F/'run1.sh'),str(D/k)]).returncode,ks))
    return int(any(r))
def levels(p):
    b=p.read_bytes();w,h,c,n=head(p);cc=struct.pack('<I',c);s=16 if cc in (b'DXT5',b'DXT3') else 8;o=20
    if cc[:3]!=b'DXT':return
    for _ in range(n):
        z=max(1,(w+3)//4)*max(1,(h+3)//4)*s;dds=struct.pack('<4s7I44x2I4s5I4I4x',b'DDS ',124,0x81007,h,w,0,0,1,32,4,cc,0,0,0,0,0,0x1000,0,0,0)
        yield np.asarray(Image.open(io.BytesIO(dds+b[o:o+z])).convert('RGBA')).astype(float);o+=z;w=max(1,w//2);h=max(1,h//2)
def check(k):
    r=[];al=0
    for x,y in zip(levels(G/(k+'.tex')),levels(D/'maps'/(k+'.tex'))):
        al+=np.abs(x[...,3]-y[...,3]).sum();m=x[...,3]>=96;r.append('%.0f/%.0f'%(x[m][:,:3].mean(),y[m][:,:3].mean()) if m.any() else '-')
    print(k,'alpha diff',al,'brightness old/new per mip',*r[:8],flush=True)
def make(ks):
    for d in 'old','maps','lit':(D/d).mkdir(exist_ok=True)
    if not (D/'repo').exists():(D/'repo').symlink_to(T.parent)
    bad=0
    for k in ks:
        f=cpu()
        try:build(k);check(k)
        except Exception as e:bad=1;print(k,'FAILED',repr(e),flush=True)
        finally:f.close()
    return bad
def sheet():
    ks=[k for k in M if (D/'maps'/(k+'.tex')).exists()];blue=(70,100,150)
    def cut(im,p,k):
        a,_=R.read(p/(k+'.tex'));return Image.composite(im,Image.new('RGB',im.size,blue),Image.fromarray(a[:900,:900,3]).resize(im.size).point(lambda v:255 if v>=96 else 0)) if M[k][5] in (0,255) else im
    rows=-(-len(ks)//8);S=Image.new('RGB',(8*400,rows*820));d=ImageDraw.Draw(S)
    for i,k in enumerate(ks):
        l=Image.open(D/'lit'/(k+'.jpg'));x,y=i%8*400,i//8*820;d.text((x+4,y+2),k+'  old / new',fill='white')
        for j,p in enumerate((G,D/'maps')):S.paste(cut(l.crop((0,j*910,900,j*910+900)),p,k).resize((396,396),3),(x,y+16+j*400))
    S.save('old_new.jpg',quality=92);ts=[k for k in ks if not M[k][4]]
    if not ts:return
    S=Image.new('RGB',(8*606,-(-len(ts)//8)*1230));d=ImageDraw.Draw(S)
    for i,k in enumerate(ts):
        x,y=i%8*606,i//8*1230;d.text((x+4,y+2),k+'  3x3, old / new',fill='white')
        for j,p in enumerate((G,D/'maps')):
            t=Image.fromarray(R.read(p/(k+'.tex'))[0][...,:3]).resize((200,200),3)
            for n in range(9):S.paste(t,(x+n%3*200,y+16+j*604+n//3*200))
    S.save('tile3x3.jpg',quality=92)
if __name__=='__main__':
    if len(sys.argv)<2 or sys.argv[1]!='info' and F not in D.parents:sys.exit(__doc__)
    c,ks=sys.argv[1],sys.argv[2:] or list(M)
    sys.exit({'info':info,'prep':prep,'paint':paint_all,'build':make,'sheet':lambda _:sheet()}[c](ks))
