"""pair.py OUT DIR...: input above, painting below, for a look by eye."""
import sys
from PIL import Image
ds=sys.argv[2:];S=Image.new('RGB',(len(ds)*700,1400))
for i,d in enumerate(ds):
    for j,f in enumerate(('old.png','new.png')):S.paste(Image.open(d+'/'+f).convert('RGB').resize((696,696),3),(i*700,j*700))
S.save(sys.argv[1],quality=90)
