#!/usr/bin/env python3
"""Measure isolated CPU particle energy over 128 phases per refresh rate."""
from pathlib import Path
import tempfile
import json
import statistics
import subprocess

HERE=Path(__file__).resolve().parent
LIGHT=HERE.parent/'next/light'

def replace(text,old,new):
    if text.count(old)!=1:
        raise ValueError('Check CPU fixture')
    return text.replace(old,new)

def simulate(folder,fade):
    # All geometry and light code is shared. Only the final gain multiplier
    # is bypassed for the control. This is not a GPU readback.
    header=(LIGHT/'waft.h').read_text()
    if not fade:
        header=replace(header,'c[j]*=gain[i];','c[j]*=1.f;')
    (folder/'waft.h').write_text(header)
    (folder/'waft_math.h').write_text((LIGHT/'waft_math.h').read_text())
    (folder/'waft_code.h').write_text('/* No device on this fixture. */\n')
    fixture=replace((LIGHT/'test_light.c').read_text(),'covered+=area;',"""covered+=area;
        int id=(curr[0]>.5f)+2*(curr[1]>.5f);
        energy[id]+=curr[4]*area*fabsf(v[j].power); radiance[id]=curr[4];""")
    if not fixture.rstrip().endswith('}'):raise ValueError('Missing end of main')
    (folder/'fixture.c').write_text(fixture.rstrip()[:-1]+'    return 0;\n}\n')
    exe=folder/'energy'
    subprocess.run(['clang','-std=c11','-O1','-Wall','-Wextra','-Werror','-Wno-unused-parameter',
                    '-fsanitize=address,undefined','-fno-sanitize-recover=all','-I',folder,
                    HERE/'waft_measure.c','-lm','-o',exe],check=True)
    data=subprocess.check_output([exe],text=True).splitlines()
    return [list(map(float,row.split())) for row in data]

def main():
    with tempfile.TemporaryDirectory() as temp:
        ref,cur=[simulate(Path(temp),enabled) for enabled in (False,True)]
    assert len(ref)==len(cur)==384
    report={}
    for hz in (30,60,144):
        ab=[(a,b) for a,b in zip(ref,cur) if a[0]==hz]
        assert len(ab)==128
        assert all(a[:2]==b[:2] and a[2]>b[2] and a[5]==0 and 100<=b[5]<=105 for a,b in ab)
        stats=report[hz]={"recovery_ms":[int(ab[0][j][5]) for j in (0,1)]}
        for col,name in ((2,'spatial_peak'),(3,'sum_peak'),(4,'spatial_swap_frame')):
            stats[name]={"median":[statistics.median(p[i][col] for p in ab) for i in [0,1]],
                         "max":[max(p[i][col] for p in ab) for i in [0,1]],
                         "improved":sum(b[col]<a[col] for a,b in ab)}
    print(json.dumps(report,indent=2,allow_nan=False))

if __name__=='__main__':main()
