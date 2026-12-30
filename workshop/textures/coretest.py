"""coretest.py: core.seamless must leave a wrapping tile alone and close a real step."""
import os,tempfile;os.chdir(tempfile.mkdtemp())
import sys;from pathlib import Path;sys.path.insert(0,str(Path(__file__).resolve().parent))
from core import *
r=np.random.default_rng(1);y=np.arange(1024)[:,None]
t=128+6*np.sin(y*2*np.pi/8+1.5)+r.normal(0,3,(1024,1024));t=np.repeat(t[...,None],3,2);s=t+np.linspace(-12,12,1024)[:,None,None]
assert np.abs(seamless(t)-t).max()<1,'wrapping tile was changed';assert step(s[...,0])>3>1.5>step(seamless(s)[...,0]),'step left'
print('ok',step(s[...,0]),step(seamless(s)[...,0]))
