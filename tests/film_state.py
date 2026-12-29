"""Exercise the same submission block under sanitizers without a device."""
from pathlib import Path
import runpy
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
src=ROOT/'upstream/gfx'
pool=ROOT/'next/pools'
film=runpy.run_path(str(pool/'apply.py'))
body=film['patch']((src/'wet.h').read_text())
start='IDirect3DPixelShader9 *regular = wtPS[c->pos];'
end='filmNote(chosen!=regular,c->pos,faces,poolState,poolDraw);'
with tempfile.TemporaryDirectory() as tmp:
    folder=Path(tmp)
    (folder/'film_submit.h').write_text(body[body.index(start):body.index(end)+len(end)]+'\n')
    (folder/'film_code.h').write_text(film['variant'](src))
    exe=folder/'film-state'
    subprocess.run(['clang','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
                    '-fsanitize=address,undefined','-fno-sanitize-recover=all',
                    '-I',folder,'-I',pool,ROOT/'tests/film_state.c','-o',exe],check=True)
    for mode in range(15):
        for coord in range(1,4):
            subprocess.run([exe,str(mode),str(coord)],check=True)
print('PASS 45 pool state checks including fallback, restoration and draw failures')
