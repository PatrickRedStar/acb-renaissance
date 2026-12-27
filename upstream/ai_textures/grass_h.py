"""Карта высоты тех же травинок, что в HD-траве (seed 7): gfx/hd/grassh.tex, DXT5, высота в альфе."""
import sys,io,struct; sys.path.insert(0,"ai_textures"); import numpy as np; from PIL import Image; from grass import blades
_,h=blades(np.full((512,512,3),90,np.uint8),4096,seed=7); print(np.percentile(h,[5,25,50,75,95]).round(2)); r=np.argsort(np.argsort(h.ravel()[::64])); 
q=np.interp(h,np.quantile(h[::8,::8],np.linspace(0,1,257)),np.linspace(0,1,257)); im=Image.fromarray((q*255).astype(np.uint8)); ms=[]
for l in range(13):
    s=4096>>l; a=im if l==0 else a.resize((s,s),Image.BOX); t=a.resize((max(s,4),)*2,Image.NEAREST); z=Image.new("L",t.size,128); b=io.BytesIO(); Image.merge("RGBA",(z,z,z,t)).save(b,"DDS",pixel_format="DXT5"); ms.append(b.getvalue()[128:])
open("gfx/hd/grassh.tex","wb").write(b"HD01"+struct.pack("<2I4sI",4096,4096,b"DXT5",13)+b"".join(ms)); print("ок")
