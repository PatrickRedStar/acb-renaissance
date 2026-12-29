#!/usr/bin/env python3
"""Compare an HD01 material overlay to its source, without installing it.

Requires NumPy and Pillow with the BCN decoder. Use a fresh report path
outside version control. The report is valid JSON after every file.
Exit codes: 0 = passed, 1 = structural/coverage failure, 2 = invocation
error, 3 = review requested by pixel metrics only.
"""
import argparse
from collections import Counter
import hashlib
import json
import math
import os
from pathlib import Path
import re
import struct
import sys

import numpy as np
from PIL import Image


NAME = re.compile(r'([0-9a-f]{8})\.tex')
HEADER = struct.Struct('<4sII4sI')
FORMATS = {'DXT1': (8, 1), 'DXT5': (16, 3)}
STRIP = 128  # always a multiple of four BC rows in pixel space
RULES = {
    'channel_bias': 2, 'outlier': 32, 'extreme': 96,
    'edge_before_max': 8, 'edge_after_min': 24, 'review_fraction': 0.001,
}


class Invalid(ValueError):
    """A stable reason code that can safely be written into a report."""


def inventory(path):
    items = json.loads(path.read_text(encoding='utf-8'))['items']
    if not isinstance(items, list):
        raise ValueError('Inventory must have an items array')
    primary = {}
    for row in items:
        # An auxiliary w_<key> shares its key with the base material.
        match = NAME.fullmatch(row['file'].lower())
        if not match:
            continue
        key = match[1]
        if row.get('key') != key or key in primary:
            raise ValueError('Ambiguous inventory key ' + key)
        primary[key] = row
    return primary


def layout(head):
    if len(head) != HEADER.size:
        raise Invalid('short_header')
    magic, w, h, tag, n = HEADER.unpack(head)
    fmt = tag.decode('ascii', errors='replace')
    if magic != b'HD01' or fmt not in FORMATS:
        raise Invalid('unsupported_header')
    if not (0 < w <= 8192 and 0 < h <= 8192 and 0 < n <= max(w, h).bit_length()):
        raise Invalid('invalid_dimensions_or_mips')
    unit, _ = FORMATS[fmt]
    sizes = []
    for _ in range(n):
        sizes.append((w, h, ((w+3)//4)*((h+3)//4)*unit))
        w, h = max(1, w//2), max(1, h//2)
    return fmt, sizes


def decode(buf, w, h, codec):
    return np.asarray(Image.frombytes('RGBA', (w, h), buf, 'bcn', codec))


def jumps(a, b, axis):
    """Maximum absolute channel change between neighbours, in byte units."""
    def peak(planes):
        value = np.abs(np.diff(planes[0], axis=axis))
        for plane in planes[1:]:
            np.maximum(value, np.abs(np.diff(plane, axis=axis)), out=value)
        return value
    return (peak(a) <= RULES['edge_before_max']) & (peak(b) >= RULES['edge_after_min'])


def outside(planes):
    # Exact integer test for (2*x/255-1)^2 + (2*y/255-1)^2 > 1.
    x, y = planes
    return np.square(2*x-255, dtype=np.int32) + np.square(2*y-255, dtype=np.int32) > 65025


def level_stats(before, after, w, h, fmt, role):
    """Measure all visible texels, excluding BC padding in non-aligned mips."""
    unit, codec = FORMATS[fmt]
    pitch = ((w+3)//4)*unit
    normal = role == 'normal'
    channels = ((3, 1) if fmt == 'DXT5' else (0, 1)) if normal else (0, 1, 2)
    sums = [0]*len(channels)
    absolute = [0]*len(channels)
    peak = changed = unusual = edges = block = wrap = 0
    bad_before = bad_after = bad_added = opposing = 0
    alpha = mask = 0
    prev_a = prev_b = first_a = first_b = None
    def count(array):
        return int(np.count_nonzero(array))

    for top in range(0, h, STRIP):
        rows = min(STRIP, h-top)
        start = top//4*pitch
        end = start + (rows+3)//4*pitch
        old, new = before[start:end], after[start:end]
        if not normal and codec == 3:
            # Compare the complete BC3 alpha block, even unused endpoints
            # or selectors that would decode to identical pixel values.
            a8 = np.frombuffer(old, '<u8')[::2]
            b8 = np.frombuffer(new, '<u8')[::2]
            alpha += count(a8 != b8)
        left, right = decode(old, w, rows, codec), decode(new, w, rows, codec)
        if codec == 1:
            mask += count(left[:, :, 3] != right[:, :, 3])
        a = [left[:, :, i].astype(np.int16) for i in channels]
        b = [right[:, :, i].astype(np.int16) for i in channels]
        delta = [y-x for x, y in zip(a, b)]
        for i, diff in enumerate(delta):
            sums[i] += int(diff.sum())
            absolute[i] += int(np.abs(diff).sum())
        if normal:
            orig, result = outside(a), outside(b)
            bad_before += count(orig)
            bad_after += count(result)
            bad_added += count(result & ~orig)
            # Opposing XY directions are significant only for sizable slopes.
            sq = np.square(delta[0], dtype=np.int32) + np.square(delta[1], dtype=np.int32)
            changed += count(sq)
            unusual += count(sq >= RULES['outlier']**2)
            peak = max(peak, math.sqrt(int(sq.max())))
            if sq.max() >= 64**2:
                dot = sum(np.multiply(2*x-255, 2*y-255, dtype=np.int32) for x, y in zip(a, b))
                opposing += count((dot < 0) & (sq >= 64**2))
        else:
            magnitude = np.maximum(np.maximum(np.abs(delta[0]), np.abs(delta[1])), np.abs(delta[2]))
            changed += count((magnitude != 0) | (left[:, :, 3] != right[:, :, 3]))
            unusual += count(magnitude >= RULES['outlier'])
            peak = max(peak, int(magnitude.max()))
        # Test both sides of the strip boundary, too. The overlap is one
        # row, with the original horizontal edges counted exactly once.
        horizontal = jumps(a, b, 1)
        edges += count(horizontal)
        block += count(horizontal[:, 3::4])
        if w > 1:
            wrap += count(jumps([x[:, [0, -1]] for x in a], [x[:, [0, -1]] for x in b], 1))
        if top:
            aa = [np.vstack((p, x)) for p, x in zip(prev_a, a)]
            bb = [np.vstack((p, x)) for p, x in zip(prev_b, b)]
        else:
            aa, bb = a, b
            first_a, first_b = [x[:1].copy() for x in a], [x[:1].copy() for x in b]
        vertical = jumps(aa, bb, 0)
        edges += count(vertical)
        block += count(vertical[0 if top else 3::4])
        prev_a, prev_b = [x[-1:].copy() for x in a], [x[-1:].copy() for x in b]
    if h > 1:
        wrap += count(jumps([np.vstack(pair) for pair in zip(first_a, prev_a)],
                            [np.vstack(pair) for pair in zip(first_b, prev_b)], 0))
    pixels = w*h
    metrics = dict(changed_pixels=changed, bias=[round(x/pixels, 6) for x in sums],
                   mae=[round(x/pixels, 6) for x in absolute], peak_delta=round(peak, 6),
                   outliers=unusual, new_edges=edges, new_block_edges=block,
                   new_wrap_edges=wrap)
    if normal:
        metrics.update(xy_outside_before=bad_before, xy_outside_after=bad_after,
                       xy_outside_added=bad_added, xy_outside_growth=bad_after-bad_before,
                       opposing_xy=opposing, peak_xy_shift=round(peak/127.5, 6))
    if codec == 1:
        metrics['mask_flips'] = mask
    elif not normal:
        metrics['alpha_blocks_changed'] = alpha
    return metrics


def classify(m):
    errors, flags = [], []
    pixels = m['pixels']
    if m.get('alpha_blocks_changed'):
        errors.append('bc3_alpha_changed')
    if m.get('mask_flips'):
        errors.append('bc1_mask_changed')
    if max(map(abs, m['bias'])) > RULES['channel_bias']:
        flags.append('channel_drift')
    if m['outliers'] > pixels*RULES['review_fraction'] or m['peak_delta'] >= RULES['extreme']:
        flags.append('large_pixel_shifts')
    if m['new_edges'] > pixels*RULES['review_fraction']:
        flags.append('new_edges')
    if m['new_wrap_edges']:
        flags.append('check_wrap')
    if m.get('xy_outside_growth', 0) > 0:
        flags.append('xy_outside_growth')
    if m.get('xy_outside_added', 0) > pixels*RULES['review_fraction']:
        flags.append('new_invalid_xy')
    if m.get('opposing_xy'):
        flags.append('opposing_xy')
    return errors, flags


def verify(source, target, refs):
    name = target.name
    match = NAME.fullmatch(name)
    if not match or target.is_symlink() or not target.is_file():
        raise Invalid('unexpected_file')
    ref = refs.get(match[1])
    if not ref:
        raise Invalid('unknown_key')
    role = ref.get('role')
    if role not in ('diffuse', 'normal'):
        raise Invalid('forbidden_role')
    base = source / ref['file']
    if base.is_symlink() or not base.is_file():
        raise Invalid('missing_or_unsafe_source')
    oldsha, newsha = hashlib.sha256(), hashlib.sha256()
    errors, flags = set(), set()
    levels = []
    with base.open('rb') as orig, target.open('rb') as result:
        initial = [os.fstat(f.fileno()) for f in (orig, result)]
        head = orig.read(HEADER.size)
        fmt, sizes = layout(head)
        if result.read(HEADER.size) != head:
            raise Invalid('header_mismatch')
        w, h = sizes[0][:2]
        total = HEADER.size + sum(s[2] for s in sizes)
        if any(st.st_size != total for st in initial):
            raise Invalid('size_mismatch')
        expected = dict(width=w, height=h, format=fmt, mips=len(sizes), bytes=total, header='ok')
        if any(ref.get(k) != v for k, v in expected.items()):
            raise Invalid('inventory_mismatch')
        oldsha.update(head)
        newsha.update(head)
        for i, (x, y, size) in enumerate(sizes):
            a, b = orig.read(size), result.read(size)
            if len(a) != size or len(b) != size:
                raise Invalid('truncated_mip')
            oldsha.update(a)
            newsha.update(b)
            level = dict(mip=i, pixels=x*y, bytes_changed=a != b, changed_pixels=0)
            if level['bytes_changed']:
                level.update(level_stats(a, b, x, y, fmt, role))
                level['errors'], level['review'] = classify(level)
                errors.update(level['errors'])
                flags.update(level['review'])
            levels.append(level)
        for st, path in zip(initial, (base, target)):
            end = path.stat(follow_symlinks=False)
            if not os.path.samestat(st, end) or (st.st_size, st.st_mtime_ns) != (end.st_size, end.st_mtime_ns):
                raise Invalid('changed_during_check')
    if ref.get('sha256') and ref['sha256'] != oldsha.hexdigest():
        errors.add('source_hash_mismatch')
    changed = sum(m['changed_pixels'] for m in levels)
    if oldsha.digest() == newsha.digest():
        errors.add('unchanged_file')
    elif not changed:
        flags.add('no_pixel_change')
    packing = ('AG' if fmt == 'DXT5' else 'RG') if role == 'normal' else 'RGB'
    return dict(file=name, key=match[1], role=role, packing=packing, **expected,
                source_sha256=oldsha.hexdigest(), new_sha256=newsha.hexdigest(),
                changed_pixels=changed, levels=levels, errors=sorted(errors), review=sorted(flags))


def check(source, pack, report, inventory_path):
    for folder in (source, pack):
        if folder.is_symlink() or not folder.is_dir():
            raise ValueError('Expected real material folders')
    source, pack = source.resolve(), pack.resolve()
    folder = report.parent.resolve(strict=True)
    if (source == pack or folder.is_relative_to(source) or folder.is_relative_to(pack)
            or any(os.path.lexists(p / '.git') for p in (folder, *folder.parents))):
        raise ValueError('Use distinct input folders and a report outside Git and both inputs')
    refs = inventory(inventory_path)
    paths = sorted(pack.iterdir(), key=lambda p: p.name)
    if not paths:
        raise ValueError('The overlay is empty')
    counts, reasons = Counter(), Counter()
    summary = dict(expected=len(paths), checked=0, changed_pixels=0, statuses=counts, reasons=reasons)
    header = dict(schema=1, review_thresholds=RULES, units=[
        'Each changed mip is decoded in full. Identical mips contribute zero changes.',
        'Delta uses RGB max or AG/RG vector length in byte units. Changed diffuse pixels include alpha.',
        'Edges compare the largest channel step across adjacent texels. Wrap assumes optional tiling.',
        'XY outside counts use the unsigned unit disk. Growth is evaluated independently per mip.',
        'Review flags are diagnostics and do not establish a visual defect.',
    ])
    # Write each row once. Replace only the small JSON footer as work proceeds.
    with report.open('x', encoding='utf-8') as out:
        out.write(json.dumps(header)[:-1] + ', "files": [\n')
        for i, path in enumerate(paths, 1):
            name = path.name if NAME.fullmatch(path.name) else f'noncanonical-entry-{i}'
            try:
                row = verify(source, path, refs)
            except Invalid as exc:
                row = dict(file=name, errors=[str(exc)], review=[])
            except (OSError, ValueError, RuntimeError) as exc:
                row = dict(file=name, errors=['read_or_decode_' + type(exc).__name__], review=[])
            status = row['status'] = 'fail' if row['errors'] else 'review' if row['review'] else 'pass'
            counts[status] += 1
            reasons.update(set(row['errors'] + row['review']))
            summary['checked'] = i
            summary['changed_pixels'] += row.get('changed_pixels', 0)
            out.write((',' if i > 1 else '') + json.dumps(row, separators=(',', ':')) + '\n')
            pos = out.tell()
            out.write('], "summary": ' + json.dumps(summary, sort_keys=True))
            out.write(', "complete": ' + ('true' if i == len(paths) else 'false') + '}\n')
            out.truncate()
            out.flush()
            out.seek(pos)
            print(f'[{i}/{len(paths)}] {name} {status} {",".join(row["errors"] + row["review"])}',
                  file=sys.stderr, flush=True)
    return summary


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('gfx_hd', type=Path)
    cli.add_argument('gfx_r01', type=Path)
    cli.add_argument('report', type=Path)
    cli.add_argument('--inventory', required=True, type=Path)
    args = cli.parse_args(argv)
    try:
        summary = check(args.gfx_hd, args.gfx_r01, args.report, args.inventory)
    except (OSError, ValueError, KeyError, TypeError) as exc:
        cli.error(str(exc))
    print(json.dumps(summary, sort_keys=True))
    return 1 if summary['statuses']['fail'] else 3 if summary['statuses']['review'] else 0


if __name__ == '__main__':
    sys.exit(main())
