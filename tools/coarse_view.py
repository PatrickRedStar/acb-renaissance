"""Bind two measured lighting directions to local, unmodified RGB readbacks."""
import argparse
import hashlib
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent/'tests')]
import material_view
import tone_light


def load(path):
    return json.loads(path.read_text(encoding='utf-8'))


def build(old, new, light):
    docs = HERE.parent/'docs'
    approved = {i['diffuse']:i for i in load(docs/'coarse-01.json')['items']}
    report = tone_light.read(light/'light.json')
    summary = tone_light.summarize(report, len(approved))
    if (json.loads(json.dumps(summary)) != load(docs/'coarse-light.json')
            or set(approved) != set(summary['keys'])):
        raise ValueError('Different lighting measurements')
    images = {}
    for angle in ('reverse', 'high'):
        frames = []
        for tag, package in (('old',old),('new',new)):
            root = light/f'{angle}-{tag}-01'
            proof = load(root/'verified-mix.json')
            for field, name in [('inputs','inputs.json'),('motion','mix.jsonl'),('shots','pack-results.jsonl')]:
                if proof[field] != hashlib.sha256((root/name).read_bytes()).hexdigest():
                    raise ValueError('Incomplete lighting run')
            manifest = load(package/'pack.json')['files']
            rows = {r['key']:r for r in material_view.frames([root], package)}
            if rows.keys() != approved.keys():
                raise ValueError('Incomplete captures')
            for key, row in rows.items():
                target = approved[key]
                if (row['observed'] or row['crop'] != 512 or
                        (manifest[key+'.tex']['result'] == target['result']) != (tag=='new')):
                    raise ValueError('Changed layout, observation or map')
                for k in (key,target['normal']):
                    name = k+'.tex'
                    if manifest[name]['result'] != hashlib.sha256((package/'gfx_r01'/name).read_bytes()).hexdigest():
                        raise ValueError('Different installed map digest')
            frames.append(rows)
        for key in approved:
            before, after = [g[key] for g in frames]
            trials = report[angle]['panels'][key]
            if len(trials)!=9 or before['tail']!=after['tail']:
                raise ValueError('Mismatched trial or far mip')
            record = images.setdefault(key,dict(name=after['title'], key=key, grid=after['grid']))
            record[angle] = dict(old=before['src'], new=after['src'],
                                 counts=[[sum(x[v][0] for x in trials if x['path']==path)
                                          for v in ('y9','previous','next')] for path in ('near','mid','mip')])
    template = (HERE/'coarse_view.html').read_text(encoding='utf-8')
    data = json.dumps(list(images.values()),ensure_ascii=False,separators=(',',':')).replace('<',r'\u003c')
    return template.replace('@@DATA@@',data)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ('old','new','light','output'):
        cli.add_argument(name,type=Path)
    a = cli.parse_args()
    out = a.output.resolve()
    if (out.suffix != '.html' or a.output.is_symlink() or
            any(out.is_relative_to(p.resolve()) for p in (HERE.parent,a.old,a.new,a.light)) or
            any((d/'.git').exists() or (d/'ACBSP.exe').exists() for d in out.parents)):
        cli.error('Choose a new private HTML file outside the repository and inputs')
    page = build(a.old,a.new,a.light)
    with out.open('x',encoding='utf-8') as f:
        f.write(page)
    print('Packed two light directions for eight pairs')
