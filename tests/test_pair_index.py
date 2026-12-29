"""Small synthetic HD01 fixtures. Never opens real assets."""
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import pair_index as mod


class PairIndex(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.src = self.root / "hd"
        self.src.mkdir()
        self.out = self.root / "result"
        self.names = self.root / "names.json"
        self.labels = {}
        self.add(1, "Wood_DiffuseMap", "dif")
        self.add(2, "Wood_NormalMap", "nrm", 4, 2)
        self.index(1, 2)

    def add(self, key, label, role, w=8, h=4, prefix=""):
        name = f"{key:08x}"
        p = self.src / (prefix + name + ".tex")
        p.write_bytes(struct.pack("<4sIIII", b"HD01", w, h, 50, 1) + bytes(w*h))
        if not prefix:
            self.labels[name] = [label, w, h, 0, 0, role]
            self.names.write_text(json.dumps(self.labels))
        return p

    def index(self, *targets):
        (self.src / "index.bin").write_bytes(b"".join(
            struct.pack("<II", i, key) for i, key in enumerate(targets, 5)))

    def read(self):
        report = mod.build(self.src, self.names)
        return report["summary"], report["pairs"]["pairs"], {
            row["file"]: row for row in report["inventory"]["items"]}

    def test_exact_pair_and_optional_maps(self):
        self.add(3, "Wood_SpecularMap", "spc")
        self.add(1, "", "", prefix="w_")
        self.index(1, 2, 1, 3)
        stats, pairs, items = self.read()
        self.assertEqual((stats["files"], stats["pairs"], stats["ready_files"]), (4, 1, 3))
        self.assertEqual(pairs[0]["specular"], "00000003")
        self.assertFalse(pairs[0]["same_resolution"])
        self.assertEqual(pairs[0]["auxiliaries"], ["w_00000001.tex"])
        self.assertEqual(items["00000001.tex"]["input_crcs"], ["00000005", "00000007"])
        self.assertFalse(items["w_00000001.tex"]["indexed"])
        self.assertEqual(stats["bytes"], sum(r["bytes"] for r in items.values()))
        self.assertEqual(sum(stats["reasons"].values()), stats["unready_files"])
        self.assertEqual(stats["with_height_w"], 1)

    def test_aspect_and_source_geometry(self):
        self.add(2, "Wood_NormalMap", "nrm", 2, 4)
        stats, pairs, items = self.read()
        self.assertFalse(pairs)
        self.assertEqual(stats["reasons"]["pair_aspect_mismatch"], 2)
        self.labels["00000002"][1:3] = [4, 2]
        self.names.write_text(json.dumps(self.labels))
        self.assertEqual(self.read()[0]["reasons"]["source_aspect_changed"], 1)

    def test_unknown_ambiguous_and_missing_index(self):
        self.index(1)
        self.assertEqual(self.read()[0]["reasons"]["partner_not_indexed"], 1)
        self.add(3, "Wood_NormalMap", "nrm")
        self.index(1, 2, 3)
        self.assertEqual(self.read()[0]["reasons"]["ambiguous_normal"], 3)
        self.names.write_text("{}")
        self.assertEqual(self.read()[0]["reasons"]["missing_metadata"], 3)

    def test_bad_optional_map_and_invalid_header(self):
        self.add(3, "Wood_SpecularMap", "spc", 1, 4)
        self.index(1, 2, 3)
        self.assertIsNone(self.read()[1][0]["specular"])
        (self.src / "00000002.tex").write_bytes(b"HD01")
        stats, pairs, _ = self.read()
        self.assertFalse(pairs)
        self.assertEqual(stats["headers"]["short_header"], 1)

    def test_public_summary_and_fresh_directory(self):
        stats = mod.publish(self.src, self.names, self.out)
        self.assertEqual(json.loads((self.out / "summary.json").read_text()), stats)
        self.assertFalse(any(s in json.dumps(stats) for s in ("Wood_", "00000001", str(self.src))))
        for p in (self.out, self.src / "nested", mod.ROOT / "nested"):
            with self.assertRaises(ValueError):
                mod.publish(self.src, self.names, p)

    def test_bad_index(self):
        self.index(42)
        with self.assertRaises(ValueError):
            mod.publish(self.src, self.names, self.out)
        self.assertFalse(self.out.exists())
        (self.src / "index.bin").write_bytes(b"truncated")
        with self.assertRaises(ValueError):
            self.read()


if __name__ == "__main__":
    unittest.main()
