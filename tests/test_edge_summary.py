from pathlib import Path
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parent))
import edge_summary


def fixture(holdout=False):
    lines=[name+' draws=1' for name in ('open','blocked-source','foreground','half-source',
                                         'day','stale','repeat')]
    for distance in (4,8):
        for fire in (0,1):
            for motion in (0,1):
                tag=f'fire={fire} motion={motion}'
                for j in range(32):
                    value=11.25*(j+.5*holdout)
                    lines.append(f'ANGLE {tag} deg={value:.2f} outer=50,20 whole=54,42 channel=9,16')
                lines.append(f'EDGE {tag} frames=1728 wins=32/32 main=8/8 peak=50,20 mean=50.00,20.00 '
                             'whole=54,42 channel=9,16 blocked=0')
                lines.append(f'TAIL distance={distance} ge4=600,455 ge8=50,34 ge16=0,3')
    return lines+['PASS']


class Summary(unittest.TestCase):
    def test_both_sequences(self):
        for mode in (False,True):
            lines=fixture(mode)
            groups=edge_summary.parse(lines,mode)
            self.assertEqual(len(groups),8)
            self.assertEqual(sum(r['whole_improved'] for r in groups),256)
            self.assertEqual(groups[-1]['changes_ge16'],[0,3])
            self.assertEqual(groups[0]['channel_regressions'],32)
            with self.assertRaises(ValueError):
                edge_summary.parse(lines,not mode)

    def test_reject_incomplete_and_inconsistent(self):
        lines=fixture()
        for row,old,new in [(7,'0.00','1.00'),(10,'50,20','49,20'),(12,'54,42','54,10'),
                            (39,'32/32','30/32'),(39,'blocked=0','blocked=1'),
                            (40,'ge16=0,3','ge16=1,3'),(40,'ge8=50,34','ge8=601,34'),
                            (40,'distance=4','distance=8'),(-1,'PASS','FAIL')]:
            test=lines[:]
            test[row]=test[row].replace(old,new)
            with self.assertRaises(ValueError):
                edge_summary.parse(test)
        with self.assertRaises(ValueError):
            edge_summary.parse(lines[1:])


if __name__=='__main__':
    unittest.main()
