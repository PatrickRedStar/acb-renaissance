"""Read local triangle intersections and compare the old and new profiles."""
import argparse
import csv
import json
import math
from pathlib import Path

HERE=Path(__file__).resolve().parent
N=241


def require(ok):
    if not ok:
        raise ValueError('Malformed cornice section')


def profile(edges):
    # Sort on the initial, undisplaced surface. Sorting on the final
    # position would destroy the underside and flatten the overhang.
    points=[]
    for a,b in sorted(edges):
        require(a[0]<b[0]+1e-8)
        if not points:
            require(max(map(abs,a))<.001)
            points.append(a)
        else:
            require(math.dist(points[-1],a)<1e-5)
        points.append(b)
        if b[0]>=40:break
    require(points and points[-1][0]>=40)
    return [[round(x,5) for x in p] for p in points]


def parse(path):
    with path.open(newline='') as stream:
        rows=csv.reader(stream)
        head=next(rows)
        require(len(head)==5 and head[:3]==['cornice','1',str(N)] and
                0<int(head[3])<=150 and head[4] in ('synthetic','local'))
        data=[[[] for _ in range(N)] for _ in range(2)]
        for kind,index,*values in rows:
            require(kind in ('0','1') and 0<=int(index)<N and len(values)==6)
            a,b=sorted((tuple(map(float,values[:3])),tuple(map(float,values[3:]))))
            for t,y,z in (a,b):
                require(-.001<=t<=80 and -.001<=t-y<=6.001 and -.001<=z<=6.001)
                require(kind=='1' or abs(t-y)<.001)
            data[int(kind)][int(index)].append((a,b))
    return dict(local=head[-1]=='local',projected=int(head[3]),profiles=[
        [profile(section) for section in group] for group in data])


def measurements(doc):
    before,after=doc['profiles']
    out=[]
    for angle in (-20,0,20):
        theta=math.radians(angle)
        def height(row):
            return max(-p[1]*math.cos(theta)+p[2]*math.sin(theta) for p in row)
        old,new=map(lambda columns:list(map(height,columns)),(before,after))
        delta=[b-a for a,b in zip(old,new,strict=True)]
        require(max(old)<.001 and max(new)<8.5 and min(delta)>-.001)
        out.append(dict(degrees=angle,sections=len(delta),over_10um=sum(x>.01 for x in delta),
                        peak_mm=round(max(delta),4),mean_mm=round(sum(delta)/N,4)))
    return dict(projected=doc['projected'],views=out)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('csv',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    require(not any((d/'.git').exists() or (d/'ACBSP.exe').exists()
                    for d in args.output.resolve().parents))
    doc=parse(args.csv)
    report=measurements(doc)
    template=(HERE/'cornice_view.html').read_text()
    require(template.count('@@SECTIONS@@')==1)
    page=template.replace('@@SECTIONS@@',json.dumps(doc,separators=(',',':'),allow_nan=False))
    with args.output.open('x') as out:
        out.write(page)
    print(json.dumps(report,indent=2))


if __name__=='__main__':
    main()
