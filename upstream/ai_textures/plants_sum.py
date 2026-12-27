import sys,collections,numpy as np; sys.path.insert(0,'ai_textures'); from plants_read import read
import pickle; N={}
for v in (3,4,5):
    try:
        for k,m in pickle.load(open(f'ai_textures/work_v{v}/meta.pkl','rb')).items(): N.setdefault(k,m[0])
    except OSError: pass
def pos(m): p=m['A']['pos'][0].astype(np.float32); return p[:,:3]*np.abs(p[:,3:4])*3.81481e-06
def comps(m):      # связные куски сетки: номер куска для каждого треугольника
    p=pos(m); u,inv=np.unique(np.round(p,3),axis=0,return_inverse=True); t=inv.ravel()[m['ix']]; l=np.arange(len(u))
    while True:
        q=l[t].min(1); w=l.copy(); np.minimum.at(w,t.ravel(),np.repeat(q,3))
        if (w==l).all(): break
        l=w
    return np.unique(l[t[:,0]],return_inverse=True)[1].ravel()
def cards(m): return comps(m).max()+1
if __name__=='__main__':
    M,E=read(sys.argv[1]); G=collections.defaultdict(list); inst=collections.defaultdict(set); dist=collections.defaultdict(list)
    for i,on,f,x,y,z,D in E:
        if on: inst[i].add((round(x,1),round(y,1),round(z,1))); dist[i].append(D)
    M={i:m for i,m in M.items() if 'pos' in m['A'] and m['A']['pos'][1]==7}
    for i,m in M.items():
        if m['leaf'] and max(np.ptp(pos(m)[np.unique(m['ix'])],axis=0))<25: G[m['T'][0] if m['T'][0] in N or 1 else 0,m['vs'],m['st']].append(i)
    for (k,vs,st),l in sorted(G.items(),key=lambda x:-len(x[1])):
        print('%08x %-34s vs %08x шаг %d порог %d:'%(k,N.get(k,'?')[:34],vs,st,M[l[0]]['R'][1]),'; '.join('#%d %dтр/%dк %s м D%.0f-%.0f x%d'%(i,M[i]['n'],cards(M[i]),'x'.join('%.1f'%q for q in np.ptp(pos(M[i])[np.unique(M[i]['ix'])],axis=0)),min(dist[i] or [0]),max(dist[i] or [0]),len(inst[i])) for i in sorted(l,key=lambda i:-M[i]['n'])[:7]),'...' if len(l)>5 else '')
