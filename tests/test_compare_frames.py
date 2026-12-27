"""Small synthetic archives. No live telemetry, watcher, DLL, or game needed."""
import contextlib
import csv
import importlib.util
import io
import json
from pathlib import Path
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
SCRIPT = (HERE.parent / "tools" if HERE.name == "tests" else HERE) / "compare_frames.py"
spec = importlib.util.spec_from_file_location("compare_frames", SCRIPT)
metrics = importlib.util.module_from_spec(spec)
spec.loader.exec_module(metrics)


def frame(n, ms, **kwargs):
    row = dict.fromkeys(metrics.COLUMNS, 0)
    row.update(dict.fromkeys(metrics.OPTIONAL, None))
    row.update(id=7, frame=n, epoch=1701234567.12, module="gfx_y6.dll",
               interval_ms=ms, stage="other_cpu", flags="")
    row.update(kwargs)
    return row


class Compare(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=HERE)
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name)

    def archive(self, rows, name="a.csv"):
        path = self.path / name
        with path.open("w", newline="", encoding="utf-8") as stream:
            writer = csv.DictWriter(stream, fieldnames=metrics.COLUMNS)
            writer.writeheader()
            writer.writerows(rows)
        return path

    def summary(self, rows):
        return metrics.report([self.archive(rows)])["archives"][0]["segments"]

    def test_strict_thresholds_and_duration(self):
        s, = self.summary([frame(11, 25), frame(12, 50), frame(13, 75), frame(14, 100)])
        self.assertEqual(s["interval_ms"], {"p50": 62.5, "p95": 96.25, "p99": 99.25, "p99.9": 99.925})
        self.assertEqual(s["gt25"], dict(count=3, per_min=720))
        self.assertEqual(s["gt50"], dict(count=2, per_min=480))
        self.assertTrue(s["short"])
        self.assertEqual(s["missing"], 0)

    def test_no_mixing(self):
        p = self.archive([frame(1, 0), frame(2, 55, flags="deep|dump"),
                          frame(3, 70, probe_ms=3), frame(4, 17),
                          frame(6, 90, module="gfx_next.dll"), frame(7, 26, module="gfx_next.dll"),
                          frame(8, 44), frame(9, 59), frame(1, 13, id=8)])
        report = metrics.report([p, p])
        self.assertIsNone(report["delta_B_minus_A"])
        a, b, c, d = report["archives"][0]["segments"]
        self.assertEqual((a["diagnostic"], a["zero_intervals"], a["measured"]), (2, 1, 1))
        self.assertEqual((b["module_crossings"], b["first_gaps"]), (1, [[5, 5]]))
        self.assertEqual([x["interval_ms"]["p50"] for x in (a, b, c, d)], [17, 26, 59, 13])

    def test_diagnostic_only(self):
        s, = self.summary([frame(10, 90, flags="dump")])
        self.assertIsNone(s["interval_ms"]["p50"])
        self.assertIsNone(s["gt25"]["per_min"])
        self.assertEqual(s["seconds"], 0)

    def test_previous_upload_and_independent_gpu(self):
        s, = self.summary([frame(9, 10, upload_ms=50),
                           frame(10, 60, gpu_ms=55, stage="previous_upload", upload_ms=61),
                           frame(14, 77, stage="previous_upload"),
                           frame(15, 82, stage="before_draw", flags="thread_skips"),
                           frame(16, 62, stage="after_draw", create_tex_ms=27)])
        self.assertEqual(s["missing"], 3)
        self.assertEqual(s["gt25_cpu_stages"], {"unknown": 2, "previous_upload": 1, "after_draw": 1})
        self.assertEqual(s["gt25_observations"]["gpu_gt25"], 1)
        self.assertEqual(s["gt25_observations"]["gpu_observed"], 1)
        self.assertEqual(s["gt25_observations"]["preceding_upload_gt25"], 1)
        self.assertEqual(s["gt25_observations"]["creation_or_unlock_gt25"], 1)
        worst = s["worst_gt25"]
        self.assertEqual(worst[-1]["preceding_post"]["upload_ms"], 50)
        self.assertIsNone(worst[1]["preceding_post"])

    def test_pair(self):
        p = self.archive((frame(i, 50) for i in range(1, 1201)))
        q = self.archive((frame(i, 20, module="gfx_next.dll") for i in range(1, 3001)), "b.csv")
        diff = metrics.report([p, q])["delta_B_minus_A"]
        self.assertEqual(diff["interval_ms"]["p99.9"], -30)
        self.assertEqual(diff["gt25_per_min"], -1200)
        self.assertFalse(diff["short"])

    def test_bad_input(self):
        for rows in ([], [frame(1, "nan")], [frame(2, "inf")], [frame(2, -2)],
                     [frame(3, 1), frame(3, 3)], [frame(1, 3, flags="unknown")]):
            with self.assertRaises(ValueError):
                self.summary(rows)
        p = self.path / "private.csv"
        p.write_text("frame,interval_ms\n1,30\n")
        for path in (p, self.path / "private-missing"):
            buf = io.StringIO()
            with contextlib.redirect_stdout(buf):
                self.assertEqual(metrics.main([str(path)]), 2)
            self.assertIn("error", json.loads(buf.getvalue()))
            self.assertNotIn("private", buf.getvalue())

    def test_no_paths_or_epoch_in_output(self):
        data = self.summary([frame(1, 50, module="/private/info.dll", stage="private")])
        self.assertNotIn("private", json.dumps(data))
        self.assertNotIn("1701234567", json.dumps(data))


if __name__ == "__main__":
    unittest.main()
