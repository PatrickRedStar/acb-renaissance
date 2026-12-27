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
        self.folder = Path(tmp.name)
        self.index = self.folder / "mesh-index.jsonl"
        self.parts = []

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

    def save_index(self):
        self.index.write_text("".join(json.dumps(p) + "\n" for p in self.parts), encoding="utf-8")

    def part(self, segment=1, **overrides):
        name = f"acbw-mesh-{len(self.parts) + 1:06d}.bin"
        _, _, run, _, last = struct.unpack_from("<5I", self.data)
        first = max(1, last - 4095)
        previous = self.parts[-1] if self.parts else {}
        after = previous["last"] if previous.get("segment") == segment else 0
        begin = max(first, after + 1)
        entry = dict(segment=segment, file=name, run_id=run, first=first, first_new=begin,
                     last=last, overlap=begin - first, missing=max(0, first - after - 1),
                     rows=last - begin + 1, torn=0, prestart=0, invalid=0)
        entry.update(overrides)
        self.parts.append(entry)
        self.save_index()
        path = self.folder / name
        path.write_bytes(self.data)
        return path

    def two_parts(self):
        self.snapshot(2)
        self.row(1, frame=9)
        self.row(2)
        self.part()
        struct.pack_into("<I", self.data, 16, 4)
        self.row(3, local=21)
        self.row(4)
        return self.part()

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

    def test_auto_join_overlap_and_cross_snapshot_frame(self):
        self.two_parts()
        self.snapshot(1, run=124)
        struct.pack_into("<I", self.data, 12, 2000000)
        self.row(1)
        self.part(segment=2)
        self.archive([(run, frame, "GFX_Roma01.dll", ms, "", 0, 0) for run, frame, ms in
                      ((123, 9, 20), (123, 10, 25), (124, 10, 30))])
        r = mesh.report(self.folder)
        self.assertEqual((r["rows"], r["overlap"], r["snapshots"]), (5, 2, 3))
        self.assertEqual((r["frames"], r["matched_frames"], r["total_ms"]), (3, 3, 0.675))
        self.assertEqual([p["frames"] for p in r["segments"]], [2, 1])
        self.assertEqual([p["matched_frames"] for p in r["segments"]], [2, 1])
        self.assertEqual(r["phases"]["face"]["total_ms"], 0.18)
        self.assertFalse(r["partial"])
        slow, _, fast = r["slowest_frames"]
        self.assertEqual((slow["global_frame"], slow["segment"], slow["chunks"]), (10, 1, 3))
        self.assertEqual((slow["total_ms"], slow["engine"]["interval_ms"]), (0.45, 25))
        self.assertEqual((fast["total_ms"], fast["engine"]["interval_ms"]), (0.075, 30))
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            mesh.main([str(self.folder)])
        self.assertEqual(json.loads(output.getvalue()), r)
        for secret in (str(self.folder), "35798214", "pid"):
            self.assertNotIn(secret, output.getvalue())

    def test_gaps_prestart_invalid_and_torn_are_partial(self):
        self.snapshot(4100)
        for n in range(6, 4101):
            self.row(n)
        self.row(7, end=0)
        self.row(8, stage=6)
        self.part(rows=4093, prestart=1, torn=1, invalid=1)
        r = mesh.report(self.folder)
        self.assertEqual((r["rows"], r["missing"], r["overwritten"]), (4093, 4, 4))
        self.assertEqual((r["prestart"], r["invalid"], r["torn"]), (1, 1, 1))
        self.assertTrue(r["partial"])
        self.assertTrue(r["slowest_frames"][0]["partial"])

    def test_same_run_number_different_sessions_not_joined(self):
        self.snapshot(1)
        self.row(1)
        self.part()
        struct.pack_into("<I", self.data, 20, 200)
        self.part(segment=3)
        self.archive([(123, 10, "gfx_roma01.dll", 20, "", 0, 0)])
        r = mesh.report(self.folder)
        self.assertEqual((r["frames"], r["matched_frames"]), (2, 0))

    def test_empty_incomplete_and_abandoned_snapshots(self):
        self.index.touch()
        with self.assertRaises(ValueError):
            mesh.report(self.folder)
        self.snapshot(1)
        self.part(rows=0, torn=1)
        with self.assertRaises(ValueError):
            mesh.report(self.folder)
        self.row(2)
        struct.pack_into("<I", self.data, 16, 2)
        self.part()
        self.parts.pop()
        self.save_index()
        with self.assertRaises(ValueError):
            mesh.report(self.folder)
        self.index.write_text('{"file":', encoding="utf-8")
        with self.assertRaises(ValueError):
            mesh.report(self.folder)

    def test_reject_inconsistent_and_unsafe_index(self):
        snap = self.two_parts()
        original = self.parts[-1].copy()
        for key, value in (("segment", 0), ("run_id", 124), ("first", 2), ("first_new", 2),
                           ("last", 5), ("overlap", 1), ("missing", 1), ("rows", 3),
                           ("prestart", 1), ("invalid", True), ("file", "../other.bin"),
                           ("file", str(snap)), ("file", self.parts[0]["file"])):
            with self.subTest(key=key, value=value):
                self.parts[-1] = dict(original, **{key: value})
                self.save_index()
                with self.assertRaises(ValueError):
                    mesh.report(self.folder)
        self.parts[-1] = original
        self.save_index()
        (self.folder / "mesh-status.json").write_text('{"schema":1,"snapshots":1}')
        with self.assertRaises(ValueError):
            mesh.report(self.folder)

    def test_reject_changed_clock_run_sequence_and_overlap(self):
        snap = self.two_parts()
        baseline = snap.read_bytes()
        for offset, value in ((8, 999), (12, 2000000), (16, 3), (20, 888),
                              (128 + 32, 900), (256, 1)):
            data = bytearray(baseline)
            struct.pack_into("<I", data, offset, value)
            snap.write_bytes(data)
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                mesh.report(self.folder)

    def test_reject_links_or_missing_files(self):
        snap = self.two_parts()
        self.archive([(123, 10, "gfx_roma01.dll", 20, "", 0, 0)])
        for item in (snap, self.index, self.csv):
            tmp = item.rename(self.folder / "other")
            item.symlink_to(tmp)
            with self.assertRaises((ValueError, OSError)):
                mesh.report(self.folder)
            item.unlink()
            tmp.rename(item)
        snap.unlink()
        with self.assertRaises((ValueError, OSError)):
            mesh.report(self.folder)


if __name__ == "__main__":
    unittest.main()
