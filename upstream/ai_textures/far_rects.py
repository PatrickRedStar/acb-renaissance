"""какие плоскости дальних деревьев бывают: картинка, прямоугольник в атласе, размеры в метрах, сколько раз; -> plants/far_rects.pkl"""
import sys,pickle,collections,numpy as np; sys.path.insert(0,'ai_textures'); import plants_read as P; from plants_sum import pos
N={}
for v in (3,4,5):
    for k,x in pickle.load(open(f'ai_textures/work_v{v}/meta.pkl','rb')).items(): N[k]=x[0]
M,E=P.read('plants/e.bin'); c=collections.defaultdict(list); seen=set()
for i,m in M.items():
    if (m['st'],m['st1'])!=(20,4): continue
    k=int(m['T'][0]) or int(m['T'][1])
    if 'uv' not in m['A']: continue
    p=np.asarray(pos(m),float); uv=m['A']['uv'][0].astype(float)*16/32767
    ix=np.asarray(m['ix']).reshape(-1,3)
    j=0
    while j+1<len(ix):
        q=sorted(set(ix[j])|set(ix[j+1]))
        if len(q)==4 and max(q)<len(p):
            a=p[q]; u=uv[q]; h=np.ptp(a[:,2]); w=np.hypot(*np.ptp(a[:,:2],0)); 
            if h>3: c[(k,tuple(np.round(np.r_[u.min(0),u.max(0)],2)))].append((w,h))
            j+=2
        else: j+=1
o=[]
for (k,r),L in sorted(c.items(),key=lambda x:-len(x[1])): L=np.array(L); o.append((k,N.get(k,'?'),r,len(L),L.mean(0),L.std(0)))
pickle.dump(o,open('plants/far_rects.pkl','wb')); print(len(o))
for x in o[:26]: print('%08x'%x[0],x[1][:34],[round(float(v),2) for v in x[2]],x[3],x[4].round(1),x[5].round(1))
