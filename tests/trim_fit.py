"""Reproducible, isolated trial for intermediate mip normals of Trim 02A."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from trim_sweep import read,sha,ROOT,require,lab_suite
import check_material_pack as qc

N='d8486d16.tex'
SOLVER=ROOT/'tools/trim_lod.cpp'


def validate(folder,prior):
    proof=read(folder/'fit.json')
    target=folder/'gfx_r01'/N
    require(proof['solver']==sha(SOLVER) and proof['baseline']==sha(prior/N) and
            proof['candidate']==sha(target)!=proof['baseline'] and proof['qc']==sha(folder/'qc.json'),
            'different candidate')
    report=read(folder/'qc.json')
    require(report['complete'] and report['summary']['statuses']=={'pass':1} and
            report['files'][0]['file']==N,'different validation')
    return target


def run(base,trial,inventory,folder):
    require(os.getenv('ROME_TONE_GUARD')=='active' and lab_suite.idle(),'use tests/tone_checks.py')
    require(not folder.exists() and not folder.is_relative_to(ROOT) and not folder.is_relative_to(trial)
            and not folder.is_relative_to(base) and not any((p/f).exists() for p in folder.parents
            for f in ('.git','ACBSP.exe','ACRSP.exe')),'fresh private lab required')
    prior=trial/'gfx_r01'
    require(sha(prior/N)==read(ROOT/'docs/moulding-01.json')['normal'],'expected accepted normal')
    folder.mkdir(mode=0o700)
    maps=folder/'gfx_r01'
    maps.mkdir()
    with tempfile.TemporaryDirectory(dir=folder) as temp:
        copy=Path(temp)/'compare'
        copy.mkdir()
        counts=None
        for compiler,dest,flags in [('g++',maps,['-O2']),('clang++',copy,
                  ['-O1','-fsanitize=address,undefined','-fno-sanitize-recover=all'])]:
            exe=Path(temp)/'shape'
            subprocess.run([compiler,'-std=c++17','-Wall','-Wextra','-Werror','-ffp-contract=off',
                            *flags,SOLVER,'-o',exe],check=True)
            data=json.loads(subprocess.check_output([exe,base,prior,dest],timeout=45))
            require(counts is None or counts==data,'different acceptance')
            counts=data
        require(sha(maps/N)==sha(copy/N),'different compression')
    report=folder/'qc.json'
    summary=qc.check(base,maps,report,inventory)
    require(summary['statuses']=={'pass':1},str(summary['statuses']))
    record=dict(baseline=sha(prior/N),candidate=sha(maps/N),source=sha(base/N),solver=sha(SOLVER),
                blocks=counts,qc=sha(report))
    (folder/'fit.json').write_text(json.dumps(record,indent=2)+'\n')
    validate(folder,prior)
    print(counts)


if __name__=='__main__':
    run(*(Path(path).resolve() for path in sys.argv[1:]))
