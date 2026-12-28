"""Verify a freshly built private lab. --run also runs guarded D3D9 fixtures."""
import argparse, hashlib, json, os, re, struct, subprocess, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from pack_guard import idle
FIXTURES=('stone','roof','basestone','marble','eaves','door','trim2','trim1','door2','ornament',
          'castle','wooddoor','rdoor','cornice','cornicec','deco','decoc','fronton','frontonc','rtrim','rtrimc','atmos','paving','dressing')
SOURCES=('tests/stone.c','tests/dressing_gpu.c','tests/paving_gpu.c','tests/test_paving.py','tests/adapter.c','tests/bridge.c','tests/atmos.c',
         'tests/run.sh','tests/launch.sh','tests/test_lab.py','tests/lab_suite.py','tests/test_basis.py','tests/profiles.c','tests/test_lineage.py',
         'tests/panels.c','tests/profile_grid.h','tests/cornice.c','tests/front_angles.c',
         'tools/next.py','tools/build.py','tools/baseline.py','tools/pack_guard.py',
         'stable/release.json','stable/gfx_hd.tsv')
FILES=tuple(n+'.exe' for n in FIXTURES)+('wide.ps','soft.ps','test.ps','test.vs','gfx_lab.dll','run.sh','launch.sh',
    '3ca97557.vs','4d76bef0.vs','6ee815b7.vs','90aab900.ps','gfx_hd/grit.tex')+tuple(
    'gfx_hd/w_'+key+'.tex' for key in ('0ee03349','fc1f7b74','8cf6cf8c','4ca101b6','a9ad9535','f1349b86',
                                            '9f798707','8e294ee9','0567e7f1','b1ac1478',
                                            '3d35fdda','56fe7441','8737c7d1','99ec77c0','0c66edee','5df42f6c','c28cbda0',
                                            '2b8ea71f','97e85d8b')) # the last two have no fixture

def require(ok,reason):
    if not ok: raise ValueError(reason)
def sha(f):
    require(f.is_file() and not f.is_symlink(),'Unexpected lab file '+f.name)
    return hashlib.sha256(f.read_bytes()).hexdigest()
def snapshot(lab,dist):
    require(not (lab/'gfx_hd').is_symlink(),'Unexpected data link')
    candidate=json.loads((dist/'candidate.json').read_text())
    require(candidate['module']=='gfx_roma01.dll' and candidate['sha256']==sha(dist/'gfx_roma01.dll'),
            'Candidate SHA-256 mismatch')
    sources=[ROOT/n for n in SOURCES]
    for folder in ('upstream/gfx','upstream/y8','upstream/y9','next'):
        sources.extend(f for f in (ROOT/folder).rglob('*') if f.suffix in ('.h','.c','.sh','.py','.hlsl','.json'))
    return {'candidate':candidate['sha256'],'sources':{str(f.relative_to(ROOT)):sha(f) for f in sources},
            'files':{n:sha(lab/n) for n in FILES}}
def check(lab,dist):
    require(not lab.is_relative_to(ROOT) and not (lab/'ACBSP.exe').exists(),
            'Expected an isolated lab outside checkout and game')
    doc=json.loads((lab/'lab-build.json').read_text())
    require(doc==snapshot(lab,dist),'Stale or changed lab. Build again in a fresh directory.')
    for f in ['launch.sh','run.sh']:
        require(doc['files'][f]==doc['sources']['tests/'+f],'Runner changed')
    return doc['candidate']

def interpret(name,text):
    rows=text.strip().splitlines()
    require(rows and rows[-1]=='PASS' and not any('FAIL' in x for x in rows),'No clean PASS in '+name)
    if name=='dressing':
        require(len(rows)==4,'Missing dressing silhouettes')
        result={}
        for kind,row in zip(('flower','stone','herb'),rows):
            m=re.fullmatch(kind+r' near=(\d+) half=(\d+) hidden=(\d+) repeat=(\d+)',row)
            require(m,'Invalid dressing sample')
            near,half,hidden,repeat=map(int,m.groups())
            require(near==repeat and near>half>0 and hidden==0,'Unstable dressing silhouette')
            if kind=='stone':require(5*half>=near,'Pebbles vanish at half fade')
            result[kind]={'near':near,'half':half}
        return result
    if name=='paving':
        require(len(rows)==6 and rows[0]=='created wide soft' and rows[1][6:]==rows[4][6:],
                'Missing shader creation, duplicate row or unstable readback')
        for line,kind,goal in zip(rows[1:5],('recess','ridge','far','repeat'),
                                 ((51,42,193),(213,210,47),(190,210,193),(51,42,193))):
            fields=line.split()
            require(len(fields)==4 and fields[0]==kind and
                    all(abs(int(n)-target)<=tol for n,target,tol in zip(fields[1:],goal,(1,1,0))),
                    'Unexpected paving pixels')
        return {'created':2,'pixel_cases':4}
    if name=='atmos':
        wanted=('open','blocked-source','foreground','half-source','day','stale','repeat')
        require(tuple(row.split(' ',1)[0] for row in rows[:-1])==wanted,'Missing INTZ scene')
        return {'scenes':len(wanted)}
    def numbers(rule):
        match=re.findall(rule,text,re.M)
        require(len(match)==1,'Incomplete or duplicated result in '+name)
        return (int(match[0]),) if isinstance(match[0],str) else tuple(map(int,match[0]))
    draw,fallback=numbers(r'^SUMMARY frames=80 drawn=(\d+) fallback=(\d+) rejected=2 restored=80$')
    mesh,parallax,warmup=numbers(r'^WALL frames=80 mesh=(\d+) parallax=(\d+) warmup=(\d+) restored=80$')
    require(draw>0 and draw+fallback==78 and mesh>0 and parallax>0 and mesh+parallax+warmup==80,
            'Invalid draw counters for '+name)
    require('REJECT EQUAL frame=79' in rows and 'REJECT blend frame=80' in rows,
            'Missing fallback checks for '+name)
    once,more=numbers(r'^FADE frame=76 once=(\d+) more=(\d+)$')
    require(once+more==104000 and more<1040,'Relief mixes in twice while a house fades in '+name)
    require(any(x.startswith('DEPTH frame=0 raised=0 ') for x in rows)
            and any(re.match(r'DEPTH frame=78 raised=[1-9]\d* ',x) for x in rows),'Missing depth result')
    baseline,=numbers(r'^SLOPE frame=1 changed=(\d+)$')
    slope,=numbers(r'^SLOPE frame=77 changed=(\d+)$')
    require(baseline==0 and 1000<slope<=104000,'Missing relief lighting for '+name)
    low,mid,high,cut=numbers(r'^LOCAL frame=78 low=(\d+) mid=(\d+) high=(\d+) cut_um=(\d+)$')
    require(0<low<=104000 and high==0 and 0<=mid<=low and 0<cut<40000,
            'Invalid depth from local height map for '+name)
    rim={'local_depth':dict(low=low,mid=mid,high=high,cut_um=cut)}
    if name in ('cornice','cornicec'):
        require([x for x in rows if x.startswith('CORNICE_GUARD ')]==
                ['CORNICE_GUARD cold=0 warm=0 cull_none=1 cull_cw=1'],'Missing cornice cache guards')
        require(sum(x.startswith('CORNICE_RIM ') for x in rows)==1,'Expected one cornice rim result')
        area,repeat,columns,peak,vertices=numbers(
            r'^CORNICE_RIM before=0 after=(\d+) repeat=(\d+) columns=(\d+) peak=(\d+) vertices=(\d+)$')
        require(area==repeat and 1<=columns<=544 and 2<=peak<=27 and columns<=area<=columns*(peak-1)
                and 1<=vertices<=32400,'Unstable or excessive cornice rim')
        rim['cornice_lip']=dict(before=0,pixels=area,columns=columns,peak=peak,vertices=vertices,
                                 partial_cold=0,partial_warm=0,cull_none=1,cull_cw=1)
    if name=='rtrim':
        require(sum(x.startswith('ISOLATE ') for x in rows)==1,'Expected one map isolation result')
        rejected,reports,resumed,raised,reinit=numbers(
            r'^ISOLATE bad=5df42f6c good=c28cbda0 reason=3 rejected=(\d+) reports=(\d+) '
            r'resumed=(\d+) raised=(\d+) reinit=(\d+)$')
        pixels,lower=numbers(r'^DEPTH frame=78 raised=(\d+) lower=(\d+) cut_mm=1$')
        require((rejected,reports,resumed,reinit)==(2,1,2,1) and draw>=resumed and
                10000<raised==pixels and lower>500 and pixels+lower==104000,
                'Height failure affected the healthy mesh')
        rim['map_isolation']=dict(rejected=rejected,reports=reports,resumed=resumed,
                                  raised=raised,reinit=bool(reinit))
    if name=='trim2':
        require(sum(x.startswith('MOULD ') for x in rows)==3,'Missing moulding depth result')
        rim['moulding']={}
        for band,offset,cut_mm in [('top',44,6),('stone',96,4),('sill',180,6)]:
            old,fit,repeat=numbers(rf'^MOULD offset={offset} cut_mm={cut_mm} old=(\d+) fit=(\d+) repeat=(\d+)$')
            require(0<=old<=104000 and 0<=fit<=104000 and fit!=old and fit==repeat,'Unstable moulding')
            rim['moulding'][band]=dict(offset=offset,cut_mm=cut_mm,before=old,after=fit,repeat=repeat)
    if name in ('door','door2'):
        old,stepped,repeat=numbers(r'^PANEL old=(\d+) stepped=(\d+) repeat=(\d+)$')
        require(104000>old>stepped>10000 and stepped==repeat,'Invalid door depth result')
        rim.update(old_above_cut=old,stepped_above_cut=stepped)
    if name=='roof':
        pixels,=numbers(r'^RIM before=0 after=(\d+)$')
        require(0<pixels<=240*24,'Invalid projected eaves silhouette')
        rim['rim_pixels']=pixels
    return {**rim,'adapter_draws':draw,'wall_mesh':mesh,'parallax':parallax,'warmup':warmup,'tilt_pixels':slope}

def check_chunks(lab,name):
    p=lab/'acbw-mesh.bin'
    dest=lab/(name+'-mesh.bin')
    require(p.is_file() and not p.is_symlink() and not os.path.lexists(dest),'Missing or stale mesh trace')
    data=p.read_bytes()
    require(len(data)==4097*64,'Mesh trace length')
    h=struct.unpack_from('<16I',data)
    require(h[:3]==(0x314d4253,1,0) and h[3] and 0<h[4]<=80,'Unexpected mesh header')
    first=0
    keys=[int(Path(f).stem[2:],16) for f in FILES if f.startswith('gfx_hd/w_')]
    aliases={'cornicec':'cornice','decoc':'deco','frontonc':'fronton','rtrimc':'rtrim'}
    primary=[f for f in FIXTURES[:-3] if f not in aliases]
    require(len(keys)>=len(primary),'Missing material key')
    key=keys[primary.index(aliases.get(name,name))]
    for i in range(1,h[4]+1):
        r=struct.unpack_from('<16I',data,(i+1)*64)
        require(r[0]==r[-1]==i and r[1]==0 and 1000<r[2]<=1080 and r[3]==key,'Mesh trace identity')
        require(r[4]==first and r[5]>0 and r[4]+r[5]<=r[6] and 0<r[7]<=5200 and not r[13],
                'Unexpected mesh chunk')
        first+=r[5]
    require(first==r[6],'Incomplete mesh trace')
    p.rename(dest)

def run(lab,dist):
    candidate=check(lab,dist)
    print('Verified inputs for',candidate,flush=True)
    records={}
    for name in FIXTURES:
        if not idle():return 75
        result=lab/(name+'-test.txt')
        require(not os.path.lexists(result),'Choose a fresh lab to exclude stale reports')
        require(not os.path.lexists(lab/'acbw-mesh.bin'),'Unexpected old trace')
        status=subprocess.run(['flock','-n','-E','75','/tmp/acb-heavy.lock','nice','-n','15',
                               'bash',str(lab/'run.sh'),name+'.exe']).returncode
        if status:return status
        require(result.is_file() and not result.is_symlink(),'No lab report')
        records[name]=interpret(name,result.read_text(encoding='ascii',errors='replace'))
        if name in FIXTURES[:-3]: check_chunks(lab,name)
        print(name,records[name],flush=True)
    require(check(lab,dist)==candidate,'Inputs changed during verification')
    with (lab/'suite.json').open('x') as out:
        json.dump({'candidate':candidate,'fixtures':records},out,indent=2)
    return 0
if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('lab',type=Path)
    cli.add_argument('--dist',type=Path,default=ROOT/'dist')
    cli.add_argument('--run',action='store_true')
    a=cli.parse_args()
    try:
        lab=a.lab.resolve(strict=True)
        if a.run:sys.exit(run(lab,a.dist))
        print('Lab files verified without GPU.',check(lab,a.dist))
    except (ValueError,OSError,KeyError,TypeError) as e:
        cli.exit(2,str(e)+'\n')
