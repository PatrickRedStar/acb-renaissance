"""Bind two D3D9 coverage sweeps to the same sources and verify the crop.

These fixtures exercise ndBuild, not the renderer inside the running game.
Only aggregate results can leave the private laboratory.
"""
import argparse
import csv
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import botany_summary as b
import lab_suite as suite


def crop_check(full, small, geometry):
    keys = ('axis', 'detail_pct', 'step', 'meters', 'fade', 'visible',
            'gained', 'lost', 'top', 'pulses')
    b.check(suite.sha(full/'src/next/dressing/dressing.h') == geometry and
            suite.sha(full/'src/tests/dressing_gpu.c') == suite.sha(HERE/'dressing_gpu.c')
            and suite.sha(full/'6ee815b7.vs') == b.VS, 'Full viewport sources differ')
    with (full/'dressing-distance.csv').open(encoding='ascii') as f:
        complete = [tuple(row[k] for k in keys) for row in csv.DictReader(f)
                    if row['shape'] == 'flower']
    with (small/'botany.csv').open(encoding='ascii') as f:
        crop = [tuple(row[k] for k in keys) for row in csv.DictReader(f)
                if row['root'] == b.ROOTS[0] and int(row['axis']) <= 4 and row['part'] == 'all']
    b.check(len(complete) == 520 and complete == crop, 'Changed coverage after cropping')
    return suite.interpret('dressing', (full/'dressing-test.txt').read_text(encoding='ascii'))


def report(args):
    build = args.work
    candidate = suite.check(args.lab, build/'dist')
    stamps = [b.BASE, suite.sha(HERE.parent/'next/dressing/dressing.h')]
    b.check(suite.sha(build/'gfx/dressing.h') == stamps[1] != stamps[0], 'Stale assembly')
    outputs = json.loads((args.lab/'suite.json').read_text(encoding='ascii'))
    b.check(outputs['candidate'] == candidate and set(outputs['fixtures']) == set(suite.FIXTURES),
            'Missing candidate fixtures')
    sample = b.summarize(*args.sample)
    holdout = b.summarize(*args.holdout, holdout=True)
    b.check(sample['geometry_sha256'] == stamps and
            all(sample[k] == holdout[k] for k in ('geometry_sha256', 'exe_sha256', 'common_sha256')),
            'Cross-validation uses other sources or executables')
    for key in ('botany_gpu.c', 'botany_lab.py'):
        b.check(suite.sha(HERE/key) == sample['common_sha256'][key], 'Outdated botany fixture')
    views = [crop_check(*params) for params in zip(args.full, args.sample, stamps)]
    b.check(views[1] == outputs['fixtures']['dressing'], 'Disagreement with the full suite')
    for item in ('herb', 'stone'):
        b.check(views[0][item] == views[1][item], 'Stationary reference changed')
    return dict(schema=1, candidate=candidate, geometry_sha256=stamps, full=views,
                validated_steps_per_crop=520, sample=sample, holdout=holdout)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('work', type=Path)
    cli.add_argument('lab', type=Path)
    for name in ('full', 'sample', 'holdout'):
        cli.add_argument('--'+name, type=Path, nargs=2, required=True, metavar=('BASE', 'NEXT'))
    args = cli.parse_args()
    args.lab = args.lab.resolve()
    try:
        result = report(args)
    except b.Invalid as exc:
        cli.error(str(exc))
    except (OSError, KeyError, ValueError, UnicodeError, csv.Error, TypeError):
        cli.error('Incomplete or invalid laboratory evidence')
    print(json.dumps(result, separators=(',', ':'), allow_nan=False))
