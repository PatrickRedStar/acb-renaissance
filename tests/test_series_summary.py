from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parent))
import series_summary as series
from stream_lab import address_space


def fixture():
    samples=[]
    rows=[]
    for g,(w,h) in enumerate(series.SHAPES):
        for i in range(6):
            frame=51+g*17+i//2*3+i%2
            size={(2048,2048):5592452,(4096,4096):22369668}.get((w,h),11184868)
            rows.append(dict(width=w,height=h,frame=frame,affected_frame=frame+1,
                             pair=3*g+i//2+1,key=f'{0x7300d001+6*g+i:08x}',
                             mips=13 if g else 12,uploaded_bytes=size,
                             phases_ms={k:1.0 for k in series.PHASES},
                             foreground_ms=10,upload_ms=11+i,interval_ms=20,gpu_ms=0.1))
        for p in range(3):
            for k,c in enumerate((5,8,4)):
                samples.append(f'{g} {p} {k} 4096 {4096*c} 4096 {4096*(10-c)} 8192\n')
    with tempfile.TemporaryDirectory() as tmp:
        path=Path(tmp)/'memory'
        path.write_text(''.join(samples))
        vm=address_space(path)
    return dict(proxy_sha256='0'*64,module_sha256='1'*64,fixture_sha256='2'*64,
                gpu=dict(version=3,valid_groups=29,groups=29,partial=False),series=rows,
                mode='series',pairs=12,mips_verified=306,checked_pixels_per_draw=76800,
                frames=118,address_space=vm),samples


class Series(unittest.TestCase):
    def test_complete(self):
        d,_=fixture()
        d['private']='omitted'
        out=series.summary(d)
        self.assertNotIn('private',out)
        self.assertEqual(out['bytes_in_queue_tests'],301991136)
        self.assertEqual(out['layouts'][1]['times']['upload_ms'],dict(median=13.5,peak=16))
        self.assertEqual(out['layouts'][2]['peak_upload_frame'],92)
        self.assertEqual(out['layouts'][3]['committed_change_bytes'],
                         dict(queued=[12288]*3,drained=[-4096]*3))

    def test_corruption(self):
        d,_=fixture()
        for row,k,v in [(d['series'][6],'width',4096),(d['series'][7],'mips',12),
                        (d['series'][10],'uploaded_bytes',11184867),
                        (d['series'][5]['phases_ms'],'heap_free',1.5),
                        (d['series'][1],'frame',53),(d['series'][4],'gpu_ms',float('nan')),
                        (d['gpu'],'version',2),(d,'fixture_sha256','local/file'),
                        (d['address_space']['samples'][7],'free',124)]:
            old=row[k]
            row[k]=v
            with self.assertRaises(ValueError):
                series.summary(d)
            row[k]=old

    def test_memory(self):
        _,s=fixture()
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/'vm'
            for bad in [s[:-1],s[1:]+s[:1],s[:1]+s,
                        [s[0].replace('8192','123')]+s[1:],
                        [s[0].replace('8192','40960')]+s[1:],
                        [s[0].replace('8192','-4096')]+s[1:]]:
                p.write_text(''.join(bad))
                with self.assertRaises((ValueError,RuntimeError)):
                    address_space(p)


if __name__=='__main__':
    unittest.main()
