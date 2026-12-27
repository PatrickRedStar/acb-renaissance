"""Synthetic results only. Never invoke a lab binary."""
import unittest
from unittest.mock import patch
from pathlib import Path
import tempfile
import lab_suite as suite

REPORT="""DEPTH frame=0 raised=0 lower=104000 cut_mm=10
DEPTH frame=78 raised=24527 lower=79473 cut_mm=10
REJECT EQUAL frame=79
REJECT blend frame=80
SUMMARY frames=80 drawn=60 fallback=18 rejected=2 restored=80
WALL frames=80 mesh=35 parallax=15 warmup=30 restored=80
PASS
"""

class TestLab(unittest.TestCase):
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
        raw=''.join(kind+' near=150 half=6 hidden=0 repeat=150\n' for kind in ('flower','stone','herb'))+'PASS\n'
        self.assertEqual(suite.interpret('dressing',raw)['stone']['half'],6)
        for src,dst in [('herb','flower'),('half=6','half=0'),('repeat=150','repeat=148'),('hidden=0','hidden=1')]:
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
