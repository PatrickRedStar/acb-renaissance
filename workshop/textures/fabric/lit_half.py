"""lit/KEY.jpg for a map whose normal is smaller than the colour (lit.py cannot), plus the checks build() then skipped."""
import sys;from pathlib import Path
sys.path[:0]=[str(Path(__file__).resolve().parents[1])]
import fan;from core import *
k,n=sys.argv[1:];lock=fan.cpu();real=R.read;w,h=head(G/(k+'.tex'))[:2]
def read(p):
    a,f=real(p);return (np.asarray(Image.fromarray(a).resize((w,h),3)),f) if p.stem==n else (a,f)
src=(T/'lit.py').read_text().replace("s.loader.exec_module(r)","s.loader.exec_module(r);r.read=READ")
assert 'r.read=READ' in src
sys.argv=['lit.py',f'lit/{k}.jpg',f'{k}:{n}'];exec(src,{'READ':read,'__name__':'lit'})
for m in (n,'w_'+k):
    a,b=G/(m+'.tex'),D/'maps'/(m+'.tex')
    if not a.exists():b.unlink()
    else:assert head(a)==head(b) and a.stat().st_size==b.stat().st_size,m
fan.check(k)
