"""Independent negative checks for the binary silhouette metrics."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parent))
import spikes_summary as s


class Motion(unittest.TestCase):
    def setUp(self):
        self.rows=[]
        for i in range(65):
            t=i/64
            self.rows.append(dict(root='a',step=i,meters=4+t*4,fade=t*t*(3-2*t),
                                  visible=64-i,gained=0,lost=int(i>0),pulses=0,
                                  top=500 if i<64 else 640,z_front=23,z_back=18,z_both=9))

    def read(self):
        return s.trajectory(self.rows,'a',b'\xff'*64,b'\xff'*32)

    def test_control(self):
        self.assertEqual(self.read()['covered'],2080)
        self.assertEqual(s.seeds()[1],[2549,1035,512])

    def test_reject(self):
        for key,value in [('z_front',0),('z_both',30),('z_back',19),('pulses',2),
                          ('root','b'),('step',31),('meters',4),('lost',0),
                          ('visible',63),('top',640),('fade',0)]:
            old=self.rows[32][key]
            self.rows[32][key]=value
            with self.subTest(key=key),self.assertRaises(ValueError):
                self.read()
            self.rows[32][key]=old
        self.rows.pop()
        with self.assertRaises(ValueError):
            self.read()

    def test_rate(self):
        # A smaller object can have fewer returns but a higher rate.
        item=self.read()
        row=dict(old=dict(item,pulses=6),new=dict(item,pulses=5,covered=1040),delta=10)
        values=s.totals([row])
        self.assertEqual((values['reduced'],values['rate_increased']),(1,1))


if __name__=='__main__':
    unittest.main()
