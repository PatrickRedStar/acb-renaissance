"""Test the complete optional installer. No game path, Steam prefix or executable."""
from pathlib import Path
import argparse
import json
import shutil
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import overlay_trial as trial


def check_candidate(base,bundle):
    # A previous build can have the same baseline DLLs but different profiles.
    # Compare against the requested work tree as well as the repository dist.
    for name in (trial.MODULE, 'candidate.json', 'manifest.json'):
        expected=trial.sha(trial.file(base/'dist'/name))
        trial.require(trial.sha(trial.file(bundle/'dist'/name))==expected,
                      'Bundle does not match the requested build: '+name)


def roundtrip(base,snapshot,bundle):
    require=trial.require
    check_candidate(base,bundle)
    doc=json.loads((bundle/'dist/manifest.json').read_text())
    sel=doc['base']
    require(sel in ('gfx_y6.dll','gfx_y8.dll','gfx_y9.dll'),'Unexpected base')
    with tempfile.TemporaryDirectory(prefix='local-rome-check-') as name:
        d=Path(name)
        (d/'ACBSP.exe').write_bytes(b'test marker only')
        (d/'gfx_auto.txt').write_bytes(sel.encode()+b'\r\n')
        for f in ('d3d9.dll',sel):
            shutil.copyfile(base/'gfx'/'out'/f,d/f)
        hdr=d/'gfx_hd'
        hdr.mkdir()
        pack=json.loads((bundle/'pack.json').read_text())
        entries=pack['files']
        names=set(entries)|set(doc['additional'])|{'index.bin','w_0ee03349.tex'}
        for f in sorted(names):
            require(Path(f).name==f and f not in ('.','..'),'Bad input key')
            shutil.copyfile(snapshot/f,hdr/f)
        def state():
            return {p.relative_to(d):trial.sha(p) if p.is_file() else None for p in d.rglob('*')}
        before=state()
        for step in ('status','enable','status','undo'):
            result=trial.action(d,bundle,step)
            print(step,result,flush=True)
            if step=='enable':
                require((d/'gfx_auto.txt').read_bytes()==trial.MODULE.encode(),'Selector not active')
                require(len(list((d/'gfx_r01').iterdir()))==len(entries)+len(pack.get('extra',{})),'Incomplete trial')
        check_candidate(base,bundle)
        require(before==state(),'Roundtrip changed files')
        print('Rollback identical. All',len(names),'source dependency files checked.')


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    for name in ('base','snapshot','bundle'):cli.add_argument(name,type=Path)
    a=cli.parse_args()
    roundtrip(a.base,a.snapshot,a.bundle)
