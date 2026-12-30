from ctab import *
import re
c0,_,_=ctab(G+'90aab900.ps'); GA={q for q in c0 if q[3].startswith('g_')}
SUN={'g_ShadowedDirect','g_ShadowSampler','g_CloudShadowSampler','g_CloudUVScaleOffset','g_UseDepthTextureShadows','g_ShadowNoiseSampler'}
GB={q for q in GA if q[3] not in SUN and not q[3].startswith('g_Shadow')}
cl={}
for p in glob.glob(G+'*.ps'):
    c,d,n=ctab(p); S=set(c); h=os.path.basename(p)[:8]; m={q[3] for q in c if not q[3].startswith('g_')}
    cov=lambda N: all(any(q[0]==x[0] and q[1]==x[1] and q[3]==x[3] and x[2]>=q[2] for x in S) for q in N); k='A' if cov(GA) else 'B' if cov(GB) else '-'
    cl[h]=k+('p' if m=={'Layer0Normal_0','Layer0Diffuse_1','Layer0Color_1'} else ' ')+('o' if any(q[3]=='g_OmniLights' for q in c) else ' ')
if __name__=='__main__':
    print('B needs',sorted(q[3] for q in GB)); print(collections.Counter(cl.values()))
    L=(os.environ.get('ACB_GAME') or os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))+'/gfx_log.txt'; fr=0; w=collections.defaultdict(collections.Counter); names=collections.defaultdict(list)
    for l in open(L,errors='replace'):
        m=re.search(r'frame=(\d+)',l) or re.match(r'кадр (\d+)',l)
        if m: fr=int(m[1])
        m=re.match(r'PS (\w+) hash (\w+)',l)
        if m and m[2] in cl: w[fr//3000*3000][cl[m[2]]]+=1; names[fr//3000*3000].append(m[2]) if cl[m[2]][1]=='p' else 0
    for k in sorted(w): print(k,dict(w[k]),names[k][:12])
