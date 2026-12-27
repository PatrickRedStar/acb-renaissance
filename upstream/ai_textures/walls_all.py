"""Пересобрать все карты высоты в 1024 (стены и добавленные покрытия), глубины не меняются"""
import pickle,sys,time; sys.path.insert(0,'ai_textures')
from multiprocessing import Pool; import walls_h as W
if __name__=='__main__':
    T={t[0]:t for f in ('walls.pkl','walls_ex.pkl') for t in pickle.load(open('plants/'+f,'rb'))}; A=pickle.load(open('plants/walls_amp.pkl','rb')); t=time.time()
    with Pool(12) as P:
        for arch in (False,True):
            P.map(W.arch if arch else W.make, [(*T[x[0]][:3],-1) for x in A if bool(len(x)>3 and x[3]) == arch],4)
    print('карт',len(A),'за %.0f с'%(time.time()-t))
