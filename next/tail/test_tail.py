"""Patch the real cloth guard and run its real draw wrapper on a fake device."""
from pathlib import Path
import runpy,shutil,subprocess,tempfile
HERE=Path(__file__).resolve().parent; SRC=HERE.parents[1]/'upstream/y8'
with tempfile.TemporaryDirectory(prefix='tail-') as name:
    g=Path(name)
    for f in ('tear.h','blades.c'): shutil.copyfile(SRC/f,g/f)
    runpy.run_path(str(HERE/'apply.py'))['apply'](g)
    s=(g/'blades.c').read_text(); a=s.index('static HRESULT WINAPI Draw(Dev *d,'); (g/'draw.h').write_text(s[a:s.index('\n}',a)+3])
    subprocess.run(['clang','-std=gnu11','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all','-Wall','-Wextra','-Werror','-Wno-sign-compare','-Wno-unused-function','-Wno-format','-I',g,HERE/'test_tail.c','-lm','-o',g/'t'],check=True)
    subprocess.run([g/'t'],check=True)
