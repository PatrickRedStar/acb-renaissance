#!/usr/bin/env python3
"""Stage QC-verified profile pairs for pack_matrix.py without installable files."""
import argparse
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from material_bundle import read, sha, shortlist, require

def stage(batch,checks,dest):
    record=read(batch/'batch.json')
    require(record.get('lab_only') is True,'Expected a lab-only batch')
    files,pairs=shortlist(record,read(checks))
    require(all(p['kind']=='profile' and type(p['frames']) is int and type(p['calls']) is int
                and 0<=p['frames']<=p['calls'] and bool(p['frames'])==bool(p['calls'])
                for p in pairs),'Expected profile candidates with consistent sample counts')
    out=dest.resolve()
    require(not os.path.lexists(dest) and out.parent.is_dir() and
            not any((p/'.git').exists() for p in (out,*out.parents)) and
            not any(out.is_relative_to(p.resolve()) for p in (ROOT,batch)),
            'Use a fresh private destination')
    with tempfile.TemporaryDirectory(dir=out.parent) as temp:
        t=Path(temp)
        hd=t/'gfx_r01'
        hd.mkdir()
        for name,info in files.items():
            src=batch/'gfx_r01'/name
            require(sha(src)==info['result'],'Unexpected input')
            shutil.copyfile(src,hd/name)
            require(sha(hd/name)==info['result'],'Changed copy')
        summary=dict(pairs=len(pairs),observed=sum(bool(p['frames']) for p in pairs),files=len(files))
        for name,obj in [('pack',dict(files=files)),('materials',dict(summary=summary,pairs=pairs))]:
            (t/(name+'.json')).write_text(json.dumps(dict(lab_only=True,**obj),indent=2)+'\n')
        t.rename(out)
    return summary

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    for name in ('batch','checks','out'):
        cli.add_argument(name,type=Path)
    args=cli.parse_args()
    print(stage(args.batch,args.checks,args.out))
