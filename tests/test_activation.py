from pathlib import Path
import sys,unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from activation import report
class Activation(unittest.TestCase):
    def test_latest(self):
        r=report(['модуль gfx_roma01.dll: a\n','RELIEF draw=ee03349 faces=28 out=64512 color=0\n',
                  'модуль gfx_y6.dll: b\n'])
        self.assertEqual(len(r['missing_evidence']),5)
        self.assertEqual(r['module'],'gfx_y6.dll')
    def test_gate(self):
        r=report(['RELIEF detail=fc1f7b74 code=0 a=4ed5e883 b=10001\n',
                  'RELIEF candidate=fc1f7b74 vertices=130 faces=216\n',
                  'RELIEF draw=fc1f7b74 faces=216 out=55'])
        self.assertFalse(r['materials']['fc1f7b74']['submitted'])
        self.assertEqual(r['materials']['fc1f7b74']['details']['pixel_shader_and_layers'][0],'4ed5e883')
    def test_steep_edge(self):
        rows=['STONE code=15 frame=20 a=82 b=33048\n']
        self.assertNotIn('submitted',report(rows)['roof_edges'])
        rows+=['STONE code=16 frame=22 a=82 b=33048\n','STONE code=16 frame=23 a=40 b=2\n']
        r=report(rows)
        self.assertEqual(r['roof_edges']['submitted']['frame'],22)
        self.assertEqual(r['bad_rows'],1)
    def test_counts(self):
        r=report(['STONE code=0 frame=1 a=2 b=34300\n','RELIEF draw=ee03349 faces=28 out=64512 color=0\n',
                  'RELIEF count=ee03349 frame=1 seen=1 gate=0 state=0 vs=0 source=0 budget=0 far=0 invalid=0 full=0 pending=1 drawn=0\n',
                  'DRESS draw=5 frame=18 triangles=6\n','ATMOS draw=1 frame=28 triangles=2\n',
                  'RELIEF draw=4ca101b6 missing=1\n'])
        self.assertEqual(r['bad_rows'],1)
        self.assertNotIn('OldStone',r['missing_evidence'])
        self.assertEqual(r['mode'],2)
        self.assertEqual(r['effects']['DRESS']['draw'],5)
        self.assertEqual(r['effects']['ATMOS']['triangles'],2)
if __name__=='__main__':unittest.main()
