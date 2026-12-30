"""Slow step, once per game version: game archives (read only) -> static.json with every map object, memory and name."""
import collections, json, os, re, struct, sys, zlib
from pathlib import Path
sys.dont_write_bytecode=True; HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE),str(HERE.parent/'archives')]
from forge import entries
from datafile import chunks
from loc import strings
GAME=Path(__import__('os').environ.get('ACB_GAME') or Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood')
crc=lambda s: zlib.crc32(s.encode()); sig=lambda h: re.compile(re.escape(bytes.fromhex(h)))
U=lambda b,p: struct.unpack_from('<I',b,p)[0]
CLS={crc(c):c for c in ('Entity','EntityGroup','MapWorldInfo','Mission','MainSliceInfo','CrowdMissionSliceInfo','FactionCreedSliceInfo','LocalizationPackage','UIFastTravelItem','GlobalWorldUpgradeManager','PlayerProgressionManager','InventoryItemSettings','FactionCreedGroupInfo','Accomplishment')}
def resources(forge):
    f,e,_=entries(str(GAME/forge)); out={}
    for o,i,s in e:
        f.seek(o); raw=f.read(0x1b8+s)
        if raw[:8]!=b'FILEDATA': continue
        c=chunks(raw)
        if len(c)<2: continue
        h,d=c[0][1],c[1][1]; q=0
        for k in range(struct.unpack_from('<H',h)[0]):
            rid,sz=struct.unpack_from('<II',h,2+10*k); t=U(d,q); nl=U(d,q+8)
            if t in CLS: out[rid]=(CLS[t],d[q+12:q+12+nl].decode('latin1'),d[q:q+sz])
            q+=sz
    return out
def refs(b,known):
    o=[]
    for k in range(len(b)-3):
        i=U(b,k)
        if i>65535 and i in known and i not in o: o.append(i)
    return o
POS,LOC,ENT,UPG=sig('8e622a45'),sig('5d04a781'),sig('5e418409'),sig('417934440100000000')
def markers(b):
    for m in POS.finditer(b):
        p=m.start()-12; end=POS.search(b,m.end()); r=b[p:end.start()-12 if end else p+80]
        yield dict(type=U(r,42),ref=U(r,17),xyz=struct.unpack_from('<3f',r,28),raw=r,item=U(r,55) if len(r)>=60 else 0)
def origin(b):
    for m in ENT.finditer(b,4):
        if m.start()+69<=len(b):
            M=struct.unpack_from('<16f',b,m.start()+5)
            if abs(M[15]-1)<1e-3 and M[3]==M[7]==M[11]==0: return M[12:15]
COLLECT={23:'treasure_chest',75:'borgia_flag',89:'feather'}
BUILD={'Banks':(11,'bank'),'Blacksmith':(12,'blacksmith'),'Tailor':(13,'tailor'),'ArtDealer':(14,'art_merchant'),'Doctor':(17,'doctor'),'FastTravel':(15,'tunnel_entrance'),
    'Landmark':(25,'landmark'),'Stable':(77,'stable'),'BrokenAqueduct':(69,'aqueduct'),'FactionBuilding':(67,'faction_building'),'FactionMercHQ':(0,'faction_hq'),'FactionThiefHQ':(0,'faction_hq'),'FactionCourtHQ':(0,'faction_hq')}
NAMES={'bank':('Банк','Bank'),'blacksmith':('Кузнец','Blacksmith'),'tailor':('Портной','Tailor'),'art_merchant':('Торговец картинами','Art merchant'),'doctor':('Врач','Doctor'),
    'landmark':('Достопримечательность','Landmark'),'stable':('Конюшня','Stable'),'aqueduct':('Сломанный акведук','Broken aqueduct'),'faction_building':('Здание фракции','Faction building'),
    'treasure_chest':('Сундук','Treasure chest'),'borgia_flag':('Флаг Борджиа','Borgia flag'),'feather':('Перо','Feather'),'viewpoint':('Точка обзора','Viewpoint'),'rift':('Разрыв (глиф Субъекта 16)','Rift'),'borgia_tower':('Башня Борджиа','Borgia tower')}
HQ={'FactionMercHQ':('Казармы наёмников','Barracks (mercenaries)'),'FactionThiefHQ':('Гильдия воров','Thieves guild'),'FactionCourtHQ':('Цветущая роза (куртизанки)','Rosa in Fiore (courtesans)')}
# nearest history trigger of the game's encyclopedia (5-37 m away, the Colosseum 64 m from its centre), in the order of the panels
LANDMARKS=[('Пантеон','Pantheon'),('Храм Антонина и Фаустины','Temple of Antoninus and Faustina'),('Колизей','Colosseum'),('Арка Тита','Arch of Titus'),('Санта-Мария-ин-Арачели','Santa Maria in Aracoeli'),
    ('Рынок Траяна',"Trajan's Market"),('Пирамида Цестия','Pyramid of Cestius'),('Мавзолей Августа','Mausoleum of Augustus'),('Большой цирк или Палатин (место неоднозначно)','Circus Maximus or Palatine Hill (ambiguous)'),
    ('Арка Константина','Arch of Constantine'),('Термы Траяна','Baths of Trajan'),('Термы Каракаллы','Baths of Caracalla'),('Термы Диоклетиана','Baths of Diocletian')]
KIND=[('CMB','cristina_memory'),('CMA','assassination_contract'),('CMM','templar_agent'),('CMC','courtesan_mission'),('CMT','thief_mission'),('CMS','copernicus_mission'),
    ('SQ02M04C','lair_of_romulus'),('LGS304','templar_lair'),('LGS307','templar_lair'),('LGS','lair_of_romulus'),('EXO','war_machine'),('DLC_04_M0','dlc_da_vinci'),('Harlequin_0','dlc_harlequin'),('SQ','main'),('E04','main')]
def quests(R,loc):
    """merchant quests: table in PlayerProgressionManager (quest, reward items, required goods with quantities)"""
    b=next(b for t,n,b in R.values() if t=='PlayerProgressionManager'); it=lambda i: R[i][1]
    hexid=lambda i:'%08x'%i; goods=[dict(id=hexid(i),name_ru=loc(b2)[0][0],name_en=loc(b2)[0][1],code=n) for i,(t,n,b2) in R.items() if t=='InventoryItemSettings' and n.startswith('TradeObj_')]
    by={g['id']:g for g in goods}; out=[]; Q=sig('0d713d0a00'); G=sig('752faf1700')
    for m in Q.finditer(b):
        p=m.end(); q=U(b,p); n=U(b,p+4); p+=8
        if q not in R or not R[q][1].startswith('ShopQuest_'): continue
        rew=[U(b,p+1+5*k) for k in range(n)]; p+=5*n; k=U(b,p); p+=4; need=[]
        for _ in range(k):
            g=G.match(b,p+5); i,c=struct.unpack_from('<II',b,g.end()); need.append(dict(by[hexid(i)],need=c)); p=g.end()+8
        name,task=loc(R[q][2])[:2]
        out.append(dict(id=hexid(q),code=it(q),shop=re.sub(r'ShopQuest_|\d','',it(q)),name_ru=name[0],name_en=name[1],reward_ru=task[0],reward_en=task[1],reward_items=[dict(id=hexid(i),code=it(i)) for i in rew],goods=need))
    if len(out)!=6: raise ValueError('merchant quest table not understood')
    return out,goods
def challenges(R,loc,refs):
    out=[]; T=sig('fb63b660')
    for t,n,b in R.values():
        if t!='FactionCreedGroupInfo': continue
        for s in refs(b[40:],{i for i,v in R.items() if v[0]=='FactionCreedSliceInfo'}):
            c=R[s][2]; ru,en=loc(c)[0]; a=next(i for i in refs(c,R) if R[i][0]=='Accomplishment'); m=next(i for i in refs(c,R) if R[i][0]=='Mission')
            target=int(re.search(r'%d/(\d+)',en)[1]); d=R[a][2]
            p=T.search(d,4).end(); l=U(d,p+4)                                      # optional note of the developers before the numbers
            if U(d,p+12+l+(l>0))!=target: raise ValueError('target differs from the counter definition: '+en)
            name=lambda x: re.sub(r'%d/1 (- )?','',x).replace('%d/','')
            out.append(dict(id='%08x'%a,mission='%08x'%m,guild=re.match('[A-Z][a-z]+',n)[0].lower(),code=R[a][1],name_ru=name(ru),name_en=name(en),text_ru=ru,text_en=en,target=target))
    return out
def main():
    R=resources('DataPC.forge'); A=resources('DataPC_ACR_Rome.forge'); L={}
    for t,n,b in R.values():
        if n in('LocalizationPackage_English','LocalizationPackage_Russian'): L[n[20:]]=strings(b)
    en,ru=L['English'],L['Russian']
    loc=lambda b: [(ru[i],en[i]) for m in LOC.finditer(b) if m.end()+4<=len(b) for i in [U(b,m.end())] if en.get(i,'').strip()]
    objs=[]; add=lambda type,id,name,xyz,**k: objs.append(dict(type=type,id='%08x'%id,name_ru=name[0],name_en=name[1],x=round(xyz[0],2),y=round(xyz[1],2),z=round(xyz[2],2),**k))
    mw=next(b for t,n,b in A.values() if t=='MapWorldInfo'); M=list(markers(mw)); seq=lambda n: re.search(r'(\d+)\D*$',n)
    # collectibles: Rome, then every other world that has them
    worlds=[('Rome',M)]
    for f in sorted(GAME.glob('DataPC_LGS3*.forge'))+sorted(GAME.glob('DataPC_EXO*.forge')):
        worlds.append((re.sub('DataPC_','',f.stem),[m for t,n,b in resources(f.name).values() if t=='MapWorldInfo' for m in markers(b)]))
    for w,ms in worlds:
        n=collections.Counter()
        for m in ms:
            t=COLLECT.get(m['type'])
            if t and m['item']:
                n[t]+=1; add(t,m['item'],tuple(f'{x} {n[t]}' for x in NAMES[t]),m['xyz'],world=w)
    # renovation: the panel in front of a building is stored just before the building id; the marker is the nearest one of its kind
    gw=next(b for t,n,b in R.values() if t=='GlobalWorldUpgradeManager'); S=[m.end() for m in UPG.finditer(gw)]; cities={}
    for t,n,b in R.values():
        k=re.match(r'fti_FastTravel_Rome_(\d+)',n)
        if t=='UIFastTravelItem' and k: cities[int(k[1])]=loc(b)[0]
    used=set(); tunnels=[]
    for p,q in zip([S[0]-600]+S,S):
        i=U(gw,q); E=[e for e in refs(gw[p:q],A) if re.match('RUS_(PANEL|ARCHITECT)_',A[e][1])]
        if not E: continue
        name=A[E[-1]][1]; key=next((k for k in BUILD if k in name.replace('_','')),None)
        if not key: continue
        mt,t=BUILD[key]; P=origin(A[E[-1]][2]); d=0
        if mt:
            d,m=min(((m['xyz'][0]-P[0])**2+(m['xyz'][1]-P[1])**2,m['ref'],m) for m in M if m['type']==mt)[::2]
            if d>100 or (mt,m['ref']) in used: raise ValueError('ambiguous marker '+name)
            used.add((mt,m['ref'])); P=m['xyz']
        if t=='tunnel_entrance': k=int(seq(name)[1]); tunnels.append((k,i)); nm=tuple(a+b for a,b in zip(('Туннель: ','Tunnel: '),cities[k]))
        elif t=='landmark': nm=LANDMARKS[int(seq(name)[1])-1]
        elif t=='faction_hq': nm=HQ[key]
        else: nm=NAMES[t]
        add(t,i,nm,P,world='Rome')
    # three tunnel entrances have no panel; their building ids stand in the same row, in group order
    order=[U(gw,q) for q in S]; a=order.index(min(tunnels)[1]); have={k for k,_ in tunnels}
    for k in range(1,19):
        i=order[a+k-1]
        if k in have: assert (k,i) in tunnels, 'tunnel order'; continue
        m=next(m for m in M if m['type']==15 and any(re.search(r'Group_%03d_'%k,A[e][1]) for e in refs(m['raw'][50:],A)))
        add('tunnel_entrance',i,tuple(a+b for a,b in zip(('Туннель: ','Tunnel: '),cities[k])),m['xyz'],world='Rome')
    # memories
    slice_of={}; mis={i:v for i,v in R.items() if v[0]=='Mission'}; mid={v[1]:i for i,v in mis.items()}
    for t,n,b in R.values():
        if t.endswith('SliceInfo'):
            for m in refs(b,mis): slice_of.setdefault(m,(t,n,b))
    mem=[]
    for i,(t,n,b) in mis.items():
        kind=next((k for p,k in KIND if n.startswith(p)),None)
        if not kind or re.search('Unlock|Intro|Complete|Outro|Fly|MT99|^CM.B0|SQ.*Z$|_M00|^SpecU',n) and not re.match(r'CMB0\d$',n): continue
        nm=(loc(slice_of[i][2]) if i in slice_of else []) or [(None,None)]
        E=refs(b,A); pre=n.replace('_','')
        intro=[e for j in ([mid.get(n+'_Intro')] if n+'_Intro' in mid else []) for e in refs(mis[j][2],A)]
        c=[(e,origin(A[e][2])) for e in intro+E if re.search('Coord_(Talk|GoTo|Horse|CMA|Pigeon|Activate)|Coordinator|PigeonCage|harley_0',A[e][1])] or [(e,origin(A[e][2])) for e in E if 'Exit' in A[e][1] or 'TransitionReturn' in A[e][1]]
        c=[(e,p) for e,p in c if p]
        if 'lair' in kind: c=[(e,origin(v[2])) for e,v in A.items() if v[1]=='LGS%s_Entrance'%('303' if n=='SQ02M04C' else n[3:6])]
        if kind=='dlc_da_vinci' or kind=='dlc_harlequin': nm=[(None,None)]
        mem.append(dict(code=n,id='%08x'%i,kind=kind,name_ru=nm[0][0],name_en=nm[0][1],start=[round(v,2) for v in c[0][1]] if c else None,start_entity=A[c[0][0]][1] if c else None))
    # viewpoints: one mission step per point; rifts; towers
    for d in('Countryside','Downtown','Antique'):
        b=mis[mid['RHP_Rome_'+d]][2]; st=[m.start() for m in sig('8c3b400c').finditer(b)]
        for p,q in zip(st,st[1:]+[len(b)]):
            ref=[e for e in refs(b[p:q],A) if A[e][1].startswith('RHP')]
            nl=U(b,p+4); step=b[p+8:p+8+nl].decode('latin1')
            if step in('Intro','Body'): continue
            own=[m.start() for m in sig('9390f9b8').finditer(b,p,q) if b[m.start()+8:m.start()+11]==b'RHP']
            own=[o for o in own if not b[o+8:o+8+U(b,o+4)].endswith(b'_Loop')]
            if len(own)!=1: raise ValueError('viewpoint step '+step)
            e=ref[0] if ref else None; m=next((m for m in M if m['type']==24 and m['ref']==e),None); xyz=m['xyz'] if m else origin(A[e][2]) if e else None
            objs.append(dict(type='viewpoint',id='%08x'%U(b,own[0]-4),name_ru='Точка обзора',name_en='Viewpoint',x=xyz and round(xyz[0],2),y=xyz and round(xyz[1],2),z=xyz and round(xyz[2],2),world='Rome',code=A[e][1] if e else step))
    for i,(t,n,b) in A.items():
        if t=='Entity' and re.match(r'GEN_Rip_0\d\d$',n): add('rift',i,NAMES['rift'],origin(b),world='Rome',code=n)
        k=re.match(r'RUS_MapMarker_BT_(\w+?)_(\d+)(_Tutorial)?_Logical',n)
        if k:
            m=next(m for m in M if m['type']==65 and i in refs(m['raw'][50:],A)+[m['ref']])
            code='BT_Downtown_Tutorial' if k[3] else 'BT_%s_%02d'%(k[1].replace('Ruins','Antique'),int(k[2]))
            add('borgia_tower',mid.get(code,0),NAMES['borgia_tower'],m['xyz'],world='Rome',code=code)
    # end of MapWorldInfo: size of the in-game map (2 floats), scale x y, offset x y in map pixels of a map turned by 90 degrees; turned back here (checked on the map tiles)
    p=mw.rfind(struct.pack('<2f',1024,1024),0,mw.rfind(struct.pack('<2f',1024,1024))); sx,sy,ox,oy=struct.unpack_from('<4f',mw,p+8)
    mq,tg=quests(R,loc); gc=challenges(R,loc,refs)
    json.dump(dict(objects=objs,memories=mem,merchant_quests=mq,trade_goods=tg,guild_challenges=gc,map=dict(size=[1024,1024],scale=[-sy,-sx],offset=[oy,1024-ox])),open(HERE/'static.json','w'),ensure_ascii=False,indent=0)
    print(collections.Counter((o['type'],o['world']=='Rome') for o in objs)); print(collections.Counter(m['kind'] for m in mem)); return objs,mem
if __name__=='__main__': os.nice(19); main()
