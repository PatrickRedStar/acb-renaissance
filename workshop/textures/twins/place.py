"""Puts our maps under the key the game really loads -> accepted2/maps. Colour, normal, height; the game's own alpha blocks of the real key."""
import sys;from pathlib import Path
sys.path[:0]=[str(Path(__file__).resolve().parent),str(Path(__file__).resolve().parents[1])]
from twins import *
import core,numpy as np
from PIL import Image
R=core.R;A=D.parent/'accepted/maps';O=D.parent/'accepted2/maps'
SKIP={'e9f31755':'flat relief shared with fabric, cardboard and mosaic: ivy roots would show on them','724c8ea7':'same real key as ee9e13e0'}
out=['ours\treal\tname\tfile'];S=Image.new('RGB',(480*3,240*20));row=0
for k in sorted({p.stem.removeprefix('w_') for p in (T/'build04/unindexed').glob('*.tex')}):
    r=real(k)
    if k in SKIP:out.append(f'{k}\t{r}\t{name[k]}\tSKIPPED: {SKIP[k]}');continue
    for w in ('','w_'):
        s,g,o=A/f'{w}{k}.tex',G/f'{w}{r}.tex',O/f'{w}{r}.tex'
        if not s.exists() or (A/o.name).exists():continue
        assert g.exists(),g
        a,b=s.read_bytes(),g.read_bytes();diffuse=not w and name[k].endswith('DiffuseMap')
        if a[:20]!=b[:20]:                        # only the olive normal: DXT1 (x,y in R,G) to the game's DXT5 (x in A, y in G and B)
            assert not diffuse and not w and a[4:12]==b[4:12] and a[12:16]==b'DXT1' and b[12:16]==b'DXT5'
            p=R.read(s)[0].astype(float);q=np.dstack([np.full(p.shape[:2],255.),p[...,1],p[...,1],p[...,0]]);R.encode(T/'pack',o,'bc3',R.mips(q)[:struct.unpack('<4I',b[4:20])[3]]);a=o.read_bytes()
        elif diffuse and b[12:16]==b'DXT5':
            y=np.frombuffer(a,np.uint8,offset=20).reshape(-1,16).copy();y[:,:8]=np.frombuffer(b,np.uint8,offset=20).reshape(-1,16)[:,:8];a=a[:20]+y.tobytes()
        assert len(a)==len(b) and a[:20]==b[:20],o.name
        assert int(r,16) in target
        o.write_bytes(a);out.append(f'{k}\t{r}\t{name[r]}\t{o.name}')
        if diffuse:
            for j,f in enumerate((g,o)):S.paste(Image.fromarray(R.read(f)[0][...,:3]).resize((478,238),3),(j*480,row*240))
            row+=1
print('\n'.join(out));(D/'placed.tsv').write_text('\n'.join(out)+'\n');S.crop((0,0,960,row*240)).save(D/'sheet.jpg',quality=90)
