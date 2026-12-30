"""python3 build.py [save.SAV]  -> progress-map-data.json. Without an argument: the newest copy in workshop/saves-auto (live/savewatch.sh) or $ACB_SAVES_COPY. Reads only copies, writes only here."""
import collections, json, struct, sys, time, zlib
from pathlib import Path
sys.dont_write_bytecode=True; HERE=Path(__file__).resolve().parent; sys.path.insert(0,str(HERE))
from sav import sections, obj
AUTO=Path(__import__('os').environ.get('ACB_SAVES_COPY') or HERE.parent/'saves-auto')
C=lambda s: zlib.crc32(s.encode()); I=lambda v: struct.unpack('<I',v[-4:])[0]
P=lambda o: {n:(v,c) for n,k,v,c in o[1]}
def ids(v):
    n=I(v[1:5])
    if len(v)!=5+4*n: raise ValueError('id list length')
    return set(struct.unpack_from('<%dI'%n,v,5))
def read(path):
    b=sections(path.read_bytes())[1]; o=obj(b,10,len(b))
    if not o or o[2]!=len(b): raise ValueError('save structure not understood')
    T=P(o); mis={}; steps=set()
    for sec in (C('SsMy'),0xc23aa2e9):                   # finished sequences, then the open part of the mission history
        for h in T[sec][1]:
            for g in P(h)[0x72500739][1]:
                for m in P(g)[C('MissionSaveData')][1]:
                    q=P(m); mis['%08x'%I(q[C('Mission')][0])]=(I(q[0x44e5b54c][0]),q[0x2b7b185f][0][0])
                    for s in q[C('MissionStepSaveData')][1]:
                        z=P(s)
                        if z[C('Succeeded')][0]==b'\1': steps.add('%08x'%I(z[C('Step')][0]))
    prog=P(T[0xf486014e][1][0]); hx=lambda s: {'%08x'%i for i in s}
    chars=[P(c) for c in prog[C('PlayerCharacterData')][1]]
    owned=hx(set().union(*(ids(c[0xead7f03b][0]) for c in chars if len(c[0xead7f03b][0])>5)))
    seen=hx(ids(prog[0x4c44aa0c][0]))                    # noticed on the map, not picked up
    U=P(T[C('WorldUpgradeSaveData')][1][0]); built=ids(U[0x15e00a5c][0])
    for x in P(U[C('BuildingsSaveData')][1][0])[0x18a03404][1]:
        q=P(x)
        if q[0x5f03fd21][0]==b'\1': built.add(I(q[0x18190382][0]))
    G=P(T[C('AnimusDatabaseData')][1][0])[0x39d24d5a][1]
    rifts={'%08x'%I(P(g)[0xaf605f1f][0]) for g in G if P(g)[0xdaffe03a][0]==b'\1'}
    if owned&seen: raise ValueError('an item is both owned and only seen: the meaning of the lists is wrong')
    return mis,steps,owned,seen,hx(built),rifts
def read_extra(path):
    """goods in Ezio's bag {item id: count} and guild counters {accomplishment id: (count, completed)}"""
    b=sections(path.read_bytes())[1]; T=P(obj(b,10,len(b))); ezio=P(P(T[0xf486014e][1][0])[C('PlayerCharacterData')][1][2])
    bag=collections.Counter()
    for c in P(ezio[0x2abea3bc][1][0])[0x303eb186][1]:                       # only this list: 0xdb345970 is a temporary second copy of the same bag
        for x in P(c).get(0xb7f257b8,(b'',[]))[1]:
            q=P(x)
            if C('Item') in q: bag['%08x'%I(q[C('Item')][0])]+=1
    A=P(T[C('AccomplishmentManagerData')][1][0])[0xaefd9339][1]; cnt={}
    for x in A:
        q=P(x); cnt['%08x'%I(q[C('ObjectID')][0])]=(I(q[0xcebfa9e3][0]),q[C('Completed')][0]==b'\1')
    return bag,cnt
def extra(S,path,mis,owned):
    bag,cnt=read_extra(path)
    for g in S['trade_goods']: g['have']=bag[g['id']]
    for q in S['merchant_quests']:
        rew=[r['id'] in owned for r in q['reward_items']]; q['done']=q['id'] in owned or any(rew)
        for g in q['goods']: g['have']=bag[g['id']]; g['missing']=0 if q['done'] else max(0,g['need']-g['have'])
        q['goods_complete']=None if q['done'] else not any(g['missing'] for g in q['goods'])
    for c in S['guild_challenges']:
        n,done=cnt[c['id']]; m=mis.get(c['mission']); rec=bool(m and m[0]>0)
        c['done']=done if done==rec else None                                # two independent records must agree
        c['count']=None if done and n<c['target'] else n                     # one finished challenge keeps 0 in the counter
def main():
    path=Path(sys.argv[1]) if len(sys.argv)>1 else max((p for p in AUTO.glob('[01]*/ACBROTHERHOODSAVEGAME0.SAV')),key=lambda p:p.parent.name)
    S=json.loads((HERE/'static.json').read_text()); mis,steps,owned,seen,built,rifts=read(path); m=S['map']
    kinds=dict(treasure_chest=owned,borgia_flag=owned,feather=owned,viewpoint=steps,rift=rifts)
    for o in S['objects']:
        if o['type']=='borgia_tower': s=mis.get(o['id']); o['done']=bool(s and s[0]>0)
        else: o['done']=o['id'] in kinds.get(o['type'],built)
        if o['type']=='rift' and o['done']: o['done']=None; o['recorded']=True      # the flag is there, but found or solved is not told apart
        if o['id'] in seen: o['seen']=True
        if o['world']=='Rome' and o['x'] is not None: o['map_px']=[round(m['offset'][0]+m['scale'][0]*o['x'],1),round(m['offset'][1]+m['scale'][1]*o['y'],1)]
    for o in S['memories']:
        s=mis.get(o['id']); o['done']=bool(s and s[0]>0); o['sync']=s[0] if o['done'] else None; o['started']=bool(s)
        if o['start']: o['map_px']=[round(m['offset'][k]+m['scale'][k]*o['start'][k],1) for k in(0,1)]
    extra(S,path,mis,owned)
    tot=collections.OrderedDict()
    for o in S['objects']+[dict(type='memory_'+x['kind'],done=x['done'],world='') for x in S['memories']]:
        for t in [o['type']]+([o['type']+('_rome' if o['world']=='Rome' else '_other_worlds')] if o['type'] in('treasure_chest','borgia_flag') else []):
            q=tot.setdefault(t,[0,0]); q[0]+=bool(o['done']); q[1]+=1
    R=[o for o in S['objects'] if o['world']=='Rome' and o['x'] is not None]
    meta=dict(save_copy=path.parent.name,save_copy_time=time.strftime('%Y-%m-%d %H:%M:%S',time.localtime(path.stat().st_mtime)),units='metres, game world, x east, y north, z up; lairs and war machine worlds have their own origin (field world)',
        extents_rome={k:[min(o[k] for o in R),max(o[k] for o in R)] for k in 'xyz'},map=dict(m,note='map_px = offset + scale*xy, in-game map of 1024x1024, y down'),
        sources='game archives (MapWorldInfo, Mission, GlobalWorldUpgradeManager, LocalizationPackage) and a copy of the save',
        reliability=dict(treasure_chest='proven: item in the inventory',borgia_flag='proven: item in the inventory',feather='proven: item in the inventory',seen='inferred: noticed on the map, not taken',
            buildings='proven: id in the list of bought upgrades',borgia_tower='proven: mission record',viewpoint='proven: succeeded step in the save',rift='guess: one slot of the save is filled (null + recorded, probably solved), the other slots are empty (false)',landmark_names='inferred from the nearest encyclopedia trigger',map_px='from the map settings in the archive',
            merchant_quests='goods, quantities and rewards: proven from the archive; done: inferred from the quest or reward item in the list of everything ever obtained (no copy has a completed quest to confirm it)',trade_goods='proven: items in the bag, counted one by one',guild_challenges='proven: counter and completed flag, done agrees with the mission record; count null = finished, but the save does not keep the number',
            memories='done=true proven by the mission record (sync 50 or 100 %); done=false means no completed record in the save history'))
    json.dump(dict(meta=meta,objects=S['objects'],totals=[dict(type=t,done=a,total=b) for t,(a,b) in tot.items()],memories=S['memories'],merchant_quests=S['merchant_quests'],trade_goods=S['trade_goods'],guild_challenges=S['guild_challenges']),open(HERE/'progress-map-data.json','w'),ensure_ascii=False,indent=1)
    print(path.parent.name); [print(f'{t:32}{a:4} / {b}') for t,(a,b) in tot.items()]; print('seen, not taken',len(seen))
if __name__=='__main__': main()
