"""Recreate one private calibration overlay using the guarded CPU worker.

python3 -I -B tests/tone_study.py BATCH_JSON GFX_HD REFERENCE NEW_FOLDER
    --mode {scoped,all,firm,firm-all} [--jobs 2]

REFERENCE is the four-way calibration with verified mix-* batches. The two
extended modes retry ONLY the isolated near cases, this time on all levels.
The result supplies maps/ and only.txt for 'matrix mix --color-study'.
No game files are installed and no GPU tests are launched here.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import signal
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
sys.path.insert(0,str(HERE.parent/'tools'))
import pack_guard
import tone_selection as sel

m = sel.m
SRC = Path(pack_guard.__file__).resolve().parent/'reliefpack'
MODES = ('scoped', 'all', 'firm', 'firm-all')
FLAGS = ['-std=c++17','-O3','-Wall','-Wextra','-Werror','-ffp-contract=off']
KINDS = {'tile','masonry','wood','plaster','ground','metal','stone','marble','ceramic','profile','contour'}


def plan(doc, cases, rows, mode):
    """Match both map digests before classifying a repeated regression."""
    m.check(mode in MODES and doc['schema'] == 1 and doc['flags'] == FLAGS,
            'Invalid mode, batch schema or compiler settings')
    jobs, used = {}, set()
    for item in doc['items']:
        c, n = sel.mix.pair_key((item['diffuse'],item['normal']))
        m.check(c not in used and n not in used, 'Reused batch texture')
        used.update((c,n))
        if item['status'] == 'encoded':
            jobs[c] = item
    report = sel.judge.compare(rows,rows)
    m.check(set(cases) == {i['diffuse'] for i in report['items']}, 'Calibration map set mismatch')
    selected = []
    extend = mode in ('all','firm-all')
    for item in report['items']:
        c, n = item['diffuse'], item['normal']
        job = jobs.get(c)
        m.check(job and job['normal'] == n and job['kind'] in KINDS
                and type(job.get('strong_mips')) is bool and not job.get('tone_filter'),
                'Wrong baseline job')
        m.check(set(job['files']) == {c+'.tex',n+'.tex'}, 'Wrong pair inventory')
        for role, k in [('diffuse', c), ('normal', n)]:
            entry, case = job['files'][k+'.tex'], cases[c][role]
            m.check(case['key'] == k and case['original_sha256'] == entry['source']
                    and case['overlay_sha256'] == entry['result']
                    and entry['source'] != entry['result']
                    and all(re.fullmatch('[a-f0-9]{64}',entry[x]) for x in ('source','result'))
                    and type(entry['bytes']) is int and entry['bytes'] > 20,
                    'Calibration inputs do not match previous batch')
        confirmed = [p for p in sel.mix.PATHS if all(
            v['paths'][p]['previous'][0] > v['paths'][p]['y9'][0] for v in item['views'].values())]
        if job['kind'] == 'contour' or not confirmed or (extend and confirmed != ['near']):
            continue
        treatment = ('firm-' if mode.startswith('firm') else '')+'tone-'+sel.scope(item,extend)
        selected.append((job, confirmed, treatment))
    m.check(selected, 'No matching regressions for this mode')
    return sorted(selected, key=lambda x:x[0]['diffuse'])


def process(task, source, worker, maps):
    job, confirmed, treatment = task
    c, n = job['diffuse'], job['normal']
    for name, entry in job['files'].items():
        path = source/name
        m.check(m.sha(path) == entry['source'] and path.stat().st_size == entry['bytes'],
                'Source digest or size mismatch')
    with tempfile.TemporaryDirectory(dir=worker.parent) as tmp:
        folder = Path(tmp)
        args = [worker, source, folder, c, n, job['kind']]
        if job['strong_mips']:
            args.append('--strong-mips')
        stats = json.loads(subprocess.check_output([*args, '--'+treatment], timeout=180))
        m.check(type(stats) is dict and set(p.name for p in folder.iterdir()) == set(job['files']),
                'Unexpected worker output')
        results = {}
        for name, entry in job['files'].items():
            before, after = source/name, folder/name
            digest = m.sha(after)
            m.check(after.stat().st_size == entry['bytes'] and digest != entry['source']
                    and m.sha(before) == entry['source'], 'Changed source or output layout')
            with before.open('rb') as a, after.open('rb') as b:
                header = a.read(20)
                m.check(header[:4] == b'HD01' and header == b.read(20), 'Changed HD01 header')
            results[name] = digest
        m.check(results[n+'.tex'] == job['files'][n+'.tex']['result'], 'Normal map changed')
        if results[c+'.tex'] == job['files'][c+'.tex']['result']:
            return None
        for name in results:
            (folder/name).rename(maps/name)
        return dict(diffuse=c, normal=n, kind=job['kind'], confirmed=confirmed,
                    mode=treatment, strong_mips=job['strong_mips'], stats=stats,
                    sha256=results[c+'.tex'])


def arguments(argv):
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ('batch','gfx_hd','reference','output'):
        cli.add_argument(name, type=Path)
    cli.add_argument('--mode', required=True, choices=MODES)
    cli.add_argument('--jobs', type=int, default=2, choices=(1,2,3,4))
    a = cli.parse_args(argv)
    m.check(a.batch.is_file() and a.gfx_hd.is_dir() and a.reference.is_dir()
            and a.output.parent.is_dir() and not a.output.exists()
            and not any(p.is_symlink() for p in (a.batch,a.gfx_hd,a.reference,a.output)),
            'Use real inputs and an unused output path under an existing directory')
    a.batch, a.gfx_hd, a.reference, a.output = (
        p.resolve() for p in (a.batch,a.gfx_hd,a.reference,a.output))
    blocked = (HERE.parent, a.batch.parent, a.gfx_hd, a.reference)
    m.check(not any(a.output.is_relative_to(p) for p in blocked)
            and not any((d/'.git').exists() for d in (a.output,*a.output.parents))
            and not any((d/'ACBSP.exe').exists() for p in (a.output,a.gfx_hd,a.reference,a.batch)
                        for d in p.parents), 'Use a private working area outside the game and repository')
    return a


def build(argv):
    a = arguments(argv)
    cases, rows = sel.read(a.reference)
    selected = plan(m.read(a.batch),cases,rows,a.mode)
    with tempfile.TemporaryDirectory(dir=a.output.parent, prefix='.tone-') as name:
        temp = Path(name)
        stage, worker = temp/'result', temp/'worker'
        stage.mkdir(mode=0o700)
        maps = stage/'maps'
        maps.mkdir(mode=0o700)
        # Never pass compiler switches from private metadata to the compiler.
        subprocess.run(['g++',*FLAGS,SRC/'worker.cpp','-o',worker],check=True,
                       env=dict(os.environ,TMPDIR=str(temp)))
        with ThreadPoolExecutor(max_workers=a.jobs) as pool:
            items = [r for r in pool.map(lambda task:process(task,a.gfx_hd,worker,maps),selected)
                     if r is not None]
        keys = ' '.join('--only '+r['diffuse'] for r in items)
        (stage/'only.txt').write_text(keys+'\n')
        (stage/'items.json').write_text(json.dumps(items,indent=2,allow_nan=False)+'\n')
        m.check(not a.output.exists() and not a.output.is_symlink(),'Output path was taken')
        stage.rename(a.output)
    print(f'{a.mode}: {len(items)} changed colors from {len(selected)} candidates',file=sys.stderr)
    print(keys)


def main(argv):
    a = arguments(argv)
    # A short private entry point lets the existing guard launch the entire
    # workload in its monitored process group. No unguarded CLI flag exists.
    with tempfile.TemporaryDirectory(dir=a.output.parent, prefix='.tone-launch-') as name:
        entry = Path(name)/'start.py'
        entry.write_text('import sys\nsys.path.insert(0,'+repr(str(HERE))+')\n'
                         'from tone_study import build\nbuild(sys.argv[1:])\n')
        original = pack_guard.COMMANDS
        try:
            pack_guard.COMMANDS = {**original, 'tone-study':str(entry)}
            return pack_guard.main(['tone-study',*argv])
        finally:
            pack_guard.COMMANDS = original


if __name__ == '__main__':
    signal.signal(signal.SIGTERM,lambda *_:sys.exit(75))
    sys.exit(main(sys.argv[1:]))
