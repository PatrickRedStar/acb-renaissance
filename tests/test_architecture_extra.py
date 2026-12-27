from pathlib import Path
import runpy,unittest,random,json,struct
from PIL import Image
ns=runpy.run_path(str(Path(__file__).resolve().parents[1]/'tools'/'architecture_extra.py'))

class Tests(unittest.TestCase):
 def test_dxt1(self):
  rng=random.Random(107)
  for w,h in [(1,1),(2,2),(4,4),(1,8),(8,2),(16,16)]:
   for _ in range(25):
    raw=rng.randbytes(8*((w+3)//4)*((h+3)//4))
    alpha=Image.frombytes('RGBA',(w,h),raw,'bcn',(1,)).getchannel('A')
    self.assertEqual(ns['transparent'](raw,w,h),alpha.getextrema()[0]!=255)
  self.assertTrue(ns['transparent'](struct.pack('<HHI',8,8,3),1,1))
  self.assertFalse(ns['transparent'](struct.pack('<HHI',8,8,12),1,1))
 def test_denials(self):
  for k in ('CU_Trim_01A','RMA_A_Door_Gameplay_01A','AC2_GEN_Toolbox_01A','AC2_FIR_Lion_Trim_01A','LGS310_SecretDoor_01','AC2_LGS01_Wall_01a_Blend'):
   self.assertIsNone(ns['purpose'](k))
 def test_orientation(self):
  d=dict(review='aligned_signal',correlation=[-.2,.2],invalid=.02,alpha_range=[255,255])
  self.assertTrue(ns['strong'](d))
  for k in (dict(correlation=[.4,.4]),dict(alpha_range=[254,255]),dict(invalid=.02001),dict(correlation=[-.5,.19999])):
   self.assertFalse(ns['strong'](dict(d,**k)))
 def test_candidates(self):
  self.assertEqual(ns['purpose']('RMA_A_Door_01A'),'door')
  self.assertEqual(ns['purpose']('AC2_FIR_Trim_03A'),'moulding')
  self.assertIsNone(ns['purpose']('AC2_FIR_Trim_03A_UI'))
if __name__=='__main__':unittest.main()
