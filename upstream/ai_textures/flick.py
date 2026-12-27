"""Мигание на записи: точки, где кадр скачет и возвращается (|f1-f0| и |f2-f1| велики, а |f2-f0| мал). flick.py файл.mkv ... -> сила по секундам, лист S/flick.jpg с худшими местами"""
import sys,subprocess,numpy as np
from multiprocessing import Pool
from PIL import Image
S='/tmp/acb-graphics-lab/'; W,H=1280,720
def one(f):
    p=subprocess.Popen(['ffmpeg','-v','error','-i',f,'-vf',f'scale={W}:{H}:flags=area,format=gray','-f','rawvideo','-'],stdout=subprocess.PIPE); a=b=None; out=[]; acc=np.zeros((H//8,W//8),np.float32); i=0; sec=[]
    while True:
        r=p.stdout.read(W*H)
        if len(r)<W*H: break
        c=np.frombuffer(r,np.uint8).reshape(H,W).astype(np.int16)
        if a is not None:
            e=np.minimum(np.abs(b-a),np.abs(c-b))-2*np.abs(c-a); e=np.clip(e-10,0,60); e[:190,:200]=0; m=e.reshape(H//8,8,W//8,8).mean((1,3)); mv=np.abs(c-b).mean()
            if mv<6: acc=np.maximum(acc*.9,0)+m*(m>1.2); sec.append(((m>1.2).sum(),mv))
            else: acc*=.5; sec.append((0,mv))
            if i%20==19: out.append((i//20,int(sum(s[0] for s in sec)),round(float(np.mean([s[1] for s in sec])),1),acc.copy())); sec=[]; acc*=0
        a,b=b,c; i+=1
    return f,out
if __name__=='__main__':
    with Pool(6) as P: R=P.map(one,sys.argv[1:])
    A=sorted(((o[1],f,o[0],o[2],o[3]) for f,O in R for o in O),key=lambda t:-t[0]); [print(f.split('/')[-1],f'{s} с: мигающих клеток {n}, движение {mv}') for n,f,s,mv,_ in A[:16]]
    o=Image.new('RGB',(1920,1440))
    for k,(n,f,s,mv,m) in enumerate(A[:6]):
        q=S+'fk.png'; subprocess.run(['ffmpeg','-v','error','-ss',str(s+.5),'-i',f,'-frames:v','1','-vf','scale=960:-1','-y',q]); im=np.asarray(Image.open(q).convert('RGB')).copy(); mm=np.asarray(Image.fromarray(np.clip(m*18,0,255).astype(np.uint8)).resize((im.shape[1],im.shape[0]),Image.NEAREST)); im[mm>40]=(im[mm>40]*.4+np.array([255,0,255])*.6).astype(np.uint8); o.paste(Image.fromarray(im).resize((960,540)).resize((640,360)) if 0 else Image.fromarray(im).resize((960,480)),(k%2*960,k//2*480))
    o.save(S+'flick.jpg',quality=88)
