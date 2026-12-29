from pathlib import Path
import json
import sys
import tempfile
import unittest

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import point_release as report
from point_summary import Invalid
from edge_summary import shader


class Release(unittest.TestCase):
    def test_counts_peaks_and_energy(self):
        def event(count,peak,rgb):
            return dict(ge8=count,ge16=count,aba8=count//2,aba16=count//2,
                        peak=peak,rgb=rgb,lit=100,frames=61)
        a,b,c=event(7,28,1000),event(4,21,995),event(4,22,1010)
        data=report.describe([(a,b),(b,c),(b,b)])
        self.assertEqual(data['peak'],[28,22,-6])
        self.assertEqual(data['peak_cases'],[1,1,1])
        self.assertEqual(data['aba16_cases'],[1,2,0])
        self.assertEqual(data['ge8'],[15,12,-3])
        self.assertEqual(data['lit_range_pct'],[0,0])
        self.assertEqual(data['rgb_range_pct'],[-.5,1.507538])

    def test_stale_build_or_shader(self):
        path=HERE.parent/'next/light/waft_code.h'
        expected={path.name:path.read_bytes(),'waft_math.h':b'geometry'}
        vs,ps=[shader(path.read_text(),k) for k in ('Vertex','Pixel')]
        with tempfile.TemporaryDirectory() as tmp:
            d=Path(tmp)
            (d/'gfx').mkdir()
            (d/'dist').mkdir()
            for name,blob in expected.items():
                (d/'gfx'/name).write_bytes(blob)
            def module(blob):
                (d/'dist/gfx_roma01.dll').write_bytes(blob)
                (d/'dist/manifest.json').write_text(json.dumps({'module_sha256':report.digest(blob)}))
            for invalid in (vs,ps,vs+ps+ps):
                module(invalid)
                with self.assertRaises(Invalid):
                    report.checks(d,expected)
            module(vs+ps)
            self.assertEqual(report.checks(d,expected)[0],report.digest(vs+ps))
            (d/'dist/gfx_roma01.dll').write_bytes(vs+ps+b'stale')
            with self.assertRaises(Invalid):
                report.checks(d,expected)
            module(vs+ps)
            (d/'gfx/waft_math.h').write_bytes(b'changed')
            with self.assertRaises(Invalid):
                report.checks(d,expected)


if __name__=='__main__':
    unittest.main()
