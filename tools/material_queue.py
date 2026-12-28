#!/usr/bin/env python3
"""Rank exact HD pairs using adjacent bindings in recorded drawlists.

python3 -B tools/material_queue.py PAIR_FOLDER SIGNALS_JSON DRAWLIST_FOLDER NEW_JSON
The local output contains material labels. Counts estimate occurrence only.
"""
import argparse
from collections import Counter
import gzip
import hashlib
import json
import math
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SIGNALS = {"aligned_signal", "alpha", "uncertain", "invalid_normals", "insufficient", "no_shared_mip"}
BLOCKS = [
    ("character", r"^(?:cr|ce|cp|cf|ac2mp)_|character|soldier|guards?|ezio|wolfman|skin|torso|head|body|hand|hair|armour|armor|horse|plume|costume|assassin|leather"),
    ("interface", r"(?:^|_)(?:ui|hud|icon|menu|map|codex|font|signage)(?:_|$)"),
    ("vegetation", r"(?:^|_)veg|grass|tree|trunk|bark|moss|leaves|leaf|flower|plant|ivy|bush|hay|straw|vine"),
    ("fabric", r"cloth|fabric|linen|curtain|silk|cape|banner|flag|carpet|tapestry|rope|wool|drape|canvas"),
    ("water", r"water|puddle|river|seaweed|liquid|fountain|(?:^|_)wet(?:_|$)"),
    ("atlas_or_prop", r"atlas|props?|divers|mixed|(?:^|_)mix|lowres|lod|sheet|tileset|candleset"),
    ("mask_or_overlay", r"mask|opacity|decal|overlay|shadow|birdshit|coulisse|dirtpatch|grids?|grill|fence|chain|treilli|glass|window|transparent|_alpha|2sd|cutout"),
    ("art_or_detail", r"fresc|painting|portrait|statu[eary]|plaque|blason|emblem|pattern|mosaic|engrave|inscription|puzzle|treasure|tank|weapon|bullet|explosive|fake"),
]
MATERIALS = [
    ("tile", r"roof_?tiles?|tiles?_?roof|roof_?shingles?"),
    ("masonry", r"brick|briq|mason|(?:^|_)bric(?:_|$)|stone_?walls?|wall_?stone"),
    ("marble", r"marble|marbre|marmo"),
    ("stone", r"stone|rock|cobble|pietr"),
    ("wood", r"wood|timber|plank|lumber|bois"),
    ("plaster", r"stuc|plaster|rendercoat"),
    ("metal", r"metal|steel|iron|bronze|copper|brass|gold|silver"),
    ("ceramic", r"ceramic|pottery|terra_?cotta|terre_?cuite|clay|amphora"),
]
GROUND = r"ground|floor|road|paving|pavement|gravel|terrain|soil|sand|dirt|pebble|cement|concrete"
COUNTS = ("frames", "calls", "ordered_frames", "ordered_calls", "s0_s1_frames", "s0_s1_calls",
          "triangle_s0_s1_calls", "reversed_calls")


def classify(name, signal):
    """Use explicit material evidence only. Map alpha is carried through separately."""
    text = name.lower()
    if signal["review"] in {"invalid_normals", "insufficient", "no_shared_mip"}:
        return "review", signal["review"]
    if signal.get("invalid", 0) > .02:
        return "review", "invalid_normals"
    for reason, pattern in BLOCKS:
        if re.search(pattern, text):
            return "review", reason
    detected = {kind for kind, pattern in MATERIALS if re.search(pattern, text)}
    # Stone wall and brick/stone are masonry. A floor with a named material
    # uses that material. A bare door, wall, roof or vase is ambiguous.
    if "masonry" in detected:
        detected.discard("stone")
    if len(detected) > 1:
        return "review", "conflict_" + "_".join(sorted(detected))
    if detected:
        return detected.pop(), "explicit_material"
    if "roof" not in text and re.search(GROUND, text):
        return "ground", "ground_surface"
    return "review", "no_explicit_material"


PROFILES = {
    '8e294ee9':'6bd034a2', '9f798707':'d8486d16', 'a9ad9535':'c0998276',
    '3d35fdda':'54413647', '5df42f6c':'a6ad4fdb', '8737c7d1':'18164e9f',
    '0854c490':'16bc63b2', 'c28cbda0':'a1afe833', 'a3eb31cc':'d703fcff',
}

# These keys have a separate, manifest-checked height map. Eligibility only
# nominates an edge test. The worker must still confirm geometric support.
CONTOURS = {
    'f1349b86': ('678e2727', 'RMA_M_Door_01A'),
    '0567e7f1': ('aa5cbaed', 'RMA_M_Door_02A'),
    'b1ac1478': ('de07949b', 'RMA_R_TrimRich_01A'),
}


def contour_candidate(d, n, stem, signal, invalid):
    return (CONTOURS.get(d) == (n, stem) and signal == 'uncertain'
            and type(invalid) in (float, int) and 0 <= invalid <= .02)


def load_pairs(folder, signals_path):
    raw = json.loads((folder / "pairs.json").read_text(encoding="utf-8"))
    samples = json.loads(signals_path.read_text(encoding="utf-8"))["samples"]
    if raw.get("schema") != 1 or not raw.get("pairs") or not isinstance(samples, dict):
        raise ValueError("Expected pairs schema 1 and signal samples")
    items, used = {}, set()
    for pair in raw["pairs"]:
        d, n, stem = pair["diffuse"], pair["normal"], pair["stem"]
        if (not isinstance(stem, str) or not stem or d == n or d in used or n in used
                or not all(re.fullmatch(r"[a-f0-9]{8}", key) for key in (d, n))):
            raise ValueError("Invalid or repeated pair keys")
        used.update((d, n))
        sig = samples.get(d)
        if not isinstance(sig, dict) or sig.get("review") not in SIGNALS:
            raise ValueError("Missing or unrecognized surface signal")
        bad = sig.get("invalid", 0)
        if not math.isfinite(bad) or not 0 <= bad <= 1:
            raise ValueError("Invalid normal fraction")
        kind, reason = classify(stem, sig)
        xy=sig.get('correlation',[])
        if (PROFILES.get(d)==n and kind=='review' and sig['review']=='aligned_signal'
                and len(xy)==2 and xy[0]<=-.2 and xy[1]>=.2 and bad<=.02):
            kind,reason='profile','measured_relief_only'
        if d in CONTOURS:
            if kind == 'review' and contour_candidate(d, n, stem, sig['review'], sig.get('invalid')):
                kind, reason = 'contour', 'height_edge_candidate'
            elif kind != 'review':
                kind, reason = 'review', 'unverified_contour'
        items[d] = dict(diffuse=d, normal=n, stem=stem, kind=kind, reason=reason,
                        signal=sig["review"], preserve_alpha=True,
                        **dict.fromkeys(COUNTS, 0))
        if kind == 'contour':
            items[d]['invalid'] = bad
    if set(samples) != set(items):
        raise ValueError("Signals and pair collection differ")
    return items


def read_snapshot(path, lookup, observe=None):
    """HD bits are mandatory. Count a pair once per draw even if bound twice."""
    counts = Counter()
    digest = hashlib.sha256()
    previous = -1
    total = 0
    with gzip.open(path, "rt", encoding="utf-8-sig") as src:
        head = src.readline().split()
        if len(head) != 4 or head[0] != "кадр" or head[2] != "рисований":
            raise ValueError("Unknown drawlist header")
        frame, expected = int(head[1]), int(head[3])
        for line in src:
            parts = line.split()
            if not parts:
                continue
            if (len(parts) != 36 or parts[19] != "текст" or parts[7] != "ps" or parts[9] != "vs"
                    or int(parts[4], 16) != frame or not previous < int(parts[0]) < expected):
                raise ValueError("Malformed drawlist record")
            digest.update(line.encode())
            previous = int(parts[0])
            total += 1
            hd = int(parts[17], 16)
            if not 0 <= hd <= 65535:
                raise ValueError("Invalid slot mask")
            adjacent = hd & (hd >> 1)
            matched = {}
            while adjacent:
                bit = adjacent & -adjacent
                adjacent -= bit
                slot = bit.bit_length() - 1
                match = lookup.get((int(parts[20+slot], 16), int(parts[21+slot], 16)))
                if match:
                    d, ordered = match
                    flags = 1 if not ordered else 2 if slot else 6
                    matched[d] = matched.get(d, 0) | flags
            for key, flags in matched.items():
                counts[key, "calls"] += 1
                if flags & 1:
                    counts[key, "reversed_calls"] += 1
                if flags & 2:
                    counts[key, "ordered_calls"] += 1
                if flags & 4:
                    if observe is not None:
                        observe(key,int(parts[8],16),int(parts[10],16),int(parts[6],16))
                    counts[key, "s0_s1_calls"] += 1
                    if int(parts[6], 16) == 0x402:
                        counts[key, "triangle_s0_s1_calls"] += 1
    return (frame, expected, digest.digest()), counts, expected - total


def build(folder, signals, shots):
    items = load_pairs(folder, signals)
    lookup = {}
    for key, row in items.items():
        d, n = int(key, 16), int(row["normal"], 16)
        lookup[n, d] = (key, True)
        lookup[d, n] = (key, False)
    seen = set()
    duplicates = missing = partial = 0
    for path in sorted(shots.glob("*.draws.gz")):
        if not path.is_file() or path.is_symlink():
            raise ValueError("Expected regular drawlists")
        identity, counts, lost = read_snapshot(path, lookup)
        if identity in seen:
            duplicates += 1
            continue
        seen.add(identity)
        missing += lost
        partial += int(lost > 0)
        for (key, field), count in counts.items():
            items[key][field] += count
            if field in ("calls", "ordered_calls", "s0_s1_calls"):
                items[key][field[:-5] + "frames"] += 1
    if not seen:
        raise ValueError("No *.draws.gz files")
    ranked = sorted(items.values(), key=lambda x: (-x["frames"], -x["calls"], -x["ordered_frames"],
                                                   -x["ordered_calls"], x["diffuse"]))
    summary = dict(pairs=len(items), snapshots=len(seen), duplicates=duplicates,
                   partial_snapshots=partial, missing_draws=missing,
                   kinds=Counter(r["kind"] for r in ranked),
                   observed_kinds=Counter(r["kind"] for r in ranked if r["frames"]),
                   observed=sum(bool(r["frames"]) for r in ranked),
                   ordered=sum(bool(r["ordered_frames"]) for r in ranked),
                   primary=sum(bool(r["s0_s1_frames"]) for r in ranked),
                   review_reasons=Counter(r["reason"] for r in ranked if r["kind"] == "review"))
    return dict(schema=1, summary=summary, items=ranked, notes=[
        "Frames count distinct snapshots. Calls count draws with both HD keys adjacent in either order, once per pair.",
        "Ordered means normal then diffuse in adjacent slots. s0_s1 requires those specific slots. Reversed and ordered may coexist.",
        "triangle_s0_s1_calls additionally requires packed 0x402. Other counts include all draw types and legacy lists.",
        "Bindings can persist unused. Neither visible pixels nor shader reads are proven. Captures may come from different releases.",
        "Material names are heuristics. Keep alpha unchanged. Review UV, packing and normal direction before processing.",
    ])


def publish(folder, signals, shots, out):
    if (out.exists() or out.is_symlink() or any(out.resolve().is_relative_to(p.resolve())
                                               for p in (ROOT, folder, shots))):
        raise ValueError("Choose a new JSON path outside the repository and input directories")
    result = build(folder, signals, shots)
    with out.open("x", encoding="utf-8") as dst:
        json.dump(result, dst, ensure_ascii=False, indent=2, allow_nan=False)
        dst.write("\n")
    return result["summary"]


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for key in ("pairs", "signals", "snapshots", "output"):
        cli.add_argument(key, type=Path)
    a = cli.parse_args()
    try:
        stats = publish(a.pairs, a.signals, a.snapshots, a.output)
    except (OSError, EOFError, ValueError, TypeError, KeyError) as err:
        cli.error(str(err))
    print(json.dumps(stats))
