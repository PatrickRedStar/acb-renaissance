#!/usr/bin/env python3
"""Compile the real map, placement, reset and submission gates with CPU mocks."""
import os
from pathlib import Path
import subprocess
import tempfile


HERE = Path(__file__).resolve().parent


def check(source):
    header = (source / "stone_d9.h").read_text()

    def span(start, stop):
        if header.count(start) != 1 or header.count(stop) != 1:
            raise ValueError(f"Check map fixture boundaries for {start}")
        pos = header.index(start)
        end = header.index(stop, pos + len(start))
        line = header.count("\n", 0, pos) + 1
        return f'#line {line} "stone_d9.h"\n' + header[pos:end]

    with tempfile.TemporaryDirectory(prefix="map-isolation-") as directory:
        work = Path(directory)
        (work / "actual.h").write_text(
            span("#define SW_SLOTS", "static int swPass(")
            + span("static int swMapRead(", "static int swSpan(")
            + span("static int swEqualInput(", "static int swBuild(")
        )
        (work / "draw.h").write_text(span("static int swDraw(", "#endif"))
        subprocess.run(
            ["clang", "-std=c11", "-O1", "-g", "-Wall", "-Wextra", "-Werror",
             "-Wno-unused-function", "-fsanitize=address,undefined",
             "-fno-sanitize-recover=all", "-I", work, "-I", source,
             HERE / "map_isolation.c", "-lm", "-o", "check"],
            cwd=work, env={**os.environ, "TMPDIR": directory}, check=True,
        )
        subprocess.run([work / "check"], cwd=work, check=True)


if __name__ == "__main__":
    check(HERE.parent / "next" / "surfaces")
