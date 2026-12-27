"""Synthetic ring snapshots and archived frame joins. No game required."""
import contextlib
import csv
import importlib.util
import io
import json
from pathlib import Path
import struct
import tempfile
import unittest


HERE = Path(__file__).resolve().parent
SCRIPT = (HERE.parent / "tools" if HERE.name == "tests" else HERE) / "mesh_times.py"
SPEC = importlib.util.spec_from_file_location("mesh_times", SCRIPT)
mesh = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(mesh)


class MeshTimes(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.ring = Path(tmp.name) / "acbw-mesh.bin"
        self.csv = Path(tmp.name) / "engine-frames.csv"

    def snapshot(self, last, run=123):
        self.data = bytearray(64 * 4097)
        struct.pack_into("<6I", self.data, 0, 0x314D4253, 1, run, 1000000, last, 35798214)

    def row(self, seq, frame=10, local=20, ticks=(10, 20, 30, 40, 50), stage=0,
            begin=None, end=None):
        struct.pack_into("<16I", self.data, 64 + (seq & 4095) * 64,
                         seq if begin is None else begin, frame, local, 0xABC123, 16, 8, 24, 35,
                         *ticks, stage, 0xFFFFFFFF, seq if end is None else end)

    def measure(self, archive=False):
        self.ring.write_bytes(self.data)
        return mesh.report(self.ring, self.csv if archive else None)

    def archive(self, rows):
        with self.csv.open("w", encoding="utf-8", newline="") as out:
            writer = csv.writer(out)
            writer.writerow("id frame module interval_ms flags probe_ms max_gap_ms".split())
            writer.writerows(rows)

    def test_header_and_length(self):
        for field, value in ((0, 42), (1, 2), (3, 0), (15, 1)):
            self.snapshot(0)
            struct.pack_into("<I", self.data, 4 * field, value)
            with self.assertRaises(ValueError):
                self.measure()
        for delta in (-1, 1):
            self.data = bytearray(64 * 4097 + delta)
            with self.assertRaises(ValueError):
                self.measure()

    def test_empty_ignores_unpublished_slots(self):
        self.snapshot(0)
        self.row(1)
        result = self.measure()
        self.assertEqual((result["rows"], result["frames"], result["errors"]), (0, 0, 0))
        self.assertIsNone(result["phases"]["face"]["max_ms"])

    def test_phases_and_frame_sums(self):
        self.snapshot(4)
        self.row(1)
        self.row(2, frame=11, ticks=(0, 0, 10, 250, 0))
        self.row(3)
        self.row(4, frame=12, stage=2, ticks=(5, 85, 0, 0, 0))
        r = self.measure()
        self.assertEqual((r["rows"], r["errors"], r["frames"], r["total_ms"]), (4, 1, 3, 0.65))
        self.assertEqual(r["phases"]["create"]["errors"], 1)
        self.assertEqual(r["phases"]["create"]["slowest"][0]["phase_ms"], 0.085)
        self.assertEqual(r["phases"]["face"]["rows"], 3)
        self.assertEqual(r["phases"]["face"]["p95_ms"], 0.25)
        self.assertEqual(r["phases"]["face"]["total_ms"], 0.33)
        chunk = r["slowest_chunks"][0]
        self.assertEqual((chunk["seq"], chunk["key"], chunk["total_ms"]), (2, "00abc123", 0.26))
        frame = r["slowest_frames"][0]
        self.assertEqual((frame["global_frame"], frame["chunks"], frame["total_ms"]), (10, 2, 0.3))
        self.assertEqual(frame["phases_ms"]["face"], 0.08)

    def test_wrap_torn_and_invalid(self):
        self.snapshot(4100)
        for seq in range(5, 4101):
            self.row(seq, frame=seq)
        self.row(6, begin=0)
        self.row(7, end=0)
        self.row(4098, begin=2, end=2)
        self.row(4099, stage=6)
        self.row(4096, ticks=(0, 1000, 0, 0, 0))
        r = self.measure()
        self.assertEqual((r["rows"], r["torn"], r["overwritten"], r["invalid"]), (4092, 3, 4, 1))
        self.assertEqual(r["slowest_chunks"][0]["seq"], 4096)
        self.assertEqual(len(r["slowest_frames"]), 5)

    def test_standalone(self):
        self.snapshot(3, run=0)
        for seq in (1, 2, 3):
            self.row(seq, frame=0, local=seq // 3 + 8)
        self.archive([(0, 8, "gfx_roma01.dll", 18, "", 0, 0)])
        r = self.measure(True)
        self.assertTrue(r["standalone"])
        self.assertEqual((r["frames"], r["matched_frames"]), (2, 0))
        self.assertEqual(r["slowest_frames"][0]["local_frame"], 8)

    def test_strict_archive_join_and_private_cli(self):
        self.snapshot(8)
        for n in range(1, 9):
            self.row(n, frame=n)
        module = "Gfx_ROMA01.DLL"
        self.archive([(123, 1, module, 25.01, "", 0, 0.123),
                      (122, 2, module, 30, "", 0, 0),
                      (123, 3, "other.dll", 30, "", 0, 0),
                      (123, 4, module, 30, "dump", 0, 0),
                      (123, 5, module, 30, "", 0.001, 0),
                      (123, 6, module, 30, "", 0, 0),
                      (123, 6, module, 31, "", 0, 0),
                      (123, 7, module, "inf", "", 0, 0),
                      (123, 20, module, 30, "", 0, 0)])
        r = self.measure(True)
        self.assertEqual(r["matched_frames"], 1)
        self.assertEqual(r["slowest_frames"][0]["engine"]["interval_ms"], 25.01)
        self.assertEqual(r["slowest_chunks"][0]["engine"]["max_gap_ms"], 0.123)
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            mesh.main([str(self.ring), "--frames", str(self.csv)])
        self.assertEqual(json.loads(output.getvalue()), r)
        for private in ("35798214", "pid", str(self.ring.parent), "other.dll"):
            self.assertNotIn(private, output.getvalue())

    def test_bad_archive_columns(self):
        self.snapshot(1)
        self.row(1)
        self.csv.write_text("frame,module\n10,gfx_roma01.dll\n", encoding="utf-8")
        with self.assertRaises(ValueError):
            self.measure(True)


if __name__ == "__main__":
    unittest.main()
