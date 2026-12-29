"""Synthetic results only. Never invoke a lab binary."""
import unittest
from unittest.mock import patch
from pathlib import Path
import tempfile
import lab_suite as suite
from test_lab import MAPS, PROGRAMS
import pack_guard

class HostVisibility(unittest.TestCase):
    def test_nested_worker_cannot_certify_idle(self):
        with patch.object(Path,'read_text',return_value='codex\n'), patch.object(
                pack_guard.subprocess,'run') as check:
            self.assertFalse(suite.idle())
            check.assert_not_called()
        with patch.object(Path,'read_text',return_value='systemd\n'), patch.object(
                pack_guard.subprocess,'run') as check:
            for status in (0,1,2):
                check.return_value.returncode=status
                self.assertEqual(suite.idle(),status==1)

REPORT="""DEPTH frame=0 raised=0 lower=104000 cut_mm=10
SLOPE frame=1 changed=0
FADE frame=76 once=103761 more=239
SLOPE frame=77 changed=50000
DEPTH frame=78 raised=24527 lower=79473 cut_mm=10
REJECT EQUAL frame=79
REJECT blend frame=80
SUMMARY frames=80 drawn=60 fallback=18 rejected=2 restored=80
LOCAL frame=78 low=67100 mid=14300 high=0 cut_um=10000
WALL frames=80 mesh=35 parallax=15 warmup=30 restored=80
PASS
"""

ISOLATE='ISOLATE bad=5df42f6c good=c28cbda0 reason=3 rejected=2 reports=1 resumed=2 raised=24527 reinit=1'
RTRIM=REPORT.replace('cut_mm=10','cut_mm=1').replace('cut_um=10000','cut_um=1000').replace(
    'LOCAL frame',ISOLATE+'\nLOCAL frame')


class TestLab(unittest.TestCase):
    def test_moulding(self):
        bands=''.join(f'MOULD offset={k} cut_mm={n} old=371 fit=422 repeat=422\n'
                      for k,n in [(44,6),(96,4),(180,6)])
        text=REPORT.replace('LOCAL frame',bands+'LOCAL frame')
        self.assertEqual(suite.interpret('trim2',text)['moulding']['stone']['cut_mm'],4)
        for bad in [REPORT,text.replace('fit=422','fit=423',1),text.replace('old=371','old=422'),
                    text.replace('offset=96','offset=44'),text.replace(bands,bands*2)]:
            with self.assertRaises(ValueError): suite.interpret('trim2',bad)
    def test_map_isolation(self):
        self.assertEqual(suite.interpret('rtrim',RTRIM)['map_isolation'],
                         dict(rejected=2,reports=1,resumed=2,raised=24527,reinit=True))
        self.assertNotIn('map_isolation',suite.interpret('rtrimc',REPORT))
        for bad in ('',ISOLATE+'\n'+ISOLATE,ISOLATE.replace('5df42f6c','c28cbda0'),
                    ISOLATE.replace('good=c28cbda0','good=5df42f6c'),ISOLATE.replace('reason=3','reason=2'),
                    ISOLATE.replace('rejected=2','rejected=1'),ISOLATE.replace('reports=1','reports=2'),
                    ISOLATE.replace('resumed=2','resumed=1'),ISOLATE.replace('raised=24527','raised=24526'),
                    ISOLATE.replace('reinit=1','reinit=0')):
            with self.assertRaises(ValueError): suite.interpret('rtrim',RTRIM.replace(ISOLATE,bad))
        for token,value in (('lower=79473','lower=0'),('cut_mm=1','cut_mm=2'),
                            ('changed=50000','changed=0'),('raised=24527','raised=9999')):
            with self.assertRaises(ValueError): suite.interpret('rtrim',RTRIM.replace(token,value))

    def test_panels(self):
        for name in ('door','door2'):
            data='PANEL old=43000 stepped=22000 repeat=22000\n'+REPORT
            self.assertEqual(suite.interpret(name,data)['stepped_above_cut'],22000)
            for bad in (REPORT,data.replace('repeat=22000','repeat=22001'),data.replace('43000','21999')):
                with self.assertRaises(ValueError): suite.interpret(name,bad)
    def test_tilt(self):
        self.assertEqual(suite.interpret('stone',REPORT)['tilt_pixels'],50000)
        for bad in (REPORT.replace('50000','0'), REPORT.replace('changed=0','changed=1'),
                    REPORT.replace('50000','104001'),REPORT.replace('frame=77','frame=78')):
            with self.assertRaises(ValueError): suite.interpret('stone',bad)
    def test_local_depth(self):
        depth=suite.interpret('stone',REPORT)['local_depth']
        self.assertEqual(depth,dict(low=67100,mid=14300,high=0,cut_um=10000))
        for src,dst in [('LOCAL','OTHER'),('low=67100','low=1'),('mid=14300','mid=67101'),
                        ('high=0','high=1'),('cut_um=10000','cut_um=40000'),
                        ('low=67100','low=104001'),('LOCAL frame=78','LOCAL frame=1')]:
            with self.assertRaises(ValueError):
                suite.interpret('stone',REPORT.replace(src,dst))

    def test_roof(self):
        row='RIM before=0 after=361'
        def roof(s):return suite.interpret('roof',REPORT.replace('PASS',s+'\nPASS'))
        self.assertEqual(roof(row)['rim_pixels'],361)
        for bad in ('',row+'\n'+row,row.replace('=0','=2'),row.replace('361','0'),row.replace('361','5761')):
            with self.assertRaises(ValueError): roof(bad)
    def test_cornice_lip_controls(self):
        source='CORNICE_RIM before=0 after=41 repeat=41 columns=8 peak=9 vertices=15'
        for name in ('cornice','cornicec'):
            guard='CORNICE_GUARD cold=0 warm=0 cull_none=1 cull_cw=1'
            def read(s):
                return suite.interpret(name,REPORT.replace('PASS',guard+'\n'+s+'\nPASS'))
            self.assertEqual(read(source)['cornice_lip'],dict(before=0,pixels=41,columns=8,peak=9,vertices=15,
                             partial_cold=0,partial_warm=0,cull_none=1,cull_cw=1))
            with self.assertRaises(ValueError):
                suite.interpret(name,REPORT.replace('PASS',source+'\nPASS'))
            for bad in ('',source+'\n'+source,source.replace('repeat=41','repeat=40'),
                        source.replace('=0','=1'),source.replace('=8','=545'),
                        source.replace('peak=9','peak=28'),source.replace('peak=9','peak=5'),
                        source.replace('vertices=15','vertices=0')):
                with self.assertRaises(ValueError):
                    read(bad)

    def test_surface_inventory(self):
        names=[Path(exe).stem for exe,_ in PROGRAMS]
        self.assertEqual(len(names),21)
        self.assertEqual(len(set(names)),len(names))
        self.assertEqual(tuple(names),suite.FIXTURES[:-3])
        self.assertEqual(set(MAPS),{Path(s).name for s in suite.FILES if s.startswith('gfx_hd/')})
        for name,key in [('castle','3d35fdda'),('wooddoor','56fe7441'),('rdoor','8737c7d1'),
                        ('deco','0c66edee'),('decoc','0c66edee'),
                        ('fronton','5df42f6c'),('frontonc','5df42f6c'),
                        ('rtrim','c28cbda0'),('rtrimc','c28cbda0')]:
            self.assertIn(name+'.exe',suite.FILES)
            self.assertIn('gfx_hd/w_'+key+'.tex',suite.FILES)
            self.assertEqual(dict(PROGRAMS)[name+'.exe'],['-D'+name.upper()+'_TEST=1'])
            data=RTRIM if name=='rtrim' else REPORT
            self.assertEqual(suite.interpret(name,data)['wall_mesh'],35)
            with self.assertRaises(ValueError):
                suite.interpret(name,data.replace('DEPTH frame=78 raised=24527','DEPTH frame=78 raised=0'))
    def test_surface(self):
        self.assertEqual(suite.interpret('stone',REPORT)['wall_mesh'],35)
        for x in ('REJECT EQUAL','FADE','more=239','SUMMARY','DEPTH frame=78','WALL','PASS','rejected=2','mesh=35'):
            with self.assertRaises(ValueError):suite.interpret('stone',REPORT.replace(x,'missing'))
        with self.assertRaises(ValueError):suite.interpret('stone',REPORT+REPORT)
        with self.assertRaises(ValueError):suite.interpret('stone','FAIL\n'+REPORT)
    def test_paving(self):
        raw='created wide soft\nrecess 51 42 193\nridge 213 210 47\nfar 190 210 193\nrepeat 51 42 193\nPASS\n'
        self.assertEqual(suite.interpret('paving',raw)['pixel_cases'],4)
        for token in ['wide','recess','47','190','repeat 51']:
            with self.assertRaises(ValueError):suite.interpret('paving',raw.replace(token,'0'))
    def test_dressing(self):
        raw=''.join(kind+' near=150 half=46 hidden=0 repeat=150\n' for kind in ('flower','stone','herb'))+'PASS\n'
        self.assertEqual(suite.interpret('dressing',raw)['stone']['half'],46)
        for src,dst in [('herb','flower'),('half=46','half=0'),('stone near=150 half=46','stone near=150 half=29'),('repeat=150','repeat=148'),('hidden=0','hidden=1')]:
            with self.assertRaises(ValueError):suite.interpret('dressing',raw.replace(src,dst))
    def test_atmos(self):
        s='open\nblocked-source\nforeground\nhalf-source\nday\nstale\nrepeat\nPASS\n'
        self.assertEqual(suite.interpret('atmos',s)['scenes'],7)
        with self.assertRaises(ValueError):suite.interpret('atmos',s.replace('stale','repeat'))
    def test_guards(self):
        with tempfile.TemporaryDirectory() as t,patch.object(suite,'check',return_value='abc'),\
             patch.object(suite.subprocess,'run') as program:
            p=Path(t)
            with patch.object(suite,'idle',return_value=False):
                self.assertEqual(suite.run(p,p),75)
            (p/'stone-test.txt').write_text('PASS')
            with patch.object(suite,'idle',return_value=True):
                with self.assertRaises(ValueError):suite.run(p,p)
            program.assert_not_called()
            self.assertFalse((p/'suite.json').exists())
if __name__=='__main__':unittest.main()
