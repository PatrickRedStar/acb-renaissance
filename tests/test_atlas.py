"""Synthetic eligibility checks for the four private atlas jobs."""
from pathlib import Path
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import atlas_rules as a
import material_batch as batch
from atlas_slots import trace


def source():
    return dict(schema=1,items=[dict(diffuse=d,normal=n,kind='review',reason='atlas_or_prop',
                                     s0_s1_frames=5,s0_s1_calls=20,calls=20,reversed_calls=0)
                                for d,(n,_) in a.PAIRS.items()])


class Atlas(unittest.TestCase):
    def test_classify_sampler_paths(self):
        normal=['texld r7.xyzw, v6.xyzw, s0','mul r7.x, r7.w, r7.x','add r5.xy, r7.xyzw, c2.w']
        colour=['texld r9.xyzw, v6.xyzw, s1','mul r9.xyz, r9.xyzw, c7.x']
        twin=['texld r4.xyzw, r6.xyzw, s0','texld r2.xyzw, r5.xyzw, s0',
              'lrp r3.yzw, c1.x, r2.xxyw, r4.xxyw','mul r3.x, r3.w, r3.y','add r0.zw, r3.xyxz, c2.w']
        def classify(seq):
            return trace(['ps_3_0',*seq,*colour])
        self.assertEqual(classify(normal),'single_input')
        self.assertEqual(classify(twin),'dual_blend')
        for bad in [normal[:1],normal[:2],normal[1:],normal*2,twin[:2],twin[:-1],
                    [normal[0].replace('v6','v2'),*normal[1:]],['texldp r1.xyzw, v0.xyzw, s0']]:
            with self.assertRaises(ValueError):
                classify(bad)

    def test_isolation(self):
        queue=a.atlas_queue(source(),a.MANIFEST,a.QUEUE_SHA256)
        self.assertTrue(queue['lab_only'])
        self.assertFalse(queue['approved_for_game'])
        self.assertTrue(a.valid(batch.select(queue,atlas=True)))
        for row in queue['items']:
            with self.assertRaises(ValueError):
                batch.select(dict(items=[row]))
            with self.assertRaises(ValueError):
                batch.select(dict(items=[dict(row,diffuse='00000000')]))

    def test_wrong_binding(self):
        for changed in [dict(s0_s1_calls=0),dict(normal='00000000'),dict(kind='stone'),
                        dict(calls=21),dict(s0_s1_frames=40),dict(reversed_calls=1)]:
            doc=source()
            doc['items'][0].update(changed)
            with self.assertRaises(ValueError):
                a.atlas_queue(doc,a.MANIFEST,a.QUEUE_SHA256)

    def test_wrong_sources(self):
        for doc,manifest,q in [(source(),'0'*64,a.QUEUE_SHA256),(source(),a.MANIFEST,'1'*64),
                                 (dict(schema=1,items=source()['items'][:3]),a.MANIFEST,a.QUEUE_SHA256)]:
            with self.assertRaises(ValueError):
                a.atlas_queue(doc,manifest,q)


if __name__=='__main__':
    unittest.main()
