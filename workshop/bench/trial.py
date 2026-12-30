"""trial.py CLONE GFX LAB: the module with one change, swVS remembers the vertex programs it has checked. Only proves a measurement."""
import shutil,sys,tempfile
from pathlib import Path
root,gfx,lab=(Path(x).resolve() for x in sys.argv[1:4]); sys.path.insert(0,str(root/'tools')); sys.dont_write_bytecode=True
from build import plugin,FLAGS
with tempfile.TemporaryDirectory(dir=lab.parent) as t:
    g=Path(t)/'gfx'; shutil.copytree(gfx,g); p=g/'stone_d9.h'; s=p.read_text()
    a='    /* Query the actual size using COM.'; b='    if(k==4) { swDetail(2,size,hash); return 0; }\n'
    assert s.count(a)==1 and s.count(b)==1
    s=s.replace(a,'''    static struct { void *p; int k; } known[256];
    int at=(int)(((UINT_PTR)o->vs>>4)&255);
    if(known[at].p==(void*)o->vs) {
        int q=known[at].k;
        if(q==4 || sw.lit[q]<0) return 0;
        if(sw.mode==1) { o->program=q; o->colored=q&1; return 1; }
    }
'''+a).replace(b,'    known[at].p=(void*)o->vs; known[at].k=k;\n'+b)
    p.write_text(s); shutil.copy(plugin(g,'trial',flags=FLAGS),lab)
