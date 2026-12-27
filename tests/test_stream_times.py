"""CPU-only synthetic SBT1 rows with exact post-Present pairing."""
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
import stream_times as stream


RUN = 395833
PID = 692800
MODULE = "GFX_Roma01.dll"


class StreamTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.ring = Path(tmp.name) / "acbw-stream.bin"
        self.csv = self.ring.with_name("engine-frames.csv")
        self.header(1)

    def header(self, last, hz=1000000):
        self.data = bytearray(524416)
        struct.pack_into("<6I", self.data, 0, 0x31544253, 1, RUN, hz, last, PID)

    def row(self, seq, frame=10, outcome=1, source=1, size=1044, ticks=360, edits=None):
        row = [0] * 32
        row[0] = row[31] = seq
        row[1:7] = [frame, frame + 1, 0xfedcba98, size, outcome, source]
        row[8:11] = [10, 5, 3]
        row[11:16] = [60000, 30000, 90000, 20000, 70000]
        if outcome not in (2, 3):
            row[16:23] = [10, 20, 30, 40, 50, 60, 70]
        row[24] = ticks
        for k, v in (edits or {}).items():
            row[k] = v
        struct.pack_into("<32I", self.data, 128 * (1 + (seq & 4095)), *row)

    def archive(self, rows):
        with self.csv.open("w", newline="", encoding="utf-8") as file:
            fields = "id frame module flags probe_ms interval_ms upload_ms uploaded_bytes".split()
            writer = csv.DictWriter(file, fieldnames=fields)
            writer.writeheader()
            for n, changes in rows:
                baseline = dict(id=RUN, frame=n, module=MODULE, flags="", probe_ms=0,
                                interval_ms=18, upload_ms=0.5, uploaded_bytes=1044)
                writer.writerow(dict(baseline, **changes))

    def measure(self, joins=False):
        self.ring.write_bytes(self.data)
        return stream.report(self.ring, self.csv if joins else None)

    def test_only_render_ticks_contribute(self):
        self.header(1, hz=2000000)
        self.row(1, source=2)
        r = self.measure()
        self.assertEqual((r["rows"], r["foreground_ms"], r["background_read_ms"]), (1, 0.18, 10))
        self.assertEqual((r["longest"]["key"], r["longest"]["source"]), ("fedcba98", "overlay"))
        self.assertEqual((r["longest"]["frame"], r["longest"]["affected_frame"]), (10, 11))
        self.assertEqual(r["longest"]["phases_ms"]["other_foreground"], 0.04)
        self.assertEqual(r["phases"]["ready_wait"]["scope"], "queue")
        self.assertEqual(r["phases"]["activation_wait"]["scope"], "loader")
        self.assertEqual(r["phases"]["critical_section_wait"]["scope"], "render")
        self.assertAlmostEqual(sum(v["total_ms"] for v in r["phases"].values() if v["scope"] == "render"),
                               r["foreground_ms"])
        self.assertIsNone(r["unmatched_frames"])

    def test_exact_n_to_next_join_and_aggregate_same_frame(self):
        self.header(5)
        self.row(1, size=1044, source=2)
        self.row(2, size=20+256, source=3)
        self.row(3, size=1024, outcome=2, ticks=200)
        self.row(4, size=1024, outcome=7, ticks=300)
        self.row(5, frame=11, size=400)
        self.archive([(10, dict(upload_ms=1.32, uploaded_bytes=1320, interval_ms=100)),
                      (11, dict(upload_ms=0.7, uploaded_bytes=400, interval_ms=39)),
                      (12, dict(uploaded_bytes=0, interval_ms=25))])
        r = self.measure(True)
        self.assertEqual((r["matched_frames"], r["upload_frames"], r["uploaded_bytes"]), (2, 2, 1720))
        self.assertEqual((r["errors"], r["skipped"]), (1, 1))
        self.assertEqual(r["longest"]["engine"], dict(upload_ms=1.32, uploaded_bytes=1320, interval_ms=39))
        self.assertEqual(r["longest_frame"]["foreground_ms"], 1.22)
        self.assertEqual(r["longest_frame"]["rows"], 4)
        self.assertEqual(r["coincidences"]["interval_gt25"], 1)
        self.assertEqual(r["coincidences"]["interval_gt50"], 0)
        self.assertEqual(r["coincidences"]["max_foreground"]["frame"], 10)
        self.assertFalse(r["partial"])

    def test_every_outcome_including_stale_without_payload(self):
        self.header(7)
        for n in range(1, 8):
            missing = n in (2, 3)
            self.row(n, outcome=n, source=0 if missing else 1, size=0 if missing else 100)
        r = self.measure()
        self.assertEqual((r["errors"], r["skipped"], r["missing"], r["invalid"]), (5, 1, 1, 0))
        self.assertEqual(r["outcomes"], dict.fromkeys(stream.OUTCOMES[1:], 1))
        self.assertEqual(r["uploaded_bytes"], 100)
        self.assertEqual(r["sources"], dict(none=2, base=5))

    def test_mismatch_and_impossible_upload_rejected(self):
        self.row(1)
        for n, values, reason in ((10, dict(uploaded_bytes=1024), "uploaded_bytes"),
                                  (10, dict(upload_ms=0.35), "timing"),
                                  (11, dict(interval_ms=0.4), "timing")):
            self.archive([(i, values if i == n else {}) for i in (10, 11)])
            with self.subTest(n=n, values=values):
                r = self.measure(True)
                self.assertEqual((r["matched_frames"], r["mismatches"]), (0, {reason: 1}))
                self.assertTrue(r["partial"])
                self.assertNotIn("engine", r["longest_frame"])

    def test_interval_selects_all_uploads_after_the_previous_present(self):
        self.header(10)
        for i in range(1, 10):
            self.row(i, ticks=i*300, edits={3: i})
        self.row(10, frame=11)
        self.archive([(10, dict(upload_ms=14, uploaded_bytes=1044*9)),
                      (11, dict(interval_ms=45)), (12, {})])
        report = self.measure(True)
        item, = report["slowest_uploads"]
        self.assertEqual((item["rows"], item["omitted"], len(item["events"])), (9, 3, 6))
        self.assertEqual(item["events"][0]["key"], "00000009")
        details = stream.report(self.ring, self.csv, interval=11)["selected"]
        self.assertEqual([x["seq"] for x in details["events"]], list(range(9, 0, -1)))
        self.assertTrue(details["matched"])
        self.assertFalse(stream.report(self.ring, self.csv, interval=10)["selected"]["matched"])
        with self.assertRaises(ValueError):
            stream.report(self.ring, interval=1)

    def test_bad_frame_or_duplicate_on_either_side_has_no_engine_context(self):
        self.row(1)
        for n in (10, 11):
            for bad in (dict(id=RUN+1), dict(flags="attach"), dict(module="gfx_other.dll"),
                        dict(probe_ms=0.1), dict(upload_ms=-1), dict(uploaded_bytes="-1"),
                        dict(uploaded_bytes=2**32), dict(interval_ms=0), dict(interval_ms="NaN"),
                        dict(upload_ms="inf")):
                self.archive([(i, bad if i == n else {}) for i in (10, 11)])
                with self.subTest(n=n, bad=bad):
                    self.assertEqual(self.measure(True)["matched_frames"], 0)
            for pair in ([(n, {})], [(10, {}), (11, {}), (n, {})]):
                self.archive(pair)
                self.assertEqual(self.measure(True)["unmatched_frames"], 1)

    def test_invalid_columns(self):
        self.row(1)
        self.csv.write_text("id,frame,module,flags,interval_ms\n", encoding="utf-8")
        with self.assertRaises(ValueError):
            self.measure(True)

    def test_header_length_and_link_guard(self):
        for field, value in ((0, 0x31524253), (1, 2), (2, 0), (3, 0), (5, 0), (6, 1), (31, 5)):
            self.header(1)
            struct.pack_into("<I", self.data, field * 4, value)
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.measure()
        for delta in (-1, 1):
            self.header(1)
            self.data = self.data[:-1] if delta < 0 else self.data + bytes(1)
            with self.assertRaises(ValueError):
                self.measure()
        self.header(1)
        self.row(1)
        self.measure()
        link = self.ring.with_suffix(".link")
        link.symlink_to(self.ring)
        with self.assertRaises((OSError, ValueError)):
            stream.report(link)

    def test_malformed_and_impossible_foreground_sums(self):
        edits = [{1: 0, 2: 1}, {2: 10}, {1: 0xffffffff, 2: 0}, {4: 0}, {6: 0},
                 {3: 0}, {4: 23}, {4: (32 << 20) + 1}, {5: 3}, {5: 2}, {4: 0, 6: 0}, {5: 0}, {5: 8}, {6: 4}, {7: 1}, {8: 0}, {8: 4001},
                 {9: 0}, {9: 4001}, {9: 1, 10: 2}, {10: 0}, {10: 4}, {23: 1},
                 {24: 279}, {25: 2}, {30: 22}, {16: 0xffffffff, 24: 0xffffffff}]
        self.header(len(edits))
        for seq, bad in enumerate(edits, 1):
            self.row(seq, edits=bad)
        r = self.measure()
        self.assertEqual((r["rows"], r["invalid"], r["torn"]), (0, len(edits), 0))
        self.assertTrue(r["partial"])
        self.assertIsNone(r["longest"])

    def test_wrap_and_torn_slots(self):
        self.header(4101)
        for i in range(6, 4102):
            self.row(i, frame=i)
        self.row(6, edits={0: 0})
        self.row(7, edits={31: 0})
        self.row(4098, edits={0: 2, 31: 2})
        self.row(4096, frame=4096, ticks=800)
        r = self.measure()
        self.assertEqual((r["rows"], r["overwritten"], r["torn"]), (4093, 5, 3))
        self.assertEqual(r["longest"]["seq"], 4096)
        self.assertTrue(r["partial"])
        self.assertLess(len(json.dumps(r)), 5500)

    def test_empty_and_private_cli(self):
        self.header(0)
        self.row(1)
        r = self.measure()
        self.assertTrue(r["partial"])
        self.assertEqual(r["rows"], 0)
        self.assertIsNone(r["longest_frame"])
        self.header(1)
        self.row(1)
        self.archive([(10, {}), (11, dict(interval_ms=50.01))])
        r = self.measure(True)
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            stream.main([str(self.ring), "--frames", str(self.csv)])
        self.assertEqual(json.loads(output.getvalue()), r)
        for private in (str(PID), str(RUN), str(self.ring.parent), "pid"):
            self.assertNotIn(private, output.getvalue())
        self.assertEqual(r["coincidences"]["interval_gt50"], 1)


if __name__ == "__main__":
    unittest.main()
