"""Build a private lighting preview of the fronton or the Trim 02 test chart."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
MAP = 'w_5df42f6c.tex'
TRIM_MAP = 'w_c28cbda0.tex'


def page(template, raw, rtrim):
    vertices, triangles = (31878, 55566) if rtrim else (552*55, 44712)
    model = json.loads(raw)
    if (set(raw)-set('0123456789-.,"ivr:{}[]') or
            set(model) != ({'v', 'i', 'r'} if rtrim else {'v', 'i'}) or
            len(model['v']) != vertices*3 or len(model['i']) != triangles*3 or
            min(model['i']) != 0 or max(model['i']) != vertices-1 or
            not all(type(i) is int for i in model['i']) or
            (rtrim and (len(model['r']) != vertices or model['r'] == model['v'][2::3] or
                        not all(0 <= z <= 4.001 for z in model['r'])))):
        raise ValueError('Unexpected mesh data')
    labels = {
        'TITLE': 'Отделка руин' if rtrim else 'Фронтон',
        'NAME': 'Каменная отделка руин' if rtrim else 'Фронтон',
        'MODEL': 'RMA_A_Trim_02A · Испытательная плоскость' if rtrim else 'Геометрия фасадов',
        'SURFACE': 'каменной отделки' if rtrim else 'фронтона',
        'DEPTH': 'Режим сравнения' if rtrim else 'Высота рельефа',
        'FLAT': 'Плоскость' if rtrim else '0 мм',
        'RAW': '<button data-mode="raw" aria-pressed="false">Без фильтра</button>' if rtrim else '',
        'FULL': 'С фильтром' if rtrim else '4 мм',
        'HALVES': ('слева показан исходный рельеф, справа сглаженный. '
                   'Карта высот сглажена по двум осям с весами 1, 2, 1. '
                   'Обе сетки имеют один масштаб до 4 мм и одинаковые границы.'
                   if rtrim else 'слева показана плоскость, справа рельеф.'),
        'MESH': raw,
    }
    for key, text in labels.items():
        marker = f'@@{key}@@'
        if template.count(marker) != 1:
            raise ValueError('Invalid template')
        template = template.replace(marker, text)
    return template


def generate(folder, out, rtrim=False):
    out = out.absolute()
    parent = out.parent.resolve(strict=True)
    if (os.path.lexists(out) or parent.is_relative_to(ROOT) or
            parent.is_relative_to(folder.resolve(strict=True)) or
            any(os.path.lexists(p/'.git') or (p/'ACBSP.exe').exists()
                for p in (parent, *parent.parents))):
        raise ValueError('Choose a new private HTML file outside the repository and game')
    name = TRIM_MAP if rtrim else MAP
    path = folder / name
    records = (ROOT / 'stable/gfx_hd.tsv').read_text(encoding='ascii').splitlines()
    if path.is_symlink() or not path.is_file() or path.stat().st_size != 1398121:
        raise ValueError('Not a regular height map')
    data = path.read_bytes()
    if f'{hashlib.sha256(data).hexdigest()}\t{len(data)}\t{name}' not in records:
        raise ValueError('Unknown height map')
    template = (ROOT/'tools/front_view.html').read_text(encoding='utf-8')
    with tempfile.TemporaryDirectory(dir=parent) as tmp:
        (Path(tmp)/name).write_bytes(data)
        exe = Path(tmp)/'front'
        subprocess.run(['clang','-std=c11','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function',
                        ROOT/'tests/front_export.c','-lm','-o',exe], check=True,
                       env={**os.environ, 'TMPDIR':tmp})
        raw = subprocess.check_output([exe, tmp] + (['--rtrim'] if rtrim else [])).decode('ascii').strip()
    html = page(template, raw, rtrim)
    with out.open('x',encoding='utf-8') as f:
        f.write(html)
    print('Generated local inspection view for {:,} triangles.'.format(55566 if rtrim else 44712))


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--rtrim', action='store_true', help='Compare unfiltered and filtered Trim 02 relief')
    cli.add_argument('gfx_hd',type=Path)
    cli.add_argument('out',type=Path)
    args = cli.parse_args()
    generate(args.gfx_hd, args.out, args.rtrim)
