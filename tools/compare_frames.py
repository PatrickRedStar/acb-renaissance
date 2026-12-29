#!/usr/bin/env python3
"""Compare archived ACB Watch intervals. Reads local CSVs and prints JSON.

python3 tools/compare_frames.py y6/engine-frames.csv next/engine-frames.csv
One input also works. Use the same route, scene and settings for both captures.
The optional delta follows input order. No winner or causal diagnosis is inferred.
"""
import argparse
from collections import Counter
import csv
import json
import math
from pathlib import Path
import re
import sys

# diagnostics/engine_archive.py. Keep this reader independent of the live watcher.
COLUMNS = """id frame epoch module interval_ms present_ms gpu_ms before_draw_ms
max_gap_ms next_draw_id after_draw_ms draw_ms draw_count max_draw_ms max_draw_seq
create_vs_ms create_ps_ms create_tex_ms tex_unlock_ms upload_ms warm_ms attach_ms
uploaded_bytes queue_depth probe_ms reset_ms stage flags""".split()
OPTIONAL = {"gpu_ms", "before_draw_ms", "max_gap_ms", "after_draw_ms", "next_draw_id"}
FLAGS = {"deep", "dump", "reset", "attach", "thread_skips"}
POST = ("upload_ms", "warm_ms", "attach_ms")
CPU = {"before_draw", "between_draws", "after_draw", "draw", "present", "other_cpu",
       "previous_upload", "previous_warm", "previous_attach", "unknown"}
PERCENTILES = {"p50": 0.5, "p95": 0.95, "p99": 0.99, "p99.9": 0.999}


def parse(fields):
    if len(fields) != len(COLUMNS):
        raise ValueError
    row = dict(zip(COLUMNS, fields))
    row["flags"] = set(row["flags"].split("|")) if row["flags"] else set()
    if row["flags"] - FLAGS:
        raise ValueError
    for key, raw in row.items():
        if key in ("module", "flags", "stage"):
            continue
        if key in OPTIONAL and not raw:
            row[key] = None
        elif key.endswith("_ms") or key == "epoch":
            value = float(raw)
            if not math.isfinite(value) or not 0 <= value <= 2**32 * 1000:
                raise ValueError
            row[key] = value
        else:
            if not re.fullmatch(r"[0-9]{1,10}", raw) or not 0 <= int(raw) < 2**32:
                raise ValueError
            row[key] = int(raw)
    if not row["frame"] or not row["id"]:
        raise ValueError
    row["diagnostic"] = bool(row["flags"] & {"deep", "dump"} or row["probe_ms"])
    return row


def percentile(sorted_ms, fraction):
    if not sorted_ms:
        return None
    i = (len(sorted_ms) - 1) * fraction
    lo = int(i)
    return round(sorted_ms[lo] + (i - lo) * (sorted_ms[math.ceil(i)] - sorted_ms[lo]), 6)


class Segment:
    def __init__(self, row, module, index):
        self.data = dict(segment=index, id=row["id"], module=module, first=row["frame"],
                         rows=0, diagnostic=0, missing=0, gap_count=0, first_gaps=[],
                         module_crossings=0, zero_intervals=0, flags=Counter())
        self.data["frame_ranges"] = {
            key: dict(measured=0, gt25=0, gt50=0, max_ms=None, worst_frame=None)
            for key in ("through_30", "after_30")
        }
        self.ms = []
        self.slow = Counter()
        self.stages = Counter()
        self.worst = []
        self.pairs = dict(count=0, gpu_observed=0, gpu_gt25=0, gpu_gt25_then_interval_gt25=0,
                          uploaded=0, uploaded_then_interval_gt25=0)
        self.last_measured = self.pending = None

    def add(self, row, prev):
        d = self.data
        frame = row["frame"]
        gap = frame - prev["frame"] - 1 if prev else 0
        if gap < 0:
            raise ValueError
        if gap:
            d["missing"] += gap
            d["gap_count"] += 1
            if len(d["first_gaps"]) < 5:
                d["first_gaps"].append([prev["frame"] + 1, frame - 1])
        crossed = bool(prev and row["module"] != prev["module"])
        d["last"] = frame
        d["rows"] += 1
        d["flags"].update(sorted(row["flags"]))
        d["diagnostic"] += int(row["diagnostic"])
        d["module_crossings"] += int(crossed)
        duration = row["interval_ms"]
        d["zero_intervals"] += int(not duration)
        if row["diagnostic"] or crossed or not duration:
            self.last_measured = self.pending = None
            return
        self.ms.append(duration)
        # The proxy tries its automatic attach at Present 30. A later trace
        # start, a gap or a module reload never starts that window again.
        bucket = d["frame_ranges"]["through_30" if frame <= 30 else "after_30"]
        bucket["measured"] += 1
        bucket["gt25"] += int(duration > 25)
        bucket["gt50"] += int(duration > 50)
        if bucket["max_ms"] is None or duration > bucket["max_ms"]:
            bucket.update(max_ms=duration, worst_frame=frame)
        # Count all usable pairs, including cases with a normal second interval.
        # A new segment starts without a predecessor, even if frame numbers match.
        post = self.last_measured if not gap else None
        self.last_measured = row
        if post is not None:
            p = self.pairs
            p["count"] += 1
            p["gpu_observed"] += int(post["gpu_ms"] is not None)
            if post["gpu_ms"] is not None and post["gpu_ms"] > 25:
                p["gpu_gt25"] += 1
                p["gpu_gt25_then_interval_gt25"] += int(duration > 25)
            if post["uploaded_bytes"] > 0:
                p["uploaded"] += 1
                p["uploaded_then_interval_gt25"] += int(duration > 25)
            if self.pending is not None:
                self.pending["following_draw_count"] = row["draw_count"]
        self.pending = None
        if duration <= 25:
            return

        # The CSV stage is already computed by trace9._location. Post-Present
        # operations in i-1 belong to interval i. Never carry them across gaps.
        stage = row["stage"]
        if (stage not in CPU or "thread_skips" in row["flags"]
                or (stage.startswith("previous_") and not post)):
            stage = "unknown"
        self.stages[stage] += 1
        gpu = row["gpu_ms"]
        self.slow.update({
            "gpu_observed": int(gpu is not None),
            "gpu_gt25": int(gpu is not None and gpu > 25),
            "preceding_post_observed": int(post is not None),
            "preceding_upload_gt25": int(bool(post and post["upload_ms"] > 25)),
            "creation_or_unlock_gt25": int(any(row[k] > 25 for k in (
                "create_vs_ms", "create_ps_ms", "create_tex_ms", "tex_unlock_ms"))),
        })
        worst = dict(frame=frame, interval_ms=duration, cpu_stage=stage, gpu_ms=gpu,
                     present_ms=row["present_ms"], draw_ms=row["draw_ms"],
                     max_gap_ms=row["max_gap_ms"], before_draw_ms=row["before_draw_ms"],
                     after_draw_ms=row["after_draw_ms"], next_draw_id=row["next_draw_id"],
                     # Only attribute an internal gap to the following draw if
                     # this was the winning interval. Do not equate its index
                     # with the absolute sequence of the most expensive draw.
                     pause_before_draw=(row["next_draw_id"] if stage=="between_draws"
                                        and row["max_gap_ms"] and row["next_draw_id"]
                                        and row["next_draw_id"]<=row["draw_count"] else
                                        1 if stage=="before_draw" and row["before_draw_ms"]
                                        and row["draw_count"] else None),
                     max_draw_ms=row["max_draw_ms"], max_draw_seq=row["max_draw_seq"],
                     preceding_gpu_ms=post["gpu_ms"] if post else None,
                     preceding_draw_count=post["draw_count"] if post else None,
                     draw_count=row["draw_count"], following_draw_count=None,
                     preceding_post={k: post[k] for k in POST} if post else None)
        self.pending = worst
        self.worst.append(worst)
        self.worst.sort(key=lambda x: -x["interval_ms"])
        del self.worst[5:]

    def result(self):
        ordered = sorted(self.ms)
        total = math.fsum(ordered)
        result = dict(self.data, measured=len(ordered), seconds=round(total / 1000, 6),
                      short=total < 60000 or len(ordered) < 1000,
                      interval_ms={p: percentile(ordered, f) for p, f in PERCENTILES.items()},
                      gt25_cpu_stages=self.stages, gt25_observations=self.slow, worst_gt25=self.worst,
                      adjacent_pairs=self.pairs)
        for limit in (25, 50):
            count = sum(x > limit for x in ordered)
            result[f"gt{limit}"] = dict(count=count, per_min=round(count * 60000 / total, 6) if total else None)
        return result


def read_archive(path, label):
    parts = []
    part = prev = None
    names = {}
    line = 0
    try:
        with Path(path).open("r", encoding="utf-8-sig", newline="") as stream:
            reader = csv.reader(stream, strict=True)
            if next(reader, None) != COLUMNS:
                raise ValueError
            for fields in reader:
                line = reader.line_num
                row = parse(fields)
                if prev and prev["id"] != row["id"]:
                    prev = None
                if not prev or prev["module"] != row["module"]:
                    if part:
                        parts.append(part.result())
                    name = row["module"]
                    if name and not re.fullmatch(r"(?:gfx_[\w.-]{1,55}|y6|next)(?:\.dll)?", name, re.ASCII | re.I):
                        name = names.setdefault(name, f"other_{len(names)+1}")
                    part = Segment(row, name or None, len(parts)+1)
                part.add(row, prev)
                prev = row
            if not part:
                raise ValueError
            parts.append(part.result())
    except (ValueError, csv.Error, OSError) as exc:
        # Never echo paths, timestamps, row contents or raw OS exception strings.
        raise ValueError(f"{label}: invalid engine-frames.csv row {line}" if line else
                         f"{label}: unreadable, empty or incompatible engine-frames.csv") from exc
    return dict(input=label, segments=parts)


def report(paths):
    if not 1 <= len(paths) <= 2:
        raise ValueError("Expected one or two engine-frames.csv files")
    archives = [read_archive(p, name) for p, name in zip(paths, "AB")]
    kept = [[s for s in a["segments"] if s["measured"]] for a in archives]
    delta = None
    if len(kept) == 2 and all(len(group) == 1 for group in kept):
        a, b = kept[0][0], kept[1][0]
        delta = {"interval_ms": {k: round(b["interval_ms"][k] - a["interval_ms"][k], 6)
                                  for k in PERCENTILES},
                 "short": a["short"] or b["short"], "missing": bool(a["missing"] or b["missing"])}
        for key in ("gt25", "gt50"):
            delta[key+"_per_min"] = round(b[key]["per_min"] - a[key]["per_min"], 6)
    return dict(archives=archives, delta_B_minus_A=delta, notes=[
        "Linear percentiles and rates use summed positive intervals excluding module transitions, deep, dump and probe_ms > 0. Exclusions can overlap.",
        "CSV omits request IDs and focus. Reset, attach, loading screens and background intervals may remain.",
        "Frame ranges split measured intervals at absolute frame 30 of the run, the proxy's scheduled auto-attach. Actual attachment may differ.",
        "Only gaps inside a run are counted. The first five inclusive missing ranges are shown per segment.",
        "Adjacent pairs require consecutive measured frames in one segment. GPU and uploaded_bytes > 0 refer to the first, interval_gt25 to the second.",
        "Short means under 60 measured seconds or 1000 intervals. Delta requires one measured segment per input and matching test conditions for interpretation.",
        "CPU stage estimates the longest region. GPU and creation/upload timings can overlap. They do not establish cause.",
    ])


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("csv", nargs="+", type=Path)
    try:
        output = report(cli.parse_args(argv).csv)
    except ValueError as exc:
        print(json.dumps({"error": str(exc)}))
        return 2
    print(json.dumps(output, allow_nan=False, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
