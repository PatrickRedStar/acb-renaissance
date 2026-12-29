"""Sparse synthetic acbw.bin files. No device, game or network access."""
import contextlib
import csv
import io
import json
from pathlib import Path
import tempfile
import unittest

import gap_report as gap
from d3d9 import trace9


class GapReport(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.lab = Path(tmp.name) / "lab"
        self.lab.mkdir()
        self.out = self.lab.parent / "result"

    def fixture(self, pad=0, nested=False, edits=None):
        folder = self.lab / "telemetry" if nested else self.lab
        folder.mkdir(exist_ok=True)
        raw = folder / "acbw.bin"
        with raw.open("wb") as stream:
            stream.truncate(trace9.LENGTH)
            stream.write(trace9.HEADER.pack(trace9.MAGIC, trace9.VERSION, 91234567, 1_000_000,
                                            260+pad, 20800, 0, 0, 0, 0, 0, 81234567, 0, 0))
            off, _, layout = trace9.FRAME
            stamp = trace9.EPOCH + 1_700_000_000 * 10_000_000
            for n in range(1, 261+pad):
                frame = n-pad
                row = [0]*64
                row[0] = row[-1] = n
                row[3] = 0 if n == 1 else 16667
                if frame > 0:
                    row[4], row[12] = 200, 400
                    row[14:16] = [(frame-1)*80+1, 80]
                    row[57:61] = [100, 50, 23, 100]
                if frame == 100:
                    row[3], row[57] = 71123, 70111
                if frame == 190:
                    row[3], row[58], row[59] = 71234, 70222, 57
                for col, value in (edits or {}).get(frame, {}).items():
                    row[col] = value
                stamp += row[3]*10
                row[1:3] = [stamp & 0xffffffff, stamp >> 32]
                stream.seek(off + n*layout.size)
                stream.write(layout.pack(*row))
        return raw

    def test_roundtrip(self):
        # Noise displaces the artificial delays from a plain top-five ranking.
        raw = self.fixture(nested=True, edits={i: {3: 87000, 4: 85000} for i in range(10, 17)})
        stamp = raw.stat().st_mtime_ns
        result = gap.report(self.lab, self.out)
        self.assertEqual(stamp, raw.stat().st_mtime_ns)
        self.assertEqual(sorted(p.name for p in self.out.iterdir()), ["engine-frames.csv", "summary.json"])
        text = (self.out / "summary.json").read_text()
        self.assertEqual(json.loads(text), result)
        for secret in ("91234567", "81234567", "1700000000", str(self.lab), '"id"', '"module"'):
            self.assertNotIn(secret, text)
        self.assertEqual(result["intervals_ge55"], 9)
        self.assertEqual([(r["present"], r["stage"], r["before_draw"], r["pause_ms"])
                          for r in result["pauses"]],
                         [(100, "before_draw", 1, 70.111), (190, "between_draws", 57, 70.222)])
        with (self.out / "engine-frames.csv").open(newline="") as stream:
            rows = list(csv.DictReader(stream))
        self.assertEqual([int(r["frame"]) for r in rows], list(range(1, 261)))
        self.assertEqual(rows[189]["next_draw_id"], "57")
        with self.assertRaises(FileExistsError):
            gap.report(self.lab, self.out)

    def test_startup_presents(self):
        for pad in (1, 2):
            self.fixture(pad=pad)
            result = gap.report(self.lab, self.lab.parent / str(pad))
            self.assertEqual(result["empty_startup"], pad)
            self.assertEqual([r["present"] for r in result["pauses"]], [100+pad, 190+pad])

    def test_reject(self):
        for i, edits in enumerate((
                {190: {59: 56}}, {190: {58: 54999}}, {100: {3: 53000}},
                {100: {3: 155000, 4: 80000}}, {189: {5: 80000}},
                {4: {15: 79}}, {119: {63: 0}}, {260: {63: 0}},
                {190: {26: 16}}, {50: {24: 555}}, {192: {3: 0}},
                {100: {3: 16000, 57: 100}, 101: {3: 73000, 57: 70000}},
        )):
            with self.subTest(case=i):
                self.fixture(edits=edits)
                out = self.lab.parent / str(i)
                with self.assertRaises(ValueError):
                    gap.report(self.lab, out)
                self.assertFalse((out / "summary.json").exists())

    def test_unusable_source(self):
        self.fixture(nested=True)
        self.fixture()
        stdout = io.StringIO()
        with contextlib.redirect_stdout(stdout):
            self.assertEqual(gap.main([str(self.lab), str(self.out)]), 2)
        self.assertFalse(json.loads(stdout.getvalue())["ok"])
        self.assertNotIn(str(self.lab), stdout.getvalue())
        self.assertFalse(self.out.exists())


if __name__ == "__main__":
    unittest.main()
