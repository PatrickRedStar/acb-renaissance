"""Judge results/ with the repository's own rules (tests/lab_suite.py). PASS or FAIL per fixture."""
import runpy, shutil, sys, tempfile
from pathlib import Path
b=Path(__file__).resolve().parent
s=runpy.run_path(str(Path(sys.argv[1])/'tests/lab_suite.py')); bad=0
for n in s['FIXTURES']:
    try:
        r=s['interpret'](n,(b/'results'/(n+'-test.txt')).read_text(encoding='ascii',errors='replace'))
        if n in s['FIXTURES'][:-3]:
            with tempfile.TemporaryDirectory() as t:
                shutil.copy(b/'results'/(n+'-trace.bin'),Path(t)/'acbw-mesh.bin'); s['check_chunks'](Path(t),n)
        print('PASS',n,{k:r[k] for k in ('adapter_draws','wall_mesh') if k in r})
    except Exception as e: bad+=1; print('FAIL',n,type(e).__name__,e)
sys.exit(bool(bad))
