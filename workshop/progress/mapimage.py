"""The in-game map of Rome (tiles rome_2_RR_CC of DataPC_extra.forge) -> rome-map.png, 2048x2048, north up. Game picture: do not publish."""
import io, re, struct, sys
sys.dont_write_bytecode=True
from static import GAME, entries, chunks, HERE
from repack import parse, dds, FOURCC, D
from PIL import Image
def main():
    im=Image.new('RGB',(2048,2048)); n=0; f,e,_=entries(str(GAME/'DataPC_extra.forge'))
    for o,i,s in e:
        f.seek(o); raw=f.read(0x1b8+s)
        if raw[:8]!=b'FILEDATA': continue
        c=chunks(raw)
        if len(c)<2 or b'rome_2_' not in c[1][1]: continue
        h,d=c[0][1],c[1][1]; q=0
        for k in range(struct.unpack_from('<H',h)[0]):
            sz=struct.unpack_from('<I',h,6+10*k)[0]; r=d[q:q+sz]; q+=sz; m=re.match(rb'rome_2_(\d\d)_(\d\d)_Map',r[12:40])
            if not m or struct.unpack_from('<I',r)[0]!=0xa2b7e917: continue
            b,w,hh,fmt,mips,size=parse(r); t=Image.open(io.BytesIO(dds(w,hh,mips,FOURCC[fmt],r[b+D:b+D+size]))).convert('RGB')
            im.paste(t.transpose(Image.Transpose.ROTATE_270),((int(m[2])-1)*256,(int(m[1])-1)*256)); n+=1
    im.transpose(Image.Transpose.FLIP_LEFT_RIGHT).transpose(Image.Transpose.ROTATE_180).save(HERE/'rome-map.png'); print('tiles',n)
if __name__=='__main__': main()
