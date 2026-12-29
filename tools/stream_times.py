#!/usr/bin/env python3
"""Analyze an offline SBT1/SBT2/SBT3 HD stream snapshot, optionally against engine-frames.csv.

The upload runs after Present(N). The affected interval ends at Present(N+1).
Only foreground time belongs to that interval. Producer and queue spans can
overlap other work. SBT2+ GPU timestamps cover the upload group, never one
texture. Their elapsed time and issue cost are not added to CPU totals.
SBT3 splits system texture release and heap free out of foreground overhead.
"""
import argparse
from collections import Counter, defaultdict
import csv
import json
import math
from pathlib import Path
import struct

if __package__:
    from . import mesh_times as mesh
else:
    import mesh_times as mesh


BLOCK = struct.Struct("<32I")
CAPACITY = 4096
SIZE = (1 + CAPACITY) * BLOCK.size
MAGIC = 0x31544253
GPU_STATUS = (None, "valid", "disabled", "busy", "unsupported", "issue_failed",
              "read_failed", "disjoint", "timeout", "range", "reset", "incomplete")
OUTCOMES = (None, "ok", "stale", "missing_or_invalid", "create_system_failed",
            "create_default_failed", "lock_failed", "update_failed")
SOURCES = ("none", "base", "overlay", "fallback")
PHASES = ("queue_wait", "activation_wait", "backpressure_wait", "background_read",
          "ready_wait", "critical_section_wait", "create_system", "create_default",
          "lock", "copy", "unlock", "update", "other_foreground")
PHASES_V3 = (*PHASES[:-1], "release_system", "heap_free", PHASES[-1])


def _snapshot(path):
    with mesh._regular(path, "rb") as stream:
        head = stream.read(BLOCK.size)
        stream.seek(0)
        data = stream.read(SIZE + 1)
        if len(data) != SIZE:
            raise ValueError("unexpected stream ring length")
        h = BLOCK.unpack_from(data)
        # SBT2+ updates the GPU fields after publication. An odd revision
        # means the producer is still modifying a group.
        if (h[0] != MAGIC or h[1] not in (1, 2, 3) or not h[2] or not h[3] or not h[5]
                or any(h[7:]) or (h[6] if h[1] == 1 else h[6] & 1)):
            raise ValueError("invalid stream header")
        stream.seek(0)
        if stream.read(BLOCK.size) != head or head != data[:BLOCK.size]:
            raise ValueError("stream changed during copy")
    return h[2:5], data


def _other_foreground(row):
    # SBT1/2 require zeros in 7 and 23. Use unbounded integer arithmetic so
    # overflowing sums cannot pass validation with a wrapped DWORD total.
    return row[24] - sum(row[16:23]) - row[7] - row[23]


def _valid(row, version=1):
    return (row[1] > 0 and row[2] == row[1] + 1
            and row[3] and 1 <= row[5] < len(OUTCOMES) and row[6] < len(SOURCES)
            and (not row[4] or 24 <= row[4] <= 32 << 20) and (row[5] != 3 or not row[4])
            and (row[5] not in (2, 3) or not any(row[17:23]))
            and bool(row[4]) == bool(row[6]) and (row[6] or row[5] in (2, 3))
            and (version == 3 or not (row[7] or row[23]))
            and 1 <= row[8] <= 4000 and 1 <= row[9] <= 4000
            and 1 <= row[10] <= min(3, row[9])
            and _other_foreground(row) >= 0 and (version >= 2 or not any(row[25:31])))


def _engine(path, run, wanted):
    """Same identity and quality gates as mesh_times, plus upload fields in one scan."""
    if path is None or not wanted:
        return {}
    found = {}
    with mesh._regular(path, encoding="utf-8-sig", newline="") as stream:
        reader = csv.DictReader(stream)
        fields = reader.fieldnames or []
        required = {"id", "frame", "module", "flags", "interval_ms", "upload_ms", "uploaded_bytes"}
        if len(set(fields)) != len(fields) or not required <= set(fields):
            raise ValueError("unexpected engine archive columns")
        for r in reader:
            if (r["id"] != str(run) or r["frame"] not in wanted or
                    (r["module"] or "").casefold() != "gfx_roma01.dll"):
                continue
            n = int(r["frame"])
            if n in found or r["flags"] != "" or None in r or None in r.values():
                found[n] = None
                continue
            try:
                upload, interval = float(r["upload_ms"]), float(r["interval_ms"])
                size = r["uploaded_bytes"]
                aux = [float(r[k]) for k in ("draw_ms", "max_draw_ms", "max_gap_ms", "gpu_ms") if r.get(k)]
                if (float(r.get("probe_ms", "0")) != 0 or interval <= 0 or
                        any(not math.isfinite(x) or x < 0 for x in (upload, interval, *aux)) or
                        not size.isascii() or not size.isdecimal() or len(size) > 10 or int(size) >= 2**32):
                    raise ValueError
                found[n] = dict(upload_ms=upload, uploaded_bytes=int(size), interval_ms=interval)
            except ValueError:
                found[n] = None
    return {n: v for n, v in found.items() if v is not None}


def _durations(row, version=1):
    cleanup = (row[7], row[23]) if version == 3 else ()
    return (*row[11:23], *cleanup, _other_foreground(row))


def _group(rows, broken, dropped, overwritten):
    """Check only the GPU extension. A bad block must not erase a good CPU row."""
    start, end = rows[0][0], rows[-1][0]
    if broken or end - start + 1 != len(rows):
        return "incomplete", None
    if any(any(row[25:31]) for row in rows[:-1]):
        return "invalid", None
    block = rows[-1][25:31]
    if not any(block):
        return "pending", None
    first, last, status, ns, delay, _ = block
    if first and first < start and (first <= overwritten or first in dropped):
        return "incomplete", None
    if (first != start or last != end or not 1 <= status < len(GPU_STATUS)
            or bool(ns) != (status == 1) or delay > 60 or (status == 1 and delay < 3)):
        return "invalid", None
    return GPU_STATUS[status], block


def _gpu(version, events, broken, dropped, overwritten, ms):
    counts = Counter()
    details = {}
    total_ns = issue = orphan_blocks = 0
    peak = None
    if version >= 2:
        for n, rows in events.items():
            if not any(row[5] in (1, 7) for row in rows):
                # Unrelated errors/stale resources do not trigger UpdateTexture.
                orphan_blocks += sum(any(row[25:31]) for row in rows)
                continue
            status, block = _group(rows, n in broken, dropped, overwritten)
            counts[status] += 1
            info = dict(status=status, ms=None, delay_frames=None, issue_cpu_ms=None)
            if block is not None:
                issue += block[5]
                info.update(delay_frames=block[4], issue_cpu_ms=ms(block[5]))
                if status == "valid":
                    total_ns += block[3]
                    info["ms"] = block[3] / 1_000_000
                    if peak is None or info["ms"] > peak["ms"]:
                        peak = dict(frame=n, affected_frame=n + 1, **info)
            details[n] = info
    partial = version >= 2 and bool(overwritten or dropped or orphan_blocks or
                                    len(details) != counts["valid"])
    summary = dict(version=version, groups=len(details), counts=dict(counts),
                   valid_groups=counts["valid"], orphan_blocks=orphan_blocks,
                   total_ms=total_ns / 1_000_000 if peak else None,
                   max_ms=peak["ms"] if peak else None, peak=peak,
                   issue_cpu_ms=ms(issue), partial=partial)
    return summary, details


def report(path, frames=None, *, interval=None):
    if interval is not None and not 2 <= interval < 2**32:
        raise ValueError("invalid affected frame")
    (run, hz, last), data = _snapshot(path)
    version = BLOCK.unpack_from(data)[1]
    phase_names = PHASES_V3 if version == 3 else PHASES
    broken, dropped = set(), set()

    def ms(ticks):
        return round(ticks * 1000 / hz, 6)

    def ref(row):
        return dict(seq=row[0], frame=row[1], affected_frame=row[2], key=f"{row[3]:08x}")

    overwritten = max(0, last - CAPACITY)
    rows = torn = invalid = total = 0
    outcomes, sources, sums = Counter(), Counter(), Counter()
    seen = defaultdict(Counter)
    events = defaultdict(list)
    peaks = {}
    longest = None
    for seq in range(overwritten + 1, last + 1):
        row = BLOCK.unpack_from(data, BLOCK.size * (1 + (seq & (CAPACITY - 1))))
        if row[0] != seq or row[-1] != seq:
            torn += 1
            dropped.add(seq)
            continue
        if not _valid(row, version):
            dropped.add(seq)
            broken.add(row[1])
            invalid += 1
            continue
        rows += 1
        total += row[24]
        outcomes[OUTCOMES[row[5]]] += 1
        sources[SOURCES[row[6]]] += 1
        events[row[1]].append(row)
        frame = seen[row[1]]
        frame["rows"] += 1
        frame["ticks"] += row[24]
        if row[5] == 1:
            # Fi[18] receives Q[i].n only on successful UpdateTexture.
            # That is the full HD01 size including its 20-byte header.
            frame["uploaded_bytes"] += row[4]
        elif row[5] == 2:
            frame["skipped"] += 1
        else:
            frame["errors"] += 1
        if longest is None or row[24] > longest[24]:
            longest = row
        for phase, ticks in zip(phase_names, _durations(row, version)):
            sums[phase] += ticks
            if ticks > peaks.get(phase, (0,))[0]:
                peaks[phase] = ticks, row

    gpu, gpu_frames = _gpu(version, events, broken, dropped, overwritten, ms)
    archive = _engine(frames, run, {str(n + offset) for n in seen for offset in (0, 1)})
    matched = {}
    mismatches = Counter()
    for n, frame in seen.items():
        current, following = archive.get(n), archive.get(n + 1)
        if current is None or following is None:
            continue
        if current["uploaded_bytes"] != frame["uploaded_bytes"]:
            mismatches["uploaded_bytes"] += 1
        elif (ms(frame["ticks"]) > current["upload_ms"] + 0.000001 or
              current["upload_ms"] > following["interval_ms"] + 0.000001):
            mismatches["timing"] += 1
        else:
            matched[n] = dict(upload_ms=current["upload_ms"], uploaded_bytes=current["uploaded_bytes"],
                              interval_ms=following["interval_ms"])

    def describe(row):
        if row is None:
            return None
        result = dict(ref(row), outcome=OUTCOMES[row[5]], source=SOURCES[row[6]], bytes=row[4],
                      enqueue_depth=row[8], pull_depth=row[9], ready=row[10],
                      foreground_ms=ms(row[24]),
                      phases_ms={name: ms(t) for name, t in zip(phase_names, _durations(row, version))})
        if row[1] in matched:
            result["engine"] = matched[row[1]]
        return result

    def frame_detail(n):
        info = seen[n]
        result = dict(frame=n, affected_frame=n + 1, rows=info["rows"],
                      errors=info["errors"], skipped=info["skipped"],
                      uploaded_bytes=info["uploaded_bytes"], foreground_ms=ms(info["ticks"]))
        if n in matched:
            result["engine"] = matched[n]
        if n in gpu_frames:
            result["gpu"] = gpu_frames[n]
        return result

    phases = {}
    for i, phase in enumerate(phase_names):
        peak = None
        if phase in peaks:
            ticks, row = peaks[phase]
            peak = dict(ref(row), ms=ms(ticks), source=SOURCES[row[6]])
        scope = "render" if i >= 5 else ("queue" if i in (0, 4) else "loader")
        phases[phase] = dict(scope=scope, total_ms=ms(sums[phase]), peak=peak)

    def details(n, limit=None):
        items = sorted(events.get(n, []), key=lambda r: -r[24])
        if not items:
            return dict(frame=n, affected_frame=n+1, rows=0, events=[], matched=False)
        return dict(frame_detail(n), matched=n in matched, events=[describe(r) for r in items[:limit]],
                    omitted=max(0, len(items)-limit) if limit else 0)

    slow = [n for n, pair in matched.items() if pair["interval_ms"] > 25]
    def cost(n):
        return seen[n]["ticks"]

    # SBT3 has no dedicated reuse bit. The byte count alone does not
    # identify DXT5, and a short timed operation can round to zero. Report
    # the paired signature for inspection, never a definitive cache hit.
    stage_pattern = None
    if version == 3:
        previous = None
        candidates = paired = slow_second = 0
        pairs = []
        for group in events.values():
            for row in group:
                a, previous = previous, row
                if (not a or a[0]+1 != row[0] or a[1]+1 != row[1] or
                        a[5] != 1 or row[5] != 1 or a[4] != row[4] or
                        a[4] not in (5592452, 11184868, 22369668)):
                    continue
                candidates += 1
                if a[7] or row[17]:
                    continue
                linked = a[1] in matched and row[1] in matched
                paired += int(linked)
                slow_second += int(linked and matched[row[1]]['interval_ms'] > 25)
                pairs.append((a, row))
        stage_pattern = dict(equal_size_neighbours=candidates, signatures=len(pairs),
                             matched=paired, second_interval_gt25=slow_second,
                             second_lock_peak_ms=ms(max((r[19] for _,r in pairs), default=0)),
                             slowest=[dict(first=ref(a), second=describe(b))
                                      for a,b in sorted(pairs, key=lambda p: -p[1][24])[:12]])

    return dict(rows=rows, errors=rows-outcomes["ok"]-outcomes["stale"], skipped=outcomes["stale"],
                stage_pattern=stage_pattern,
                missing=outcomes["missing_or_invalid"], outcomes=dict(outcomes), sources=dict(sources),
                torn=torn, invalid=invalid, overwritten=overwritten,
                partial=bool(not rows or overwritten or torn or invalid or mismatches or
                             (frames is not None and len(matched) != len(seen))),
                uploaded_bytes=sum(v["uploaded_bytes"] for v in seen.values()),
                foreground_ms=ms(total), background_read_ms=ms(sums["background_read"]),
                upload_frames=len(seen), matched_frames=len(matched),
                unmatched_frames=len(seen)-len(matched) if frames is not None else None,
                gpu=gpu, mismatches=dict(mismatches), phases=phases, longest=describe(longest),
                longest_frame=frame_detail(max(seen, key=cost)) if seen else None,
                selected=details(interval-1) if interval is not None else None,
                slowest_uploads=[details(n, 6) for n in sorted(slow, key=cost, reverse=True)[:12]],
                coincidences=dict(interval_gt25=len(slow),
                                  interval_gt50=sum(matched[n]["interval_ms"] > 50 for n in slow),
                                  max_foreground=frame_detail(max(slow, key=cost)) if slow else None))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ring", metavar="acbw-stream.bin", type=Path)
    parser.add_argument("--frames", metavar="engine-frames.csv", type=Path)
    parser.add_argument("--interval", type=int, help="list every event affecting interval N, from upload N-1")
    args = parser.parse_args(argv)
    try:
        result = report(args.ring, args.frames, interval=args.interval)
    except (OSError, ValueError, csv.Error) as exc:
        parser.error(f"cannot read stream snapshot or frame archive ({type(exc).__name__})")
    print(json.dumps(result, allow_nan=False, separators=(",", ":")))


if __name__ == "__main__":
    main()
