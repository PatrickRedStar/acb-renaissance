"""review.py check FAMILY...  numbers per map: header, alpha, far mips, repeat, layout match, normal ownership
review.py look FAMILY...   review/<family>.jpg: whole maps, game | new, holes blue
review.py accept           accepted/maps from the earlier waves plus every key marked ok in REVIEW.tsv"""
import sys,json,csv,shutil,struct;sys.dont_write_bytecode=True
from pathlib import Path
F=Path(__file__).resolve().parent;T=F.parent;sys.path[:0]=[str(T.parent/'tools/redraw'),str(T/'textures-first/wave3')]
import redraw as R,numpy as np
from repeat import stat,G
from PIL import Image,ImageDraw
import io
WAVES=[T/'maps',T/'textures-first/maps',T/'textures-first/wave2/maps',T/'textures-first/wave3/maps',F/'fix570/maps',F/'fixf3b/maps']
WRONG={(T/'maps','c1068989')}   # relief of 570fea68 written into the normal of another plaster
def mip(p,far):
    b=p.read_bytes();w,h,c,n=struct.unpack('<4I',b[4:20]);cc=struct.pack('<I',c);s=16 if cc in(b'DXT5',b'DXT3') else 8;o=20
    for _ in range(min(far,n-1)):o+=max(1,(w+3)//4)*max(1,(h+3)//4)*s;w=max(1,w//2);h=max(1,h//2)
    d=struct.pack('<4s7I44x2I4s5I4I4x',b'DDS ',124,0x81007,h,w,0,0,1,32,4,cc,0,0,0,0,0,0x1000,0,0,0);return np.asarray(Image.open(io.BytesIO(d+b[o:])).convert('RGBA')).astype(float)
def edges(a):
    l=R.fit(a[...,:3].astype(float).mean(2)[...,None],512,512)[...,0];l=R.blur(l,1.5)-R.blur(l,12);return R.blur(np.hypot(*np.gradient(l)),3)
def owners():
    o={}
    for d in WAVES:
        for p in d.glob('*.tex'):
            if (d,p.stem) not in WRONG:o.setdefault(p.stem,[]).append(d.parent.name if d!=T/'maps' else 'square')
    for d in F.glob('*/spec.json'):
        for p in (d.parent/'maps').glob('*.tex'):o.setdefault(p.stem,[]).append(d.parent.name)
    return o
def check(f):
    sp=json.loads((F/f/'spec.json').read_text());own=owners();pairs={r['key']:r for r in csv.DictReader((F/'normals.tsv').open(),delimiter='\t')}
    m=F/f/'maps';expect=set()
    for k,v in sp.items():
        p=m/(k+'.tex');expect|={k,'w_'+k,v.get('normal')}
        if not p.exists():print(k,'NO MAP');continue
        bad=[]
        for x in (k,'w_'+k,v.get('normal')):
            q=m/f'{x}.tex'
            if x and q.exists():
                a,b=(G/q.name),q
                if a.stat().st_size!=b.stat().st_size or a.open('rb').read(20)!=b.open('rb').read(20):bad.append('HEADER '+x)
                if len(own.get(x,[]))>1:bad.append(f'TWICE {x} {own[x]}')
        a,b=mip(G/p.name,0),mip(p,0);bad+=['ALPHA'] if np.abs(a[...,3]-b[...,3]).max()>0 else []
        vis=lambda t:t[t[...,3]>=96][:,:3].mean() if (t[...,3]>=96).any() else 0
        x4,y4=vis(mip(G/p.name,5)),vis(mip(p,5));br=vis(a),vis(b);bad+=['MIP'] if br[1] and abs(y4/br[1]-x4/max(br[0],1))>.1 else []
        match=np.corrcoef(edges(a).ravel(),edges(b).ravel())[0,1]
        rep=''
        if not v.get('atlas') and v.get('hole') not in(0,255):
            s,t=stat(a[...,:3]),stat(b[...,:3]);over=[f'{n}{x:.1f}>{y:.1f}' for n,x,y in zip('L8 L8p RG8 RG8p YB8 YB8p L16 L16p RG16 RG16p YB16 YB16p'.split(),s,t) if y>x*1.1+.3];rep='repeat '+(' '.join(over) or 'ok')
        real=pairs.get(k,{}).get('normal_in_draws(count)','-').split('(')[0];n=v.get('normal')
        if real not in('-',n) and n:bad.append(f'NORMAL {n}, draws {real}')
        print(k,'%dx%d'%a.shape[1::-1],'bright %.0f>%.0f far %.0f>%.0f'%(*br,x4,y4),'layout %.2f'%match,rep,*bad,flush=True)
    ex={p.stem for p in m.glob('*.tex')}-expect
    if ex:print('EXTRA files',ex)
def look(f):
    ks=[k for k in json.loads((F/f/'spec.json').read_text()) if (F/f/'maps'/(k+'.tex')).exists()];sp=json.loads((F/f/'spec.json').read_text());q=480
    S=Image.new('RGB',(4*q,-(-len(ks)//2)*(q+14)));d=ImageDraw.Draw(S)
    for i,k in enumerate(ks):
        x,y=i%2*2*q,i//2*(q+14);d.text((x+3,y+1),k,fill='white')
        for j,p in enumerate((G,F/f/'maps')):
            a,_=R.read(p/(k+'.tex'));t=Image.fromarray(a[...,:3])
            if sp[k].get('hole') in(0,255):t=Image.composite(t,Image.new('RGB',t.size,(70,100,150)),Image.fromarray(a[...,3]).point(lambda v:255 if v>=96 else 0))
            S.paste(t.resize((q-4,q-4),3),(x+j*q,y+14))
    (F/'review').mkdir(exist_ok=True);S.save(F/'review'/(f+'.jpg'),quality=90)
def accept():
    o=F/'accepted/maps';o.mkdir(parents=True,exist_ok=True)
    for p in o.glob('*.tex'):p.unlink()
    for d in WAVES:
        for p in d.glob('*.tex'):
            if (d,p.stem) not in WRONG:shutil.copyfile(p,o/p.name)
    n=0
    for r in csv.DictReader((F/'REVIEW.tsv').open(),delimiter='\t'):
        if r['verdict']!='ok':continue
        v=json.loads((F/r['family']/'spec.json').read_text())[r['key']];n+=1
        for x in (r['key'],'w_'+r['key'],v.get('normal')):
            q=F/r['family']/'maps'/f'{x}.tex'
            if x and q.exists():shutil.copyfile(q,o/q.name)
        assert (o/(r['key']+'.tex')).exists(),r['key']
    for q in sorted((F/'level/maps').glob('*.tex')):   # ledge brightness, only while its source is still the accepted map
        same=(F/'level/src'/q.name).read_bytes()==(o/q.name).read_bytes();print('level',q.stem,'used' if same else 'STALE, rerun level.py')
        if same:shutil.copyfile(q,o/q.name)
    print('families',n,'files',len(list(o.glob('*.tex'))))
def later():
    """After accepted/READY: every accepted map that is new or was rebuilt since goes to accepted2/maps; accepted/maps stays as installed."""
    a,b=F/'accepted/maps',F/'accepted2/maps';lev={p.name for p in (F/'level/maps').glob('*.tex')}
    for r in csv.DictReader((F/'REVIEW.tsv').open(),delimiter='\t'):
        if r['verdict']!='ok':continue
        v=json.loads((F/r['family']/'spec.json').read_text())[r['key']]
        for x in (r['key'],'w_'+r['key'],v.get('normal')):
            q=F/r['family']/'maps'/f'{x}.tex'
            if x and q.exists() and q.name not in lev and not (F/'peel/src'/q.name).exists() and not ((a/q.name).exists() and (a/q.name).read_bytes()==q.read_bytes()):shutil.copyfile(q,b/q.name);print('later',r['family'],q.name)
if __name__=='__main__':
    c=sys.argv[1]
    if c=='later':later()
    if c=='accept':
        if (F/'accepted/READY').exists():sys.exit('accepted/ is handed over: use later')
        accept()
    for f in sys.argv[2:]:print('==',f);{'check':check,'look':look}[c](f)
