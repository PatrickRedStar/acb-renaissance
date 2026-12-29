"""Synthetic HD queue snapshots. No game, graphics device, window or worker thread."""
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
from d3d9 import trace9
import map_archive as archive

BLOCK = struct.Struct("<32I")
SIZE = 524416
IDENTITY = (53124, 1000000, 87152)


class StreamArchiveTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        self.out = root / "capture"
        self.out.mkdir()
        self.engine = root / "acbw.bin"
        self.ring = root / "acbw-stream.bin"
        self.snapshot = self.out / "acbw-stream-000001.bin"
        self.result = self.out / "stream-report.json"
        for mock in (patch("threading.Thread.start"), patch("threading.Thread.join")):
            mock.start()
            self.addCleanup(mock.stop)
        self.a = archive.MapFrameArchive(self.out, self.engine, 8)
        self.addCleanup(self.cleanup_files)
        self.clock()

    def cleanup_files(self):
        for f in (self.a.file, self.a.slow):
            if f:
                f.close()

    def clock(self, last=30, identity=IDENTITY):
        run, hz, pid = identity
        with self.engine.open("wb") as stream:
            stream.truncate(trace9.LENGTH)
            stream.write(trace9.HEADER.pack(trace9.MAGIC, trace9.VERSION, run, hz, last,
                                            0, 0, 0, 0, 0, 0, pid, 0, 0))
            base, _, fmt = trace9.FRAME
            for n in range(1, last + 1):
                row = [0]*64
                row[0] = row[-1] = n
                stamp = trace9.EPOCH + n * 10000000
                row[1:4] = [stamp & 0xFFFFFFFF, stamp >> 32, 54000 if n == 10 else 15000]
                row[5], row[18] = 1000, 174796
                row[40:44] = struct.unpack("<4I", b"gfx_roma01.dll\0\0")
                stream.seek(base + n * fmt.size)
                stream.write(fmt.pack(*row))

    def publish(self, frames=(9,), identity=IDENTITY, start=1, broken=0, wrong=0,
                version=1, revision=0, gpu=None, cpu=(0, 0)):
        run, hz, pid = identity
        data = bytearray(SIZE)
        last = start + len(frames) - 1
        struct.pack_into("<7I", data, 0, 0x31544253, version, run, hz, last, pid, revision)
        for seq, n in enumerate(frames, start):
            row = [seq, n, n + (2 if seq == wrong else 1), 0x7300A001, 174796, 1, 2, 0]
            row += [1]*15 + [0, 9] + [0]*6 + [0 if seq == broken else seq]
            row[7], row[23] = cpu
            if seq == last and gpu:
                row[25:31] = gpu
            BLOCK.pack_into(data, (1 + (seq & 4095)) * BLOCK.size, *row)
        self.ring.write_bytes(data)
        return data

    def finish(self):
        self.a.stop.set()
        self.a.worker()
        self.a.close()
        return self.a.stream.summarize()

    def test_only_accepted_pairs_and_valid_tags_reach_report(self):
        original = self.publish((7, 9, 11, 12, 20, 30), broken=3, wrong=4)
        self.a.collect(False)
        self.assertFalse(self.snapshot.exists())
        note = self.finish()
        self.assertEqual(self.ring.read_bytes(), original)
        self.assertIn("stream-report.json", note)
        result = json.loads(self.result.read_text())
        self.assertEqual((result["rows"], result["matched_frames"], result["upload_frames"]), (2, 2, 2))
        self.assertTrue(result["partial"])
        capture, = result["snapshots"]
        self.assertEqual([capture[k] for k in ("before_start", "unpresented", "torn", "invalid_pair")],
                         [1, 1, 1, 1])
        peak = capture["report"]["longest_frame"]
        self.assertEqual((peak["frame"], peak["affected_frame"], peak["engine"]["interval_ms"]),
                         (9, 10, 54))
        self.assertAlmostEqual(result["max_foreground_ms"], .009)
        self.assertAlmostEqual(result["background_read_ms"], .002)
        self.assertAlmostEqual(result["foreground_ms"], .018)
        for seq in (1, 3, 4, 6):
            offset = BLOCK.size * (1 + seq)
            original[offset:offset+BLOCK.size] = bytes(BLOCK.size)
        self.assertEqual(self.snapshot.read_bytes(), original)
        for private in (str(self.out.parent), "87152", "53124"):
            self.assertNotIn(private, self.result.read_text() + note)

    def test_pending_interval_matures_without_recopy(self):
        self.publish((30,))
        self.a.collect(False)
        self.clock(last=31)
        with patch("map_archive.os.pread", wraps=os.pread) as reads:
            self.finish()
        self.assertNotIn(SIZE, [c.args[1] for c in reads.call_args_list])
        result = json.loads(self.result.read_text())
        self.assertEqual(result["matched_frames"], 1)
        self.assertFalse(result["partial"])

    def test_final_csv_boundary_applies_to_affected_frame(self):
        self.publish((7, 30, 31))
        self.clock(last=32)
        self.a.stream.poll(IDENTITY, 8, final_frame=30)
        self.a.stream.flush()
        self.assertEqual(self.a.stream.summarize(), "")
        self.assertFalse(self.snapshot.exists())

    def test_ring_wrap_and_stale_clock(self):
        self.publish((9, 15), start=4096)
        self.a.collect(False)
        self.engine.unlink()
        self.ring.unlink()
        self.finish()
        result = json.loads(self.result.read_text())
        self.assertEqual((result["rows"], result["overwritten"]), (2, 1))
        self.assertTrue(result["partial"])
        self.assertTrue(result["snapshots"][0]["cached_tail"])

    def test_session_switch_with_reused_id_disables_joins(self):
        self.publish()
        self.a.collect(False)
        other = (IDENTITY[0], IDENTITY[1], 98)
        self.clock(identity=other)
        self.publish((12,), identity=other)
        self.finish()
        result = json.loads(self.result.read_text())
        self.assertEqual((len(result["snapshots"]), result["rows"], result["matched_frames"]), (2, 2, 0))

    def test_absence_wrong_identity_header_and_replaced_source(self):
        self.a.collect(False)
        for index, value in ((0, 0x31524253), (1, 4), (2, 0), (3, 42), (4, 0), (5, 37), (6, 2), (31, 1)):
            data = self.publish()
            struct.pack_into("<I", data, index*4, value)
            self.ring.write_bytes(data)
            self.a.collect(False)
            self.assertIsNone(self.a.stream.data)
        self.ring.write_bytes(bytes(SIZE-1))
        self.a.collect(False)
        self.publish()
        src = self.ring.rename(self.ring.with_suffix(".original"))
        self.ring.symlink_to(src)
        self.a.collect(False)
        self.ring.unlink()
        src.rename(self.ring)
        pread = os.pread

        def racing_read(fd, length, offset):
            data = pread(fd, length, offset)
            if length == SIZE:
                self.publish((9, 10))
            return data

        with patch("map_archive.os.pread", side_effect=racing_read):
            self.a.collect(False)
        self.assertIsNone(self.a.stream.data)
        self.ring.unlink()
        self.assertEqual(self.finish(), "")
        self.assertEqual(self.a.stats["frames"], 23)
        self.assertFalse(list(self.out.glob("*stream*")))

    def test_missing_and_broken_analyzer_never_lose_frames(self):
        self.publish()
        with patch.object(archive, "TOOLS", self.out / "missing"):
            self.assertIn("отсутствует", self.finish())
        with patch.object(archive, "_analyzer", side_effect=SystemExit(2)):
            self.assertIn("недоступен", self.a.stream.summarize())
        self.assertTrue(self.snapshot.is_file())
        self.assertFalse(self.result.exists())
        self.assertEqual(self.a.stats["frames"], 23)
        self.assertNotIn("error", self.a.stats)

    def test_backfill_at_close_with_same_sequence(self):
        self.publish(version=2)
        self.a.collect(False)
        data = self.publish(version=2, revision=2, gpu=(1, 1, 1, 2500000, 3, 1))
        note = self.finish()
        self.assertIn("GPU", note)
        self.assertEqual(self.snapshot.read_bytes(), data)
        result = json.loads(self.result.read_text())
        self.assertEqual(result["gpu"]["valid_groups"], 1)
        self.assertEqual(result["gpu"]["max_ms"], 2.5)
        self.assertAlmostEqual(result["max_foreground_ms"], .009)
        self.assertEqual(result["matched_frames"], 1)

    def test_sbt3_preserves_cpu_fields_and_masks_torn_or_unpaired_rows(self):
        # High bits verify an opaque 32-bit copy, independently of any
        # timing interpretation or validity checks by the offline analyzer.
        original = self.publish((7, 9, 11, 12, 20, 30), broken=3, wrong=4,
                                version=3, cpu=(0xFEDCBA98, 0x81234567))
        capture = self.a.stream
        capture.poll(IDENTITY, 8, final_frame=30)
        capture.flush()
        self.assertEqual(self.ring.read_bytes(), original)
        for seq in (1, 3, 4, 6):
            off = BLOCK.size * (1 + seq)
            original[off:off+BLOCK.size] = bytes(BLOCK.size)
        self.assertEqual(self.snapshot.read_bytes(), original)
        self.assertEqual(capture.saved[0][1], dict(
            file=self.snapshot.name, before_start=1, unpresented=1, torn=1,
            cached_tail=False, invalid_pair=1))

    def test_sbt3_wrap_and_delayed_gpu_write_at_close(self):
        capture = self.a.stream
        opts = dict(frames=(9, 10), start=4095, version=3, cpu=(2, 1))
        self.publish(**opts, revision=0xFFFFFFFE)
        capture.poll(IDENTITY, 8)
        # No new CPU sequence. The seqlock wraps to zero on the last poll.
        pread = os.pread
        latest = None

        def finish_gpu(fd, amount, offset):
            nonlocal latest
            data = pread(fd, amount, offset)
            if latest is None and amount == BLOCK.size and BLOCK.unpack(data)[0] == capture.magic:
                latest = self.publish(**opts, revision=0, gpu=(4096, 4096, 1, 860000, 4, 1))
            return data

        with patch("map_archive.os.pread", side_effect=finish_gpu):
            capture.poll(IDENTITY, 8, final_frame=30)
        capture.flush()
        self.assertIsNotNone(latest)
        self.assertEqual(self.snapshot.read_bytes(), latest)
        self.assertFalse(capture.saved[0][1]["cached_tail"])

    def test_sbt3_reject_reserved_header_odd_revision_and_future_versions(self):
        capture = self.a.stream
        for version, revision, reserved in ((3, 0, 7), (3, 2, 31), (3, 1, None),
                                            (3, 0xFFFFFFFF, None), (4, 2, None),
                                            (0xFFFFFFFF, 0, None)):
            with self.subTest(version=version, revision=revision, reserved=reserved):
                data = self.publish(version=version, revision=revision)
                if reserved is not None:
                    struct.pack_into("<I", data, reserved*4, 1)
                    self.ring.write_bytes(data)
                capture.poll(IDENTITY, 8, final_frame=30)
                self.assertIsNone(capture.data)
        capture.flush()
        self.assertFalse(self.snapshot.exists())

    def test_sbt3_mid_copy_update_and_changed_layout_keep_last_stable_bytes(self):
        capture = self.a.stream
        stable = self.publish(version=3, cpu=(2, 1))
        capture.poll(IDENTITY, 8)
        pread = os.pread
        self.publish(version=3, revision=2, cpu=(2, 1), gpu=(1, 1, 1, 840000, 3, 1))

        def racing_read(fd, amount, offset):
            data = pread(fd, amount, offset)
            if amount == SIZE:
                self.publish(version=3, revision=3, cpu=(2, 1))
            return data

        with patch("map_archive.os.pread", side_effect=racing_read):
            capture.poll(IDENTITY, 8)
        self.assertEqual(capture.data, stable)
        # A writer cannot downgrade a live session under the same identity.
        self.publish(version=2, revision=4)
        capture.poll(IDENTITY, 8, final_frame=30)
        capture.flush()
        self.assertEqual(self.snapshot.read_bytes(), stable)
        self.assertTrue(capture.partial)
        self.assertTrue(capture.saved[0][1]["cached_tail"])

    def test_backfill_before_close_cached_even_after_source_disappears(self):
        self.publish(version=2)
        self.a.collect(False)
        data = self.publish(version=2, revision=2, gpu=(1, 1, 1, 1900000, 5, 1))
        self.a.collect(False)
        self.ring.unlink()
        self.finish()
        self.assertEqual(self.snapshot.read_bytes(), data)
        self.assertEqual(json.loads(self.result.read_text())["gpu"]["max_ms"], 1.9)

    def test_backfill_during_last_idle_header_read_retries(self):
        self.publish(version=2)
        self.a.collect(False)
        pread = os.pread
        latest = None

        def changed(fd, amount, offset):
            nonlocal latest
            data = pread(fd, amount, offset)
            if latest is None and amount == BLOCK.size and BLOCK.unpack(data)[0] == 0x31544253:
                latest = self.publish(version=2, revision=2, gpu=(1, 1, 1, 860000, 4, 1))
            return data

        with patch("map_archive.os.pread", side_effect=changed):
            self.finish()
        self.assertEqual(self.snapshot.read_bytes(), latest)
        self.assertEqual(json.loads(self.result.read_text())["gpu"]["max_ms"], .86)

    def test_odd_or_reserved_revision_and_mid_copy_change(self):
        self.publish(version=2, revision=1)
        self.a.collect(False)
        self.assertIsNone(self.a.stream.data)
        reserved = self.publish(version=2)
        struct.pack_into("<I", reserved, 7*4, 1)
        self.ring.write_bytes(reserved)
        self.a.collect(False)
        self.assertIsNone(self.a.stream.data)
        stable = self.publish(version=2)
        self.a.collect(False)
        pread = os.pread
        self.publish(version=2, revision=2, gpu=(1, 1, 1, 860000, 4, 1))

        def changed(fd, amount, offset):
            data = pread(fd, amount, offset)
            if amount == SIZE:
                self.publish(version=2, revision=3)
            return data

        with patch("map_archive.os.pread", side_effect=changed):
            self.a.collect(False)
        self.assertEqual(self.a.stream.data, stable)
        self.finish()
        self.assertEqual(self.snapshot.read_bytes(), stable)
        result = json.loads(self.result.read_text())
        self.assertTrue(result["partial"])
        self.assertEqual(result["gpu"]["valid_groups"], 0)
        self.assertIsNone(result["gpu"]["max_ms"])

    def test_fresh_revision_after_switch_and_legacy_snapshot(self):
        self.publish()
        self.a.collect(False)
        for run, ns in ((7, 3000000), (8, 2000000)):
            identity = (run, IDENTITY[1], run + 1)
            self.clock(identity=identity)
            self.publish(version=2, revision=2, identity=identity, gpu=(1, 1, 1, ns, 4, 1))
            self.a.collect(False)
        self.finish()
        result = json.loads(self.result.read_text())
        self.assertEqual((len(result["snapshots"]), result["rows"], result["matched_frames"]), (3, 3, 3))
        self.assertEqual(result["gpu"]["valid_groups"], 2)
        self.assertEqual(result["gpu"]["max_ms"], 3.0)

    def test_disabled_gpu_has_no_fake_duration(self):
        self.publish(version=2, revision=2, gpu=(1, 1, 2, 0, 0, 0))
        note = self.finish()
        result = json.loads(self.result.read_text())
        self.assertNotIn("GPU", note)
        self.assertEqual(result["rows"], 1)
        self.assertEqual(result["gpu"]["valid_groups"], 0)
        self.assertIsNone(result["gpu"]["max_ms"])

    def test_legacy_cpu_only_analyzer_still_works(self):
        self.publish()
        analyze = archive._analyzer("stream")

        def legacy(*args):
            stats = analyze(*args)
            stats.pop("gpu", None)
            return stats

        with patch.object(archive, "_analyzer", return_value=legacy):
            self.assertIn("stream-report.json", self.finish())
        result = json.loads(self.result.read_text())
        self.assertNotIn("gpu", result)
        self.assertEqual(result["rows"], 1)

    def test_existing_file_is_preserved(self):
        self.publish()
        self.snapshot.write_bytes(b"untouched")
        self.assertEqual(self.finish(), "")
        self.assertEqual(self.snapshot.read_bytes(), b"untouched")
        self.assertEqual(self.a.stats["frames"], 23)


if __name__ == "__main__":
    unittest.main()
