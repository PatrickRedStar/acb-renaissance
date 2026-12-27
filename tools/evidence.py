#!/usr/bin/env python3
"""Summarize local drawlist.py snapshots and an optional ACB Watch CSV. Read-only."""
import argparse
from collections import Counter, defaultdict
import csv
import gzip
import hashlib
import json
import math
from pathlib import Path


TARGET = dict(s0="37b3f468", s1="0ee03349", vs="3ca97557", triangles=28)
# drawlist.py writes d[3] (ticks, decimal) at parts[5], then d[5] (hex) at
# parts[6]. The legacy writer used 0 for DIP, with no topology byte. In
# upstream/gfx/d3d9.c DIP calls enter9(...,2,t,n) and telemetry.h packs
# kind | (t << 8). Require TRIANGLELIST (4) for that format. Bare 2 meant
# DIPUP in the old format. It must not be interpreted as a modern DIP.
LEGACY_DIP = 0
DIP_TRIANGLELIST = (4 << 8) | 2


def frame_rows(path, *, target=None):
    """drawlist.py emits zero-based draw numbers and four hexadecimal state fields."""
    digest = hashlib.sha256()
    with gzip.open(path, "rt", encoding="utf-8-sig") as src:
        title = src.readline().split()
        if len(title) != 4 or title[0] != "кадр" or title[2] != "рисований":
            raise ValueError(f"{path.name}: неизвестный заголовок")
        frame, expected = int(title[1]), int(title[3])
        rows = []
        recorded = 0
        last = -1
        for line_num, line in enumerate(src, 2):
            parts = line.split()
            if not parts:
                continue
            if (len(parts) != 36 or parts[19] != "текст" or parts[7] != "ps"
                    or parts[9] != "vs" or int(parts[4], 16) != frame):
                raise ValueError(f"{path.name}, строка {line_num}: неверная запись")
            draw = int(parts[0])
            if not last < draw < expected:
                raise ValueError(f"{path.name}, строка {line_num}: номер вне последовательности")
            last = draw
            recorded += 1
            digest.update((" ".join(parts) + "\n").encode())
            # telemetry.h Mi[9] is the HD key mask. Mi[10] is the CRC mask.
            hd = int(parts[17], 16)
            ps, vs, s0, s1, s2 = (f"{int(parts[i],16):08x}" for i in (8,10,20,21,22))
            kind = int(parts[6], 16)
            # With a target filter, keep only the packed DIP topology.
            # Legacy rows do not distinguish triangles from other primitives.
            if target is not None and (kind!=DIP_TRIANGLELIST or parts[13]!=target
                    or int(parts[15],16)!=0x15 or int(parts[16],16)!=0):
                continue
            if kind in (LEGACY_DIP, DIP_TRIANGLELIST):
                rows.append((draw, int(parts[2]), vs, ps, hd, s0, s1, s2))
    return (frame, expected, digest.digest()), rows, expected - recorded


def summary(hits):
    return {
        "frames": len({row[0] for row in hits}),
        "draws": len(hits),
        "ps_counts": dict(sorted(Counter(row[2] for row in hits).items())),
        "columns": ["frame", "draw_zero_based", "ps", "vs", "triangles", "snapshot"],
        "rows": sorted(hits),
    }


def top_pairs(pairs):
    ranked = []
    for (s0,s1), calls in pairs.items():
        if (s0,s1) == (TARGET["s0"], TARGET["s1"]):
            continue
        (ps,vs), count = Counter((c[1],c[2]) for c in calls).most_common(1)[0]
        ranked.append(dict(s0=s0, s1=s1, frames=len({c[0] for c in calls}), draws=len(calls),
                           common_ps=ps, common_vs=vs, common_shader_draws=count))
    return sorted(ranked,key=lambda r: (-r["frames"],-r["draws"],r["s0"],r["s1"]))[:5]


def snapshots(folders):
    paths = sorted((p for folder in folders for p in folder.glob("*.draws.gz") if p.is_file()),
                   key=lambda p: p.name)
    if not paths:
        raise ValueError("Нет снимков *.draws.gz в указанных каталогах")
    seen = set()
    numbers = set()
    pairs = defaultdict(list)
    exact, secondary = [], []
    missing = incomplete = total = indexed = 0
    for path in paths:
        key, rows, lost = frame_rows(path)
        if key in seen:
            continue
        frame, expected, _ = key
        if frame in numbers:
            raise ValueError(f"Кадр {frame} имеет разные записи. Обрабатывайте запуски отдельно")
        seen.add(key)
        numbers.add(frame)
        missing += lost
        incomplete += int(lost > 0)
        total += expected
        indexed += len(rows)
        for draw, triangles, vs, ps, hd, s0, s1, s2 in rows:
            hit = (frame, draw, ps, vs, triangles, path.name)
            if (hd & 3) == 3 and int(s0,16) and int(s1,16):
                if int(vs,16) and int(ps,16):
                    pairs[s0,s1].append((frame,ps,vs))
                if (s0 == TARGET["s0"] and s1 == TARGET["s1"] and
                        vs == TARGET["vs"] and triangles == TARGET["triangles"]):
                    exact.append(hit)
            if hd & 4 and s2 == TARGET["s1"]:
                secondary.append(hit)
    shaders = {hit[2] for hit in exact}
    similar = {pair: [c for c in calls if c[1] in shaders] for pair,calls in pairs.items()}
    return {
        "snapshots": dict(files=len(paths), distinct_frames=len(numbers),
                          duplicates=len(paths)-len(seen), partial_frames=incomplete,
                          declared_draws=total, recorded_draws=total-missing, missing_draws=missing,
                          indexed_candidates=indexed),
        "target": TARGET,
        "exact": summary(exact),
        "same_texture_in_s2": summary(secondary),
        "top5_other_hd_pairs": top_pairs(pairs),
        "top5_other_hd_pairs_with_observed_ps": top_pairs({k:v for k,v in similar.items() if v}),
    }


def distribution(values):
    if not values:
        return {"samples": 0}
    values.sort()
    def percentile(q):
        x = (len(values)-1)*q
        i = int(x)
        return round(values[i] + (x-i)*(values[math.ceil(x)]-values[i]), 4)
    return dict(samples=len(values), p50=percentile(.5), p95=percentile(.95),
                p99=percentile(.99), max=values[-1],
                over_ms={str(n):sum(v>n for v in values) for n in (25,33.33,50)})


def timing(path):
    series = defaultdict(lambda: {"interval_ms": [], "gpu_ms": []})
    opener = gzip.open if path.suffix == ".gz" else open
    with opener(path, "rt", encoding="utf-8-sig", newline="") as src:
        reader = csv.DictReader(src)
        if not {"module","interval_ms"}.issubset(reader.fieldnames or ()):
            raise ValueError(f"{path.name}: нужны поля module, interval_ms")
        for row in reader:
            bucket = series[Path((row["module"] or "unknown").replace("\\","/")).name]
            for name in bucket:
                if row.get(name):
                    value = float(row[name])
                    if math.isfinite(value) and value > 0:
                        bucket[name].append(value)
    return {name:{k:distribution(v) for k,v in data.items()} for name,data in sorted(series.items())}


def main():
    cli = argparse.ArgumentParser(description="Сводка drawlist одного сеанса. Результат в JSON.")
    cli.add_argument("folders", type=Path, nargs="+", help="Каталоги со снимками *.draws.gz")
    cli.add_argument("--timing", type=Path, help="Сводка ACB Watch .csv или .csv.gz")
    args = cli.parse_args()
    try:
        for folder in args.folders:
            if not folder.is_dir():
                raise ValueError(f"Нет каталога {folder.name}")
        report = snapshots(args.folders)
        if args.timing:
            report["timing_by_module"] = timing(args.timing)
        report["notes"] = [
            "Один сеанс. Копии с тем же кадром, заголовком и строками учтены один раз. В неполных кадрах подсчитаны только сохранившиеся вызовы.",
            "Номера draw взяты из drawlist.py с нуля. Для trace9.py прибавьте 1.",
            "В новых записях выбран 0x402 (DIP, TRIANGLELIST). В старых принят DIP с кодом 0. Тип примитива для него не записан.",
            "Отбор по индексированным вызовам и маске HD. Слот s2 подсчитан отдельно. Наблюдаемый PS мог быть подменён модом.",
            "Пары ранжированы по числу разных кадров, затем вызовов. Привязка не доказывает выборку, видимость, слой, пригодность меша или связь с конкретным пикселем.",
            "Интервалы между возвратами Present и время GPU приведены отдельно в мс. Перцентили линейные, учтены положительные измерения. Пороги строгие.",
            "Архив исходной игры с модом до прототипа. По совпадению материала нельзя установить микрофриз, его причину или стоимость новой геометрии.",
        ]
    except (OSError, EOFError, ValueError, csv.Error) as exc:
        cli.error(str(exc))
    print(json.dumps(report,ensure_ascii=False,indent=2))


if __name__ == "__main__":
    main()
