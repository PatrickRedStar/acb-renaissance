"""twins.py [KEY...]: which key the game really loads. index.bin maps the CRC of a texture's level 0 to one key; when several game files hold
the same pixels only one key is in the index, the others are never read. meta.pkl (built with the pack) has the CRC of every key. -> twins.tsv"""
import sys,struct,pickle,json,gzip,re,collections as C
from pathlib import Path
D=Path(__file__).resolve().parent;T=D.parents[1];G=Path(__import__('os').environ.get('ACB_GAME') or Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood')/'gfx_hd'
M=T/'night/meta_v4.pkl'      # archives/names.py
ix=dict(struct.iter_unpack('<II',(G/'index.bin').read_bytes()));target=set(ix.values());meta=pickle.load(open(M,'rb'))
crc={f'{k:08x}':m[6] for k,m in meta.items()};name={f'{k:08x}':m[0] for k,m in meta.items()}
def real(k):
    """the key the game reads for the pixels of k, or None"""
    return k if int(k,16) in target else (f'{ix[crc[k]]:08x}' if k in crc and crc[k] in ix else None)
if __name__=='__main__':
    ks=sys.argv[1:] or sorted({p.stem.removeprefix('w_') for p in (T/'build04/unindexed').glob('*.tex')});done={p.stem for p in (D.parent/'accepted/maps').glob('*.tex')}
    calls=C.Counter();tot=0
    for f in (T/'night/shots').glob('*.draws.gz'):
        for l in gzip.open(f,'rt'):
            m=re.match(r'\d+ тр (\d+) .* текст (.*)',l)
            if m:
                tot+=1
                for k in {x.zfill(8) for x in m[2].split()}:calls[k]+=1
    print('draws',tot);out=['key\tname\tcrc\treal key\treal name\treal calls\tkey calls\trepainted under real key']
    for k in ks:
        r=real(k);out.append('\t'.join(map(str,(k,name.get(k,'?'),f'{crc[k]:08x}' if k in crc else 'no meta',r or 'NOT IN INDEX',name.get(r,'-'),calls[r] if r else 0,calls[k],'yes' if r in done else 'no'))))
    print('\n'.join(out));(D/'twins.tsv').write_text('\n'.join(out)+'\n')
