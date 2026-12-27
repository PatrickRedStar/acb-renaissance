"""Добавить карты высоты материалам из plants/walls_ex.pkl, не пересчитывая остальные; переписывает gfx/wall_keys.h"""
import pickle,sys,numpy as np; sys.path.insert(0,'ai_textures')
from multiprocessing import Pool; import walls_h as W
if __name__=='__main__':
    ex=pickle.load(open('plants/walls_ex.pkl','rb')); old=[tuple(x) for x in pickle.load(open('plants/walls_amp.pkl','rb'))]; h={x[0] for x in old}; ex=[t for t in {t[0]:t for t in ex}.values() if t[0] not in h]
    with Pool(4) as P: m=[x for x in P.map(W.make,[(t[0],t[1],t[2],-1) for t in ex],2) if x]
    a=sorted(old+m); W.table(a)
    m.sort(key=lambda x:-x[2]); print('добавлено',len(m),'всего',len(a)); print('глубина в %% ширины:',np.percentile([x[2]*100 for x in m],[5,25,50,75,95]).round(2)); print([(x[1][:-11],round(x[2]*100,1)) for x in m[:14]]); print('дорога и черепица',[(x[1][:-11],round(x[2]*100,2)) for x in m if 'RMA' in x[1]])
