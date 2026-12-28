"""Synthetic results only. Never invoke a lab binary."""
import unittest
from unittest.mock import patch
from pathlib import Path
import tempfile
import lab_suite as suite
from test_lab import MAPS, PROGRAMS

REPORT="""DEPTH frame=0 raised=0 lower=104000 cut_mm=10
SLOPE frame=1 changed=0
SLOPE frame=77 changed=50000
DEPTH frame=78 raised=24527 lower=79473 cut_mm=10
REJECT EQUAL frame=79
REJECT blend frame=80
SUMMARY frames=80 drawn=60 fallback=18 rejected=2 restored=80
LOCAL frame=78 low=67100 mid=14300 high=0 cut_um=10000
WALL frames=80 mesh=35 parallax=15 warmup=30 restored=80
PASS
"""

class TestLab(unittest.TestCase):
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
            self.assertEqual(suite.interpret(name,REPORT)['wall_mesh'],35)
            with self.assertRaises(ValueError):
                suite.interpret(name,REPORT.replace('DEPTH frame=78 raised=24527','DEPTH frame=78 raised=0'))
    def test_surface(self):
        self.assertEqual(suite.interpret('stone',REPORT)['wall_mesh'],35)
        for x in ('REJECT EQUAL','SUMMARY','DEPTH frame=78','WALL','PASS','rejected=2','mesh=35'):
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
