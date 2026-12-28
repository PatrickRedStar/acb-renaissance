"""Reproduce the four guarded pairs from local inputs under ASan and UBSan."""
from pathlib import Path
import argparse
import json
import os
import subprocess
import sys
import tempfile
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/'tools'))
from atlas_rules import PAIRS, MANIFEST, valid
from material_bundle import read,sha,shortlist,require
from material_batch import expected


def run(folder,source,manifest):
    b=read(folder/'batch/batch.json')
    files,rows=shortlist(b,read(folder/'qc.json'))
    require(b['lab_only'] and valid(rows) and sha(manifest)==MANIFEST==b['inputs'],'Expected reviewed source set')
    table=expected(manifest)
    require(not any((p/'.git').exists() or (p/'ACBSP.exe').exists()
                    for p in (folder.resolve(),*folder.resolve().parents)),'Private fixture only')
    for k,data in files.items():
        require(sha(source/k)==table[k][1]==data['source'],'Different original')
    with tempfile.TemporaryDirectory(dir=folder) as root:
        exe=Path(root)/'atlas'
        flags=['-std=c++17','-Wall','-Wextra','-Werror','-O1','-ffp-contract=off',
               '-fsanitize=address,undefined','-fno-sanitize-recover=all']
        subprocess.run(['clang++',*flags,HERE.parent/'tools/atlas_surface.cpp','-o',exe],check=True)
        for key,(n,kind) in PAIRS.items():
            dest=Path(root)/key
            dest.mkdir()
            p=subprocess.run([exe,source,dest,key,n,kind],timeout=90,check=True,stdout=subprocess.PIPE)
            record=next(r for r in b['items'] if r['diffuse']==key)
            require(all(record[k]==v for k,v in json.loads(p.stdout).items()),'Different processing counts')
            for name in (key+'.tex',n+'.tex'):
                require(sha(dest/name)==files[name]['result']==sha(folder/'trial/gfx_r01'/name),
                        'Different BC result')
    return dict(pairs=len(rows),identical_files=len(files),sanitizers=['address','undefined'])


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    for k in ('folder','source','manifest'):
        cli.add_argument(k,type=Path)
    args=cli.parse_args()
    print(json.dumps(run(args.folder,args.source,args.manifest)))
