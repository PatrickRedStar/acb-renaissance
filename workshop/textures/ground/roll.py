"""f85e39d8 has joints on the picture edge, where a painting is worst. roll.py out: shift old.png by half a tile (1/8). roll.py back: close the wrap step inside the tiles, shift new.png back."""
import sys;sys.path.insert(0,'..');sys.dont_write_bytecode=True
from core import *
p=D/'f85e39d8'
if sys.argv[1]=='out':
    a=np.asarray(Image.open(p/'old.png'));s=a.shape[0]//8;Image.fromarray(np.roll(a,(s,s),(0,1))).save(p/'old.png')
else:
    assert not (p/'rolled.png').exists(),'already shifted back'
    (p/'rolled.png').write_bytes((p/'new.png').read_bytes())
    a=R.seamless(np.asarray(Image.open(p/'rolled.png').convert('RGB').resize((2048,2048),3)).astype(float))
    Image.fromarray(np.roll(a,(-256,-256),(0,1)).clip(0,255).astype(np.uint8)).save(p/'new.png')
