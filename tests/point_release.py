"""Bind two D3D9 motion schedules to their exact test and build inputs."""
import argparse
from hashlib import sha256
from itertools import product
import json
from pathlib import Path
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import edge_summary
import point_energy
import point_summary as summary
import waft_point
from point_summary import check

def digest(blob):
    return sha256(blob).hexdigest()


def describe(pairs):
    out=summary.totals(pairs)
    for name in ('lit','rgb'):
        values=[100*(y[name]/x[name]-1) for x,y in pairs]
        out[name+'_range_pct']=[round(min(values),6),round(max(values),6)]
    for name in ('ge8','ge16','aba8','aba16','peak'):
        out[name+'_cases']=[sum((x[name]>y[name])-(x[name]<y[name])==i for x,y in pairs)
                             for i in (1,0,-1)]
    return out


def checks(build, expected):
    src=build/'gfx'
    module=(build/'dist/gfx_roma01.dll').read_bytes()
    signature=digest(module)
    manifest=json.loads((build/'dist/manifest.json').read_text())
    check(manifest['module_sha256']==signature,'Wrong module')
    for key,value in expected.items():
        check((src/key).read_bytes()==value,'Build changed an input header')
    header=expected['waft_code.h'].decode('utf-8')
    programs=[edge_summary.shader(header,k) for k in ('Vertex','Pixel')]
    check(all(module.count(b)==1 for b in programs),'Shader missing from module')
    return signature,programs


def release(before,after,normal,holdout):
    light=HERE.parent/'next/light'
    prior,current,footprint=point_energy.headers(light/'waft_math.h')
    common={n:(light/n).read_bytes() for n in ('waft.h','waft_code.h')}
    inputs={n:digest((HERE/n).read_bytes()) for n in ('waft_point.py','waft_point.c','waft_gpu.py','atmos.c')}
    inputs['test.c']=digest(waft_point.fixture().encode('utf-8'))
    inputs.update({n:digest(v) for n,v in common.items()})
    signatures=[]
    for build,header in zip((before,after),(prior,current)):
        signature,programs=checks(build,dict(common,**{'waft_math.h':header}))
        signatures.append(signature)
    check(signatures[0]!=signatures[1],'Expected different builds')
    tests=[]
    combined=[]
    higher=[]
    for held,labs in enumerate((normal,holdout)):
        report=summary.summarize(*labs,bool(held))
        check(report['start_ms']==(51500 if held else 37000),'Wrong clock for standard comparison')
        rows=[]
        for lab,header in zip(labs,(prior,current)):
            hashes,start,values=summary.read_lab(lab,bool(held))
            check(all(hashes[n]==v for n,v in inputs.items()) and
                  hashes['waft_math.h']==digest(header),'Unmatched laboratory inputs')
            binary=(lab/'point.exe').read_bytes()
            check(all(binary.count(b)==1 for b in programs),'Shader missing from fixture')
            rows.append(values)
        pairs=list(zip(*rows))
        combined.extend(pairs)
        for i,(a,b) in enumerate(pairs):
            if b['peak']>a['peak']:
                higher.append(dict(holdout=bool(held),sequence=i+1,
                                   source=a['source'],mode=a['mode'],hz=a['hz'],z=a['z'],
                                   peak=[a['peak'],b['peak']]))
        tests.append(dict(holdout=bool(held),start_ms=report['start_ms'],
                          fixture_sha256=[report['base_sha256'],report['next_sha256']],
                          totals=describe(pairs),
                          modes={k:summary.totals([p for p in pairs if p[0]['mode']==k])
                                 for k in summary.MODES}))
    groups={}
    for key,values in (('mode',summary.MODES),('hz',summary.RATES),
                       ('z',summary.DEPTHS),('source',summary.SOURCES)):
        groups[key]={str(v):describe([p for p in combined if p[0][key]==v]) for v in values}
    joint=[]
    for mode,z,hz in product(summary.MODES,summary.DEPTHS,summary.RATES):
        subset=[p for p in combined if (p[0]['mode'],p[0]['z'],p[0]['hz'])==(mode,z,hz)]
        joint.append(dict(mode=mode,z=z,hz=hz,**summary.totals(subset)))
    return dict(control=signatures[0],candidate=signatures[1],radius=float(footprint),
                size=[summary.W,summary.H],columns=['before','after','difference'],
                case_columns=['lower','equal','higher'],inputs=inputs,
                math_headers=[digest(blob) for blob in (prior,current)],
                tests=tests,totals=describe(combined),by=groups,splits=joint,higher_peaks=higher)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before',type=Path)
    parser.add_argument('after',type=Path)
    for phase in ('normal','holdout'):
        parser.add_argument('--'+phase,type=Path,nargs=2,required=True,metavar=('BASE','NEXT'))
    args=parser.parse_args()
    result=release(args.before,args.after,args.normal,args.holdout)
    print(json.dumps(result,allow_nan=False,indent=2))
