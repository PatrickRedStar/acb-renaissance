"""Synthetic synchronous texture loads. No game, DLL, archive service or GPU."""
import contextlib
import csv
import io
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import map_times


class MapTimes(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.ring = Path(tmp.name) / "acbw-map.bin"
        self.csv = self.ring.with_name("engine-frames.csv")
        self.data = bytearray(262208)

    def header(self, last, hz=1000000):
        struct.pack_into("<6I", self.data, 0, 0x31524253, 1, 35984, hz, last, 35798214)

    def row(self, seq, frame=91, kind="w", key=0xfc1f7b74, error=0, total=220,
            times=(15, 99, 17, 8, 12, 14, 41), begin=None, end=None):
        struct.pack_into("<16I", self.data, 64 + (seq & 4095) * 64, seq if begin is None else begin,
                         frame, 59, key, ord(kind), 40, *times, error, total, seq if end is None else end)

    def report(self, frames=False):
        self.ring.write_bytes(self.data)
        return map_times.report(self.ring, self.csv if frames else None)

    def archive(self, rows):
        with self.csv.open("w", encoding="utf-8", newline="") as stream:
            writer = csv.writer(stream)
            writer.writerow("id frame module interval_ms flags probe_ms max_gap_ms".split())
            writer.writerows(rows)

    def test_cpu_fixture_and_nontrivial_frequency(self):
        self.header(1, hz=2000000)
        self.row(1)
        r = self.report()
        self.assertEqual((r["rows"], r["errors"], r["total_ms"]), (1, 0, 0.11))
        item = r["longest"]
        self.assertEqual((item["global_frame"], item["local_frame"], item["key"]), (91, 59, "fc1f7b74"))
        self.assertEqual((item["purpose"], item["bytes_read"]), ("wall_height", 40))
        self.assertEqual(item["phases_ms"], dict(setup=0.0075, read=0.0495, create=0.0085,
                         lock=0.004, copy=0.006, unlock=0.007, log=0.0205, other=0.007))
        self.assertFalse(r["partial"])
        self.assertIsNone(r["longest_error"])

    def test_isolate_failed_requests_and_rollup_draw_frame(self):
        self.header(7)
        self.row(1, frame=90)
        self.row(2, frame=90, kind="g", key=0, total=300)
        for i in range(1, 6):
            self.row(i + 2, frame=i + 90, error=i, total=310 + i,
                     times=(1, 20 * i, 0, 0, 0, 0, 41))
        r = self.report()
        self.assertEqual(r["errors"], 5)
        self.assertEqual(r["failures"], dict.fromkeys(map_times.FAILURES[1:], 1))
        self.assertEqual(r["longest_error"]["error"], "transfer")
        self.assertEqual(r["longest"]["purpose"], "stone_grit")
        self.assertIsNone(r["longest"]["key"])
        self.assertEqual(r["phases"]["read"]["peak"]["seq"], 7)
        self.assertEqual(r["phases"]["read"]["total_ms"], 0.498)
        self.assertEqual(r["longest_draw_frame"], dict(global_frame=90, loads=2, errors=0, total_ms=0.52))

    def test_all_kinds_attach_is_not_a_draw_even_with_same_frame_id(self):
        self.header(7)
        for seq, kind in enumerate("whsfagn", 1):
            self.row(seq, kind=kind, key=0 if kind in "gn" else seq, total=900 if kind=="h" else 220)
        self.archive([(35984, 91, "gfx_roma01.dll", 18, "", 0, 1.5)])
        r = self.report(True)
        self.assertEqual(r["kinds"], dict.fromkeys("whsfagn", 1))
        self.assertEqual((r["attach_rows"], r["matched_frames"]), (1, 1))
        self.assertNotIn("engine", r["longest"])
        self.assertEqual(r["longest_draw_frame"]["loads"], 6)
        self.assertEqual(r["longest_draw_frame"]["engine"]["max_gap_ms"], 1.5)

    def test_join_only_exact_clean_unambiguous_frames(self):
        self.header(8)
        for seq in range(1, 9):
            self.row(seq, frame=seq, total=500 if seq == 1 else 220)
        m = "GFX_Roma01.dll"
        self.archive([(35984, 1, m, 30, "", 0, 1),
                      (35983, 2, m, 30, "", 0, 1),
                      (35984, 3, "other.dll", 30, "", 0, 1),
                      (35984, 4, m, 30, "dump", 0, 1),
                      (35984, 5, m, 30, "", 0.1, 1),
                      (35984, 6, m, 30, "", 0, 1),
                      (35984, 6, m, 30, "", 0, 1),
                      (35984, 7, m, "nan", "", 0, 1),
                      (35984, 59, m, 30, "", 0, 1)])
        r = self.report(True)
        self.assertEqual(r["matched_frames"], 1)
        self.assertEqual(r["longest"]["engine"]["interval_ms"], 30)
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            map_times.main([str(self.ring), "--frames", str(self.csv)])
        self.assertEqual(json.loads(out.getvalue()), r)
        for private in (str(self.ring.parent), "35798214", "35984", "other.dll", "pid"):
            self.assertNotIn(private, out.getvalue())

    def test_invalid_length_header_run_frequency_pid_reserved(self):
        for i, bad in ((0, 0x314D4253), (1, 2), (2, 0), (3, 0), (5, 0), (15, 9)):
            self.header(0)
            struct.pack_into("<I", self.data, 4 * i, bad)
            with self.subTest(field=i), self.assertRaises(ValueError):
                self.report()
        for delta in (-1, 1):
            self.data = bytearray(262208 + delta)
            self.header(1)
            with self.assertRaises(ValueError):
                self.report()

    def test_overwrite_torn_invalid_and_bounded_output(self):
        self.header(4101)
        for i in range(6, 4102):
            self.row(i, frame=i)
        self.row(7, begin=0)
        self.row(8, end=0)
        self.row(9, error=6)
        self.row(10, kind="x")
        self.row(11, kind="n", key=33)
        self.row(12, frame=0)
        self.row(13, total=205)
        self.row(4096, total=1000)
        r = self.report()
        self.assertEqual((r["overwritten"], r["torn"], r["invalid"], r["rows"]), (5, 2, 5, 4089))
        self.assertEqual(r["longest"]["seq"], 4096)
        self.assertTrue(r["partial"])
        self.assertLess(len(json.dumps(r)), 4096)

    def test_empty_and_failure_only(self):
        self.header(0)
        self.row(1, error=1)
        r = self.report()
        self.assertTrue(r["partial"])
        self.assertIsNone(r["longest"])
        self.assertIsNone(r["longest_draw_frame"])
        self.assertIsNone(r["phases"]["log"]["peak"])
        self.header(1)
        r = self.report()
        self.assertIsNone(r["longest"])
        self.assertEqual(r["longest_error"]["error"], "open")

    def test_symlink_refused(self):
        self.header(0)
        self.report()
        link = self.ring.with_name("link")
        link.symlink_to(self.ring)
        with self.assertRaises((ValueError, OSError)):
            map_times.report(link)


if __name__ == "__main__":
    unittest.main()
