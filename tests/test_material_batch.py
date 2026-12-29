"""Synthetic fixtures only. Run C++ worker with ASan/UBSan and independent BC decoder."""
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

TOOLS=Path(__file__).resolve().parents[1]/'tools'
sys.path.insert(0,str(TOOLS))
import check_material_pack as qc
import material_batch as batch

def terrain(w,h,normal,bc3):
    prefix=struct.pack('<4sII4sI',b'HD01',w,h,b'DXT5' if bc3 else b'DXT1',max(w,h).bit_length())
    raw=bytearray(prefix)
    while True:
        for y in range((h+3)//4):
            for x in range((w+3)//4):
                if bc3:
                    v=128+(0,18,40,52,36,13,0,-13,-36,-52,-40,-18)[x%12]
                    raw.extend(bytes([v+2,v-2,22,10,40,9,65,21] if normal else
                                     [213,14,219,182,109,219,182,109]))
                if normal:
                    top,low=(0xfc10,0xfbef) if bc3 else (0x8c5f,0x7bdf)
                else:
                    top=low=0x94b1 if x%17 else 0x7bcf
                    if not bc3:low-=1
                raw.extend(struct.pack('<HHI',top,low,0xfab0a000 if y%5 else 0xecb06001))
        if w==1 and h==1:break
        w,h=max(1,w//2),max(1,h//2)
    return bytes(raw)

class Worker(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory()
        cls.folder=Path(cls.tmp.name)
        cls.exe=cls.folder/'worker'
        subprocess.run(['clang++','-std=c++17','-fsanitize=address,undefined',
                        '-fno-sanitize-recover=all','-Wall','-Wextra','-Werror','-O1',
                        TOOLS/'reliefpack/worker.cpp','-o',cls.exe],check=True)
    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def pair(self,c,n,kind,success=True):
        folder=Path(tempfile.mkdtemp(dir=self.folder))
        src=folder/'src';dst=folder/'dst'
        src.mkdir();dst.mkdir()
        (src/'00000001.tex').write_bytes(c)
        (src/'00000002.tex').write_bytes(n)
        run=subprocess.run([self.exe,src,dst,'00000001','00000002',kind],
                           capture_output=True,text=True)
        self.assertEqual(run.returncode,0 if success else 2,kind+': '+run.stderr[:300])
        self.assertEqual((src/'00000001.tex').read_bytes(),c)
        self.assertEqual((src/'00000002.tex').read_bytes(),n)
        if not success:
            self.assertFalse(list(dst.iterdir()))
            return
        hashes=[]
        for i,b in enumerate((c,n),1):
            result=(dst/f'{i:08x}.tex').read_bytes()
            self.assertNotEqual(b,result)
            self.assertEqual(len(result),len(b))
            self.assertEqual(b[:20],result[:20])
            fmt,levels=qc.layout(b[:20])
            start=20
            for w,h,size in levels:
                old=b[start:start+size];new=result[start:start+size];start+=size
                if max(w,h)<=128:
                    self.assertEqual(old,new)
                    continue
                metrics=qc.level_stats(old,new,w,h,fmt,'normal' if i==2 else 'diffuse')
                metrics['pixels']=w*h
                self.assertEqual(qc.classify(metrics),([],[]))
                for field in ('new_edges','mask_flips','new_wrap_edges','alpha_blocks_changed','xy_outside_added'):
                    self.assertEqual(metrics.get(field,0),0,field)
            hashes.append(hashlib.sha256(result).hexdigest())
        return hashes

    def test_recipes(self):
        c,n=terrain(1024,256,False,True),terrain(1024,256,True,True)
        # Contour needs two scales of independent height evidence and an
        # exact key pair. Reject arbitrary synthetic keys even on valid BC.
        self.pair(c,n,'contour',False)
        free=batch.KINDS-{'contour'}
        outputs={k:tuple(self.pair(c,n,k)) for k in sorted(free)}
        self.assertEqual(len(set(outputs.values())),len(free))
        self.assertEqual(outputs['tile'],tuple(self.pair(c,n,'tile')))

    def test_mixed_footprints_and_bc1(self):
        self.pair(terrain(1024,512,False,False),terrain(512,256,True,False),'stone')
        self.pair(terrain(512,256,False,True),terrain(1024,512,True,True),'wood')

    def test_reject(self):
        c,n=terrain(256,256,False,False),terrain(256,256,True,True)
        self.pair(c[:-1],n,'tile',False)
        self.pair(c,n,'unknown',False)
        self.pair(c,terrain(256,128,True,True),'metal',False)
        self.pair(c,terrain(256,256,False,True),'tile',False)
        self.pair(c[:20]+b'\0\0\0\0\xff\xff\xff\xff'+c[28:],n,'tile',False)
        self.pair(c[:12]+b'DXT3'+c[16:],n,'tile',False)

    def test_queue(self):
        row={'diffuse':'00111111','normal':'00222222','kind':'wood','frames':4,'calls':5}
        self.assertEqual(batch.select({'items':[row,dict(row,kind='review')]}),[row])
        for bad in [row,dict(row,kind='unknown'),dict(row,diffuse='../foo')]:
            with self.assertRaises(ValueError):batch.select({'items':[row,bad]})

if __name__=='__main__':unittest.main()
