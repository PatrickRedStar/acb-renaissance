"""Build the experimental module in an isolated folder. Does not install it."""
import argparse, json, runpy, shutil
from build import ROOT, FLAGS, plugin, sha
from baseline import BASES, DEFAULT, prepare
from pathlib import Path
LAYERS=('surfaces','dressing','light','paving','pools')
def build(out,layers,version=DEFAULT):
    g,m=prepare(out,version)
    base='gfx_'+version+'.dll'
    for layer in layers:
        runpy.run_path(str(ROOT/'next'/layer/'apply.py'))['apply'](g)
    dll=plugin(g,'gfx_roma01')
    pkg=out/'dist'
    pkg.mkdir()
    shutil.copyfile(dll,pkg/dll.name)
    m.update({'branch':'next','module':dll.name,'sha256':sha(dll),'layers':layers,'flags':FLAGS})
    (pkg/'candidate.json').write_text(json.dumps(m,indent=2)+'\n')
    hd={row.split('\t')[2]:row.split('\t')[0] for row in (ROOT/'stable/gfx_hd.tsv').read_text().splitlines()}
    trial={'module':dll.name,'base':base,'module_sha256':m['sha256'],
           'base_sha256':m['files'][base]['sha256'],'proxy_sha256':m['files']['d3d9.dll']['sha256'],
           'height_sha256':hd['w_0ee03349.tex'],
           'additional':{name:hd[name] for name in [
               'w_fc1f7b74.tex','grit.tex','fc1f7b74.tex','c3e1033c.tex','37b3f468.tex','0ee03349.tex',
               'f56101c5.tex','8cf6cf8c.tex','w_8cf6cf8c.tex','600bb116.tex','4ca101b6.tex','w_4ca101b6.tex',
               'c0998276.tex','a9ad9535.tex','w_a9ad9535.tex',
               '678e2727.tex','f1349b86.tex','w_f1349b86.tex',
               'd8486d16.tex','9f798707.tex','w_9f798707.tex',
               '6bd034a2.tex','8e294ee9.tex','w_8e294ee9.tex',
               'aa5cbaed.tex','0567e7f1.tex','w_0567e7f1.tex',
               'de07949b.tex','b1ac1478.tex','w_b1ac1478.tex',
               '54413647.tex','3d35fdda.tex','w_3d35fdda.tex',
               '46be990d.tex','56fe7441.tex','w_56fe7441.tex',
               '18164e9f.tex','8737c7d1.tex','w_8737c7d1.tex']}}
    if 'paving' in layers:
        trial['additional'].update({name:hd[name] for name in (
            '672b6a85.tex','55b92664.tex','w_55b92664.tex','ec862f5e.tex','329d5179.tex',
            'a4ab8819.tex','25beef0d.tex','58cfcca4.tex','a81d52d0.tex')})
    if 'pools' in layers:
        trial['additional'].update({name:hd[name] for name in (
            '09300ea9.tex','f0b2b110.tex','aea32aa1.tex','2024434d.tex')})
    (pkg/'manifest.json').write_text(json.dumps(trial,indent=2)+'\n')
    print('EXPERIMENTAL',dll.name,sha(dll))
    return g
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out',required=True,type=Path)
    p.add_argument('--without',action='append',choices=LAYERS,default=[])
    p.add_argument('--base',choices=BASES,default=DEFAULT)
    a=p.parse_args()
    build(a.out.resolve(),[l for l in LAYERS if l not in a.without],a.base)
