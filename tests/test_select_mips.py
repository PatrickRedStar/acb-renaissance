from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from select_mips import token,select

class Selection(unittest.TestCase):
    def setUp(self):
        self.base={'aaaa0001':dict(normal='bbbb0002',kind='stone',seen=True,
              signature=[('aaaa0001','a'*64),('bbbb0002','b'*64)],
              paths={p:dict(base=[25,1200,54],trial=[14,820,38],repeat_changed=0)
                     for p in ('near','mid','mip')})}
        self.trial=deepcopy(self.base)
        self.paths=self.trial['aaaa0001']['paths']
        self.paths['mid']['trial']=[10,510,37]

    def test_exact_inputs(self):
        self.assertEqual(select(self.base,self.base),{})
        sig=select(self.base,self.trial)['aaaa0001']
        self.assertEqual(sig,token('aaaa0001','bbbb0002','stone','a'*64,'b'*64))
        self.assertNotEqual(sig,token('aaaa0001','bbbb0002','stone','a'*64,'d'*64))

    def test_reject_if_sum_or_count_grows(self):
        for trial in ([12,821,39],[15,740,35]):
            self.paths['mip']['trial']=trial
            self.assertFalse(select(self.base,self.trial))

    def test_unchanged_control(self):
        for field in ('base','trial'):
            candidate=deepcopy(self.trial)
            candidate['aaaa0001']['paths']['near'][field][0]-=1
            with self.assertRaises(ValueError):select(self.base,candidate)
        self.paths['mid']['repeat_changed']=1
        with self.assertRaises(ValueError):select(self.base,self.trial)

    def test_reject_different_originals(self):
        self.trial['aaaa0001']['signature'][1]=('bbbb0002','c'*64)
        with self.assertRaises(ValueError):select(self.base,self.trial)
        with self.assertRaises(ValueError):select(self.base,{})

if __name__=='__main__':unittest.main()
