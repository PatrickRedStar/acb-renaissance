"""Apply the layer to a copy of the game pot code and run it on a mock device. Give a folder to test other sources."""
from pathlib import Path
import runpy,shutil,subprocess,tempfile
HERE=Path(__file__).resolve().parent
G=HERE.parents[1]/'upstream/gfx'
with tempfile.TemporaryDirectory() as t:
    t=Path(t)
    for n in ('pots.h','pots_game.h'): shutil.copyfile(G/n,t/n)
    runpy.run_path(str(HERE/'apply.py'))['apply'](t)
    subprocess.run(['clang','-std=c11','-O1','-g','-fsanitize=address,undefined','-fno-sanitize-recover=all','-Wall','-Wextra','-Wno-unused-function','-Wno-unused-variable','-Wno-misleading-indentation','-I',str(t),str(HERE/'test_pots.c'),'-lm','-o',str(t/'t')],check=True)
    for a in ([],['off']): subprocess.run([str(t/'t'),*a],check=True,env={'ASAN_OPTIONS':'detect_leaks=0'})
