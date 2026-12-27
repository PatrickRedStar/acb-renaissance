"""BC1/3 byte and registration checks. All patterns are synthetic."""
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import surface_signals as s


class Signals(unittest.TestCase):
    def test_channels(self):
        pixel=np.array([[[255,0,127,64]]],np.uint8)
        np.testing.assert_allclose(s.components(pixel,'DXT1'),[[[1,-1]]])
        np.testing.assert_allclose(s.components(pixel,'DXT5'),[[[64/127.5-1,-1]]],atol=1.e-6)
        with self.assertRaises(ValueError):s.components(pixel,'DXT3')

    def test_mips(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            for tag,key in [(b'DXT1','00000001'),(b'DXT5','00000002')]:
                info=struct.pack('<4sII4sI',b'HD01',256,128,tag,3)
                for i in range(3):
                    blk=(bytes([77,64])+bytes(6) if tag==b'DXT5' else b'')
                    blk+=struct.pack('<HHI',0xf800 if i==1 else 0x07e0,0,0)
                    info+=blk*(2048>>(i*2))
                (root/(key+'.tex')).write_bytes(info)
                lvl=s.levels(root,key)[128,64]
                self.assertEqual(lvl[-1],1)
                a=s.decode(lvl,(128,64))
                self.assertEqual(a.shape,(64,128,4))
                self.assertEqual(list(a[0,0]),[255,0,0,77 if tag==b'DXT5' else 255])
            with self.assertRaises(ValueError):s.levels(root,'../test')
            (root/'00000003.tex').write_bytes(info[:-1])
            with self.assertRaises(ValueError):s.levels(root,'00000003')

    def test_slope(self):
        y,x=np.indices((32,32))
        c=np.full((32,32,4),255,np.uint8)
        c[:,:,:3]=(x%8*9+y%8*12)[:,:,None]
        gy,gx=np.gradient(c[:,:,0].astype(float))
        n=np.stack((-gx,gy),-1)/100
        out=s.measure(c,n)
        self.assertEqual(out['review'],'aligned_signal')
        self.assertEqual(out['correlation'],[-1.,1.])
        self.assertEqual(s.measure(c,n*0)['review'],'uncertain')
        n[:3]=1
        self.assertEqual(s.measure(c,n)['review'],'invalid_normals')
        c[:,:,3]=0
        self.assertEqual(s.measure(c,n)['review'],'alpha')


if __name__=='__main__':unittest.main()
