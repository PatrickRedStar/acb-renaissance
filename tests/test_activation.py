from pathlib import Path
import sys,unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from activation import report, PROFILE_KEYS
class Activation(unittest.TestCase):
    def test_moulding(self):
        fit='MOULD fit=1 frame=20 key=9f798707\n'
        draw='MOULD draw=9f798707 frame=24 vertices=33060\n'
        pair=[fit,'CLAY fit=1 frame=21 key=fc1f7b74\n',draw]
        r=report(pair)
        self.assertEqual(r['mould'],dict(fit=1,fit_frame=20,draw_frame=24,vertices=33060))
        self.assertEqual(r['clay'],dict(fit=1,fit_frame=21))
        self.assertNotIn('mould',report(pair+['module gfx_y9.dll: init\n']))
        self.assertIsNone(report([draw])['mould']['fit'])
        self.assertNotIn('draw_frame',report([fit.replace('fit=1','fit=0'),draw])['mould'])
        for bad in [draw.rstrip(),draw.replace('24','19'),draw.replace('33060','34301'),
                    draw.replace('9f798707','fc1f7b74'),fit.replace('9f798707','8e294ee9')]:
            self.assertNotIn('draw_frame',report([fit,bad])['mould'])
    def test_clay_draw_and_fit(self):
        fit='CLAY fit=1 frame=1033 key=fc1f7b74\n'
        draw='CLAY draw=fc1f7b74 frame=1048 vertices=33048\n'
        self.assertEqual(report([fit,draw])['clay'],dict(fit=1,fit_frame=1033,draw_frame=1048,vertices=33048))
        self.assertIsNone(report([draw])['clay']['fit'])
        self.assertNotIn('draw_frame',report([fit])['clay'])
        self.assertNotIn('clay',report([fit,draw,'module gfx_y9.dll: init\n']))
        self.assertNotIn('draw_frame',report([fit.replace('fit=1','fit=0'),draw])['clay'])
        for bad in [draw.rstrip(),draw.replace('1048','0'),draw.replace('33048','0'),
                    draw.replace('33048','34301'),draw.replace('fc1f7b74','0'),draw.replace('frame','fit=1 frame')]:
            self.assertNotIn('draw_frame',report([fit,bad])['clay'])

    def test_reflection_fallback_is_not_an_active_variant(self):
        x=report(['POOL draw=1 frame=34 faces=104\n','FILM failed=1 frame=37 input=2\n'])
        self.assertIn('POOL',x['effects'])
        self.assertNotIn('FILM',x['effects'])
        self.assertEqual(x['film_failed'],{'2':dict(frame=37,input=2)})
    def test_reflection_draw(self):
        ok='FILM draw=1 frame=40 input=1 faces=139\n'
        x=report([ok,ok.replace('40','60')])
        self.assertEqual(x['effects']['FILM'],dict(draw=1,frame=40,input=1,triangles=139))
        for bad in [ok.rstrip(),ok.replace('input=1','input=0'),ok.replace('139','0'),
                    ok.replace('1 faces','1 input=1 faces'),ok.replace('draw=1','failed=1')]:
            self.assertNotIn('FILM',report([bad])['effects'])
        self.assertNotIn('FILM',report([ok,'module gfx_y9.dll: init\n'])['effects'])
    head='PAVEMESH family=1 frame=1 nv=4 faces=2 vs=eccbb5a1 bytes=1832 b15=0 fail=0 decl=700,508,50c,910,10400,414 uv=12500,-5000 mix=20000,7500,31250,-1250\n'
    tail='PAVEBUF family=1 frame=1 v0=96,64,6,0,1,24,1 v1=16,64,6,0,1,4,1 ib=12,65,7,0,1 span=7 full=7\n'
    def test_pave_mesh(self):
        x=report([self.head,self.tail])['paving_mesh']
        self.assertEqual((x['records'],x['matched']),(1,1))
        r=x['last'][0]
        self.assertEqual(r['layout']['ao4'],dict(stream=1,type=4,offset=0))
        self.assertEqual(r['buffers']['ib']['format'],101)
        self.assertEqual(r['uv'],[1.25,-.5])
        self.assertEqual(r['mix'],[2,.75,3.125,-.125])
        self.assertNotIn('paving_mesh',report([self.head,self.tail,'module gfx_y9.dll: init\n']))
    def test_pave_bad_pair(self):
        for rows in ([self.tail],[self.head,'module gfx_roma01.dll: init\n',self.tail],
                     [self.head,self.tail.replace('frame=1','frame=2')],
                     [self.head.replace('vs=eccbb5a1','vs=0'),self.tail],
                     [self.head,self.tail.replace('span=7','span=3')],
                     [self.head.replace('fail=0','fail=0 fail=8'),self.tail],
                     [self.head.replace('910','oops'),self.tail]):
            r=report(rows)
            self.assertEqual(r['bad_rows'],1)
            self.assertNotIn('paving_mesh',r)
        self.assertNotIn('paving_mesh',report([self.head,self.tail.rstrip()]))
    def test_pave_bounded_samples(self):
        r=report([self.head.replace('fail=0','fail=180'),self.tail]*13)
        self.assertEqual(r['paving_mesh']['matched'],0)
        self.assertEqual(len(r['paving_mesh']['last']),9)
        self.assertEqual(r['paving_mesh']['last'][0]['issues'],['uv_scale','blend_constants'])
    def test_profile_order_matches_dll(self):
        import re
        h=(Path(__file__).resolve().parents[1]/'next/surfaces/stone_budget.h').read_text()
        table=h.split('static const SwMaterial swMat[]=',1)[1].split('};',1)[0]
        self.assertEqual(tuple(re.findall(r'\{0x[0-9a-f]{8}u,0x([0-9a-f]{8})u,',table)),PROFILE_KEYS)
    def test_height_failure_is_local_and_other_mesh_draws(self):
        r=report(['STONE code=0 frame=1 a=2 b=34300\n',
                  'STONE code=14 frame=10 a=16 b=4 key=C28CBDA0\n',
                  'RELIEF draw=ee03349 faces=28 out=64512 color=0\n'])
        self.assertEqual((r['bad_rows'],r['errors'],r['mode']),(0,[],2))
        self.assertEqual(r['height_failures'],{'c28cbda0':dict(
            profile=16,material='RMA_A_Trim_02A',frame=10,reason_code=4,reason='lock')})
        self.assertTrue(r['materials']['0ee03349']['submitted'])
        self.assertNotIn('OldStone',r['missing_evidence'])
        self.assertIn('RMA_A_Trim_02A',r['missing_evidence'])

    def test_height_failure_reason_codes_and_key_order(self):
        # Colour keys in swMat order. Include profile zero and a leading zero.
        keys=('fc1f7b74','0ee03349','8cf6cf8c','4ca101b6','a9ad9535','f1349b86',
              '9f798707','8e294ee9','0567e7f1','b1ac1478','3d35fdda','56fe7441',
              '8737c7d1','99ec77c0','0c66edee','5df42f6c','c28cbda0','2b8ea71f','97e85d8b')
        reasons=('desc_or_null','format_or_pool','size','lock','pitch_or_pointer','unlock')
        rows=[f'STONE code=14 frame={n} a={n} b={1+n%6} key={key}\n'
              for n,key in enumerate(keys)]
        r=report(rows)
        self.assertEqual((r['errors'],r['bad_rows']),([],0))
        self.assertEqual(set(r['height_failures']),set(keys))
        for n,key in enumerate(keys):
            event=r['height_failures'][key]
            self.assertEqual((event['profile'],event['reason']),(n,reasons[n%6]))

    def test_height_legacy_and_reset(self):
        legacy='STONE code=14 frame=77 a=0 b=0\n'
        r=report([legacy,'STONE code=11 frame=79 a=50 b=0\n'])
        self.assertEqual(r['errors'],[14,11])
        self.assertNotIn('height_failures',r)
        rows=[legacy,'module gfx_roma01.dll: init\n',
              'RELIEF draw=fc1f7b74 faces=216 out=54000 color=0\n',
              'STONE code=14 frame=88 a=0 b=1 key=fc1f7b74\n',
              'STONE code=14 frame=99 a=0 b=6 key=fc1f7b74\n']
        r=report(rows)
        self.assertTrue(r['materials']['fc1f7b74']['submitted'])
        self.assertEqual(r['height_failures']['fc1f7b74']['frame'],88)
        self.assertEqual(r['errors'],[])
        self.assertNotIn('height_failures',report(rows+['модуль gfx_y9.dll: init\n']))

    def test_height_reject_corruption_without_global_or_local_fault(self):
        fields=['frame=1 a=1 b=1 key=fc1f7b74',     # index disagrees
                'frame=1 a=1 b=1 key=37b3f468',     # normal, not colour
                'frame=1 a=1 b=1 key=ee03349',      # missing leading digit
                'frame=1 a=1 b=1 key=00ee03349',
                'frame=1 a=1 b=1 key=0ee0334x',
                'frame=1 a=1 b=1 key=01234567',
                'frame=1 a=1 b=1 key=',
                'frame=1 a=1 b=1',
                'frame=1 a=0 b=1',
                'frame=1 a=0 b=0 key=fc1f7b74',
                'frame=1 a=1 b=7 key=0ee03349',
                'frame=1 a=-1 b=1 key=c28cbda0',
                'frame=1 a=17 b=1 key=c28cbda0',
                'frame=1 a=0_1 b=1 key=0ee03349',
                'frame=-1 a=1 b=1 key=0ee03349',
                'frame=2147483648 a=1 b=1 key=0ee03349',
                'frame=1 a=1 b=1 key=0ee03349 key=0ee03349',
                'frame=1 a=1 b=1 key=0ee03349 code=13',
                'frame=1 a=0 b=0 key',
                'frame=1 a=0']
        rows=['STONE code=14 '+x+'\n' for x in fields]
        r=report(rows+['STONE code=14 frame=1 a=1 b=1 key=0ee03349'])
        self.assertEqual((r['bad_rows'],r['errors']),(len(fields),[]))
        self.assertNotIn('height_failures',r)
        self.assertFalse(r['materials'])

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
        self.assertEqual(len(r['missing_evidence']),19)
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

    def test_cornice_lip(self):
        rows=['STONE code=18 frame=5 a=9 b=33048\n','STONE code=20 frame=14 a=21 b=32400\n']
        self.assertNotIn('submitted',report(rows)['cornice_lip'])
        rows+=['STONE code=21 frame=26 a=21 b=32400\n','STONE code=21 frame=29 a=109 b=41\n']
        r=report(rows)
        self.assertEqual(r['cornice_lip']['built']['full_weight_vertices'],21)
        self.assertEqual(r['cornice_lip']['submitted']['frame'],26)
        self.assertNotIn('submitted',r['overhang'])
        self.assertEqual(r['bad_rows'],1)
        details=report(['RELIEF detail=99ec77c0 code=7 a=3 b=0\n',
                        'RELIEF detail=99ec77c0 code=8 a=2 b=0\n'])['materials']['99ec77c0']['details']
        self.assertEqual(details['cornice_partial_buffers'][0],'00000003')
        self.assertEqual(details['cornice_cull_mode'][0],'00000002')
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
    def test_dressing_layout(self):
        import re
        h=(Path(__file__).resolve().parents[1]/'next/dressing/dressing.h').read_text()
        constants=[int(re.search(key+r'\s*=\s*(\d+)',h)[1]) for key in ('ND_PEBBLE','ND_FLOWER','ND_LIMIT')]
        self.assertEqual(constants,[5,14,16])
        combos={}
        for stones in range(17):
            for plants in range(17-stones):
                if plants+stones:
                    combos.setdefault(15*stones+42*plants,[]).append(dict(stones=stones,plants=plants))
        for triangles,expected in combos.items():
            r=report(['module gfx_roma01.dll: init\n',f'DRESS draw=1 frame=23 triangles={triangles}\n'])
            self.assertEqual(r['dressing']['latest']['possibilities'],expected)
            self.assertEqual(r['dressing']['confirmed'],int(all(x['stones'] for x in expected)))
            self.assertEqual(r['dressing']['ambiguous'],int(len(expected)>1))
    def test_dressing_samples(self):
        log=['модуль gfx_roma01.dll: init\n','DRESS draw=1 frame=2 triangles=210\n',
             'DRESS draw=7200 frame=33 triangles=57\n','DRESS draw=14400 frame=61 triangles=42\n']
        r=report(log)
        d=r['dressing']
        self.assertEqual((d['samples'],d['ambiguous'],d['confirmed']),(3,1,1))
        self.assertEqual(d['first_stone_draw']['frame'],33)
        self.assertEqual(d['latest']['frame'],61)
        self.assertNotIn('dressing',report(log+['module gfx_y9.dll: init\n',log[1]]))
        self.assertNotIn('dressing',report(log[1:]))
    def test_dressing_rejects_bad_samples(self):
        row='DRESS draw=1 frame=7 triangles=30\n'
        log=['module gfx_roma01.dll: init\n',row,row,'DRESS draw=2 frame=-1 triangles=30\n',
             'DRESS draw=2 frame=5 triangles=15 triangles=42\n','DRESS draw=3 frame=9 triangles=6\n',
             'DRESS draw=4 frame=11 triangles=687\n','DRESS draw=5 frame=13 triangles=15']
        r=report(log)
        self.assertEqual(r['bad_rows'],5)
        self.assertEqual(r['dressing']['samples'],1)
        self.assertEqual(r['effects']['DRESS']['draw'],1)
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
