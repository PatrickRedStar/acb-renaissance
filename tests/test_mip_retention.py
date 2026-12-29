from pathlib import Path
import tempfile
import hashlib
import unittest
import json
import struct
import numpy as np
import mip_retention as r

class Contrast(unittest.TestCase):
    def test_constant(self):
        zeros=np.full((8,8,2),123,dtype=np.float32)
        self.assertEqual(r.bands(zeros),(0,0))
        zeros[:,4:,0]+=2
        self.assertEqual(r.bands(zeros),(32,8))
        zeros[:,::2,1]+=3
        self.assertEqual(r.bands(zeros),(536,8))

    def test_scales(self):
        a,b=r.bands(np.arange(128,dtype=np.float32).reshape(8,8,2))
        info=r.summarize([dict(mip=1,pixels=64,absolute=128,normal='a',before=a,after=a*.25,
                              macro_before=b,macro_after=b*.81)],1)
        self.assertEqual(info['changed_levels']['neighbour_rms_ratio'],.5)
        self.assertEqual(info['changed_levels']['block_rms_ratio'],.9)
        self.assertEqual(info['by_mip']['1']['xy_mae'],1)

    def test_protected(self):
        with tempfile.TemporaryDirectory() as d:
            old=Path(d)/'control'
            new=Path(d)/'candidate'
            a,b='00000001','00000002'
            head=struct.pack('<4sII4sI',b'HD01',512,512,b'DXT1',3)
            payload=head+bytes((512**2+256**2+128**2)//2)
            for root in (old,new):
                (root/'gfx_r01').mkdir(parents=True)
            def put(root,key,offset=None):
                raw=bytearray(payload)
                if offset is not None:raw[offset]=224
                (root/'gfx_r01'/(key+'.tex')).write_bytes(raw)
                return dict(source='source',result=hashlib.sha256(raw).hexdigest(),bytes=len(raw))
            files={key+'.tex':put(old,key) for key in (a,b)}
            (old/'pack.json').write_text(json.dumps(dict(files=files)))
            (old/'materials.json').write_text(json.dumps(dict(pairs=[dict(diffuse=a,normal=b)])))
            def trial(c,n):
                files={a+'.tex':put(new,a,c),b+'.tex':put(new,b,n)}
                (new/'batch.json').write_text(json.dumps(dict(items=[dict(files=files,status='encoded')])))
                return r.compare(old,new)
            for c,n in ((20,None),(None,20),(None,-8)):
                with self.assertRaises(ValueError):trial(c,n)
            self.assertEqual(trial(None,None),([],1))
            rows,n=trial(None,20+512**2//2)
            self.assertEqual((n,len(rows),rows[0]['mip']),(1,1,1))
            self.assertGreater(rows[0]['absolute'],0)

if __name__=='__main__':unittest.main()
