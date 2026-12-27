"""Synthetic pairs, signal summaries and tiny compressed drawlists."""
from pathlib import Path
import gzip
import json
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import material_queue as queue


class SemanticRules(unittest.TestCase):
    def test_explicit_and_ambiguous_names(self):
        names = {
            "Roof_Tiles": "tile", "Ground_Tiles": "ground", "StoneWall": "masonry",
            "Brick": "masonry", "Wall_Stone": "masonry", "WoodDoor": "wood",
            "Ground_Marble": "marble", "PavingStone": "stone", "Stuc": "plaster",
            "MetalRoof": "metal", "Ceramic": "ceramic",
        }
        for stem, expected in names.items():
            with self.subTest(stem=stem):
                self.assertEqual(queue.classify(stem, {"review": "alpha"})[0], expected)
        for stem in ["CR_G_Wood", "ClothMetal", "GEN_Water_Stone", "Leaf_Rock", "UI_Stone",
                     "PropsDivers_Metal", "GrassGround", "Roof_Dirt", "Door", "Trim", "Wood_Metal",
                     "Brick_Stuc", "Atlas_Wood", "Stone_Mask", "Window_Marble", "Vase"]:
            with self.subTest(stem=stem):
                self.assertEqual(queue.classify(stem, {"review": "aligned_signal"})[0], "review")

    def test_signal_risks(self):
        for signal in ({"review": "no_shared_mip"}, {"review": "invalid_normals"},
                       {"review": "alpha", "invalid": 0.03}, {"review": "insufficient"}):
            self.assertEqual(queue.classify("Roof_Tiles", signal)[0], "review")


class QueueTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.folder = self.root / "pairs"
        self.shots = self.root / "shots"
        self.folder.mkdir()
        self.shots.mkdir()
        self.signals = self.root / "signals.json"
        pairs = [dict(diffuse="00000001", normal="00000002", stem="Door"),
                 dict(diffuse="00000003", normal="00000004", stem="Roof_Tiles"),
                 dict(diffuse="00000005", normal="00000006", stem="Metal")]
        (self.folder / "pairs.json").write_text(json.dumps(dict(schema=1, pairs=pairs)))
        samples = {p["diffuse"]: dict(review="uncertain") for p in pairs}
        self.signals.write_text(json.dumps(dict(samples=samples)))

    def snapshot(self, frame, rows, copy=""):
        f = self.shots / f"{frame}{copy}.draws.gz"
        with gzip.open(f, "wt", encoding="utf-8") as dst:
            print("кадр", frame, "рисований", len(rows), file=dst)
            for i, (keys, mask, kind) in enumerate(rows):
                slots = " ".join(str(n) for n in keys+[0]*(16-len(keys)))
                print(f"{i} тр 90 d {frame:x} 7 {kind:x} ps aa vs bb RT 1 800x600 сост 15 0 "
                      f"{mask:x} 0 текст {slots}", file=dst)

    def test_exact_contours_only(self):
        cases = [
            ('f1349b86', '678e2727', 'RMA_M_Door_01A'),
            ('0567e7f1', 'aa5cbaed', 'RMA_M_Door_02A'),
            ('b1ac1478', 'de07949b', 'RMA_R_TrimRich_01A'),
        ]
        self.assertEqual(queue.CONTOURS, {d: (n, stem) for d, n, stem in cases})

        def row(d, n, stem, review='uncertain', invalid=.02):
            pair = dict(diffuse=d, normal=n, stem=stem)
            sample = dict(review=review)
            if invalid is not None:
                sample['invalid'] = invalid
            (self.folder / 'pairs.json').write_text(json.dumps(dict(schema=1, pairs=[pair])))
            self.signals.write_text(json.dumps(dict(samples={d: sample})))
            return queue.load_pairs(self.folder, self.signals)[d]

        for d, n, stem in cases:
            with self.subTest(diffuse=d):
                accepted = row(d, n, stem)
                self.assertEqual((accepted['kind'], accepted['invalid']), ('contour', .02))
                self.assertTrue(accepted['preserve_alpha'])
                for args in [(d, 'deadbeef', stem), ('deadbeef', n, stem),
                             (d, n, stem.lower()), (d, n, 'WoodDoor'),
                             (d, n, stem, 'uncertain', .020001),
                             (d, n, stem, 'uncertain', None),
                             (d, n, stem, 'uncertain', False)]:
                    self.assertEqual(row(*args)['kind'], 'review')
                for review in queue.SIGNALS - {'uncertain'}:
                    self.assertEqual(row(d, n, stem, review)['kind'], 'review')

    def test_order_and_duplicates(self):
        rows = [([2, 1, 2, 1], 15, 0x402), ([1, 2], 3, 0x401),
                ([4, 3], 1, 0x402), ([4, 0, 3], 5, 0x402),
                ([0]*14 + [4, 3], 0xc000, 0x402)]
        self.snapshot(1, rows)
        self.snapshot(1, rows, "-copy")
        self.snapshot(2, [([4, 3], 3, 0)])
        data = queue.build(self.folder, self.signals, self.shots)
        self.assertEqual(data["summary"]["duplicates"], 1)
        tile, door, metal = data["items"]
        self.assertEqual((tile["kind"], tile["frames"], tile["calls"]), ("tile", 2, 2))
        self.assertEqual((tile["ordered_calls"], tile["s0_s1_calls"], tile["triangle_s0_s1_calls"]), (2, 1, 0))
        self.assertEqual((door["frames"], door["calls"], door["ordered_calls"]), (1, 2, 1))
        self.assertEqual((door["ordered_frames"], door["s0_s1_frames"], door["triangle_s0_s1_calls"]), (1, 1, 1))
        self.assertEqual((door["reversed_calls"], metal["frames"]), (2, 0))

    def test_refuse_missing_signals_or_existing_destination(self):
        self.snapshot(1, [([1, 2], 3, 0x402)])
        for out in (self.signals, self.shots / "result.json", queue.ROOT / "result.json"):
            with self.assertRaises(ValueError):
                queue.publish(self.folder, self.signals, self.shots, out)
        self.signals.write_text('{"samples":{}}')
        with self.assertRaises(ValueError):
            queue.build(self.folder, self.signals, self.shots)


if __name__ == "__main__":
    unittest.main()
