"""Локальное ослабление парных кайм на камне. Из корня проекта, одно ядро.

python ai_textures/calm.py scan                      # таблица в stdout
python ai_textures/calm.py write ПАПКА cd7f7399 ... # только изменившиеся файлы
bash gfx/heavy.sh python ai_textures/calm.py write ПАПКА all
Исходные HD01, индексы палитры DXT, альфа и нормали не перезаписываются.
"""
import os
for var in ('OPENBLAS_NUM_THREADS', 'OMP_NUM_THREADS', 'MKL_NUM_THREADS'):
    os.environ[var] = '1'

import argparse
import csv
import io
from pathlib import Path
import re
import signal
import struct
import sys
import tempfile
import time

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
HD = ROOT / 'gfx/hd'
REPORT = ROOT / 'ответы/03-замеры.tsv'
L8 = b'2\0\0\0'
KEEP = {'41d2a220', '5b2e7704', '3de01513'}  # ручные варианты из 02 уже в пачке
LIMIT = 1.80
EXTRA = r'wall|brick|bric_|stone|rock|cobble|pave|slab|plaster|stuc|marble|stair|column|colonne|pillar|concrete|cement|mosaic'


def catalog():
    """В неполном рабочем дереве достаточно двух первых столбцов отчёта и признака pairs."""
    if not (ROOT / 'ai_textures/work_v4/meta.pkl').exists():
        with REPORT.open(encoding='utf8') as f:
            for row in csv.DictReader(f, delimiter='\t'):
                yield row['key'], row['name'], int(row['pairs'])
        return
    import stone
    from covers import M
    pairs = {k for _, _, keys in stone.pairs() for k in keys}
    for k, v in sorted(M.items(), key=lambda item: item[1][0]):
        name, sep, _ = v[0].partition('_DiffuseMap')
        if not sep or not v[0].endswith('_DiffuseMap'):
            continue
        if k not in pairs and (not re.search(EXTRA, name, re.I) or stone.X.search(name)):
            continue
        key = f'{k:08x}'
        if (HD / f'{key}.tex').is_file():
            yield key, name, int(k in pairs)


def material(name):
    """У stone.kind часть кладки попадает в землю из-за Dirty/Ground, часть металла в камень."""
    import stone
    if re.search('window|wood|door|plank|gold|metal|fresco|paint|peint|paper|roof|research|vantrim|vanwall|cape|builder', name, re.I):
        return '-'
    for pattern, kind in [('plaster|stuc', 'штукатурка'), ('marble', 'мрамор'),
                          ('brick|bric_', 'кирпич'), ('stone|rock|cobble|pave|slab|cement|concrete|til(e|ing)|colonne|pillar|column|mosaic|pebble', 'камень')]:
        if re.search(pattern, name, re.I):
            return kind
    if re.search('props', name, re.I) and stone.kind(name) != 'мрамор':
        return '-'
    return 'камень' if stone.kind(name) in ('камень', 'мрамор') else '-'


def header(data):
    magic, w, h, fmt, count = struct.unpack_from('<4sII4sI', data)
    if magic != b'HD01' or fmt not in (b'DXT1', b'DXT5', L8) or min(w, h, count) < 1:
        raise ValueError(f'Некорректный HD01 {data[:20]!r}')
    return w, h, fmt, count


def levels(data):
    w, h, fmt, count = header(data)
    pos = 20
    for _ in range(count):
        size = w*h if fmt == L8 else ((w+3)//4)*((h+3)//4)*(8 if fmt == b'DXT1' else 16)
        yield w, h, fmt, memoryview(data)[pos:pos+size]
        pos += size
        w, h = max(1, w//2), max(1, h//2)
    if pos != len(data):
        raise ValueError('Не совпадает размер цепочки мипов')


def decode(data, w, h, fmt):
    if fmt == L8:
        return Image.frombytes('L', (w, h), bytes(data))
    return Image.frombytes('RGBA', (w, h), bytes(data), 'bcn', (1 if fmt == b'DXT1' else 3, fmt.decode()))


def probe(f, w, h, fmt, phase=0):
    # 4×4 непересекающихся окна, DXT-блоки исходного уровня без ресайза.
    if min(w, h) < 128 or fmt == L8:
        raise ValueError('Для замера нужен DXT не меньше 128×128')
    size = 8 if fmt == b'DXT1' else 16
    chunks = []
    for i in range(16):
        x = i%4*(w//16) + (w//4-32)*((i*7+5+phase)%17+1)//72
        y = i//4*(h//16) + (h//4-32)*((i*11+3+phase)%17+1)//72
        for j in range(8):
            f.seek(20+((y+j)*(w//4)+x)*size)
            chunks.append(f.read(8*size))
    return np.asarray(decode(b''.join(chunks), 32, 512, fmt).convert('L'), np.float32).reshape(16, 32, 32)


def rims(z):
    """Откат яркости с двух сторон фронта. Последняя ось вдоль профиля."""
    b = .5*(z[..., :-1] + z[..., 1:])
    left, right = b[..., :-10], b[..., 10:]  # фон в ±5
    def pair(l, r):
        sign = np.sign(r-l)
        d = (r-l)*sign
        over = np.minimum((left-l)*sign, (r-right)*sign)
        # За обеими каймами должна оставаться ступень той же полярности.
        return np.where((d >= 12) & ((right-left)*sign >= .1*d),
                        np.minimum(np.clip(over-2, 0, 14), .35*d), 0)
    excess = np.maximum(pair(b[..., 4:-6], b[..., 6:-4]), pair(b[..., 3:-7], b[..., 7:-3]))
    return excess*np.sign(right-left)


def rms(a):
    return float(np.sqrt(np.mean(a*a)))


def measure(a):
    """S = СКЗ парных кайм × отношение энергий на ширине 3 к соседним 1 и 9."""
    z = np.concatenate((a, a.transpose(0, 2, 1)))
    z = .25*(z[:, :-2] + 2*z[:, 1:-1] + z[:, 2:])
    p = np.pad(z.cumsum(-1), ((0, 0), (0, 0), (1, 0)))
    def haar(s):
        return rms((p[..., 2*s:] - 2*p[..., s:-s] + p[..., :-2*s])/s)
    a1, a3, a9 = map(haar, (1, 3, 9))
    ratio = a3/max(1., (a1*a9)**.5)
    ring = rms(rims(z))
    return ring*ratio**2, ring, ratio, a1, a3, a9


def sample(f, w, h, fmt):
    return measure(np.concatenate([probe(f, w, h, fmt, i) for i in (0, 4, 8, 12)]))


def inspect(key):
    with (HD / f'{key}.tex').open('rb', buffering=0) as f:
        w, h, fmt, _ = header(f.read(20))
        return (w, h, fmt.decode()), sample(f, w, h, fmt)


def strength(score):
    # Не тянуть хвост к медиане за один проход. На границе сила непрерывна.
    return min(.45, 1.08*(1-LIMIT/max(score, LIMIT)))


def decision(key, kind, score):
    if key in KEEP:
        return '02'
    if kind == '-':
        return 'вне группы'
    return 'проба' if strength(score) else 'пропуск'


def scan(items, file):
    table = csv.writer(file, delimiter='\t', lineterminator='\n')
    table.writerow('key name pairs материал W H DXT w S R Q A1 A3 A9 решение'.split())
    for key, name, paired in items:
        shape, values = inspect(key)
        kind = material(name)
        table.writerow([key, name, paired, kind, *shape, int((HD / f'w_{key}.tex').is_file()),
                        *(f'{x:.6f}' for x in values), decision(key, kind, values[0])])


def smooth(a, step=1):
    """Треугольное ядро с круговым продолжением, без восьмибитного округления."""
    for axis in (1, 0):
        a = .25*(np.roll(a, step, axis) + 2*a + np.roll(a, -step, axis))
    return a


def target(y, amount):
    """Парные поправки противоположного знака по обе стороны от границы."""
    mask = np.zeros_like(y)
    pull = np.zeros_like(y)
    for z, dst, u in ((y, mask, pull), (y.T, mask.T, pull.T)):
        p = .25*(np.roll(z, 1, 0) + 2*z + np.roll(z, -1, 0))
        v = rims(np.pad(p, ((0, 0), (5, 6)), mode='wrap'))
        np.maximum(dst, np.maximum(abs(v), abs(np.roll(v, 1, 1))), out=dst)
        # Центр пары между x и x+1. Вычитаем кайму справа и возвращаем слева.
        for offset, weight in ((0, 1.), (1, 1.), (2, .4)):
            u += weight*(np.roll(v, -offset, 1) - np.roll(v, offset+1, 1))
    # Защищаем зерно, запрещаем усиление противоположной полярности.
    soft = smooth(y)
    band = .20*y + .80*soft - smooth(smooth(soft, 2), 3)
    lobes = np.clip(-1.6*pull*np.sign(band), 0, abs(band))*np.sign(band)
    local = np.minimum(1., smooth(smooth(mask), 2)*.85)
    change = -amount*(lobes + .65*local*band)
    return (change - smooth(smooth(smooth(change), 2), 4)).clip(-16, 16)


def endpoints(buf, delta, fmt):
    """Подбор сдвига двух концов RGB565 без смены палитровых индексов.

    Один шаг (1,2,1) ≈ 8,2 уровня серого. Учитываем смешение концов в каждом
    из 16 пикселей. Оставляем старый блок при плохой аппроксимации.
    """
    h, w = delta.shape
    blocks = np.frombuffer(buf, '<u2').reshape(-1, 4 if fmt == b'DXT1' else 8).copy()
    d = delta.reshape(h//4, 4, w//4, 4).transpose(0, 2, 1, 3).reshape(-1, 16)
    use = (np.max(np.abs(d), axis=1) > 2.5)
    if fmt == b'DXT1':
        # Пропускаем трёхцветный режим целиком, включая все блоки с прозрачностью.
        use &= blocks[:, 0] > blocks[:, 1]
    i = np.flatnonzero(use)
    if not i.size:
        return bytes(buf)
    colors = blocks[i, -4:-2].astype(np.int32)
    indices = blocks[i, -2:].copy().view('<u4')
    code = (indices >> (2*np.arange(16, dtype=np.uint32))) & 3
    x = np.array([1., 0., 2/3, 1/3], np.float32)[code]
    y = 1-x
    z = d[i]/8.2
    def dot(u, v):
        return np.einsum('ij,ij->i', u, v)
    aa, ab, bb = dot(x, x)+.2, dot(x, y), dot(y, y)+.2
    ax, by = dot(x, z), dot(y, z)
    det = aa*bb - ab*ab
    step = np.stack(((ax*bb-by*ab)/det, (by*aa-ax*ab)/det), axis=1)
    step = step.round().clip(-2, 2).astype(np.int32)
    r, g, b = colors >> 11, (colors >> 5) & 63, colors & 31
    low = np.minimum(np.minimum(r, b), g//2)
    high = np.minimum(31-np.maximum(r, b), (63-g)//2)
    step = np.clip(step, -low, high)
    new = colors + step*0x0841
    err = z - (x*step[:, :1] + y*step[:, 1:]).astype(np.float32)
    good = dot(err, err) < .80*dot(z, z)
    if fmt == b'DXT1':
        good &= new[:, 0] > new[:, 1]
    blocks[i[good], -4:-2] = new[good]
    return blocks.tobytes()


def resize(a, size):
    if a.shape[::-1] == size:
        return a
    if a.shape[0] >= size[1] and a.shape[1] >= size[0]:
        return np.asarray(Image.fromarray(a).resize(size, Image.Resampling.BOX))
    # Для узких карт одна из осей может увеличиваться. Замыкаем край и здесь.
    p = Image.fromarray(np.pad(a, 2, mode='wrap'))
    box = (2, 2, p.width-2, p.height-2)
    return np.asarray(p.resize(size, Image.Resampling.BILINEAR, box=box))


def diffuse(data, amount):
    """Обработка полосами, чтобы 4096² не требовали гигабайтов временных массивов."""
    out = bytearray(data[:20])
    for level, (w, h, fmt, buf) in enumerate(levels(data)):
        if fmt == L8 or w & (w-1) or h & (h-1):
            raise ValueError('Ожидался DXT со сторонами в степени двойки')
        if level and min(w, h) < 4:
            out.extend(buf)
            continue
        stride = (w//4)*(8 if fmt == b'DXT1' else 16)
        if level == 0:
            src = np.asarray(decode(buf, w, h, fmt).convert('L'), np.float32)
            change = np.empty_like(src)
        else:
            change = resize(delta, (w, h))
            if np.max(np.abs(change)) < 2.5:
                out.extend(buf)
                continue
        for start in range(0, h, 256):
            end = min(start+256, h)
            part = buf[start//4*stride:end//4*stride]
            if level == 0:
                # Поля шире суммарного радиуса детектора и всех фильтров.
                slab = src[np.arange(start-20, end+20) % h]
                goal = target(slab, amount)[20:-20]
            else:
                goal = change[start:end]
            packed = endpoints(part, goal, fmt)
            out.extend(packed)
            if level == 0:
                lum = decode(packed, w, end-start, fmt).convert('L')
                change[start:end] = np.asarray(lum, np.float32) - src[start:end]
        if level == 0:
            delta = change  # фактически записанная поправка, не идеальная
    return bytes(out), src, delta


def height(data, src, delta):
    """Как fine() в walls_h, только разность мелкой полосы при прежнем масштабе."""
    out = bytearray(data[:20])
    for level, (w, h, fmt, buf) in enumerate(levels(data)):
        if fmt != L8:
            raise ValueError('Для w_ ожидалась высота L8')
        base = np.frombuffer(buf, np.uint8).reshape(h, w).astype(np.float32)
        if not level:
            y = resize(src, (w, h))
            new = y + resize(delta, (w, h))
            def fine(a):
                lo = smooth(a)
                return lo - smooth(smooth(lo, 2), 3)
            old = np.log(y/255 + .06)
            difference = fine(np.log(new/255 + .06) - old)
            d = difference * (255*.085/max(.03, float(fine(old).std())))
            # Не наращивать высоту и не срезать несвязанный с цветом уступ.
            relief = base - smooth(smooth(smooth(base), 2), 3)
            d = np.where(d*relief < 0, np.sign(d)*np.minimum(abs(d), .4*abs(relief)), 0)
            d = d - smooth(smooth(smooth(d), 2), 4)
            change = (base + d.clip(-16, 16)).clip(0, 255).round() - base
        out.extend((base + resize(change, (w, h))).clip(0, 255).round().astype(np.uint8).tobytes())
    return bytes(out)


def convert(key, kind, score):
    if decision(key, kind, score) != 'проба':
        return {}
    name = f'{key}.tex'
    data = (HD / name).read_bytes()
    w, h, fmt, _ = header(data)
    initial = sample(io.BytesIO(data), w, h, fmt)
    for scale in (1., .7):
        result, y, d = diffuse(data, scale * strength(score))
        if result == data:
            return {}
        after = sample(io.BytesIO(result), w, h, fmt)
        # Проверка после квантования. При излишней потере мелочи отступаем.
        if 1.60 <= after[0] < initial[0] and after[3] >= .82*initial[3]:
            break
    else:
        return {}
    files = {name: result}
    wall = HD / ('w_' + name)
    if wall.exists():
        original = wall.read_bytes()
        corrected = height(original, y, d)
        if original != corrected:
            files[wall.name] = corrected
    return files


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='cmd', required=True)
    sub.add_parser('scan')
    write = sub.add_parser('write')
    write.add_argument('out', type=Path)
    write.add_argument('keys', nargs='+')
    args = parser.parse_args()
    items = list(catalog())
    if not items or any(not re.fullmatch('[0-9a-f]{8}', k) for k, _, _ in items):
        parser.error('Проверьте справочник ключей HD01')
    if args.cmd == 'scan':
        scan(items, sys.stdout)
        return
    selected = {k for k, _, _ in items} if args.keys == ['all'] else set(args.keys)
    missing = selected.difference(k for k, _, _ in items)
    if missing:
        parser.error(f'Нет в списке: {sorted(missing)}')
    out = args.out.resolve()
    if not (ROOT in out.parents or Path('/tmp/acb-codex') in out.parents) or HD.resolve() in (out, *out.parents):
        parser.error('Нужна новая папка в проекте или в /tmp/acb-codex, вне gfx/hd')
    out.mkdir(parents=True, exist_ok=True)
    if any(out.iterdir()):
        parser.error('Для пробы нужна пустая папка')
    # heavy.sh прерывает работу сигналом TERM. До завершения папка выдачи пуста.
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(143))
    with tempfile.TemporaryDirectory(dir=out.parent, prefix='.calm-') as tmp:
        for key, name, _ in items:
            if key not in selected:
                continue
            start = time.monotonic()
            _, (score, *_) = inspect(key)
            files = convert(key, material(name), score)
            for filename, data in files.items():
                (Path(tmp) / filename).write_bytes(data)
            print(f'{key} {score:.4f} {len(files)} файлов {time.monotonic()-start:.3f} с', flush=True)
        Path(tmp).rename(out)


if __name__ == '__main__':
    if hasattr(os, 'sched_getaffinity'):
        os.sched_setaffinity(0, {min(os.sched_getaffinity(0))})
    main()
