"""Synthetic telemetry only. Exercise the real frame bridge and snapshot reader."""
import json
import os
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "diagnostics"), str(ROOT / "tools")]
from d3d9 import trace9
from engine_archive import FrameArchive
from mesh_archive import MeshArchive, THRESHOLD, summarize_capture
import mesh_times


def engine_header(run=123, pid=456, frames=30):
    return (trace9.MAGIC, trace9.VERSION, run, 1000000, frames, 0, 0, 0, 0, 0, 0, pid, 0, 0)


class MeshArchiveTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        self.out = root / "archive"
        self.out.mkdir()
        self.engine = root / "acbw.bin"
        self.source = root / "acbw-mesh.bin"
        self.archive = MeshArchive(self.out, self.source)

    def clock(self, **args):
        h = engine_header(**args)
        with self.engine.open("wb") as stream:
            stream.truncate(trace9.LENGTH)
            stream.write(trace9.HEADER.pack(*h))
            off, _, layout = trace9.FRAME
            for n in range(1, h[4] + 1):
                row = [0] * 64
                row[0] = row[-1] = n
                row[3] = 17000
                stamp = trace9.EPOCH + n * 10000000
                row[1:3] = [stamp & 0xFFFFFFFF, stamp >> 32]
                row[40:44] = struct.unpack("<4I", b"gfx_roma01.dll\0\0")
                stream.seek(off + n * layout.size)
                stream.write(layout.pack(*row))

    def ring(self, last, run=123, pid=456, hz=1000000, frame=21, errors=None):
        data = bytearray(262208)
        struct.pack_into("<6I", data, 0, 0x314D4253, 1, run, hz, last, pid)
        for n in range(max(1, last - 4095), last + 1):
            f = frame(n) if callable(frame) else frame
            row = [n, f, f, 0xF123, 0, 32, 32, 66, 100, 50, 20, 200, 30, 0, 0, n]
            for col, value in (errors or {}).get(n, {}).items():
                row[col] = value
            struct.pack_into("<16I", data, 64 + (n & 4095) * 64, *row)
        self.source.write_bytes(data)

    def entries(self):
        return [json.loads(line) for line in (self.out / "mesh-index.jsonl").read_text().splitlines()]

    def status(self):
        return json.loads((self.out / "mesh-status.json").read_text())

    def test_digest(self):
        from report import _mesh
        self.assertIsNone(summarize_capture(self.out))
        self.ring(4,frame=lambda n:100 if n==1 else 190)
        self.archive.poll(engine_header(frames=260))
        self.archive.close()
        (self.out/'engine-frames.csv').write_text(
            'id,frame,module,interval_ms,flags,probe_ms\n'
            '123,100,gfx_roma01.dll,68,,0\n123,190,gfx_roma01.dll,27,,0\n')
        summary=summarize_capture(self.out)
        self.assertEqual((summary['rows'],summary['matches'],summary['gt25'],summary['gt50']),(4,2,2,1))
        self.assertEqual(summary['peak'],1.2)
        report=json.loads((self.out/'mesh-report.json').read_text())
        self.assertEqual([x['global_frame'] for x in report['coincidences']['longest_intervals']],[100,190])
        self.assertEqual(report['slowest_frames'][0]['global_frame'],190)
        self.assertIn('mesh-report.json',_mesh(summary))
        self.assertEqual(_mesh(None),'')
        self.assertEqual(summarize_capture(self.out),dict(unavailable=True))

    def test_pressure_overlap_and_tail(self):
        a = self.archive
        h = engine_header()
        self.ring(THRESHOLD - 1)
        a.poll(h)
        self.assertFalse(list(self.out.iterdir()))
        for n in (THRESHOLD, THRESHOLD * 2, THRESHOLD * 2 + 5):
            self.ring(n)
            a.poll(h)
            a.poll(h)
        a.close()
        a.close()
        hits = self.entries()
        self.assertEqual([x["reason"] for x in hits], ["pressure", "pressure", "close"])
        self.assertEqual([x["overlap"] for x in hits], [0, 1024, 4091])
        self.assertEqual([x["first_new"] for x in hits], [1, 3073, 6145])
        self.assertEqual(self.status()["rows"], 6149)
        self.assertEqual(self.status()["missing"], 0)
        for x in hits:
            path = self.out / x["file"]
            self.assertEqual(path.stat().st_size, 262208)
            self.assertEqual(mesh_times.report(path)["rows"], x["rows"] + x["overlap"])

    def test_burst_rescues_cached_prefix_and_accounts_for_gaps(self):
        a = self.archive
        for n in (2400, 6000, 11000):
            self.ring(n)
            a.poll(engine_header())
        a.close()
        self.assertEqual([x["reason"] for x in self.entries()], ["rescue", "pressure", "pressure"])
        self.assertEqual(self.status()["missing"], 904)
        self.assertEqual(self.status()["rows"], 11000 - 904)

    def test_torn_and_invalid_counted_once(self):
        for n in (4300, 4310):
            self.ring(n, errors={4200: {0: 0}, 4298: {15: 0}, 4300: {13: 6}})
            self.archive.poll(engine_header())
        self.archive.close()
        s = self.status()
        self.assertEqual((s["rows"], s["torn"], s["invalid"], s["missing"]), (4103, 2, 1, 204))

    def test_identity_change_and_source_removed(self):
        self.ring(50)
        self.archive.poll(engine_header())
        self.ring(7, run=555, pid=777)
        self.archive.poll(engine_header(run=555, pid=777))
        self.source.unlink()
        self.archive.close()
        hits = self.entries()
        self.assertEqual([(x["segment"], x["rows"], x["reason"]) for x in hits],
                         [(1, 50, "switch"), (2, 7, "close")])
        self.assertEqual(self.status()["overlap"], 0)

    def test_run_switch_during_read_rejected(self):
        self.ring(3)
        read = os.pread

        def switched(fd, size, offset):
            data = read(fd, size, offset)
            if size == 262208:
                self.ring(2, run=124)
            return data

        with patch("mesh_archive.os.pread", side_effect=switched):
            self.archive.poll(engine_header())
        self.archive.close()
        self.assertFalse(list(self.out.iterdir()))
        self.archive.poll(engine_header(run=124))
        self.archive.close()
        self.assertEqual(self.status()["rows"], 2)

    def test_mismatch_and_absent_file_do_not_affect_frames(self):
        self.clock()
        for opt in (None, {"run": 0}, {"pid": 42}, {"hz": 500}, {"run": 888}):
            if opt is not None:
                self.ring(1, **opt)
            a = FrameArchive(self.out, self.engine, start=0)
            a.close()
            self.assertEqual(a.stats["frames"], 30)
            self.assertNotIn("error", a.stats)
            self.assertFalse(list(self.out.glob("*mesh*")))

    def test_old_session_and_partial_current_run(self):
        self.clock()
        self.ring(15, frame=lambda n: n)
        before = self.source.read_bytes()
        a = FrameArchive(self.out, self.engine, start=31)
        a.close()
        self.assertFalse(list(self.out.iterdir()))
        a = FrameArchive(self.out, self.engine, start=11)
        a.close()
        snap = self.out / self.entries()[0]["file"]
        report = mesh_times.report(snap, self.out / "engine-frames.csv")
        self.assertEqual((report["rows"], report["matched_frames"]), (5, 5))
        self.assertEqual((self.status()["prestart"], self.status()["torn"]), (10, 0))
        self.assertEqual(before, self.source.read_bytes())

    def test_worker_triggers_on_close_and_checks_delayed_gpu_tail(self):
        self.clock(frames=8)
        self.ring(3, frame=lambda n: 5 + n)
        # Step through a heartbeat deterministically, without waiting or racing.
        with patch("engine_archive.threading.Thread.start"), patch("engine_archive.threading.Thread.join"):
            a = FrameArchive(self.out, self.engine, start=7)
            a.collect(False)
            self.assertEqual(a.stats["frames"], 0)
            self.assertFalse(list(self.out.iterdir()))
            self.ring(4, frame=lambda n: min(8, 5 + n))
            a.collect(False)
            a.close()
            a.worker()
        self.assertEqual(a.stats["frames"], 2)
        self.assertEqual(self.status()["rows"], 3)
        self.assertEqual(self.status()["snapshots"], 1)

    def test_reject_short_link_pipe_and_invalid_header(self):
        h = engine_header()
        self.source.write_bytes(b"short")
        self.archive.poll(h)
        self.source.write_bytes(bytes(262208))
        self.archive.poll(h)
        self.source.unlink()
        os.mkfifo(self.source)
        self.archive.poll(h)
        self.source.unlink()
        self.ring(10)
        target = self.source.with_suffix(".original")
        self.source.rename(target)
        self.source.symlink_to(target)
        self.archive.poll(h)
        self.archive.close()
        self.assertFalse(list(self.out.iterdir()))

    def test_snapshot_failure_isolated_from_frame_archive(self):
        self.clock()
        self.ring(10)
        existing = self.out / "acbw-mesh-000001.bin"
        existing.write_bytes(b"untouched")
        a = FrameArchive(self.out, self.engine, start=0)
        a.close()
        self.assertEqual(existing.read_bytes(), b"untouched")
        self.assertEqual(a.stats["frames"], 30)
        self.assertEqual(a.mesh.stats["errors"], 1)
        self.assertNotIn("error", a.stats)

    def test_index_failure_rolls_back_and_retries(self):
        self.ring(THRESHOLD)
        index = self.out / "mesh-index.jsonl"
        index.symlink_to(self.source)
        original = self.source.read_bytes()
        self.archive.poll(engine_header())
        self.assertEqual(self.source.read_bytes(), original)
        self.assertEqual(list(self.out.iterdir()), [index])
        index.unlink()
        self.archive.close()
        self.assertEqual(self.status()["rows"], THRESHOLD)
        self.assertEqual(self.status()["errors"], 1)


if __name__ == "__main__":
    unittest.main()
