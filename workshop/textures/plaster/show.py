import sys;sys.path.insert(0,'..')
from core import *
S=Image.new('RGB',(2400,800));a=R.read(D/'maps/1b8420d8.tex')[0][...,:3]
t=Image.fromarray(a).resize((266,266),3)
S.paste(Image.fromarray(a).resize((795,795),3),(0,0));S.paste(Image.fromarray(a[700:1500,700:1500]),(800,0))
for i in range(9):S.paste(t,(1600+i%3*266,i//3*266))
S.save('/tmp/acb-lab/c.png')
