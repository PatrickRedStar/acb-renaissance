import base64
from pathlib import Path
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parent))
import pebble_summary as p


class Metrics(unittest.TestCase):
    def test_runs(self):
        for bits in (0, 7<<166, (1<<906)|(31<<3500)|(15<<25200)):
            raw = base64.b64decode(p.encode(bits))
            rebuilt = sum(((1<<n)-1)<<(x+160*y) for x,y,n in zip(raw[0::3],raw[1::3],raw[2::3]))
            self.assertEqual(rebuilt,bits)
        for bits in (1,7<<319,1<<25599):
            with self.assertRaises(ValueError):
                p.encode(bits)

    def test_single_pixel_return(self):
        center = 1<<(104*160+80)
        row = [center,center,0,center]+[0]*62+[center]
        data = p.measure(row,True)
        self.assertEqual((data['pulses'],data['returns'],data['center_only']),(2,1,1))
        self.assertEqual((data['gained'],data['area_grew'],data['peak_delta']),(1,1,1))
        self.assertEqual(data['sweep'],2)
        row[3] = 2*center
        self.assertEqual(p.measure(row,True)['center_only'],0)

    def test_full_fade(self):
        row = [3]+[1]*43+[0]*22+[3]
        self.assertEqual(p.measure(row,False)['six_m'],1)
        with self.assertRaises(ValueError):
            p.measure(row,True)
        for malformed in (row[:-1],row[:-1]+[4],row[:-2]+[1,3]):
            with self.assertRaises(ValueError):
                p.measure(malformed,False)


if __name__=='__main__':
    unittest.main()
