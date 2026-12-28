"""CPU-only synthetic SBT1/SBT2/SBT3 rows with exact post-Present pairing."""
import contextlib
import csv
import io
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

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

    def v2(self, last, revision=2, hz=1000000):
        self.header(last, hz)
        struct.pack_into("<I", self.data, 4, 2)
        struct.pack_into("<I", self.data, 24, revision)

    def v3(self, last, revision=2, hz=1000000):
        self.v2(last, revision, hz)
        struct.pack_into("<I", self.data, 4, 3)

    def gpu(self, first, last, status=1, ns=1234567, delay=3, issue=20, slot=None):
        where = last if slot is None else slot
        struct.pack_into("<6I", self.data, 128 * (1 + (where & 4095)) + 25 * 4,
                         first, last, status, ns, delay, issue)

    def test_adjacent_timing_signature(self):
        size = 5592452
        self.v3(2)
        self.row(1, size=size)
        self.row(2, frame=11, size=size, edits={17:0, 3:123, 7:34})
        self.archive([(10, dict(uploaded_bytes=size)), (11, dict(uploaded_bytes=size)),
                      (12, dict(interval_ms=31))])
        s = self.measure(True)['stage_pattern']
        self.assertEqual((s['signatures'], s['matched'], s['second_interval_gt25']), (1, 1, 1))
        self.assertEqual(s['second_lock_peak_ms'], .04)
        self.assertEqual(s['slowest'][0]['second']['affected_frame'], 12)
        self.assertEqual(self.measure()['stage_pattern']['matched'], 0)
        for change in ({1:12, 2:13}, {4:size+16}, {17:3}, {31:44}):
            self.row(2, frame=11, size=size, edits={17:0, **change})
            self.assertFalse(self.measure()['stage_pattern']['signatures'])
        self.row(2, frame=11, size=size, edits={17:0})
        self.row(1, size=size, edits={7:25})
        self.assertEqual(self.measure()['stage_pattern']['equal_size_neighbours'], 1)
        self.assertFalse(self.measure()['stage_pattern']['signatures'])
        self.v2(0)
        self.assertIsNone(self.measure()['stage_pattern'])

    def test_v3_cleanup_accounting_peaks_and_interval(self):
        self.v3(2, hz=2000000)
        self.row(1, ticks=380, edits={7: 50, 23: 20})
        self.row(2, edits={7: 40, 23: 40})
        self.gpu(1, 2)
        self.archive([(10, dict(uploaded_bytes=2088)), (11, dict(interval_ms=31))])
        r = self.measure(True)
        self.assertEqual((r["gpu"]["version"], r["gpu"]["valid_groups"]), (3, 1))
        self.assertEqual((r["foreground_ms"], r["matched_frames"], r["partial"]), (0.37, 1, False))
        self.assertEqual(r["gpu"]["issue_cpu_ms"], 0.01)
        detail = r["longest"]["phases_ms"]
        keys = ["release_system", "heap_free", "other_foreground"]
        self.assertEqual(list(detail)[-3:], keys)
        self.assertEqual([detail[k] for k in keys], [0.025, 0.01, 0.015])
        phases = r["phases"]
        self.assertEqual([phases[k]["total_ms"] for k in keys], [0.045, 0.03, 0.015])
        self.assertEqual([phases[k]["peak"]["seq"] for k in keys], [1, 2, 1])
        self.assertTrue(all(phases[k]["scope"] == "render" for k in keys))
        self.assertAlmostEqual(sum(p["total_ms"] for p in phases.values() if p["scope"] == "render"),
                               r["foreground_ms"])
        selected = stream.report(self.ring, self.csv, interval=11)["selected"]
        self.assertEqual(selected["events"], r["slowest_uploads"][0]["events"])
        self.assertEqual(selected["events"][1]["phases_ms"]["other_foreground"], 0)
        self.assertEqual(selected["gpu"]["status"], "valid")

    def test_legacy_cleanup_fields_absent_and_reserved(self):
        for header in self.header, self.v2:
            with self.subTest(header=header.__name__):
                header(3)
                self.row(1)
                self.row(2, edits={7: 1})
                self.row(3, edits={23: 1})
                r = self.measure()
                self.assertEqual((r["rows"], r["invalid"]), (1, 2))
                for key in "release_system", "heap_free":
                    self.assertNotIn(key, r["phases"])
                    self.assertNotIn(key, r["longest"]["phases_ms"])
                self.assertEqual(r["longest"]["phases_ms"]["other_foreground"], 0.08)

    def test_v3_cleanup_sum_excess_overflow_and_incomplete_group(self):
        self.v3(4)
        self.row(1, edits={7: 40, 23: 41})
        self.row(2, ticks=0xffffffff, edits={7: 0xffffffff, 23: 1})
        self.row(3, ticks=0xffffffff, edits={7: 50, 23: 0xffffffff})
        self.row(4, edits={7: 5, 23: 75})
        self.gpu(1, 4)
        r = self.measure()
        self.assertEqual((r["rows"], r["invalid"], r["foreground_ms"]), (1, 3, 0.36))
        self.assertEqual(r["phases"]["other_foreground"]["total_ms"], 0)
        self.assertEqual(r["gpu"]["counts"], {"incomplete": 1})
        self.assertTrue(r["partial"] and r["gpu"]["partial"])

    def test_v3_cleanup_on_failed_and_skipped_uploads(self):
        self.v3(3)
        self.row(1, outcome=2, ticks=21, edits={23: 20})
        self.row(2, outcome=3, source=0, size=0, ticks=2)
        self.row(3, outcome=7, edits={7: 7, 23: 13})
        self.gpu(1, 3, status=5, ns=0, delay=0)
        r = self.measure()
        self.assertEqual((r["skipped"], r["errors"], r["uploaded_bytes"]), (1, 2, 0))
        self.assertEqual(r["gpu"]["counts"], {"issue_failed": 1})
        self.assertEqual(r["phases"]["heap_free"]["total_ms"], 0.033)
        self.assertEqual(r["phases"]["release_system"]["total_ms"], 0.007)
        self.assertEqual(r["phases"]["other_foreground"]["total_ms"], 0.063)

    def test_v3_late_gpu_stamp_leaves_cpu_cost_unchanged(self):
        self.v3(1, revision=0)
        self.row(1, edits={7: 10, 23: 3})
        pending = self.measure()
        self.assertEqual(pending["gpu"]["counts"], {"pending": 1})
        struct.pack_into("<I", self.data, 24, 1)
        self.gpu(1, 1)
        with self.assertRaises(ValueError):
            self.measure()
        struct.pack_into("<I", self.data, 24, 2)
        complete = self.measure()
        self.assertEqual(complete["gpu"]["counts"], {"valid": 1})
        self.assertEqual(complete["phases"], pending["phases"])
        self.assertEqual(complete["longest"], pending["longest"])

    def test_version1_reserves_fields_and_has_no_gpu_claims(self):
        self.row(1)
        self.assertEqual(self.measure()["gpu"]["groups"], 0)
        self.gpu(1, 1)
        self.assertEqual(self.measure()["invalid"], 1)
        self.header(1)
        struct.pack_into("<I", self.data, 24, 2)
        with self.assertRaises(ValueError):
            self.measure()

    def test_gpu_group_not_attributed_to_a_texture_or_cpu_cost(self):
        self.v2(4, hz=2000000)
        self.row(1, outcome=2)
        self.row(2, outcome=1)
        self.row(3, outcome=7)
        self.row(4, outcome=3, source=0, size=0)
        self.gpu(1, 4)
        self.archive([(10, dict(upload_ms=1.5)), (11, dict(interval_ms=40))])
        result = self.measure(True)
        gpu = result["gpu"]
        self.assertEqual(gpu["counts"], {"valid": 1})
        self.assertEqual((gpu["groups"], gpu["valid_groups"], gpu["max_ms"]), (1, 1, 1.234567))
        self.assertEqual((gpu["total_ms"], gpu["issue_cpu_ms"]), (1.234567, 0.01))
        self.assertFalse(gpu["partial"])
        self.assertEqual(result["foreground_ms"], 0.72)
        self.assertEqual(result["background_read_ms"], 40)
        self.assertNotIn("gpu", result["longest"])
        self.assertNotIn("key", gpu["peak"])
        expected = dict(status="valid", ms=1.234567, delay_frames=3, issue_cpu_ms=0.01)
        self.assertEqual(result["longest_frame"]["gpu"], expected)
        self.assertEqual(result["coincidences"]["max_foreground"]["gpu"], expected)
        self.assertEqual(result["slowest_uploads"][0]["gpu"], expected)
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            stream.main([str(self.ring), "--frames", str(self.csv), "--interval", "11"])
        selected = json.loads(out.getvalue())["selected"]
        self.assertEqual((selected["gpu"], selected["affected_frame"]), (expected, 11))
        self.assertTrue(all("gpu" not in row for row in selected["events"]))

    def test_gpu_statuses_pending_and_no_attempt(self):
        self.v2(13)
        for i in range(1, 12):
            self.row(i, frame=i + 1, outcome=7)
            self.gpu(i, i, status=i, ns=101 if i == 1 else 0, delay=60 if i == 1 else 0)
        self.row(12, frame=13)
        self.row(13, frame=14, outcome=2)
        gpu = self.measure()["gpu"]
        self.assertEqual(gpu["counts"], dict.fromkeys((*stream.GPU_STATUS[1:], "pending"), 1))
        self.assertEqual((gpu["valid_groups"], gpu["groups"], gpu["max_ms"]), (1, 12, 0.000101))
        self.assertEqual(gpu["issue_cpu_ms"], 0.22)
        self.assertTrue(gpu["partial"])
        self.assertIsNone(stream.report(self.ring, interval=14)["selected"]["gpu"]["ms"])
        self.assertNotIn("gpu", stream.report(self.ring, interval=15)["selected"])

    def test_gpu_multiple_groups_and_zero_stamp_not_valid(self):
        self.v2(4)
        self.row(1, frame=50)
        self.row(2, frame=50)
        self.gpu(1, 2, ns=2222222)
        self.row(3, frame=51)
        self.gpu(3, 3, ns=3333333)
        self.row(4, frame=52, outcome=4)
        self.gpu(4, 4)
        r = self.measure()
        self.assertEqual((r["rows"], r["invalid"]), (4, 0))
        gpu = r["gpu"]
        self.assertEqual((gpu["valid_groups"], gpu["orphan_blocks"]), (2, 1))
        self.assertEqual((gpu["total_ms"], gpu["max_ms"]), (5.555555, 3.333333))
        self.assertEqual((gpu["peak"]["frame"], gpu["peak"]["affected_frame"]), (51, 52))
        self.assertTrue(gpu["partial"])

    def test_bad_gpu_payload_does_not_invalidate_cpu_rows(self):
        for kwargs in (dict(status=0), dict(status=12), dict(ns=0), dict(status=7),
                       dict(delay=2), dict(delay=61), dict(status=8, ns=0, delay=61)):
            with self.subTest(kwargs=kwargs):
                self.v2(1)
                self.row(1)
                self.gpu(1, 1, **kwargs)
                r = self.measure()
                self.assertEqual((r["rows"], r["invalid"], r["foreground_ms"]), (1, 0, 0.36))
                self.assertEqual(r["gpu"]["counts"], {"invalid": 1})
                self.assertIsNone(r["gpu"]["max_ms"])
                self.assertIsNone(r["longest_frame"]["gpu"]["ms"])
                self.assertFalse(r["partial"])
                self.assertTrue(r["gpu"]["partial"])

    def test_gpu_reject_wrong_location_duplicate_and_cross_frame(self):
        for bad in ("misplaced", "duplicate", "prefix", "suffix", "other_frame", "zero_first"):
            with self.subTest(bad=bad):
                self.v2(3)
                self.row(1, frame=8, outcome=2)
                self.row(2, frame=9)
                self.row(3, frame=9)
                if bad in ("misplaced", "duplicate"):
                    self.gpu(2, 3, slot=2)
                    if bad == "duplicate":
                        self.gpu(2, 3)
                else:
                    start, end = {"prefix": (3, 3), "suffix": (2, 4),
                                  "other_frame": (1, 3), "zero_first": (0, 3)}[bad]
                    self.gpu(start, end, slot=3)
                r = self.measure()
                self.assertEqual((r["rows"], r["gpu"]["valid_groups"]), (3, 0))
                self.assertEqual(r["gpu"]["counts"], {"invalid": 1})

    def test_gpu_gaps_in_ranges_are_not_a_success(self):
        for edits in ({0: 0}, {31: 0}, {24: 0}, {1: 11, 2: 12}):
            with self.subTest(edits=edits):
                self.v2(3)
                self.row(1)
                self.row(2, edits=edits)
                self.row(3)
                self.gpu(1, 3)
                r = self.measure()
                self.assertEqual(r["gpu"]["valid_groups"], 0)
                self.assertEqual(r["gpu"]["counts"]["incomplete"], 1)
                self.assertGreaterEqual(r["rows"], 2)

    def test_gpu_prefix_overwritten_and_intact_group_after_wrap(self):
        self.v2(4098)
        self.row(3, frame=2)
        self.gpu(1, 3)
        for n in range(4, 4095):
            self.row(n, frame=3, outcome=2)
        for n in range(4095, 4099):
            self.row(n, frame=4)
        self.gpu(4095, 4098, ns=3000)
        r = self.measure()
        self.assertEqual((r["rows"], r["overwritten"], r["torn"]), (4096, 2, 0))
        self.assertEqual(r["gpu"]["counts"], {"incomplete": 1, "valid": 1})
        self.assertEqual(r["gpu"]["total_ms"], 0.003)

    def test_odd_or_changing_header_rejected_even_without_new_cpu_rows(self):
        self.v2(1, revision=5)
        self.row(1)
        with self.assertRaises(ValueError):
            self.measure()
        self.v2(1)
        self.row(1)
        struct.pack_into("<I", self.data, 28, 1)
        with self.assertRaises(ValueError):
            self.measure()
        class Changed(io.BytesIO):
            def read(self, size=-1):
                data = super().read(size)
                if size > 128:
                    struct.pack_into("<I", self.getbuffer(), 24, 4)
                return data

        for header in self.v2, self.v3:
            header(1)
            self.row(1)
            with patch.object(stream.mesh, "_regular", return_value=Changed(self.data)):
                with self.assertRaises(ValueError):
                    self.measure()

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
        for field, value in ((0, 0x31524253), (1, 4), (2, 0), (3, 0), (5, 0), (6, 1), (31, 5)):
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
