#!/usr/bin/env python3
"""Index local HD01 headers and exact, indexed diffuse/normal pairs.

python3 -B tools/pair_index.py GFX_HD NAMES_JSON NEW_LOCAL_DIRECTORY

Only summary.json is intended for sharing. A ready pair still needs a UV,
alpha and material review. No pixels or texture payloads are read here.
"""
import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import struct

if __package__:
    from . import catalog
else:
    import catalog

ROOT = Path(__file__).resolve().parents[1]
SUFFIX = {"diffuse": "_DiffuseMap", "normal": "_NormalMap", "specular": "_SpecularMap"}


def load_names(path):
    if not path.is_file() or path.is_symlink():
        raise ValueError("Expected a regular names.json")
    raw = catalog.load_json(path)
    names = catalog.normalise(raw)
    if len(names) != len(raw):
        raise ValueError("Invalid or duplicate texture key")
    for item in names.values():
        if (not isinstance(item, list) or len(item) < 6 or not isinstance(item[0], str)
                or not isinstance(item[5], str) or not item[0]
                or any(type(n) is not int or n <= 0 for n in item[1:3])):
            raise ValueError("Expected names[key] = [label, width, height, ..., role, ...]")
    return names


def scan(folder, names):
    if not folder.is_dir() or folder.is_symlink():
        raise ValueError("Expected a local gfx_hd directory")
    items, primary, extras = [], {}, defaultdict(list)
    filenames = set()
    for path in sorted(folder.iterdir(), key=lambda p: p.name):
        name = path.name.lower()
        if not name.endswith(".tex"):
            continue
        if name in filenames or path.is_symlink() or not path.is_file():
            raise ValueError("Duplicate or nonregular texture")
        filenames.add(name)
        size = path.stat().st_size
        w, h, fmt, levels, status = catalog.header(path, size)
        match = catalog.FILE.fullmatch(name)
        prefix, key = match.groups() if match else (None, None)
        meta = names.get(key)
        if not key:
            role = "named_utility"
        elif prefix:
            role = catalog.AUX.get(prefix, "other_aux")
        else:
            role = catalog.ROLE.get(meta[5], "other_role") if meta else "unclassified"
        label = meta[0] if meta else None
        family = "ui" if role == "ui" else catalog.family(label) if label else "unknown"
        item = dict(file=path.name, key=key, role=role, family=family, label=label,
                    width=w, height=h, format=fmt, mips=levels, bytes=size, header=status,
                    source_wh=meta[1:3] if meta and not prefix else None,
                    indexed=False, input_crcs=[], ready=False, pair=None, reason="not_a_pair_role")
        if status != "ok":
            item["reason"] = status
        elif not meta and key and not prefix:
            item["reason"] = "missing_metadata"
        if prefix:
            extras[key].append(item)
        elif key:
            primary[key] = item
        items.append(item)
    if not items:
        raise ValueError("No .tex files")
    return items, primary, extras


def attach_index(path, primary):
    if not path.is_file() or path.is_symlink() or path.stat().st_size > 32 * 1024 * 1024:
        raise ValueError("Missing or oversized index.bin")
    targets, info = catalog.index_summary(path, set(primary))
    if (targets is None or info["trailing_bytes"] or not info["strictly_increasing_input_crc"]
            or info["missing_target_files"] or not info["rows"]):
        raise ValueError("Index must have sorted unique CRCs and existing targets")
    for crc, key in struct.iter_unpack("<II", path.read_bytes()):
        item = primary[f"{key:08x}"]
        item["indexed"] = True
        item["input_crcs"].append(f"{crc:08x}")
    return {k: v for k, v in info.items() if k != "missing_examples"}


def quality(row):
    if row["header"] != "ok":
        return row["header"]
    w, h = row["source_wh"]
    if row["width"] * h != row["height"] * w:
        return "source_aspect_changed"
    if not row["indexed"]:
        return "not_indexed"
    return None


def proportional(a, b):
    return a["width"] * b["height"] == a["height"] * b["width"]


def match_pairs(primary, extras):
    groups = defaultdict(lambda: defaultdict(list))
    for row in primary.values():
        suffix = SUFFIX.get(row["role"])
        if not suffix:
            continue
        label = row["label"]
        if not label.endswith(suffix) or len(label) == len(suffix):
            row["reason"] = quality(row) or "nonstandard_name"
            continue
        groups[label[:-len(suffix)]][row["role"]].append(row)
    pairs = []
    for stem, group in sorted(groups.items()):
        diffuse, normal, spec = (group[k] for k in SUFFIX)
        reason = None
        for role, candidates in (("diffuse", diffuse), ("normal", normal)):
            if len(candidates) != 1:
                reason = ("ambiguous_" if candidates else "missing_") + role
                break
        if not reason:
            d, n = diffuse[0], normal[0]
            error = quality(d) or quality(n)
            reason = "partner_" + error if error else None
            if not reason and not proportional(d, n):
                reason = "pair_aspect_mismatch"
        if reason:
            for row in diffuse + normal + spec:
                row["reason"] = quality(row) or reason
            continue
        selected = [d, n]
        if len(spec) == 1:
            s = spec[0]
            if not quality(s) and proportional(d, s):
                selected.append(s)
            else:
                s["reason"] = quality(s) or "specular_aspect_mismatch"
        elif spec:
            for s in spec:
                s["reason"] = quality(s) or "ambiguous_specular"
        for row in selected:
            row.update(ready=True, pair=d["key"], reason=None)
        pairs.append(dict(stem=stem, family=d["family"], diffuse=d["key"], normal=n["key"],
                          specular=selected[2]["key"] if len(selected) == 3 else None,
                          same_resolution=d["width"] == n["width"] and d["height"] == n["height"],
                          auxiliaries=[a["file"] for a in extras[d["key"]] if a["header"] == "ok"]))
    return pairs


def build(folder, names_path):
    names = load_names(names_path)
    items, primary, extras = scan(folder, names)
    index = attach_index(folder / "index.bin", primary)
    pairs = match_pairs(primary, extras)
    role_bytes = Counter()
    for row in items:
        role_bytes[row["role"]] += row["bytes"]
    ready = sum(r["ready"] for r in items)
    stats = dict(schema=1, files=len(items), bytes=sum(role_bytes.values()), primary=len(primary),
                 auxiliary=len(items) - len(primary), names_without_file=len(names.keys() - primary.keys()),
                 index=index, headers=Counter(r["header"] for r in items),
                 roles=Counter(r["role"] for r in items), role_bytes=role_bytes,
                 formats=Counter(r["format"] for r in items), families=Counter(r["family"] for r in items),
                 ready_files=ready, unready_files=len(items)-ready,
                 reasons=Counter(r["reason"] for r in items if not r["ready"]),
                 pairs=len(pairs), with_specular=sum(p["specular"] is not None for p in pairs),
                 with_height_w=sum(any(a["role"] == "height_w" and a["header"] == "ok"
                                       for a in extras[p["diffuse"]]) for p in pairs),
                 same_resolution=sum(p["same_resolution"] for p in pairs),
                 pair_families=Counter(p["family"] for p in pairs))
    return {"inventory": dict(schema=1, items=items), "pairs": dict(schema=1, pairs=pairs),
            "summary": stats}


def publish(folder, names_path, out):
    if out.exists() or out.is_symlink() or any(out.resolve().is_relative_to(base.resolve())
                                               for base in (ROOT, folder)):
        raise ValueError("Choose a new directory outside the repository and texture tree")
    reports = build(folder, names_path)
    out.mkdir(mode=0o700, parents=True, exist_ok=False)
    for name, report in reports.items():
        with (out / (name + ".json")).open("x", encoding="utf-8") as f:
            json.dump(report, f, ensure_ascii=False, sort_keys=True, indent=2)
            f.write("\n")
    return reports["summary"]


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("gfx_hd", type=Path)
    cli.add_argument("names", type=Path)
    cli.add_argument("out", type=Path)
    a = cli.parse_args()
    try:
        stats = publish(a.gfx_hd, a.names, a.out)
    except (OSError, ValueError, struct.error) as error:
        cli.error(str(error))
    print(json.dumps({key: stats[key] for key in ("files", "bytes", "pairs", "with_specular",
                                                    "with_height_w", "same_resolution")}))


if __name__ == "__main__":
    main()
