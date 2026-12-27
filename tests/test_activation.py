from pathlib import Path
import sys,unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from activation import report
class Activation(unittest.TestCase):
    def test_skip_recovery(self):
        r=report(['PAVE skip=3 gate=3 frame=10\n','PAVE skip=3 gate=4 frame=70\n',
                  'PAVE skip=3 gate=4 frame=71\n','PAVE skip=3 gate=-1 frame=77\n',
                  'PAVE draw=3 frame=82 faces=3\n'])
        family=r['paving']['families']['3']
        self.assertEqual(family['first_skip'],dict(shader_warmup=10,height_map=70))
        self.assertTrue(family['submitted'])
        self.assertEqual(r['bad_rows'],1)
    def test_first_pool(self):
        r=report(['POOL draw=0 frame=1 faces=34\n','POOL draw=1 frame=2 faces=34\n',
                  'POOL draw=1 frame=3 faces=58\n','POOL draw=1 frame=4 faces=0\n'])
        self.assertEqual(r['effects']['POOL'],dict(draw=1,frame=2,triangles=34))
        self.assertEqual(r['bad_rows'],2)
    def test_paving_candidates_and_build(self):
        rows=['PAVE candidate=1 ps=546f0258 wide=AbCd frame=50\n',
              'PAVE built=2120 frame=51\n','PAVE draw=1 frame=52 faces=4']
        r=report(rows)
        self.assertEqual(r['bad_rows'],0)
        self.assertNotIn('PAVE',r['effects'])
        p=r['paving']
        self.assertEqual(p['built'],dict(frame=51,words=2120))
        self.assertEqual(p['families']['1'],dict(submitted=False,
                         candidate=dict(frame=50,ps='546f0258',wide='0000abcd')))
    def test_paving_first_draw_per_family(self):
        r=report(['PAVE candidate=1 ps=546f0258 wide=abcd frame=50\n',
                  'PAVE candidate=2 ps=11111111 wide=beef frame=53\n',
                  'PAVE draw=1 frame=82 faces=48\n','PAVE draw=3 frame=83 faces=12\n',
                  'PAVE draw=1 frame=90 faces=99\n','PAVE failed=restore\n'])
        self.assertEqual(r['bad_rows'],0)
        f=r['paving']['families']
        self.assertTrue(f['1']['submitted'])
        self.assertEqual(f['1']['first_draw'],dict(frame=82,faces=48))
        self.assertFalse(f['2']['submitted'])
        self.assertEqual(f['3'],dict(submitted=True,first_draw=dict(frame=83,faces=12)))
        self.assertEqual(r['paving']['failures'],['restore'])
    def test_paving_failure_and_reset(self):
        rows=['PAVE failed=shader\n','PAVE draw=0 frame=4 faces=7\n',
              'PAVE draw=4 frame=4 faces=7\n','PAVE draw=1 frame=4 faces=0\n',
              'PAVE draw=2 frame=1\n','PAVE candidate=2 ps=xyz wide=3 frame=10\n',
              'PAVE built=0 frame=22\n','PAVE failed=other\n',
              'PAVE candidate=1 draw=1 frame=11 faces=5\n']
        r=report(rows)
        self.assertEqual(r['bad_rows'],8)
        self.assertEqual(r['paving'],dict(failures=['shader']))
        self.assertNotIn('paving',report(rows+['module gfx_y6.dll: b\n']))
    def test_latest(self):
        r=report(['модуль gfx_roma01.dll: a\n','RELIEF draw=ee03349 faces=28 out=64512 color=0\n',
                  'модуль gfx_y6.dll: b\n'])
        self.assertEqual(len(r['missing_evidence']),15)
        self.assertEqual(r['module'],'gfx_y6.dll')
    def test_slope_selection(self):
        r=report(['RELIEF slope=3d35fdda frame=325 tilted=81 vertices=32760\n',
                  'RELIEF draw=3d35fdda faces=42 out=60648 color=0\n',
                  'RELIEF slope=56fe7441 frame=325 tilted=0 vertices=31620\n',
                  'RELIEF slope=8737c7d1 frame=331 tilted=100 vertices=2\n',
                  'STONE code=17 frame=8 a=1 b=0\n'])
        self.assertEqual(r['slope_fallback'],['color'])
        self.assertEqual(r['slope_draws']['3d35fdda']['tilted'],81)
        self.assertNotIn('TrimsCastel_01A',r['missing_evidence'])
        self.assertIn('R_Door_01A',r['missing_evidence'])
        self.assertEqual(r['bad_rows'],2)
    def test_door(self):
        r=report(['RELIEF draw=f1349b86 faces=22 out=50688 color=0\n'])
        self.assertNotIn('Door_01A',r['missing_evidence'])
        self.assertEqual(r['materials']['f1349b86']['first_mesh']['out'],50688)
    def test_pace(self):
        first='RELIEF pace=56fe7441 frame=25 warm=1 admitted=0 submitted=0 half=0 strong=0 peak=0\n'
        sample='RELIEF pace=56fe7441 frame=70 warm=30 admitted=15 submitted=7 half=3 strong=0 peak=737\n'
        self.assertIn('WoodDoor_01A',report([first])['missing_evidence'])
        r=report([first,sample,sample.replace('half=3','half=8'),sample.replace('peak=737','peak=904')])
        self.assertEqual(r['bad_rows'],2)
        self.assertEqual(r['material_frames']['56fe7441']['half'],3)
        self.assertNotIn('WoodDoor_01A',r['missing_evidence'])
        self.assertNotIn('material_frames',report([first,'module gfx_y8.dll: test\n']))
    def test_architecture(self):
        r=report(['RELIEF draw=567e7f1 faces=336 out=48384 color=1\n',
                  'RELIEF draw=9f798707 faces=76 out=59584 color=1\n'])
        self.assertTrue(r['materials']['0567e7f1']['submitted'])
        self.assertNotIn('Trim_02A',r['missing_evidence'])
        self.assertIn('Trim_01A',r['missing_evidence'])
        self.assertIn('TrimRich_01A',r['missing_evidence'])
    def test_priority(self):
        r=report(['RELIEF priority=567e7f1 frame=26 scans=20 promoted=1\n',
                  'RELIEF priority=f1349b86 frame=29 scans=0 promoted=1\n'])
        self.assertEqual(r['priority_sample']['material'],'Door_02A')
        self.assertEqual(r['bad_rows'],1)
        self.assertIn('Door_02A',r['missing_evidence'])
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
    def test_overhang(self):
        rows=['STONE code=18 frame=13 a=19 b=33048\n']
        self.assertNotIn('submitted',report(rows)['overhang'])
        rows+=['STONE code=19 frame=20 a=19 b=33048\n','STONE code=19 frame=21 a=9 b=2\n']
        r=report(rows)
        self.assertEqual(r['overhang']['built']['full_weight_vertices'],19)
        self.assertEqual(r['overhang']['submitted']['frame'],20)
        self.assertEqual(r['bad_rows'],1)
    def test_post_failures(self):
        r=report(['POST failed=4 frame=70\n','POST failed=4 frame=99\n',
                  'POST failed=12 frame=105\n','POST failed=13 frame=106\n',
                  'POST failed=0 frame=1\n','POST failed=14 frame=1\n','POST failed=1 frame='])
        self.assertEqual(r['bad_rows'],2)
        self.assertEqual(r['post_failures'],dict(depth_transfer=70,particle_cleanup=105,restore_state=106))
    def test_light_sources(self):
        rows=['WAFT source=1 frame=1 embers=8 triangles=62\n',
              'module gfx_roma01.dll : init\n',
              'WAFT source=0 frame=4 embers=0 triangles=64\n',
              'WAFT source=1 frame=5 embers=7 triangles=60\n',
              'WAFT source=1 frame=6 embers=1 triangles=4\n',
              'WAFT source=1 frame=7 embers=9 triangles=2\n',
              'WAFT source=0 frame=8 embers=3 triangles=20\n',
              'WAFT source=1 frame=9 embers=0 triangles=16\n',
              'WAFT source=1 frame=10 embers=5 triangles=15\n',
              'WAFT source=1 frame=11 embers=9 triangles=']
        r=report(rows)
        self.assertEqual(r['bad_rows'],4)
        self.assertEqual(r['light_sources']['lamp']['embers'],0)
        self.assertEqual(r['light_sources']['fire'],dict(frame=5,embers=7,triangles=60))
        self.assertNotIn('ATMOS',r['effects'])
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
