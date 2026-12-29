#!/usr/bin/env python3
"""Read one offline SBR1 synchronous material-load snapshot.

All times are elapsed on the submitting thread. ReadFile may hit the OS cache.
Direct3D calls do not measure GPU completion. The h_ maps are loaded during
Attach after Present and are excluded from draw-frame comparisons.
"""
import argparse
from collections import Counter, defaultdict
import csv
import json
from pathlib import Path

if __package__:
    from . import mesh_times as mesh
else:
    import mesh_times as mesh

MAGIC = 0x31524253
PHASES = ("setup", "read", "create", "lock", "copy", "unlock", "log", "other")
KINDS = {ord(c): name for c, name in {
    "w": "wall_height", "h": "paving_height_attach", "s": "hair_or_hay",
    "f": "distant_foliage", "a": "direct_texture", "g": "stone_grit", "n": "fire_noise"
}.items()}
FAILURES = (None, "open", "allocation_or_read", "header", "create", "transfer")


def _snapshot(path):
    with mesh._regular(path, "rb") as stream:
        data = stream.read(mesh.SIZE + 1)
        if len(data) != mesh.SIZE:
            raise ValueError("unexpected material ring length")
        h = mesh.BLOCK.unpack_from(data)
        if h[:2] != (MAGIC, 1) or not h[2] or not h[3] or not h[5] or any(h[6:]):
            raise ValueError("invalid material ring header")
        stream.seek(0)
        if stream.read(mesh.BLOCK.size) != data[:mesh.BLOCK.size]:
            raise ValueError("material ring changed during copy")
    return h[2:5], data


def report(path, frames=None):
    (run, hz, last), data = _snapshot(path)

    def ms(ticks):
        return round(ticks * 1000 / hz, 6)

    def ref(row):
        kind = chr(row[4])
        return dict(seq=row[0], global_frame=row[1], kind=kind,
                    key=None if kind in ("n", "g") else f"{row[3]:08x}")

    def parts(row):
        raw = row[6:13]
        # Close, validation, cleanup and untimed transitions. Never clamp a
        # negative remainder, as that would present corrupt data as valid.
        return (*raw, row[14] - sum(raw))

    overwritten = max(0, last - mesh.CAPACITY)
    torn = invalid = rows = total = attach_rows = 0
    sums, failures, by_kind = Counter(), Counter(), Counter()
    peaks = {}
    longest = {}
    by_frame = defaultdict(list)
    for seq in range(overwritten + 1, last + 1):
        row = mesh.BLOCK.unpack_from(data, (1 + (seq & (mesh.CAPACITY - 1))) * mesh.BLOCK.size)
        if row[0] != seq or row[-1] != seq:
            torn += 1
            continue
        ticks = parts(row)
        if (not row[1] or row[4] not in KINDS or row[13] >= len(FAILURES) or ticks[-1] < 0
                or (row[4] in (ord("g"), ord("n")) and row[3])):
            invalid += 1
            continue
        rows += 1
        total += row[14]
        by_kind[chr(row[4])] += 1
        failed = bool(row[13])
        if failed:
            failures[FAILURES[row[13]]] += 1
        if failed not in longest or row[14] > longest[failed][14]:
            longest[failed] = row
        if row[4] == ord("h"):
            attach_rows += 1
        else:
            by_frame[row[1]].append(row)
        for k, duration in zip(PHASES, ticks):
            sums[k] += duration
            if duration > peaks.get(k, (0,))[0]:
                peaks[k] = duration, row

    matched = mesh._matches(frames, {(str(run), str(f)) for f in by_frame})

    def add_engine(result):
        pair = str(run), str(result["global_frame"])
        if pair in matched:
            result["engine"] = matched[pair]

    def describe(row):
        event = ref(row)
        event.update(local_frame=row[2], purpose=KINDS[row[4]], bytes_read=row[5],
                     error=FAILURES[row[13]], total_ms=ms(row[14]),
                     phases_ms={k: ms(t) for k, t in zip(PHASES, parts(row))})
        if row[4] != ord("h"):
            add_engine(event)
        return event

    phases = {}
    for k in PHASES:
        peak = None
        if k in peaks:
            t, row = peaks[k]
            peak = dict(ref(row), ms=ms(t), error=FAILURES[row[13]])
        phases[k] = dict(total_ms=ms(sums[k]), peak=peak)

    frame_peak = None
    if by_frame:
        def elapsed(frame):
            return sum(r[14] for r in by_frame[frame])
        frame = max(by_frame, key=elapsed)
        frame_peak = dict(global_frame=frame, loads=len(by_frame[frame]),
                          errors=sum(bool(r[13]) for r in by_frame[frame]), total_ms=ms(elapsed(frame)))
        add_engine(frame_peak)

    return dict(rows=rows, errors=sum(failures.values()), failures=dict(failures),
                overwritten=overwritten, torn=torn, invalid=invalid,
                partial=bool(not rows or overwritten or torn or invalid),
                total_ms=ms(total), kinds=dict(by_kind), phases=phases,
                longest=describe(longest[False]) if False in longest else None,
                longest_error=describe(longest[True]) if True in longest else None,
                attach_rows=attach_rows, draw_frames=len(by_frame), matched_frames=len(matched),
                longest_draw_frame=frame_peak)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ring", metavar="acbw-map.bin", type=Path)
    parser.add_argument("--frames", metavar="engine-frames.csv", type=Path)
    args = parser.parse_args(argv)
    try:
        result = report(args.ring, args.frames)
    except (OSError, ValueError, csv.Error) as exc:
        parser.error(f"cannot read material snapshot or frame archive ({type(exc).__name__})")
    print(json.dumps(result, allow_nan=False, separators=(",", ":")))


if __name__ == "__main__":
    main()
