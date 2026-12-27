#!/usr/bin/env python3
"""Summarize a local acbw-mesh.bin file or a directory with mesh-index.jsonl.

Directory mode uses engine-frames.csv if available. Only newly covered rows
contribute to the statistics. Gaps can leave frames incomplete. Times include
waits on the submitting thread and do not establish the cause of a slow frame.
"""
import argparse
from collections import Counter, defaultdict
import csv
import heapq
import json
import math
import os
from pathlib import Path
import stat
import struct


BLOCK = struct.Struct("<16I")
CAPACITY = 4096
SIZE = (1 + CAPACITY) * BLOCK.size
PHASES = ("prepare", "create", "lock", "face", "unlock")
TOP = 5
COUNTS = ("overlap", "missing", "rows", "torn", "invalid", "prestart")
FIELDS = ("segment", "run_id", "first", "first_new", "last", *COUNTS)


def _regular(path, mode="r", **options):
    def opener(name, flags):
        fd = os.open(name, flags | os.O_NOFOLLOW | os.O_NONBLOCK)
        if not stat.S_ISREG(os.fstat(fd).st_mode):
            os.close(fd)
            raise ValueError("expected regular file")
        return fd

    return open(path, mode, opener=opener, **options)


def _snapshot(path):
    with _regular(path, "rb") as stream:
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


def _matches(path, wanted):
    """Scan once for exact decimal (run, frame) pairs, excluding ambiguous probes."""
    if path is None or not wanted:
        return {}
    found = {}
    with _regular(path, encoding="utf-8-sig", newline="") as stream:
        reader = csv.DictReader(stream)
        fields = reader.fieldnames or []
        if (len(set(fields)) != len(fields) or
                not {"id", "frame", "module", "interval_ms", "flags"} <= set(fields)):
            raise ValueError("unexpected frame archive columns")
        for row in reader:
            pair = row["id"], row["frame"]
            if pair not in wanted or (row["module"] or "").casefold() != "gfx_roma01.dll":
                continue
            if pair in found or row["flags"] != "" or None in row or None in row.values():
                found[pair] = None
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
            found[pair] = context
    return {f: data for f, data in found.items() if data is not None}


def _unique(pairs):
    result = dict(pairs)
    if len(result) != len(pairs):
        raise ValueError("duplicate archive field")
    return result


def _slices(path, directory):
    if not directory:
        (run, hz, last), data = _snapshot(path)
        first = max(1, last - CAPACITY + 1)
        yield dict(segment=1, run_id=run, first_new=first, last=last,
                   overlap=0, missing=first - 1, prestart=0), hz, data
        return

    segment = previous = 0
    identity = None
    files, identities = set(), set()
    prior = None
    with _regular(path / "mesh-index.jsonl", encoding="utf-8") as index:
        for i, line in enumerate(index, 1):
            # Generate every relative path ourselves. No path from JSON is opened.
            name = f"acbw-mesh-{i:06d}.bin"
            if len(line) > 4096 or not line.endswith("\n"):
                raise ValueError("incomplete or oversized index line")
            entry = json.loads(line, object_pairs_hook=_unique)
            if (not isinstance(entry, dict) or entry.get("file") != name or
                    any(type(entry.get(k)) is not int or not 0 <= entry[k] < 2**32 for k in FIELDS)):
                raise ValueError("invalid mesh index")
            (run, hz, last), data = _snapshot(path / name)
            pid = BLOCK.unpack_from(data)[5]
            if not run or not pid or not entry["segment"] or entry["segment"] < segment:
                raise ValueError("invalid archive identity")
            if entry["segment"] != segment:
                segment, previous, identity = entry["segment"], 0, (run, hz, pid)
                if identity in identities:
                    raise ValueError("duplicate telemetry session")
                identities.add(identity)
            first = max(1, last - CAPACITY + 1)
            begin = max(first, previous + 1)
            if (identity != (run, hz, pid) or run != entry["run_id"] or
                    not previous < last == entry["last"] or first != entry["first"] or
                    begin != entry["first_new"] or entry["overlap"] != begin - first or
                    entry["missing"] != max(0, first - previous - 1)):
                raise ValueError("snapshot and index disagree")
            for seq in range(first, begin):
                offset = BLOCK.size * (1 + (seq & (CAPACITY - 1)))
                a, b = BLOCK.unpack_from(prior, offset), BLOCK.unpack_from(data, offset)
                if a[0] == a[-1] == b[0] == b[-1] == seq and a != b:
                    raise ValueError("conflicting overlapping observations")
            files.add(name)
            previous, prior = last, data
            yield entry, hz, data
    if not files or files != {p.name for p in path.glob("acbw-mesh-*.bin")}:
        raise ValueError("empty or incomplete mesh archive")


def _top(heap, score, order, *payload):
    item = (score, -order, *payload)
    if len(heap) < TOP:
        heapq.heappush(heap, item)
    elif item > heap[0]:
        heapq.heapreplace(heap, item)


def _phase(hist, errors, slowest):
    n = sum(hist.values())
    target = math.ceil(n * 0.95)
    percentile = None
    for value in sorted(hist):
        target -= hist[value]
        if target <= 0:
            percentile = round(value, 6)
            break
    return dict(rows=n, errors=errors,
                total_ms=round(math.fsum(v * count for v, count in hist.items()), 6),
                max_ms=round(max(hist), 6) if n else None, p95_ms=percentile, slowest=slowest)


def report(path, frames=None):
    path = Path(path)
    if path.is_symlink():
        raise ValueError("linked input")
    directory = path.is_dir()
    if directory and frames is None:
        candidate = path / "engine-frames.csv"
        if candidate.exists() or candidate.is_symlink():
            frames = candidate

    # Keep one accumulator per frame and five small leaderboards. Do not retain
    # every decoded chunk when a long recording spans hundreds of snapshots.
    segments, clocks = {}, {}
    by_frame = defaultdict(lambda: [0] * 7)
    peaks = [[] for _ in range(6)]
    histograms = [Counter() for _ in PHASES]
    failures = Counter()
    rows = 0
    for entry, hz, data in _slices(path, directory):
        seg = entry["segment"]
        run = entry["run_id"]
        clocks[seg] = run, hz
        part = segments.setdefault(seg, dict(segment=seg, snapshots=0, frames=0, matched_frames=0,
                                             **dict.fromkeys(COUNTS, 0)))
        part["snapshots"] += 1
        counts = dict(overlap=entry["overlap"], missing=entry["missing"], prestart=entry["prestart"],
                      torn=0, invalid=0, rows=0)
        zeros = 0
        for seq in range(entry["first_new"], entry["last"] + 1):
            row = BLOCK.unpack_from(data, BLOCK.size * (1 + (seq & (CAPACITY - 1))))
            if row[0] != seq or row[-1] != seq:
                counts["torn"] += 1
                zeros += not any(row)
                continue
            frame, local, stage = row[1], row[2], row[13]
            if stage > len(PHASES) or (not run and frame) or (directory and not frame):
                counts["invalid"] += 1
                continue
            rows += 1
            counts["rows"] += 1
            key = seg, frame, 0 if frame else local
            acc = by_frame[key]
            acc[0] += 1
            acc[1] += bool(stage)
            if stage:
                failures[stage - 1] += 1
            ticks = row[8:13]
            _top(peaks[-1], sum(ticks) * 1000 / hz, rows, key, row)
            for i, t in enumerate(ticks):
                acc[i + 2] += t
                # A failed chunk did not reach phases after its error.
                if not stage or i < stage:
                    ms = t * 1000 / hz
                    histograms[i][ms] += 1
                    _top(peaks[i], ms, rows, key, row)
        # Pre-watch rows are zeroed by the writer. Their index count must
        # fit the observed empty slots, never an arbitrary corrupt row.
        counts["torn"] -= counts["prestart"]
        if directory and (zeros < counts["prestart"] or any(counts[k] != entry[k] for k in COUNTS)):
            raise ValueError("snapshot row counts disagree with index")
        for k, count in counts.items():
            part[k] += count

    totals = {k: sum(p[k] for p in segments.values()) for k in (*COUNTS, "snapshots")}
    archive_errors = 0
    if directory:
        if not rows:
            raise ValueError("no valid archived mesh samples")
        status = path / "mesh-status.json"
        if status.exists() or status.is_symlink():
            with _regular(status, encoding="utf-8") as stream:
                info = json.load(stream, object_pairs_hook=_unique)
            if (not isinstance(info, dict) or info.get("schema") != 1 or
                    any(info.get(k) != count for k, count in totals.items())):
                raise ValueError("archive status and index disagree")
            archive_errors = info.get("errors", 0)
            if type(archive_errors) is not int or archive_errors < 0:
                raise ValueError("invalid collector error count")

    # A reused run id cannot identify which segment an engine row belongs to.
    run_counts = Counter(run for run, _ in clocks.values())
    wanted = {}
    for key in by_frame:
        seg, frame, _ = key
        run = clocks[seg][0]
        segments[seg]["frames"] += 1
        if frames is not None and run and frame and run_counts[run] == 1:
            wanted[str(run), str(frame)] = key
    matched = {wanted[pair]: data for pair, data in _matches(frames, wanted).items()}
    for seg, _, _ in matched:
        segments[seg]["matched_frames"] += 1
    for part in segments.values():
        part["partial"] = any(part[k] for k in ("missing", "torn", "invalid", "prestart"))

    def describe(key, ticks):
        seg, frame, local = key
        hz = clocks[seg][1]
        detail = dict(global_frame=frame, total_ms=round(sum(ticks) * 1000 / hz, 6))
        if directory:
            detail.update(segment=seg, partial=segments[seg]["partial"])
        if not frame:
            detail["local_frame"] = local
        if key in matched:
            detail["engine"] = matched[key]
        return detail

    def slowest(heap, phase=False):
        result = []
        for score, _, key, row in sorted(heap, reverse=True):
            ticks = row[8:13] if row else by_frame[key][2:]
            detail = describe(key, ticks)
            if row:
                detail.update(seq=row[0], local_frame=row[2], key=f"{row[3]:08x}",
                              first_triangle=row[4], triangles=row[5], total_triangles=row[6],
                              vertices=row[7], error_stage=row[13])
            else:
                detail.update(chunks=by_frame[key][0], errors=by_frame[key][1])
            if phase:
                detail.update(phase_ms=round(score, 6))
            else:
                hz = clocks[key[0]][1]
                detail["phases_ms"] = {name: round(t * 1000 / hz, 6) for name, t in zip(PHASES, ticks)}
            result.append(detail)
        return result

    frame_peaks, sums = [], Counter()
    slow_intervals, over25, over50 = [], 0, 0
    for order, (key, acc) in enumerate(by_frame.items()):
        hz = clocks[key[0]][1]
        ticks = sum(acc[2:])
        sums[hz] += ticks
        _top(frame_peaks, ticks * 1000 / hz, order, key, None)
        if key in matched and matched[key]['interval_ms']>25:
            ms=matched[key]['interval_ms']
            over25+=1
            over50+=ms>50
            _top(slow_intervals,ms,order,key,None)
    phases = {name: _phase(histograms[i], failures[i], slowest(peaks[i], True))
              for i, name in enumerate(PHASES)}
    output = dict(rows=rows, errors=sum(failures.values()), torn=totals["torn"],
                  invalid=totals["invalid"], overwritten=totals["missing"],
                  standalone=not directory and not clocks[1][0], frames=len(by_frame),
                  matched_frames=len(matched), total_ms=round(math.fsum(
                      t * 1000 / hz for hz, t in sums.items()), 6),
                  phases=phases, slowest_chunks=slowest(peaks[-1]), slowest_frames=slowest(frame_peaks))
    output['coincidences']=dict(interval_gt25=over25,interval_gt50=over50,
                                longest_intervals=slowest(slow_intervals))
    if directory:
        output.update(totals, segments=list(segments.values()), archive_errors=archive_errors,
                      partial=bool(archive_errors) or any(p["partial"] for p in segments.values()),
                      coverage="indexed rows only, overlaps excluded, capture boundaries may cut frames")
    return output


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ring", metavar="RING_OR_ARCHIVE")
    parser.add_argument("--frames", metavar="engine-frames.csv")
    args = parser.parse_args(argv)
    try:
        output = report(args.ring, args.frames)
    except (OSError, ValueError, csv.Error) as exc:
        parser.error(f"cannot read mesh ring or frame archive ({type(exc).__name__})")
    print(json.dumps(output, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
