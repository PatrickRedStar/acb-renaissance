"""Measure post-BC color differences in two matched HD01 overlay bundles.

python3 -I -B tests/tone_detail.py OLD_BUNDLE NEW_BUNDLE

Read-only. Only differing diffuse mips are decoded. RGB MAE and signed luma
shift are in byte units. Spatial statistics use adjacent horizontal/vertical
differences of code-value luma (Rec.709 weights) on the texel grid and on
non-overlapping 4x4 box means. Fully transparent texels and boxes containing
them are excluded from spatial statistics, partial alpha is unweighted.

For old and new differences x,y, lost_projection is
sum(x*x - clamp(x*y,0,x*x)) / sum(x*x). A sharper unrelated edge cannot
compensate for lost old structure. It measures attenuation, displacement and
reversal together, not a count of lost objects. No acceptance cutoff is used.
"""
import argparse
from hashlib import sha256
import json
from math import sqrt
from pathlib import Path
import re
import struct

import numpy as np
from PIL import Image

HEADER = struct.Struct('<4sII4sI')
BC = {b'DXT1':(8,1), b'DXT5':(16,3)}
STRIP = 128
KEY = re.compile('[a-f0-9]{8}')
DIGEST = re.compile('[a-f0-9]{64}')


class Invalid(ValueError):
    """Diagnostics that contain no private paths or user-provided text."""


def check(ok, message):
    if not ok:
        raise Invalid(message)


def unique(items):
    result = dict(items)
    check(len(result) == len(items), 'Duplicate JSON field')
    return result


def metadata(path):
    check(not path.is_symlink() and path.is_file(), 'Unsafe metadata file')
    doc = json.loads(path.read_text(encoding='utf-8'), object_pairs_hook=unique)
    check(type(doc) is dict, 'Invalid bundle metadata')
    return doc


def inventory(root):
    maps = root/'gfx_r01'
    check(root.is_dir() and not root.is_symlink() and maps.is_dir() and not maps.is_symlink(),
          'Expected an overlay bundle')
    manifest = metadata(root/'pack.json')
    material = metadata(root/'materials.json')
    files = manifest.get('files')
    rows = material.get('pairs')
    check(type(manifest.get('schema')) is int and manifest['schema'] == 1 and type(files) is dict
          and type(rows) is list and rows, 'Invalid inventory format')
    pairs, used = [], set()
    for row in rows:
        check(type(row) is dict, 'Invalid pair')
        pair = row.get('diffuse'), row.get('normal')
        for key in pair:
            check(type(key) is str and KEY.fullmatch(key) and key not in used, 'Invalid or reused map')
            used.add(key)
        pairs.append(pair)
    check({k+'.tex' for k in used} == set(files) == {p.name for p in maps.iterdir()},
          'Inventory does not match map set')
    for name, entry in files.items():
        check(type(entry) is dict and type(entry.get('bytes')) is int and entry['bytes'] > HEADER.size
              and all(type(entry.get(k)) is str and DIGEST.fullmatch(entry[k]) for k in ('source','result')),
              'Invalid hash or size metadata')
        path = maps/name
        check(not path.is_symlink() and path.is_file() and path.stat().st_size == entry['bytes'],
              'Missing, unsafe or truncated map')
    return sorted(pairs), files


def layout(header):
    check(len(header) == HEADER.size, 'Truncated map header')
    magic, w, h, tag, count = HEADER.unpack(header)
    check(magic == b'HD01' and tag in BC and 0 < w <= 8192 and 0 < h <= 8192
          and 0 < count <= max(w,h).bit_length(), 'Invalid HD01 header')
    levels = []
    for _ in range(count):
        levels.append((w, h, ((w+3)//4)*((h+3)//4)*BC[tag][0]))
        w, h = max(1,w//2), max(1,h//2)
    return tag, levels


def decode(raw, w, h, codec):
    return np.asarray(Image.frombytes('RGBA', (w,h), raw, 'bcn', codec))


class Gradient:
    """One old/new luma field, processing each grid edge exactly once."""
    def __init__(self):
        self.prev = None
        self.values = [0, 0., 0., 0., 0.]

    def add(self, a, b, mask):
        if not a.size:
            return
        overlap = int(self.prev is not None)
        if overlap:
            a, b, mask = (np.concatenate((p,x)) for p,x in zip(self.prev,(a,b,mask)))
        self.prev = tuple(x[-1:].copy() for x in (a,b,mask))
        for axis in (0,1):
            # The preceding last row only contributes the vertical seam.
            if axis == 1 and overlap:
                a, b, mask = a[1:], b[1:], mask[1:]
            valid = (mask[:-1] & mask[1:]) if axis == 0 else (mask[:,:-1] & mask[:,1:])
            x, y = np.diff(a,axis=axis)[valid], np.diff(b,axis=axis)[valid]
            xx, xy = x*x, x*y
            values = [x.size, float(xx.sum()), float((y*y).sum()), float(xy.sum()),
                      float((xx - np.clip(xy,0,xx)).sum())]
            self.values = [u+v for u,v in zip(self.values,values)]


def spatial(values):
    n, xx, yy, xy, lost = values
    return dict(edges=n, rms=[sqrt(xx/n), sqrt(yy/n)] if n else [None,None],
                rms_ratio=sqrt(yy/xx) if xx else None,
                cosine=max(-1.,min(1.,xy/sqrt(xx*yy))) if xx and yy else None,
                lost_projection=lost/xx if xx else None)


def luma(rgba):
    return .2126*rgba[:,:,0] + .7152*rgba[:,:,1] + .0722*rgba[:,:,2]


def boxes(x):
    h, w = x.shape
    return x[:h//4*4,:w//4*4].reshape(h//4,4,w//4,4)


def measure(before, after, w, h, tag):
    """Return additive statistics for one changed mip; keep strip memory bounded."""
    stride, codec = BC[tag]
    cols, rows = (w+3)//4, (h+3)//4
    a, b = [np.frombuffer(raw, np.uint8).reshape(rows,cols,stride) for raw in (before,after)]
    check(all(np.array_equal(left,right) for left,right in
              ((a[:1],b[:1]), (a[-1:],b[-1:]), (a[:,:1],b[:,:1]), (a[:,-1:],b[:,-1:]))),
          'Outer BC block changed')
    if tag == b'DXT5':
        check(np.array_equal(a[:,:,:8],b[:,:,:8]), 'BC3 alpha payload changed')
    pixel, block = Gradient(), Gradient()
    absolute = changed = maximum = visible = 0
    shift = 0.
    for y in range(0,h,STRIP):
        count = min(STRIP,h-y)
        start = (y//4)*cols*stride
        end = start+((count+3)//4)*cols*stride
        left, right = (decode(raw[start:end],w,count,codec) for raw in (before,after))
        check(np.array_equal(left[:,:,3],right[:,:,3]), 'Decoded alpha mask changed')
        ok = left[:,:,3] > 0
        diff = np.abs(np.subtract(left[:,:,:3],right[:,:,:3],dtype=np.int16))
        absolute += int(diff.sum())
        changed += int(np.any(diff,axis=2).sum())
        maximum = max(maximum,int(diff.max()))
        visible += int(ok.sum())
        x, z = luma(left), luma(right)
        shift += float((z-x)[ok].sum())
        pixel.add(x,z,ok)
        if count >= 4 and w >= 4:
            block.add(boxes(x).mean((1,3)),boxes(z).mean((1,3)),boxes(ok).all((1,3)))
    return dict(pixels=w*h, changed=changed, visible=visible, absolute=absolute,
                maximum=maximum, shift=shift, native=pixel.values, block4=block.values)


def summarize(rows):
    count = len(rows)
    pixels, visible = (sum(r[key] for r in rows) for key in ('pixels','visible'))
    def gradient(key):
        return spatial([sum(col) for col in zip(*(r[key] for r in rows))]) if count else None
    return dict(levels=count, pixels=pixels, visible=visible, changed_pixels=sum(r['changed'] for r in rows),
                rgb_mae=sum(r['absolute'] for r in rows)/(3*pixels) if pixels else None,
                rgb_max=max((r['maximum'] for r in rows),default=0),
                visible_luma_shift=sum(r['shift'] for r in rows)/visible if visible else None,
                native=gradient('native'), block4=gradient('block4'))


def compare_map(old, new, name, a, b, normal):
    check(a['source'] == b['source'] and a['bytes'] == b['bytes'], 'Different source or size')
    check(not normal or a['result'] == b['result'], 'Normal map changed')
    with (old/'gfx_r01'/name).open('rb') as left, (new/'gfx_r01'/name).open('rb') as right:
        header = left.read(HEADER.size)
        check(header == right.read(HEADER.size), 'Different map layout')
        tag, levels = layout(header)
        check(HEADER.size+sum(n for _,_,n in levels) == a['bytes'], 'Invalid mip layout')
        sa, sb, changed = sha256(header), sha256(header), []
        for i, (w,h,n) in enumerate(levels):
            x, y = left.read(n), right.read(n)
            check(len(x) == len(y) == n, 'Truncated mip')
            sa.update(x)
            sb.update(y)
            if x != y:
                check(not normal and a['result'] != b['result'], 'Unexpected map difference')
                changed.append((i,w,h,measure(x,y,w,h,tag)))
        check(not left.read(1) and not right.read(1) and sa.hexdigest() == a['result']
              and sb.hexdigest() == b['result'], 'Map hash mismatch')
    return tag.decode('ascii'), changed


def compare(old_bundle, new_bundle):
    old, new = Path(old_bundle), Path(new_bundle)
    pairs, a = inventory(old)
    other, b = inventory(new)
    check(pairs == other, 'Different pair assignment')
    items, top, lower = [], [], []
    tail = 0
    for diffuse, normal in pairs:
        n, d = normal+'.tex', diffuse+'.tex'
        compare_map(old,new,n,a[n],b[n],True)
        fmt, changed = compare_map(old,new,d,a[d],b[d],False)
        if not changed:
            continue
        levels = []
        for i,w,h,row in changed:
            (lower if i else top).append(row)
            tail += int(max(w,h) <= 128)
            levels.append(dict(mip=i, width=w, height=h, **summarize([row])))
        items.append(dict(diffuse=diffuse, normal=normal, format=fmt, mips=levels))
    return dict(schema=1, checked_pairs=len(pairs), changed_diffuse=len(items), changed_normal=0,
                mask_changed=0, bc3_alpha_blocks_changed=0, perimeter_blocks_changed=0,
                changed_levels_at_most_128=tail, all=summarize(top+lower),
                mip0=summarize(top), lower=summarize(lower), items=items)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('old_bundle',type=Path)
    parser.add_argument('new_bundle',type=Path)
    args = parser.parse_args()
    try:
        result = compare(args.old_bundle, args.new_bundle)
    except Invalid as exc:
        parser.error(str(exc))
    except (OSError, ValueError, RecursionError):
        parser.error('Unreadable or malformed map bundle')
    print(json.dumps(result,allow_nan=False,separators=(',',':')))
