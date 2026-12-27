"""walls_arch.py [часть частей] — добавить в рельеф архитектуру и утварь по именам: двери, окна, карнизы, колонны, арки, доски, бочки, ящики. Пара «картинка — родной рельеф» берётся по имени из work_v4/meta.pkl.
Без частей: только выбрать и записать список plants/walls_ex.pkl; с частями — посчитать карты своей доли в plants/arch_N.pkl; table — свести в gfx/wall_keys.h"""
import pickle,re,os,sys,glob; sys.path.insert(0,'ai_textures'); os.nice(15)
from multiprocessing import Pool
TAKE=re.compile(r'Trim|Door|Window|Fenetre|Moulure|Volet|Colonn|Colomn|Colum|Pillar|Relief|_Arc_|Arche|Fronton|Linteau|Deco|Coli_|Props|Divers|Barrel|Chest|Bouette|Cart_wood|Step_|Ceiling|Blason|Stuc|Wood|Constantine|Fountain|Hyerog|Choir|Trottoir|Roof_Elem|MetalRoof|Panel|Pannel|Coffin|Altar|Galleon_Crest|Galleon_orn|Tank_Orn|Ornament|Gate|Hatch|Shutter|Pattern|Angel|Pierre|Couverture|HeadBoard|SealChest|SewerEntr|CS_Sistine|Boat|Seal_vault',re.I)
DROP=re.compile(r'^(CR_|CS_|CF_|CM_|CE_|CG_|CP_|CT_|CU_|CV_|v_toy|WM_|Univ|Eagle|HUD|UI|FX|AN_|SPN_|WPN)|Fake|Statue|Hair|Cloth|Skin|Horse|Grass|Bush|Lea[fv]|Tree|Forest|Flower|Moss|mousse|veg|Plant|Ivy|Vine|Root|Alpha|Ultra|Water|Sky|Cloud|Puddle|Mud|Hay|Smoke|Fire|Blood|Ground|Dirt|Sand|Terrain|Road|Path|Field|Rock|Cliff|Fabric|flag|Banner|Rug|Carpet|matte|Glass|Stain|book|paper|Food|Rope|Net_|treil|Grid|Grill|Fence|_RT_|ABS_|HID_|Van_|Car_|Keyb|PC_|Decal|Paint_|Painting|Fres|Curtain|Tapis|Tent|Coin|Skelet|Bone|Candle|Lamp|Lantern|Weapon|Sword|Gun|trunk|DEAD|Bird|Chain|Number|Symbol|Map_|Sign|Indic|Sail|Plastic|Modern|Hazard|Key_|Pelt|Rag|Wolfman|Rubbish|Dust|Vase|Cape',re.I)
def pick():
    m=pickle.load(open('ai_textures/work_v4/meta.pkl','rb')); N={}; have=lambda k: any(os.path.exists(f'ai_textures/work_v{i}/in/{k:08x}.npy') for i in (3,4,5)); L=[]
    for k,v in m.items():
        if v[0].endswith('_NormalMap') and have(k): N.setdefault(v[0][:-10].lower(),[]).append((k,v[1]/v[2]))
    for k,v in m.items():
        b=v[0][:-11]
        if v[0].endswith('_DiffuseMap') and TAKE.search(b) and not DROP.search(b) and os.path.exists(f'gfx/hd/{k:08x}.tex'):
            q=[n for n,r in N.get(b.lower(),[]) if r==v[1]/v[2]]
            if q: L.append((k,q[0],v[0],v[1],v[2]))
    return L
if __name__=='__main__':
    X=pickle.load(open('plants/walls_ex.pkl','rb')); A=pickle.load(open('plants/walls_amp.pkl','rb')); H={t[0] for t in A}; new=[t for t in pick() if t[0] not in H or os.path.exists('plants/arch_all') and t[0] in {a[0] for a in A if len(a)>3}]      # файл arch_all — пересчитать и прежние такие же, кладку и штукатурку не трогать
    if len(sys.argv)<2: h={t[0] for t in X}; pickle.dump(X+[t for t in new if t[0] not in h],open('plants/walls_ex.pkl','wb')); print('новых',len(new)); print('; '.join(sorted(t[2][:-11] for t in new)))
    elif sys.argv[1]=='table':
        import walls_h as W; R=[tuple(x)+(1,) for f in glob.glob('plants/arch_*.pkl') for x in pickle.load(open(f,'rb')) if x[2]>1e-5]; W.table(list({t[0]:t for t in A+R}.values())); print('добавлено',len(R))
    else:
        import walls_h as W; i,n=int(sys.argv[1]),int(sys.argv[2]); L=sorted(new)[i::n]
        with Pool(int(os.environ.get('PAR','5'))) as P: R=P.map(W.arch,L,1)
        pickle.dump(R,open(f'plants/arch_{i}.pkl','wb')); print('часть',i,'карт',len(R))
