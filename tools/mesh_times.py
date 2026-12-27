#!/usr/bin/env python3
"""Summarize a local acbw-mesh.bin snapshot, optionally with exact frame matches.

Times are elapsed on the submitting thread. They can include waits. Only the
retained chunks are summed, so the oldest frame can be incomplete after wrap.
"""
import argparse
from collections import Counter, defaultdict
import csv
import json
import math
from pathlib import Path
import struct


BLOCK = struct.Struct("<16I")
CAPACITY = 4096
SIZE = (1 + CAPACITY) * BLOCK.size
PHASES = ("prepare", "create", "lock", "face", "unlock")
TOP = 5


def _snapshot(path):
    with Path(path).open("rb") as stream:
        data = stream.read(SIZE + 1)
        if len(data) != SIZE:
            raise ValueError("unexpected mesh ring length")
        header = BLOCK.unpack_from(data)
        if header[:2] != (0x314D4253, 1) or not header[3] or any(header[6:]):
            raise ValueError("invalid mesh ring header")
        # A writer can advance during the copy. Never combine two sessions.
        stream.seek(0)
        check = stream.read(BLOCK.size)
        if len(check) != BLOCK.size:
            raise ValueError("mesh header disappeared")
        newer = BLOCK.unpack(check)
        if newer[:4] != header[:4] or newer[5:] != header[5:] or newer[4] < header[4]:
            raise ValueError("mesh session changed while reading")
    return header[2:5], data


def _matches(path, run, wanted):
    """Only unambiguous, unflagged, non-probe records. Archive ids are decimal."""
    if path is None or not run or not wanted:
        return {}
    found = {}
    with Path(path).open(encoding="utf-8-sig", newline="") as stream:
        reader = csv.DictReader(stream)
        fields = reader.fieldnames or []
        if (len(set(fields)) != len(fields) or
                not {"id", "frame", "module", "interval_ms", "flags"} <= set(fields)):
            raise ValueError("unexpected frame archive columns")
        for row in reader:
            if (row["id"] != str(run) or row["frame"] not in wanted or
                    (row["module"] or "").casefold() != "gfx_roma01.dll"):
                continue
            frame = int(row["frame"])
            if frame in found or row["flags"] != "" or None in row or None in row.values():
                found[frame] = None
                continue
            try:
                context = {k: float(row[k]) for k in
                           ("interval_ms", "draw_ms", "max_draw_ms", "max_gap_ms", "gpu_ms")
                           if row.get(k)}
                if (float(row.get("probe_ms", "0")) != 0 or context["interval_ms"] <= 0 or
                        any(not math.isfinite(x) or x < 0 for x in context.values())):
                    context = None
            except (KeyError, ValueError):
                context = None
            found[frame] = context
    return {f: data for f, data in found.items() if data is not None}


def report(path, frames=None):
    (run, frequency, last), data = _snapshot(path)

    def ms(ticks):
        return round(ticks * 1000 / frequency, 6)

    def costs(ticks):
        return {name: ms(t) for name, t in zip(PHASES, ticks)}

    overwritten = max(0, last - CAPACITY)
    torn = invalid = 0
    chunks = []
    by_frame = defaultdict(list)
    failures = Counter()
    for seq in range(overwritten + 1, last + 1):
        row = BLOCK.unpack_from(data, BLOCK.size * (1 + (seq & (CAPACITY - 1))))
        if row[0] != seq or row[-1] != seq:
            torn += 1
            continue
        _, frame, local, key, first, count, total, vertices = row[:8]
        stage = row[13]
        if stage > len(PHASES) or (not run and frame):
            invalid += 1
            continue
        if stage:
            failures[PHASES[stage - 1]] += 1
        detail = dict(seq=seq, global_frame=frame, local_frame=local, key=f"{key:08x}",
                      first_triangle=first, triangles=count, total_triangles=total,
                      vertices=vertices, error_stage=stage)
        item = (detail, row[8:13])
        chunks.append(item)
        # A local counter is useful on the bench, never as an archive key.
        by_frame[(frame, 0 if frame else local)].append(item)

    matched = _matches(frames, run, {str(f) for f, _ in by_frame if f})
    totals = []
    for (frame, local), items in by_frame.items():
        ticks = tuple(map(sum, zip(*(t for _, t in items))))
        detail = dict(global_frame=frame, chunks=len(items),
                      errors=sum(d["error_stage"] != 0 for d, _ in items))
        if not frame:
            detail["local_frame"] = local
        totals.append((detail, ticks))

    def slowest(items, phase=None):
        def score(item):
            return sum(item[1]) if phase is None else item[1][phase]

        result = []
        for detail, ticks in sorted(items, key=score, reverse=True)[:TOP]:
            entry = dict(detail, total_ms=ms(sum(ticks)))
            frame = detail["global_frame"]
            if phase is None:
                entry["phases_ms"] = costs(ticks)
            else:
                entry["phase_ms"] = ms(ticks[phase])
            if frame in matched:
                entry["engine"] = matched[frame]
            result.append(entry)
        return result

    phases = {}
    for i, name in enumerate(PHASES):
        # Failed chunks did not enter the stages following their error.
        reached = [(d, t) for d, t in chunks if not d["error_stage"] or d["error_stage"] > i]
        values = sorted(t[i] for _, t in reached)
        n = len(values)
        phases[name] = dict(rows=n, errors=failures[name], total_ms=ms(sum(values)),
                            max_ms=ms(values[-1]) if n else None,
                            p95_ms=ms(values[math.ceil(0.95 * n) - 1]) if n else None,
                            slowest=slowest(reached, i))
    return dict(rows=len(chunks), errors=sum(failures.values()), torn=torn, invalid=invalid,
                overwritten=overwritten, standalone=not run, frames=len(totals),
                matched_frames=len(matched), total_ms=ms(sum(sum(t) for _, t in chunks)),
                phases=phases, slowest_chunks=slowest(chunks), slowest_frames=slowest(totals))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ring", metavar="acbw-mesh.bin")
    parser.add_argument("--frames", metavar="engine-frames.csv")
    args = parser.parse_args(argv)
    try:
        output = report(args.ring, args.frames)
    except (OSError, ValueError, csv.Error) as exc:
        parser.error(f"cannot read mesh ring or frame archive ({type(exc).__name__})")
    print(json.dumps(output, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
