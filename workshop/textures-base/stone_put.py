"""stone_put.py С_КОГДА(unix) — готовые файлы gfx/hd, изменённые после этого времени, проверить и положить в игру (подмена файла целиком)"""
import sys,os,struct,glob,shutil
t=float(sys.argv[1]); G=(os.environ.get('ACB_GAME') or os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))+'/gfx_hd/'; n=bad=0
for p in glob.glob('gfx/hd/*.tex'):
    if os.path.getmtime(p)<t: continue
    q=G+os.path.basename(p)
    if os.path.exists(q) and os.path.getmtime(q)>=os.path.getmtime(p): continue
    b=open(p,'rb').read(); w,h,f,m=struct.unpack_from('<2I4sI',b,4)
    if f in(b'DXT1',b'DXT5',b'DXT3'):
        z=20+sum(max((max(w>>i,1)+3)//4,1)*max((max(h>>i,1)+3)//4,1)*(8 if f==b'DXT1' else 16) for i in range(m))
        if z!=len(b): bad+=1; print('битый',p,z,len(b)); continue
    open(q+'.new','wb').write(b); os.replace(q+'.new',q); n+=1
print('положено',n,'битых',bad)
