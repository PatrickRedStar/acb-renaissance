"""leaf_<ключ>.npy -> gfx/hd/<ключ>.tex: мипы как у build_v4 (листва вдали не редеет), потом подгонка прозрачности fixalpha"""
import sys,os,struct,numpy as np; os.environ['AC']='acb'; sys.path.insert(0,'ai_textures'); from multiprocessing import Pool
def go(k):
    import build_v4 as B4, fixalpha as FA; far=os.path.exists(f'ai_textures/work_v4/far_{k:08x}.npy'); im=np.load(f'ai_textures/work_v4/{"far" if far else "leaf"}_{k:08x}.npy'); ms=B4.mips(im,5,'veg'); p=f'gfx/hd/{k:08x}.tex'; bak=f'gfx/hd_was/{k:08x}.tex'; os.makedirs('gfx/hd_was',exist_ok=True)
    if far:
        p=f'gfx/hd/f_{k:08x}.tex'; open(p,'wb').write(b'HD01'+struct.pack('<2I4sI',im.shape[1],im.shape[0],b'DXT5',len(ms))+b''.join(ms)); return 'f_%08x'%k,im.shape,'мипы держат густоту',os.path.getsize(p)>>20
    if not os.path.exists(bak): os.replace(p,bak)
    open(p+'.tmp','wb').write(b'HD01'+struct.pack('<2I4sI',im.shape[1],im.shape[0],b'DXT5',len(ms))+b''.join(ms)); os.replace(p+'.tmp',p); r=FA.one(k); q=f'{FA.OUT}/{k:08x}.tex'
    if r[1]=='исправлено': os.replace(q,p)
    return '%08x'%k,im.shape,r[1],os.path.getsize(p)>>20
if __name__=='__main__':
    from stamp_trees import JOBS
    with Pool(5) as P: [print(x) for x in P.imap_unordered(go,[int(x,16) for x in sys.argv[1:]] or list(JOBS))]
