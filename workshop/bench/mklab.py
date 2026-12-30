"""tests/test_lab.py of the given clone with our layer bridge added. mklab.py CLONE [test_lab options]"""
import sys
from pathlib import Path
root=Path(sys.argv.pop(1)).resolve(); path=root/'tests/test_lab.py'
extra=(Path(__file__).resolve().parent/'src/bridge_layers.c').read_text()
s=path.read_text()
for a,b in (('(HERE / "bridge.c").read_text())','(HERE / "bridge.c").read_text()+"\\n"+EXTRA)'),
            ('exports + r"TestStoneWall\\n"','exports + r"TestStoneWall\\nTestLayer\\n"')):
    if s.count(a)!=1: raise SystemExit('Unknown lab builder: '+a)
    s=s.replace(a,b)
exec(compile(s,str(path),'exec'),{'__name__':'__main__','__file__':str(path),'EXTRA':extra})
