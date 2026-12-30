"""Compare the frames of rome.sh. One line per pair: changed pixels, largest and mean difference, box."""
import numpy as np, re
from pathlib import Path
b=Path(__file__).resolve().parent/'results'
def image(t): return np.frombuffer((b/f'rome-{t}.ppm').read_bytes()[-1920*1080*3:],np.uint8).reshape(1080,1920,3).astype(int)
def pair(x,y,same):
    try: d=abs(image(x)-image(y)).max(-1)
    except OSError as e: print('MISSING',x,y); return
    n=int((d>0).sum()); w=np.argwhere(d>0); ok=(n==0)==same
    print('PASS' if ok else 'FAIL',f'{x:9} {"==" if same else "!="} {y:11} changed={n}',f'max={d.max()} mean={d[d>0].mean():.1f} box={w.min(0)[::-1].tolist()}..{w.max(0)[::-1].tolist()}' if n else '')
for x,y,s in (('g-on','g-off',0),('g-off','g-no',1),('g-night','g-nightoff',1),('b-on','b-off',0),('b-off','b-no',1),('a-on','a-off',0),('a-off','a-no',1),('as-on','as-off',0),('as-on','a-on',1),('as-off','a-off',1),
    ('l-on','l-off',0),('l-off','l-no',1),('s-on','s-on2',1),('s-on','s-off',0),('s-on','s-nohang',0),('s-on','s-nostreet',0),('s-off','s-no',1),
    ('c-on','c-on2',1),('c-on','c-nostone',0),('c-on','c-noplaster',0),('c-on','c-noholds',0),('c-on','c-nohouses',0),('c-on','c-noprops',0),('c-on','c-nohang',0),('c-noplaster','c-xplaster',1),('c-noholds','c-xholds',1),
    ('c-hoho','c-xhouses',1),('c-prha','c-xprops',1),('c-on','c-full',1),('c-half','c-halfoff',0),('c-on','c-base',0)): pair(x,y,bool(s))
for f in sorted(b.glob('rome-*.txt')):
    t=f.read_text(); g=lambda p:(re.search(p,t) or [None]*2)[1]
    bad=[int(v) for v in re.findall(r'=(\d+)',(re.search(r'STATE calls=\d+ changed (.*)',t) or ['',''])[1])]
    print(f'{f.stem[5:]:10}','DONE' if t.endswith('DONE\n') else 'BROKEN '+t[-200:],f'samples={g(r"SAMPLES (.*)")} gpu {g(r"GPU us (.*)")} cpu {g(r"CPU us (.*)")} mem {g(r"MEM before committed_kb=(\d+)")}->{g(r"MEM after (.*)")} state '+('intact' if bad and not any(bad) else str(bad)))
