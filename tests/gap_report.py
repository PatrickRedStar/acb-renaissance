#!/usr/bin/env python3
"""Verify the completed 260-Present lab run. Only summary.json is shareable.

python3 -B tests/gap_report.py LAB OUT
"""
import argparse
import csv
import json
from pathlib import Path
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "diagnostics"), str(ROOT / "tools")]
import compare_frames
from engine_archive import FrameArchive

FRAMES, DRAWS, MIN_MS = 260, 80, 55
TARGETS = ((100, "before_draw", "before_draw_ms", 1),
           (190, "between_draws", "max_gap_ms", 57))


def source(lab):
    candidates = (lab / "telemetry" / "acbw.bin", lab / "acbw.bin")
    if lab.is_symlink() or (lab / "telemetry").is_symlink() or any(p.is_symlink() for p in candidates):
        raise ValueError("linked input")
    found = [p for p in candidates if p.is_file()]
    if len(found) != 1:
        raise ValueError("missing or ambiguous input")
    return found[0]


def verify(path, stats):
    # Read every interval, including pauses outside the five worst in a noisy run.
    with path.open(encoding="utf-8", newline="") as stream:
        reader = csv.reader(stream, strict=True)
        if next(reader, None) != compare_frames.COLUMNS:
            raise ValueError("invalid archive")
        rows = [compare_frames.parse(fields) for fields in reader]
    offset = len(rows) - FRAMES
    # A shift is admissible only with the same number of empty startup Presents.
    if (offset not in (0, 1, 2) or stats["runs"] != 1 or stats["missing"] or stats["diagnostic"]
            or any(r["frame"] != i or r["id"] != rows[0]["id"]
                   or r["draw_count"] != (0 if i <= offset else DRAWS)
                   or (i > 1 and not r["interval_ms"]) or r["diagnostic"]
                   or r["flags"] & {"thread_skips", "reset"} for i, r in enumerate(rows, 1))):
        raise ValueError("incomplete or unexpected run")
    pauses = []
    for frame, stage, field, draw in TARGETS:
        i = frame + offset - 1
        prev, r = rows[i-1:i+1]
        # Use the same CPU region and Draw attribution as the production comparison.
        part = compare_frames.Segment(prev, prev["module"], 1)
        part.add(prev, None)
        part.add(r, prev)
        match = next((p for p in part.worst if p["frame"] == r["frame"]), None)
        regions = [r[k] for k in ("before_draw_ms", "max_gap_ms", "after_draw_ms",
                                  "present_ms", "draw_ms")] + [prev[k] for k in compare_frames.POST]
        if (not match or match["cpu_stage"] != stage or match["pause_before_draw"] != draw
                or not r[field] or not MIN_MS <= r[field] <= r["interval_ms"]
                or regions.count(r[field]) != 1 or max(regions) != r[field]):
            raise ValueError("missing or misplaced pause")
        pauses.append(dict(frame=frame, present=r["frame"], stage=stage, before_draw=draw,
                           interval_ms=r["interval_ms"], pause_ms=r[field]))
    return dict(ok=True, frames=FRAMES, draws_per_frame=DRAWS, empty_startup=offset,
                intervals_ge55=sum(r["interval_ms"] >= MIN_MS for r in rows), pauses=pauses)


def report(lab, out):
    raw = source(lab)
    out.mkdir(mode=0o700, exist_ok=False)
    path = out / "engine-frames.csv"
    # close() triggers a final synchronous drain, including the deferred GPU tail.
    # Keep the local CSV. Do not retain the archive's per-process sidecars.
    with tempfile.TemporaryDirectory(dir=out) as scratch:
        archive = FrameArchive(Path(scratch), raw, 0)
        archive.close()
        if archive.stats.get("error") or not archive.stats["frames"]:
            raise ValueError("unreadable run")
        (Path(scratch) / path.name).rename(path)
    result = verify(path, archive.stats)
    (out / "summary.json").write_text(json.dumps(result, indent=2, allow_nan=False) + "\n",
                                      encoding="utf-8")
    return result


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("lab", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args(argv)
    try:
        result = report(args.lab, args.out)
    except (ValueError, OSError, csv.Error):
        print('{"ok": false, "error": "check lab input, new output directory and pause positions"}')
        return 2
    print(json.dumps(result, allow_nan=False))
    return 0


if __name__ == "__main__":
    sys.exit(main())
