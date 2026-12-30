"""Extra modules for rome.exe: the clone's build without one layer, and two with the sky clock exported.
modules.py CLONE LAB. Runs after build.sh; nothing is written into the clone."""
import shutil,subprocess,sys,tempfile
from pathlib import Path
root,lab=(Path(x).resolve() for x in sys.argv[1:3]); sys.path.insert(0,str(root/'tools'))
sys.dont_write_bytecode=True
from build import plugin,FLAGS
SKY='\nvoid TestSky(float hour) { skF[0]=frameNo; skTod[0]=hour/24; }\n'
def build(out,*args): subprocess.run([sys.executable,'-IB',str(root/'tools/next.py'),'--out',str(out),*args],check=True,stdout=subprocess.DEVNULL)
with tempfile.TemporaryDirectory(dir=lab.parent) as t:
    t=Path(t)
    for n in ('full','props','houses','grade','plaster','banktext','holds'):
        build(t/n,*(() if n=='full' else ('--without','houses','--without','holds','--without','shadow') if n=='houses' else ('--without','props','--without','shadow') if n=='props' else ('--without',n)))
        if n not in ('full','grade'): shutil.copy(t/n/'dist/gfx_roma01.dll',lab/('no_'+n+'.dll'))
    for n,name in (('full','sky'),('grade','sky_no_grade')):
        g=t/n/'gfx'; (g/'blades.c').write_text((g/'blades.c').read_text()+SKY)
        p=g/'plug.sh'; x=p.read_text(); assert x.count(r'EXPORTS\nAttach\n')==1; p.write_text(x.replace(r'EXPORTS\nAttach\n',r'EXPORTS\nAttach\nTestSky\n'))
        shutil.copy(plugin(g,name,flags=FLAGS),lab)
