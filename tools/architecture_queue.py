#!/usr/bin/env python3
"""Export an offline relief-profile queue for unobserved architectural pairs.

python3 -I -B tools/architecture_queue.py QUEUE PAIRS_DIR SIGNALS BATCH WALL_KEYS OUT
The export nominates samples for the lab. Actual shader use and transparency
across the full mip chain have not been established.
"""
import argparse
import json
import math
from pathlib import Path
import re
import runpy


ROOT = Path(__file__).resolve().parents[1]
QUEUE = runpy.run_path(str(ROOT / "tools/material_queue.py"))
BATCH = runpy.run_path(str(ROOT / "tools/material_batch.py"))
NAMES = re.compile(
    r"(?:LGS(?:[0-9]{3}|_GEN)|RMA_(?:CS|A|Tr)|AC2_(?:LGS02|VEN|Fir|FIR|LGS_Church_Generic))_"
    r"(?:Trims?|Pillar_Trims|Trim_(?:Pillar|Linteau|White)|Column|Arche)_[0-9]{2}[aA]?(?:_Old)?"
)
WALL = re.compile(r"\{\s*0x([a-f0-9]{8}),\s*\d+,\s*-?\d+,\s*(\d+)\s*\}")


def index(rows, field):
    result = {r[field]: r for r in rows}
    if len(result) != len(rows):
        raise ValueError("Repeated metadata key")
    return result


def matches(row, **expected):
    return all(k in row and type(row[k]) is type(v) and row[k] == v for k, v in expected.items())


def candidate(row, pair, sig, inventory):
    d, n, stem = row["diffuse"], row["normal"], row["stem"]
    if not NAMES.fullmatch(stem) or not matches(
            pair, normal=n, stem=stem, same_resolution=True, specular=None, auxiliaries=["w_"+d+".tex"]):
        return None
    c, normal, height = (inventory.get(key+".tex", {}) for key in (d, n, "w_"+d))
    w, h = c.get("width"), c.get("height")
    if any(type(x) is not int or not 512 <= x <= 4096 or x & (x-1) for x in (w, h)):
        return None
    levels = max(w, h).bit_length()
    common = dict(header="ok", width=w, height=h, mips=levels, indexed=True, ready=True, pair=d)
    if not (matches(c, **common, key=d, role="diffuse", format="DXT1", label=stem+"_DiffuseMap")
            and matches(normal, **common, key=n, role="normal", format="DXT5", label=stem+"_NormalMap")
            and matches(height, key=d, header="ok", role="height_w", format="L8", width=1024,
                        height=1024, mips=11, label=stem+"_DiffuseMap")):
        return None
    mip = levels - 8
    if not matches(sig, review="aligned_signal", packing="DXT5", alpha_range=[255, 255],
                   wh=[w >> mip, h >> mip], mips=[mip, mip]) or sig.get("high_alpha") != 1:
        return None
    xy, bad = sig.get("correlation"), sig.get("invalid")
    if (not isinstance(xy, list) or len(xy) != 2 or not all(
            type(v) in (float, int) and math.isfinite(v) for v in [*xy, bad])
            or not (-1 <= xy[0] <= -.2 and .2 <= xy[1] <= 1 and 0 <= bad <= .02)):
        return None
    first = bad == 0 and min(-xy[0], xy[1]) >= .4
    return dict(diffuse=d, normal=n, stem=stem, kind="profile", source_kind="review",
                frames=0, calls=0, preserve_alpha=True, shader_confirmed=False,
                priority=first, correlation=xy, invalid=bad, sample_mip=mip,
                bytes=c["bytes"] + normal["bytes"])


def build(queue, folder, signals, batch, walls):
    def read(path):
        return json.loads(path.read_text(encoding="utf-8"))
    source, prior = read(queue), read(batch)
    inv = read(folder / "inventory.json")
    if (source["schema"] != 1 or prior["schema"] != 1 or inv["schema"] != 1
            or len(prior["items"]) != prior["selected"]):
        raise ValueError("Incomplete metadata")
    used = {r[k] for r in prior["items"] for k in ("diffuse", "normal")}
    inventory = index(inv["items"], "file")
    samples = read(signals)["samples"]
    pairs = index(read(folder / "pairs.json")["pairs"], "diffuse")
    rows = index(source["items"], "diffuse")
    verified = QUEUE["load_pairs"](folder, signals)
    if rows.keys() != verified.keys():
        raise ValueError("Queue and pair index do not match")
    keys = WALL.findall(walls.read_text(encoding="utf-8"))
    flags = dict(keys)
    if not keys or len(flags) != len(keys):
        raise ValueError("Missing or repeated wall keys")
    selected = []
    for d, r in rows.items():
        if flags.get(d) != "1" or {d, r["normal"]} & used:
            continue
        if not matches(r, normal=verified[d]["normal"], stem=verified[d]["stem"],
                       kind="review", reason="no_explicit_material", signal="aligned_signal",
                       preserve_alpha=True, **dict.fromkeys(QUEUE["COUNTS"], 0)):
            continue
        if not matches(verified[d], kind="review", reason="no_explicit_material"):
            continue
        item = candidate(r, pairs[d], samples[d], inventory)
        if item:
            selected.append(item)
    selected.sort(key=lambda i: (not i["priority"], i["diffuse"]))
    tasks = BATCH["select"]({"items": selected})
    return dict(schema=1, lab_only=True, approved_for_game=False, items=selected, pairs=tasks,
                summary=dict(pairs=len(tasks), files=2*len(tasks), observed=0,
                             priority=sum(i["priority"] for i in selected),
                             bytes=sum(i["bytes"] for i in selected)))


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ("queue", "pairs_dir", "signals", "batch", "wall_keys", "out"):
        cli.add_argument(name, type=Path)
    a = cli.parse_args(argv)
    try:
        parent = a.out.resolve().parent
        if (parent.is_relative_to(ROOT) or parent.is_relative_to(a.pairs_dir.resolve())
                or any((p / ".git").exists() for p in (parent, *parent.parents))):
            raise ValueError("Use a new private export outside the repository and pair index")
        doc = build(a.queue, a.pairs_dir, a.signals, a.batch, a.wall_keys)
        data = json.dumps(doc, allow_nan=False, indent=2)
        a.out.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
        with a.out.open("x", encoding="utf-8") as out:
            out.write(data+"\n")
    except (OSError, ValueError, TypeError, KeyError) as exc:
        cli.error(str(exc))
    print(json.dumps(doc["summary"]))


if __name__ == "__main__":
    main()
