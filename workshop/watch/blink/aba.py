"""aba.py CLIP OUT.jpg: where does frame B differ from both neighbours while the neighbours agree (after global shift)?"""
import sys,subprocess,numpy as np
from PIL import Image
W,H=640,360
def load(p):
    b=subprocess.run(['ffmpeg','-v','error','-i',p,'-vf',f'scale={W}:{H}','-fps_mode','passthrough','-f','rawvideo','-pix_fmt','rgb24','-'],capture_output=True).stdout
    return np.frombuffer(b,np.uint8).reshape(-1,H,W,3)
def shift(a,b):
    f=np.fft.rfft2(a-a.mean())*np.conj(np.fft.rfft2(b-b.mean())); c=np.fft.irfft2(f/(abs(f)+1e-6),a.shape); y,x=np.unravel_index(c.argmax(),c.shape)
    return (y+H//2)%H-H//2,(x+W//2)%W-W//2
def res(f):
    g=f.astype(np.float32).mean(3); out=[]
    for i in range(1,len(g)-1):
        q=(slice(100,350),slice(110,510)); s1=shift(g[i][q],g[i-1][q]); s2=shift(g[i][q],g[i+1][q])
        a=np.roll(g[i-1],s1,(0,1)); c=np.roll(g[i+1],s2,(0,1)); b=g[i]
        bl=lambda z: z[:H//8*8,:W//8*8].reshape(H//8,8,W//8,8).mean((1,3))
        a,b,c=bl(a),bl(b),bl(c); d=b-(a+c)/2
        out.append((np.where((abs(d)>2*abs(a-c)+3),d,0),s1))
    return g,out
if __name__=='__main__':
    f=load(sys.argv[1]); g,out=res(f)
    print(sys.argv[1][-10:],' '.join('%d:%.0f/%d/%+.0f'%(i,g[i].mean(),(d!=0).sum(),d.sum()/8) for i,(d,s) in enumerate(out,1)))
    k=int(np.argmax([(d!=0).sum() for d,_ in out]))+1
    m=np.repeat(np.repeat(np.clip(abs(out[k-1][0])*8,0,255),8,0),8,1).astype(np.uint8)
    pic=np.zeros((2*H,2*W,3),np.uint8); pic[:H,:W]=f[k-1]; pic[:H,W:]=f[k]; pic[H:,:W]=f[k+1]; pic[H:H+m.shape[0],W:W+m.shape[1],0]=m
    Image.fromarray(pic).save(sys.argv[2],quality=90); print('worst',k)
