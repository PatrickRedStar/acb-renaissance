"""Summarize paired puddle and reflection draws in one local *.draws.gz directory."""
import argparse
from collections import Counter
import gzip
import json
from pathlib import Path
import zlib


TRIPLE = (0x09300EA9, 0xF0B2B110, 0xAEA32AA1)
FILM = (0x4D76BEF0, 0x8FCB8F22)  # VS, PS
CONTROL = (0xC805E012, 0xFA29A9F3)
REFLECTION = 0x5FC979A7


def draws(path):
    with gzip.open(path, "rb") as stream:
        limit = 16 << 20
        header = stream.readline(256).decode("utf-8").split()
        if len(header) != 4 or header[0::2] != ["кадр", "рисований"]:
            raise ValueError
        total, previous = int(header[3]), -1
        while raw := stream.readline(2049):
            limit -= len(raw)
            if limit < 0 or len(raw) > 2048:
                raise ValueError
            a = raw.decode("utf-8").split()
            if (len(a) != 36 or [a[i] for i in (1, 3, 7, 9, 11, 14, 19)] !=
                    ["тр", "d", "ps", "vs", "RT", "сост", "текст"]):
                raise ValueError
            number, faces = int(a[0]), int(a[2])
            if not previous < number < total or not 0 <= faces <= 0xFFFFFFFF:
                raise ValueError
            previous = number
            # a[17] marks actual texture keys. Unmarked words can be handles.
            mask = int(a[17], 16)
            slots = tuple(int(a[20+i], 16) if mask & (1 << i) else None for i in range(5))
            yield (number, faces, (int(a[10], 16), int(a[8], 16)), a[12:14], slots)


def summary(folder):
    counts = dict.fromkeys(("files", "s2", "triple_files", "triple", "adjacent",
                            "reflection", "same_rt", "s0_s4", "matched", "matched_files"), 0)
    variants = {key: {"calls": 0, "matched": 0}
                for key in ("4d76bef0/8fcb8f22", "c805e012/fa29a9f3", "other")}
    triangles = Counter()
    for path in folder.glob("*.draws.gz"):
        if (path.is_symlink() or not path.is_file() or path.stat().st_size > 16 << 20
                or counts["files"] >= 512):
            raise ValueError
        counts["files"] += 1
        before, hits = counts["triple"], counts["matched"]
        pending = None
        for number, faces, pair, rt, slots in draws(path):
            if pending:
                prev, source_faces, vs, target, variant = pending
                adjacent = number == prev + 1
                reflection = adjacent and pair == (vs, REFLECTION)
                same = reflection and target == rt
                remap = reflection and (slots[0], slots[4]) == (TRIPLE[2], TRIPLE[1])
                counts["adjacent"] += adjacent
                counts["reflection"] += reflection
                counts["same_rt"] += same
                counts["s0_s4"] += remap
                if same and remap:
                    counts["matched"] += 1
                    variant["matched"] += 1
                    triangles[f"{source_faces}->{faces}"] += 1
                pending = None
            counts["s2"] += slots[2] == TRIPLE[2]
            if slots[:3] == TRIPLE:
                counts["triple"] += 1
                key = "%08x/%08x" % pair if pair in (FILM, CONTROL) else "other"
                variants[key]["calls"] += 1
                pending = number, faces, pair[0], rt, variants[key]
        counts["triple_files"] += counts["triple"] > before
        counts["matched_files"] += counts["matched"] > hits
    if not counts["files"]:
        raise ValueError
    return dict(counts, s2_without_triple=counts["s2"] - counts["triple"],
                vs_ps=variants, triangles=triangles)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    try:
        print(json.dumps(summary(cli.parse_args().archive), sort_keys=True, indent=2))
    except (ValueError, OSError, EOFError, zlib.error):
        cli.error("Invalid, empty or oversized draw archive")
