"""Build the experimental module in an isolated folder. Does not install it."""
import argparse, json, re, runpy, shutil, sys
from pathlib import Path
if __name__=='__main__':
    sys.path.insert(0,str(Path(__file__).resolve().parent))
from build import ROOT, FLAGS, plugin, sha
from baseline import BASES, DEFAULT, prepare
LAYERS=('flame','redraw','surfaces','dressing','light','paving','pools','houses','props','grade','plaster','loops','banktext','holds','shadow','shade','pots','vitals','tail','hay','horizon','mend','sky','veil','spill','field','mirror','reach','lod')

def surface_files(source):
    """Use the same normal, colour and height set as swClass in the module."""
    prefix='static const SwMaterial swMat[]='
    if source.count(prefix)!=1:
        raise ValueError('Missing or ambiguous surface table')
    body=source.split(prefix,1)[1].split('};',1)[0].strip()
    if not body.startswith('{'):
        raise ValueError('Invalid surface table')
    body=re.sub(r'/\*.*?\*/','',body[1:],flags=re.S).strip().rstrip(',')
    files={'grit.tex'}
    colours=set()
    for row in re.split(r'(?<=\})\s*,\s*(?=\{)',body):
        match=re.fullmatch(r'\{\s*0x([0-9a-f]{8})u,\s*0x([0-9a-f]{8})u,[^{}]+\}',row)
        if not match or match[2] in colours:
            raise ValueError('Malformed or duplicate surface key')
        normal,colour=match.groups()
        colours.add(colour)
        files.update((normal+'.tex',colour+'.tex','w_'+colour+'.tex'))
    # This first map has its own field for compatibility with the installer.
    files.remove('w_0ee03349.tex')
    return files

def build(out,layers,version=DEFAULT,sweep=False):
    if sweep and 'light' not in layers:
        raise ValueError('Particle exposure requires the light layer')
    if 'props' in layers and 'surfaces' not in layers:
        raise ValueError('Props require the surfaces layer, add --without props')
    if 'plaster' in layers and 'surfaces' not in layers:
        raise ValueError('Plaster requires the surfaces layer, add --without plaster')
    if 'shadow' in layers and not {'props','houses'}<=set(layers):
        raise ValueError('Shadows require the props and houses layers, add --without shadow')
    if 'holds' in layers and 'houses' not in layers:
        raise ValueError('Holds require the houses layer, add --without holds')
    g,m=prepare(out,version)
    base='gfx_'+version+'.dll'
    for layer in layers:
        runpy.run_path(str(ROOT/'next'/layer/'apply.py'))['apply'](g)
    if sweep:
        runpy.run_path(str(ROOT/'next/light/sweep_apply.py'))['apply'](g)
        m['sweep']=True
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
           'additional':{name:hd[name] for name in sorted(surface_files(
               (ROOT/'next/surfaces/stone_budget.h').read_text()))}}
    if 'paving' in layers:
        trial['additional'].update({name:hd[name] for name in (
            '672b6a85.tex','55b92664.tex','w_55b92664.tex','ec862f5e.tex','329d5179.tex',
            'a4ab8819.tex','25beef0d.tex','58cfcca4.tex','a81d52d0.tex')})
    if 'pools' in layers:
        trial['additional'].update({name:hd[name] for name in (
            '09300ea9.tex','f0b2b110.tex','aea32aa1.tex','2024434d.tex')})
    if 'houses' in layers:
        trial['additional'].update({name:hd[name] for name in ('1bb4e1c3.tex','b702a80c.tex')})
    if 'props' in layers:
        table=(ROOT/'next/props/props_d9.h').read_text().split('prTex[PR_TEX] = {',1)[1].split('}',1)[0]
        trial['additional'].update({k+'.tex':hd[k+'.tex'] for k in re.findall('0x([0-9a-f]{8})u',table)})
    if 'plaster' in layers:
        trial['additional'].update({k+'.tex':hd[k+'.tex'] for k in ('0b0e13b5','f24cd70c')})
    (pkg/'manifest.json').write_text(json.dumps(trial,indent=2)+'\n')
    print('EXPERIMENTAL',dll.name,sha(dll))
    return g
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out',required=True,type=Path)
    p.add_argument('--without',action='append',choices=LAYERS,default=[])
    p.add_argument('--base',choices=BASES,default=DEFAULT)
    p.add_argument('--sweep',action='store_true',help='Opt in to the experimental motion filter')
    a=p.parse_args()
    build(a.out.resolve(),[l for l in LAYERS if l not in a.without],a.base,a.sweep)
