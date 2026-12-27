"""Synthetic drawlist records. Never reads a capture or opens a game directory."""
import importlib.util
import io
from pathlib import Path
import unittest
from unittest.mock import patch

SCRIPT = Path(__file__).resolve().parents[1] / "tools/evidence.py"
spec = importlib.util.spec_from_file_location("evidence", SCRIPT)
evidence = importlib.util.module_from_spec(spec)
spec.loader.exec_module(evidence)


def snapshot(kinds, hd=3):
    rows = [f"кадр 10 рисований {len(kinds)}"]
    textures = " ".join(["ab", "cd"] + ["0"] * 14)
    for i, kind in enumerate(kinds):
        # A decoy time of 402 ticks catches a parser using field 5 for kind.
        rows.append(f"{i} тр 20 d a 402 {kind:x} ps 1 vs 2 RT 3 800x600 "
                    f"сост 15 0 {hd:x} 0 текст {textures}")
    return io.StringIO("\n".join(rows))


class Evidence(unittest.TestCase):
    def select(self, kinds):
        with patch.object(evidence.gzip, "open", return_value=snapshot(kinds)):
            _, rows, lost = evidence.frame_rows(Path("sample.draws.gz"))
        self.assertEqual(lost, 0)
        return [r[0] for r in rows]

    def test_packed_draw_types(self):
        self.assertEqual(self.select([0x401, 0x402, 0x403, 0x404, 0x502, 0x503, 0x602]), [1])
    def test_strict_target(self):
        source=snapshot([0,0x402,0x402,0x402,0x402]).getvalue().splitlines()
        source[3]=source[3].replace('800x600','400x300')
        source[4]=source[4].replace('15 0 ','15 2 ')
        source[5]=source[5].replace('15 0 ','16 0 ')
        with patch.object(evidence.gzip,'open',return_value=io.StringIO('\n'.join(source))):
            _,rows,lost=evidence.frame_rows(Path('test.draws.gz'),target='800x600')
        self.assertEqual([r[0] for r in rows],[1])
        self.assertEqual(lost,0)

    def test_legacy_untyped_indexed_only(self):
        self.assertEqual(self.select([0, 1, 2, 3]), [0])

    def test_nonexistent_packed_kinds(self):
        self.assertEqual(self.select([0x400, 0x4FF, 0x10402]), [])

    def test_candidates_and_hd_pairs_have_distinct_counts(self):
        target = dict(s0="000000ab", s1="000000cd", vs="00000002", triangles=20)
        with patch.object(evidence, "TARGET", target):
            for mask, hits in ((3, 1), (1, 0)):
                data = snapshot([0x402, 0x401, 0x403], mask)
                with patch.object(evidence.gzip, "open", return_value=data), \
                        patch.object(Path, "glob", return_value=[Path("sample.draws.gz")]), \
                        patch.object(Path, "is_file", return_value=True):
                    report = evidence.snapshots([Path(".")])
                self.assertEqual(report["snapshots"]["recorded_draws"], 3)
                self.assertEqual(report["snapshots"]["indexed_candidates"], 1)
                self.assertEqual(report["exact"]["draws"], hits)


if __name__ == "__main__":
    unittest.main()
