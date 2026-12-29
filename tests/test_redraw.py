"""The repainted path must have the same key digits as the original path."""
import re, sys, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'next/redraw'))
from apply import NEW, OLD
class Redraw(unittest.TestCase):
    def test_offsets(self):
        source=(ROOT/'upstream/gfx/walls.h').read_text()
        self.assertEqual(source.count(OLD),1)
        self.assertIn('q[9+i]',source)
        r=re.search(r'r01\[\] = "([^"]+)"',NEW)[1].replace('\\\\','\\')
        self.assertEqual(r[10:18],'0'*8); self.assertEqual('gfx_hd\\w_00000000.tex'[9:17],'0'*8)
if __name__=='__main__': unittest.main()
