"""Synthetic captures only. Do not copy real frames or private traces here."""
import gzip
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import episodes as e


def fixture():
    frames=[]
    draws=[]
    materials={}
    for i,k in enumerate(('A','B','C')):
        materials[k]=dict(key=k,vs='0x00010000',ps='0x00020000',rt='a',width=640,height=360,format=21,
                          actual_state=False,unknown_shader=False,
                          textures=[dict(slot=1,type='crc',id='0x%08x'%(10+i)),
                                    dict(slot=2,type='com',id='0x%08x'%(1+i))])
    for n in range(1,8):
        first=1+len(draws)
        frames.append(dict(id=9,frame=n,epoch=100+n/60,module='gfx_roma01.dll',flags=[],
                           thread_skips=0,location=dict(partial=False,diagnostic=False),probe_ms=0,
                           first_seq=first,draw_count=3,present_result='0x00000000'))
        for i,k in enumerate(('A','C' if n==5 else 'B','A')):
            draws.append(dict(frame=n,seq=first+i,draw_id=i+1,primitives=30,kind='DIP',primitive_type=4,
                              material=k,material_available=True,result='0x00000000'))
    times=[100+i/60+.002 for i in range(1,16)]
    events=[dict(kind=k,repeats=3,at=times[i],detail='strong=40 lag=1')
            for k,i in (('flash',1),('shimmer',4),('shimmer',11))]
    return (dict(events=events,frame=2,delta=-2,times=times),
            dict(id=9,frame=2,incomplete=False,warnings=[],missing_frames=0,missing_draws=0,
                 missing_materials=[],frames=frames,draws=draws,materials=materials,pixels=[]))


class Episodes(unittest.TestCase):
    def setUp(self):
        self.m,self.s=fixture()
    def report(self):
        return e.summarize(self.m,self.s,Path('.'))['events']
    @patch.object(e,'sampled_slots',return_value={1,2})
    def test_alignment_and_aba(self,_):
        a,b,c=self.report()
        self.assertEqual((a['offset'],b['offset'],c['skip']),(0,3,'outside_window'))
        self.assertEqual(b['shifted_aba_counts'],[0,0])
        t=b['triplet']
        self.assertEqual((t['known'],t['actual_states'],t['stable_neighbor_count']),(3,0,1))
        self.assertEqual(t['examples'][0]['aba'],{'s1':['crc:0x0000000b','crc:0x0000000c']})
        self.assertNotIn('s2',t['examples'][0]['aba'])
        self.s['draws'][12]['primitives']=31
        self.assertFalse(self.report()[1]['triplet']['examples'][0]['stable_neighbors'])
        self.s['draws'][13]['primitives']=31
        self.assertFalse(self.report()[1]['triplet']['aba_count'])
    def test_shader_and_unknown(self):
        c=self.s['materials']['C']
        c['ps']='0x000000ff'
        self.assertIn('ps',self.report()[1]['triplet']['examples'][0]['aba'])
        c['unknown_shader']=True
        self.assertEqual(self.report()[1]['triplet']['known'],2)
    def test_unsupported_or_misaligned(self):
        self.m['events'][1]['detail']='untracked'
        self.assertEqual(self.report()[1]['skip'],'unknown_lag')
        self.m['events'][1]['detail']='lag=2'
        self.assertEqual(self.report()[1]['lag'],2)
        self.m['times'][6]+=.011
        self.assertEqual(self.report()[1]['skip'],'misaligned_neighbors')
    def test_reject_partial_or_mixed(self):
        for obj,key,bad in [(self.s,'incomplete',True),(self.s,'missing_materials',['A']),
                            (self.s['frames'][2],'module','other.dll'),(self.s['frames'][1],'thread_skips',1),
                            (self.s['frames'][5],'draw_count',5),(self.s['draws'][4],'seq',7),
                            (self.s['draws'][6],'material_available',False),(self.m,'delta',.1)]:
            with self.subTest(key=key):
                good=obj[key]
                obj[key]=bad
                with self.assertRaises(ValueError): self.report()
                obj[key]=good
    def test_index_is_not_verification(self):
        with tempfile.TemporaryDirectory() as tmp:
            d=Path(tmp)/'test'
            d.mkdir()
            (d/'meta.json').write_text(json.dumps(self.m))
            self.s['incomplete']=True
            with gzip.open(d/'draws.json.gz','wt') as f: json.dump(self.s,f)
            counts=e.shortlist(Path(tmp),'gfx_roma01.dll')['counts']
            self.assertEqual((counts['to_check'],counts['shimmer']),(1,2))
            self.assertEqual(e.shortlist(Path(tmp),'other.dll')['candidates'],[])
            index=e.shortlist(Path(tmp),'gfx_roma01.dll')
            rejected=e.verify_batch(Path(tmp),index,None,1)
            self.assertIn('test',rejected['rejected'])
            self.s['incomplete']=False
            with gzip.open(d/'draws.json.gz','wt') as f: json.dump(self.s,f)
            index['candidates']*=2
            batch=e.verify_batch(Path(tmp),index,None,3)
            self.assertEqual((batch['checked'],batch['totals']['draws'],batch['totals']['triplets']),(1,21,1))
            self.s['incomplete']=True
            with self.assertRaises(ValueError): e.read_local(d/'draws.json.gz',128)
            with self.assertRaises(ValueError): self.report()


if __name__=='__main__': unittest.main()
