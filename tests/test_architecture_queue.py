"""Metadata-only fixtures for the separate, offline architecture queue."""
import contextlib
import io
import json
from pathlib import Path
import runpy
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
ARCH = runpy.run_path(str(ROOT / "tools/architecture_queue.py"))
BUNDLE = runpy.run_path(str(ROOT / "tools/material_bundle.py"))


class Architecture(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name)
        self.folder = self.base / "pairs"
        self.folder.mkdir()
        self.queue = self.base / "review.json"
        self.signals = self.base / "signals.json"
        self.batch = self.base / "batch.json"
        self.walls = self.base / "wall_keys.h"
        self.args = (self.queue, self.folder, self.signals, self.batch, self.walls)
        self.rows, self.pairs, self.maps, self.samples = [], [], [], {}
        self.used, self.flags = [], []

    def add(self, stem="LGS301_Trim_01", corr=(-.4, .4), bad=0):
        k = len(self.rows) * 2 + 1
        d, n = f"{k:08x}", f"{k+1:08x}"
        self.rows.append(dict(diffuse=d, normal=n, stem=stem, signal="aligned_signal",
                              kind="review", reason="no_explicit_material", preserve_alpha=True,
                              **dict.fromkeys(ARCH["QUEUE"]["COUNTS"], 0)))
        self.pairs.append(dict(diffuse=d, normal=n, stem=stem, same_resolution=True,
                               auxiliaries=["w_"+d+".tex"], specular=None))
        common = dict(indexed=True, ready=True, pair=d, header="ok", width=1024, height=1024, mips=11)
        self.maps.extend([
            dict(common, file=d+".tex", key=d, role="diffuse", label=stem+"_DiffuseMap",
                 format="DXT1", bytes=699084),
            dict(common, file=n+".tex", key=n, role="normal", label=stem+"_NormalMap",
                 format="DXT5", bytes=1398148),
            dict(common, file="w_"+d+".tex", key=d, role="height_w", format="L8",
                 label=stem+"_DiffuseMap", indexed=False, ready=False),
        ])
        self.samples[d] = dict(review="aligned_signal", packing="DXT5", invalid=bad,
                               alpha_range=[255, 255], high_alpha=1., correlation=corr,
                               wh=[128, 128], mips=[3, 3])
        self.flags.append("{ 0x"+d+", 100, 0, 1 }")
        return d

    def save(self):
        for path, data in (
                (self.queue, dict(schema=1, items=self.rows)),
                (self.folder/"pairs.json", dict(schema=1, pairs=self.pairs)),
                (self.folder/"inventory.json", dict(schema=1, items=self.maps)),
                (self.signals, dict(samples=self.samples)),
                (self.batch, dict(schema=1, selected=len(self.used), items=self.used))):
            path.write_text(json.dumps(data))
        self.walls.write_text(", ".join(self.flags))

    def result(self):
        self.save()
        return ARCH["build"](*self.args)

    def test_priority_and_production_compatibility(self):
        ordinary = self.add(corr=(-.2, .2), bad=.02)
        priority = self.add("RMA_A_Arche_01A")
        third = self.add("LGS_GEN_Column_01_Old", bad=.001)
        result = self.result()
        self.assertTrue(result["lab_only"])
        self.assertFalse(result["approved_for_game"])
        self.assertEqual(result["summary"], dict(pairs=3, files=6, observed=0, priority=1,
                                                  bytes=3*(699084+1398148)))
        self.assertEqual([r["diffuse"] for r in result["items"]], [priority, ordinary, third])
        self.assertEqual(ARCH["BATCH"]["select"](result), result["pairs"])
        self.assertTrue(all(r["kind"] == "profile" and r["source_kind"] == "review"
                            and not r["shader_confirmed"] for r in result["items"]))
        self.assertTrue(all(r["kind"] == "review" for r in json.loads(self.queue.read_text())["items"]))

    def test_ineligible_metadata(self):
        for stem in ("RMA_A_Door_01A", "HUD_Trim_01", "LGS301_Trim_01_Face",
                     "LGS301_Fabric_Trim_01", "RMA_A_Quest_Trim_01A", "AC2_FIR_Lion_Trim_01A"):
            self.add(stem)
        self.add(corr=(.45, -.45))
        self.add(corr=(-.1999, .8))
        self.add(bad=.0201)
        for field, value in (("alpha_range", [0, 255]), ("mips", [2, 3]), ("packing", "DXT1")):
            d = self.add()
            self.samples[d][field] = value
        self.add()
        self.rows[-1]["normal"] = "abababab"
        self.add()
        self.rows[-1]["frames"] = 1
        self.add()
        self.maps[-1]["format"] = "DXT1"
        self.add()
        self.maps[-2]["pair"] = "00000000"
        self.add()
        self.maps[-3]["indexed"] = False
        self.add()
        self.pairs[-1]["specular"] = "unused"
        self.add()
        self.flags[-1] = self.flags[-1].replace(", 1 }", ", 3 }")
        self.add()
        self.used.append(self.rows[-1])
        self.assertEqual(self.result()["items"], [])

    def test_duplicate_keys(self):
        self.add()
        self.flags *= 2
        with self.assertRaises(ValueError):
            self.result()
        self.flags.pop()
        self.maps.append(self.maps[0])
        with self.assertRaises(ValueError):
            self.result()

    def test_lab_only_cannot_enter_release(self):
        source = self.base / "batch"
        source.mkdir()
        (source / "batch.json").write_text(json.dumps({"lab_only": True}))
        dest=self.base / "bundle"
        with self.assertRaisesRegex(ValueError, "Lab profiles"):
            BUNDLE["build"](source, self.base/"qc", self.base/"proxy", dest)
        self.assertFalse(dest.exists())

    def test_export_is_exclusive(self):
        self.add()
        self.save()
        dest = self.base / "output" / "lab.json"
        args = list(map(str, (*self.args, dest)))
        with contextlib.redirect_stdout(io.StringIO()):
            ARCH["main"](args)
        saved = dest.read_bytes()
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            ARCH["main"](args)
        self.assertEqual(dest.read_bytes(), saved)


if __name__ == "__main__":
    unittest.main()
