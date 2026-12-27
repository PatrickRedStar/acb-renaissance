"""Synthetic, synchronous capture tests. No window, live worker or graphics device."""
import json
import os
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "diagnostics"))
import engine_archive
import map_archive as maps
from d3d9 import trace9
from report import render


class MapArchiveTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        self.out = root / "capture"
        self.out.mkdir()
        self.engine = root / "acbw.bin"
        self.ring = root / "acbw-map.bin"
        tools = Path(engine_archive.__file__).resolve().parents[1] / "tools"
        for mock in (patch.object(maps, "TOOLS", tools), patch("threading.Thread.start"),
                     patch("threading.Thread.join")):
            mock.start()
            self.addCleanup(mock.stop)
        self.a = maps.MapFrameArchive(self.out, self.engine, 8)
        self.addCleanup(self.cleanup_files)

    def cleanup_files(self):
        for f in (self.a.file, self.a.slow):
            if f:
                f.close()

    def clock(self, run=53124, pid=87152, hz=1000000, last=30):
        with self.engine.open("wb") as stream:
            stream.truncate(trace9.LENGTH)
            stream.write(trace9.HEADER.pack(trace9.MAGIC, trace9.VERSION, run, hz, last,
                                            0, 0, 0, 0, 0, 0, pid, 0, 0))
            base, _, fmt = trace9.FRAME
            for n in range(1, last + 1):
                row = [0]*64
                row[0] = row[-1] = n
                stamp = trace9.EPOCH + n * 10000000
                row[1:4] = [stamp & 0xFFFFFFFF, stamp >> 32, 15000]
                row[40:44] = struct.unpack("<4I", b"gfx_roma01.dll\0\0")
                stream.seek(base + n * fmt.size)
                stream.write(fmt.pack(*row))

    def material(self, frames=(9,), run=53124, pid=87152, hz=1000000, magic=0x31524253,
                 version=1, broken=0, reserved=0):
        data = bytearray(262208)
        struct.pack_into("<7I", data, 0, magic, version, run, hz, len(frames), pid, reserved)
        for seq, frame in enumerate(frames, 1):
            struct.pack_into("<16I", data, (1 + (seq & 4095)) * 64, seq, frame, 0, 0x1234,
                             ord("w"), 1024, 20, 8500, 0, 20, 0, 80, 0, 0, 8720,
                             seq if seq != broken else 0)
        self.ring.write_bytes(data)

    def finish(self):
        self.a.stop.set()
        self.a.worker()
        self.a.close()
        return self.a.maps.summarize()

    def report(self):
        return json.loads((self.out / "map-report.json").read_text())

    def test_filter_stale_slots_and_link_frames_after_final_drain(self):
        self.clock()
        self.material((2, 8, 9, 27, 31), broken=3)
        original = self.ring.read_bytes()
        self.a.collect(False)
        self.assertFalse(list(self.out.glob("*map*")))
        note = self.finish()
        self.assertEqual(self.ring.read_bytes(), original)
        result = self.report()
        self.assertEqual((result["rows"], result["matched_frames"], result["max_read_ms"]), (2, 2, 8.5))
        self.assertTrue(result["partial"])
        capture, = result["snapshots"]
        self.assertEqual((capture["before_start"], capture["unpresented"], capture["torn"]), (1, 1, 1))
        saved = (self.out / capture["file"]).read_bytes()
        self.assertEqual(len(saved), 262208)
        self.assertEqual(saved[:64], original[:64])
        for seq in (1, 3, 5):
            self.assertEqual(saved[64*(seq+1):64*(seq+2)], bytes(64))
        self.assertIn("map-report.json", render({"note": note}, []))
        for private in (str(self.out.parent), "87152", "53124"):
            self.assertNotIn(private, json.dumps(result) + note)

    def test_absence_does_not_change_engine_or_mesh(self):
        self.clock()
        untouched = bytes(262208)
        mesh = self.ring.with_name("acbw-mesh.bin")
        mesh.write_bytes(untouched)
        with patch.object(maps, "_analyzer", side_effect=AssertionError):
            self.assertEqual(self.finish(), "")
        self.assertEqual(self.a.stats["frames"], 23)
        self.assertNotIn("error", self.a.stats)
        self.assertEqual(mesh.read_bytes(), untouched)
        self.assertFalse(list(self.out.glob("*map*")))

    def test_only_old_or_unpublished_data_is_never_saved(self):
        self.clock(last=6)
        self.material((3, 4))
        self.a.collect(False)
        self.clock()
        self.material((1, 3, 7, 31))
        self.assertEqual(self.finish(), "")
        self.assertFalse(list(self.out.glob("*map*")))

    def test_header_identity_and_format(self):
        self.clock()
        for case in (dict(magic=0x314d4253), dict(version=2), dict(run=0), dict(run=9),
                     dict(hz=42), dict(pid=77), dict(reserved=1), dict(frames=())):
            self.material(**case)
            self.a.collect(False)
            self.assertIsNone(self.a.maps.data)
        self.assertEqual(self.finish(), "")

    def test_reject_short_link_pipe_and_unstable_header(self):
        self.clock()
        self.ring.write_bytes(bytes(99))
        self.a.collect(False)
        self.ring.unlink()
        os.mkfifo(self.ring)
        self.a.collect(False)
        self.ring.unlink()
        self.material()
        src = self.ring.rename(self.ring.with_suffix(".original"))
        self.ring.symlink_to(src)
        self.a.collect(False)
        self.ring.unlink()
        src.rename(self.ring)
        read = os.pread

        def changed(fd, amount, offset):
            data = read(fd, amount, offset)
            if amount == 262208:
                self.material((11, 12))
            return data

        with patch("map_archive.os.pread", side_effect=changed):
            self.a.collect(False)
        self.assertIsNone(self.a.maps.data)
        self.ring.unlink()
        self.assertEqual(self.finish(), "")

    def test_no_repeat_body_copy_and_last_frame_matures(self):
        self.clock()
        self.material((31,))
        self.a.collect(False)
        self.clock(last=31)
        with patch("map_archive.os.pread", wraps=os.pread) as reads:
            self.finish()
        self.assertNotIn(262208, [c.args[1] for c in reads.call_args_list])
        self.assertEqual(self.report()["matched_frames"], 1)

    def test_do_not_extend_past_the_final_csv_frame(self):
        self.clock(last=32)
        self.material((20, 30, 31))
        self.a.maps.poll((53124, 1000000, 87152), 8, final_frame=30)
        self.a.maps.flush()
        self.a.maps.summarize()
        self.assertEqual(self.report()["rows"], 2)
        self.assertEqual(self.report()["snapshots"][0]["unpresented"], 1)

    def test_change_and_cached_close(self):
        self.clock()
        self.material((11, 12))
        self.a.collect(False)
        self.clock(run=7, pid=9)
        self.material((14,), run=7, pid=9)
        self.a.collect(False)
        self.assertEqual(len(list(self.out.glob("acbw-map-*.bin"))), 1)
        self.engine.unlink()
        self.ring.unlink()
        self.finish()
        report = self.report()
        self.assertTrue(report["partial"])
        self.assertTrue(all(x["cached_tail"] for x in report["snapshots"]))
        self.assertEqual((len(report["snapshots"]), report["rows"], report["matched_frames"]), (2, 3, 3))

    def test_reused_run_disables_ambiguous_csv_join(self):
        self.clock()
        self.material()
        self.a.collect(False)
        self.clock(pid=111)
        self.material((19,), pid=111)
        self.finish()
        self.assertEqual(self.report()["matched_frames"], 0)

    def test_missing_analyzer_keeps_snapshot_and_frames(self):
        self.clock()
        self.material()
        with patch.object(maps, "TOOLS", self.out / "nonexistent"):
            note = self.finish()
        self.assertIn("отсутствует", note)
        self.assertEqual(self.a.stats["frames"], 23)
        self.assertTrue((self.out / "acbw-map-000001.bin").is_file())
        self.assertFalse((self.out / "map-report.json").exists())

    def test_no_overwrite_on_collision(self):
        self.clock()
        self.material()
        existing = self.out / "acbw-map-000001.bin"
        existing.write_bytes(b"untouched")
        self.assertEqual(self.finish(), "")
        self.assertEqual(existing.read_bytes(), b"untouched")
        self.assertEqual(self.a.stats["frames"], 23)


if __name__ == "__main__":
    unittest.main()
