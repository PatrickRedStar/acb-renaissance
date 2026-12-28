"""Build the separate D3D9 spike probe from a verified, local test lab."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import lab_suite as suite

VS_SHA = 'd3f68aeab691fc15aec2cf0f4655c77bb337f8e85d56171bb98746481efa9522'


def source():
    code = (HERE / 'dressing_gpu.c').read_bytes()
    for anchor, extra in [(b'int main(int argc,', b'#include "spikes_gpu.h"\n'),
                          (b'    if(series) REQUIRE(fclose(series)', b'    scatterSeries();\n')]:
        if code.count(anchor) != 1:
            raise ValueError('Unexpected fixture entry point')
        code = code.replace(anchor, extra + anchor)
    return code.replace(b'../next/dressing/dressing.h', b'dressing.h')


def build(lab, reference):
    if (lab.exists() or lab.is_relative_to(HERE.parent) or lab.is_relative_to(reference)
            or any((p / 'ACBSP.exe').exists() for p in lab.parents)):
        raise ValueError('Expected a new isolated folder')
    suite.check(reference, HERE.parent / 'dist')
    vs = reference / '6ee815b7.vs'
    if vs.is_symlink() or suite.sha(vs) != VS_SHA:
        raise ValueError('Unknown grass shader')
    lab.mkdir(mode=0o700)
    for f in [vs, HERE.parent / 'next/dressing/dressing.h', HERE / 'spikes_gpu.h',
              HERE / 'run.sh', HERE / 'launch.sh']:
        shutil.copyfile(f, lab / f.name)
    (lab / 'spikes.c').write_bytes(source())
    subprocess.run(['i686-w64-mingw32-gcc','-std=c11','-O2','-msse2','-mfpmath=sse',
                    '-Wall','-Wextra','-Werror','-static','-Wl,--no-insert-timestamp',
                    'spikes.c','-o','spikes.exe','-ld3d9','-luser32'],cwd=lab,check=True)
    inputs = {p.name:suite.sha(p) for p in lab.iterdir()}
    inputs['candidate'] = suite.sha(HERE.parent / 'dist/gfx_roma01.dll')
    (lab / 'inputs.json').write_text(json.dumps(inputs,sort_keys=True,indent=2)+'\n')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('lab', type=Path)
    p.add_argument('reference', type=Path)
    a = p.parse_args()
    build(a.lab.resolve(), a.reference.resolve(strict=True))
