#!/usr/bin/env python3
"""Build isolated x86 D3D9 fixtures. Never starts Wine or the game.

Use --work for a tools/next.py output (or a new directory to build one).
Use --game for a local read-only source containing gfx_sh/ and gfx_hd/.
Use --lab for a fresh directory outside the repository and the game.
The disposable lab contains local data. Do not redistribute it.
"""
import argparse
import json
import os
from pathlib import Path
import runpy
import shutil
import struct
import subprocess
import sys
import tempfile


HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
SHADERS = {"3ca97557.vs": 417, "4d76bef0.vs": 420, "90aab900.ps": 1145, "6ee815b7.vs": 463}
MAPS = ("w_fc1f7b74.tex", "w_0ee03349.tex", "w_8cf6cf8c.tex", "w_4ca101b6.tex", "w_a9ad9535.tex", "w_f1349b86.tex",
        "w_9f798707.tex", "w_8e294ee9.tex", "w_0567e7f1.tex", "w_b1ac1478.tex",
        "w_3d35fdda.tex", "w_56fe7441.tex", "w_8737c7d1.tex", "w_99ec77c0.tex", "w_0c66edee.tex",
        "w_5df42f6c.tex", "w_c28cbda0.tex", "w_2b8ea71f.tex", "w_97e85d8b.tex", "grit.tex")
PROGRAMS = (("stone.exe", []), ("roof.exe", ["-DROOF_TEST=1"]),
            ("basestone.exe", ["-DBASESTONE_TEST=1"]), ("marble.exe", ["-DMARBLE_TEST=1"]),
            ("eaves.exe", ["-DEAVES_TEST=1"]), ("door.exe", ["-DDOOR_TEST=1"]),
            ("trim2.exe", ["-DTRIM2_TEST=1"]), ("trim1.exe", ["-DTRIM1_TEST=1"]),
            ("door2.exe", ["-DDOOR2_TEST=1"]), ("ornament.exe", ["-DORNAMENT_TEST=1"]),
            ("castle.exe", ["-DCASTLE_TEST=1"]), ("wooddoor.exe", ["-DWOODDOOR_TEST=1"]),
            ("rdoor.exe", ["-DRDOOR_TEST=1"]), ("cornice.exe", ["-DCORNICE_TEST=1"]),
            ("cornicec.exe", ["-DCORNICEC_TEST=1"]), ("deco.exe", ["-DDECO_TEST=1"]),
            ("decoc.exe", ["-DDECOC_TEST=1"]), ("fronton.exe", ["-DFRONTON_TEST=1"]),
            ("frontonc.exe", ["-DFRONTONC_TEST=1"]),
            ("rtrim.exe", ["-DRTRIM_TEST=1"]), ("rtrimc.exe", ["-DRTRIMC_TEST=1"]))


def local_data(game, lab):
    for name, words in SHADERS.items():
        src = game / "gfx_sh" / name
        if src.stat().st_size != words * 4:
            raise ValueError(f"Unexpected shader size: {name}")
        data = src.read_bytes()
        h = 2166136261
        for b in data:
            h = ((h ^ b) * 16777619) & 0xFFFFFFFF
        if h != int(src.stem, 16):
            raise ValueError(f"Unexpected shader hash: {name}")
        (lab / name).write_bytes(data)
    (lab / "gfx_hd").mkdir()
    for name in MAPS:
        src = game / "gfx_hd" / name
        with src.open("rb") as f:
            header = f.read(20)
            if (header != struct.pack("<4s4I", b"HD01", 1024, 1024, 50, 11)
                    or os.fstat(f.fileno()).st_size != 20 + sum(4**i for i in range(11))):
                raise ValueError(f"Expected 1024-square L8 texture with 11 levels: {name}")
            with (lab / "gfx_hd" / name).open("xb") as out:
                out.write(header)
                shutil.copyfileobj(f, out)


def prepare(work, game, lab):
    for path in (work, lab):
        if path.is_relative_to(ROOT) or path.is_relative_to(game):
            raise ValueError("Both work and lab must be outside the repository and game")
    if lab.is_relative_to(work) or work.is_relative_to(lab) or game.is_relative_to(lab):
        raise ValueError("Use separate directories for the build and lab")
    if lab.exists():
        raise ValueError("Choose a fresh lab directory")
    sys.path.insert(0, str(ROOT / "tools"))
    from build import FLAGS, clone_tree, plugin, sha
    from baseline import release

    if not work.exists():
        api = runpy.run_path(str(ROOT / "tools/next.py"))
        api["build"](work, api["LAYERS"])
    g = work / "gfx"
    info = json.loads((work / "dist/candidate.json").read_text())
    base = release(info["version"])
    module = "gfx_" + base["version"] + ".dll"
    if (info["source"] != base["source"] or info["files"] != base["files"]
            or sha(g / "out" / module) != base["files"][module]["sha256"]):
        raise ValueError("Reference build changed. Rebuild next first.")
    if (info["branch"] != "next" or "surfaces" not in info["layers"]
            or info["flags"] != FLAGS):
        raise ValueError("Expected a next build with the surfaces layer")
    for name in ("stone_d9.h", "stone_mesh.h", "stone_moulding.h", "stone_clay.h", "stone_budget.h","stone_tilt.h","stone_vs.h","stone_stencil.h","stone_rim.h","stone_time.h",
                 "material_time.h","material_load.h"):
        if sha(g / name) != sha(ROOT / "next/surfaces" / name):
            raise ValueError("Surface sources changed. Rebuild next first.")
    if "light" not in info["layers"]:
        raise ValueError("Full lab also requires the light layer")
    headers = ("waft.h", "waft_code.h", "waft_math.h", "post_state.h")
    with tempfile.TemporaryDirectory(dir=work) as tmp:
        expected = ROOT / "next/light"
        if info.get("sweep"):
            for name in headers:
                shutil.copyfile(expected / name, Path(tmp) / name)
            runpy.run_path(str(expected / "sweep_apply.py"))["apply"](Path(tmp))
            expected = Path(tmp)
            headers += ("wf_sweep.h",)
        for name in headers:
            if (g / name).is_symlink() or sha(g / name) != sha(expected / name):
                raise ValueError("Atmosphere sources changed. Rebuild next first.")
    for layer, headers in (("paving", ("paving_d9.h", "paving_shader.h", "rp_observe.h")), ("pools", ("pool_gate.h","pools.h","film_d9.h"))):
        for name in headers:
            if layer in info["layers"] and sha(g / name) != sha(ROOT / "next" / layer / name):
                raise ValueError(f"{layer} sources changed. Rebuild next first.")
    if "pools" in info["layers"]:
        film=runpy.run_path(str(ROOT/'next/pools/apply.py'))
        # by hash: the reach layer recompiles WetP afterwards, so the variant can no longer be rebuilt from this folder
        import hashlib
        if hashlib.sha256(film['code']((g/'film_code.h').read_text(),'FilmP')).hexdigest()!=film['FILM']:
            raise ValueError("Reflection shader changed. Rebuild next first.")
    script = (ROOT / "upstream/gfx/plug.sh").read_text()
    if "vitals" in info["layers"]:      # this layer adds imports to the script
        for name, old, new in runpy.run_path(str(ROOT / "next/vitals/apply.py"))["EDITS"]:
            if name == "plug.sh": script = script.replace(old, new)
    if (g / "plug.sh").read_text() != script:
        raise ValueError("Unexpected plugin build script")
    lab.mkdir(mode=0o700,parents=True)
    local_data(game, lab)
    runpy.run_path(str(HERE/'test_lineage.py'))['check'](g,game/'gfx_sh')
    runpy.run_path(str(HERE/'test_basis.py'))['check'](lab)
    with tempfile.TemporaryDirectory(dir=lab) as tmp:
        checker=Path(tmp)/"profiles"
        subprocess.run(["clang","-std=c11","-O1","-Wall","-Wextra","-Werror","-Wno-unused-function",
                        "-fsanitize=address,undefined","-fno-sanitize-recover=all",
                        HERE/"profiles.c","-lm","-o",checker],check=True)
        subprocess.run([checker,lab/"gfx_hd"],check=True)
        subprocess.run(["clang","-std=c11","-O1","-Wall","-Wextra","-Werror","-Wno-unused-function",
                        "-fsanitize=address,undefined","-fno-sanitize-recover=all",
                        HERE/"panels.c","-lm","-o",checker],check=True)
        with (lab/'panels.jsonl').open('x') as out:
            subprocess.run([checker,lab/"gfx_hd"],check=True,stdout=out)
        for stem, args in (("cornice", ["fronton"]), ("front_angles", ["4"]),
                           ("cornice", ["rtrim"]), ("front_angles", ["4","rtrim"])):
            subprocess.run(["clang","-std=c11","-O1","-Wall","-Wextra","-Werror","-Wno-unused-function",
                            "-fsanitize=address,undefined","-fno-sanitize-recover=all",
                            HERE/(stem+".c"),"-lm","-o",checker],check=True)
            result=("rtrim_"+stem) if args[-1]=="rtrim" else stem
            with (lab/(result+".txt")).open("x") as out:
                subprocess.run([checker,lab/"gfx_hd",*args],check=True,stdout=out)
    # Keep the instrumented symbol out of both release modules. build.plugin()
    # writes all of its intermediates into this private temporary tree.
    with tempfile.TemporaryDirectory(dir=lab) as tmp:
        copy = clone_tree(Path(tmp) / "build")
        for src in g.glob("*.h"):
            shutil.copyfile(src, copy / src.name)
        (copy / "blades.c").write_text((g / "blades.c").read_text() + "\n" +
                                      (HERE / "bridge.c").read_text())
        text = (g / "plug.sh").read_text()
        exports = r"EXPORTS\nAttach\n"
        if text.count(exports) != 1:
            raise ValueError("Missing or ambiguous export list in plug.sh")
        (copy / "plug.sh").write_text(text.replace(exports, exports + r"TestStoneWall\n"))
        dll = plugin(copy, "gfx_lab", flags=info["flags"])
        pe = subprocess.check_output(["i686-w64-mingw32-objdump", "-p", dll], text=True)
        if not any(row.strip().endswith(" TestStoneWall") for row in pe.splitlines()):
            raise ValueError("Missing TestStoneWall export")
        shutil.copyfile(dll, lab / dll.name)
    for exe, defines in PROGRAMS:
        subprocess.run(["i686-w64-mingw32-gcc", "-O2", "-Wall", "-Werror", "-msse2",
                        "-mfpmath=sse", "-static", *defines, HERE / "stone.c",
                        HERE / "adapter.c", "-ld3d9", "-luser32", "-o", lab / exe], check=True)
    # The atmosphere fixture must include the same headers as this build.
    with tempfile.TemporaryDirectory(dir=work) as tmp:
        source = (HERE / "atmos.c").read_text()
        anchor = '#include "../next/light/waft.h"'
        if source.count(anchor) != 1:
            raise ValueError("Review atmosphere fixture")
        path = Path(tmp) / "atmos.c"
        path.write_text(source.replace(anchor, '#include "waft.h"'))
        subprocess.run(["i686-w64-mingw32-gcc", "-O2", "-Wall", "-Werror", "-msse2",
                        "-mfpmath=sse", "-static", "-I", g, path,
                        "-ld3d9", "-luser32", "-o", lab / "atmos.exe"], check=True)
    if "paving" not in info["layers"]:
        raise ValueError("Full lab also requires the paving layer")
    fragments=runpy.run_path(str(HERE / "test_paving.py"))
    with tempfile.TemporaryDirectory(dir=work) as t:
        temp=Path(t)
        fragments["compile_fragments"](temp,[str(game / "gfx_sh/11120388.ps")])
        for name in ("wide.ps","soft.ps","test.ps","test.vs"):
            shutil.copyfile(temp / name, lab / name)
    subprocess.run(["i686-w64-mingw32-gcc", "-O2", "-Wall", "-Werror", "-msse2",
                    "-mfpmath=sse", "-static", HERE / "paving_gpu.c", "-ld3d9", "-luser32",
                    "-o",lab / "paving.exe"], check=True)
    if "dressing" not in info["layers"] or sha(g / "dressing.h") != sha(ROOT / "next/dressing/dressing.h"):
        raise ValueError("Full lab needs a fresh dressing layer")
    subprocess.run(["i686-w64-mingw32-gcc", "-O2", "-Wall", "-Werror", "-msse2",
                    "-mfpmath=sse", "-static", HERE / "dressing_gpu.c", "-ld3d9", "-luser32",
                    "-o",lab / "dressing.exe"], check=True)
    for name in ("run.sh","launch.sh"):
        shutil.copy(HERE / name, lab / name)
    suite = runpy.run_path(str(HERE / "lab_suite.py"))
    info = suite["snapshot"](lab, work / "dist")
    (lab / "lab-build.json").write_text(json.dumps(info, indent=2))
    print("Built", ", ".join(suite["FIXTURES"]), "without starting the runtime.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("game", "lab", "work"):
        parser.add_argument("--" + option, type=Path, required=True)
    options = parser.parse_args()
    try:
        prepare(options.work.resolve(), options.game.resolve(strict=True), options.lab.resolve())
    except (OSError,ValueError,subprocess.CalledProcessError) as exc:
        parser.error(str(exc))
