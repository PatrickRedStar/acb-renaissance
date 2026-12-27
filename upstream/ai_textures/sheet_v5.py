import sys,os,struct,random,numpy as np; sys.path.insert(0,'ai_textures')
import build_v5 as B; from cmpmean import dds; from PIL import Image,ImageDraw
kd,out=sys.argv[1:3]; pat=sys.argv[3] if len(sys.argv)>3 else ''; ks=[k for k,v in B.M.items() if v[5]==kd and pat.lower() in v[0].lower() and os.path.exists(f'gfx/hd/{k:08x}.tex') and max(v[1:3])>=64]; random.seed(4); random.shuffle(ks); ks=ks[:9]; o=Image.new('RGB',(1560,810),(60,0,60)); D=ImageDraw.Draw(o)
def fl(im,bg): return im.convert('RGB') if im.mode!='RGBA' else Image.alpha_composite(Image.new('RGBA',im.size,bg),im).convert('RGB')
for i,k in enumerate(ks):
    b=open(f'gfx/hd/{k:08x}.tex','rb').read(); w,h,f,m=struct.unpack_from('<2I4sI',b,4); a=np.frombuffer(b[20:20+w*h*4],np.uint8).reshape(h,w,4)[...,[2,1,0,3]] if f==B.RAW else dds(w,h,f,b[20:20+w*h//(2 if f==b'DXT1' else 1)]).clip(0,255).round().astype(np.uint8); a=a if a.shape[2]==4 else np.dstack([a,np.full(a.shape[:2],255,np.uint8)])
    s=np.load(f'{B.W}/in/{k:08x}.npy'); s=s.copy(); 
    if B.M[k][3]==2 or kd!='ui': s[...,3]=255; a=a.copy(); a[...,3]=255
    z=w//s.shape[1]; cw=min(w,520 if z>2 else 260); ch=min(h,cw); x=(w-cw)//2; y=(h-ch)//2; n=Image.fromarray(a).crop((x,y,x+cw,y+ch)); q=Image.fromarray(s).crop((x//z,y//z,(x+cw)//z,(y+ch)//z))
    X,Y=520*(i%3),270*(i//3); S=(258,max(1,min(258,258*ch//cw)))
    o.paste(fl(q,(70,90,70,255)).resize(S,Image.BILINEAR),(X,Y)); o.paste(fl(n,(70,90,70,255)).resize(S,Image.LANCZOS),(X+260,Y)); D.text((X+3,Y+2),f'{B.M[k][0][:38]} {s.shape[1]}->{w}',fill=(255,255,0))
o.save(out)
