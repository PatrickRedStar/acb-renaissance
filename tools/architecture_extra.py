"""Private metadata and UV-signal shortlist, never a package installer."""
from pathlib import Path
import collections,json,re,sys
import numpy as np
import argparse
sys.path.insert(0,str(Path(__file__).resolve().parent))
import surface_signals as sm,material_batch
read=lambda f:json.loads(f.read_text(encoding='utf-8'))
# Grammar is restricted to world assets. Never infer wood from a door or slate
# from a roof. Decorative, mixed, scripted and marked surfaces stay in review.
PREFIX=r'(?:AC[12]_(?:TOS|FIR|GEN|JERU|DAM|ROM|VEN|LGS02)|RMA_(?:AQD|A|R|CS|M|Coli|HQ)|LGS(?:30[0-9]|31[0-2]|_GEN)|SPN_[MR]|VPR(?:_Ven)?|VPA_(?:Fir|Tos)|GEN)_'
RULES={
 'door':r'Doors?(?:_(?:Church|Palace|Big))?',
 'moulding':r'Trim(?:Rich|_(?:Arch|Details|Linteau|Poor|Arc|Rich|DecoWhite))?',
 'wall':r'(?:Wall_Detail|Wall_Rich|VanWalls)',
 'arch_or_column':r'(?:Arc|Pillar|PillarBig|Colonne|Simple_Column|Altar_Pillar)',
 'roof':r'(?:Roof_Elements|Roof_Ardoise|Altar_Roof)',
 'entrance':r'(?:SewerEntrance|Step|Volets)',
 'ground':r'mud_trail',
}
TOKEN=re.compile(r'[a-f0-9]{8}')
def purpose(name):
 for group,pattern in RULES.items():
  if re.fullmatch(PREFIX+'(?:'+pattern+r')_[0-9]{2}[aA]?(?:_Rough)?',name,re.I):return group

def safe_file(hd,r):
 p=hd/r['file']
 if not TOKEN.fullmatch(r['key']) or r['file']!=r['key']+'.tex' or p.is_symlink() or not p.is_file():return False
 if p.stat().st_size!=r['bytes']:return False
 return (r['width'],r['height'],r['format'],r['mips'],'ok')==sm.catalog.header(p,r['bytes'])

def levels(hd,row):
 pos=20
 w,h=row['width'],row['height']
 for i in range(row['mips']):
  size=((w+3)//4)*((h+3)//4)*(8 if row['format']=='DXT1' else 16)
  yield (w,h),(hd/row['file'],row['format'],pos,size,i)
  pos+=size
  w,h=max(1,w//2),max(1,h//2)
 if pos!=row['bytes']:raise ValueError('unexpected byte count')

def transparent(raw,w,h):
 # BC1 index 3 means transparent iff the first endpoint is <= the second.
 # Disregard unused indices at the tail where a dimension is below four.
 a=np.frombuffer(raw,dtype='<u4').reshape(-1,2)
 used=sum(1 << (2*(4*y+x)) for y in range(min(4,h)) for x in range(min(4,w)))
 c,b=a[:,0],a[:,1]
 return bool(np.any(((c&65535)<=(c>>16))&((b&(b>>1)&used)!=0)))

def opaque(hd,row):
 with (hd/row['file']).open('rb') as f:
  for (w,h),(_,fmt,offset,length,_) in levels(hd,row):
   if fmt!='DXT1':return False
   f.seek(offset)
   while length:
    batch=f.read(min(length,1<<18))
    if not batch or transparent(batch,w,h):return False
    length-=len(batch)
 return True

def strong(m):
 x,y=m.get('correlation',(0,0))
 return (m.get('review')=='aligned_signal' and m.get('alpha_range')==[255,255]
         and 0<=m.get('invalid',1)<=.02 and -1<=x<=-.20 and .20<=y<=1)

def screen(hd,q,c,n,spec,signal):
 if q['kind']!='review':return 'outside_review'
 if q['reason']!='no_explicit_material':
  return 'conflict' if q['reason'].startswith('conflict_') else q['reason']
 stem=q['stem']
 category=purpose(stem)
 if not category:return 'unverified_purpose'
 if category=='ground':return 'trail_may_be_overlay'
 if q['diffuse'] in spec:return 'specular'
 if c['format']!='DXT1' or n['format'] not in ('DXT1','DXT5'):return 'packing'
 if signal.get('alpha_range')!=[255,255]:return 'alpha_sample'
 for r,role,suffix in [(c,'diffuse','_DiffuseMap'),(n,'normal','_NormalMap')]:
  if (r['role']!=role or not r['ready'] or not r['indexed'] or r['pair']!=c['key']
      or r['header']!='ok' or r['label']!=stem+suffix or not safe_file(hd,r)):return 'pair_mismatch'
  w,h=r['width'],r['height']
  if min(w,h)<512 or max(w,h)>4096 or w&(w-1) or h&(h-1) or r['mips']!=max(w,h).bit_length():return 'layout'
 a,b=c['width'],n['width']
 if a*n['height']!=b*c['height'] or max(a,b)>2*min(a,b):return 'uv_ratio'
 # 256 is the last edited level. 512 is the preceding one.
 maps=[dict(levels(hd,row)) for row in (c,n)]
 record=[]
 for size in (256,512):
  both=[wh for wh in maps[0].keys() & maps[1].keys() if max(wh)==size]
  if len(both)!=1:return 'missing_mip'
  wh=both[0]
  ci,ni=maps[0][wh],maps[1][wh]
  m=sm.measure(sm.decode(ci,wh),sm.components(sm.decode(ni,wh),ni[1]))
  if not strong(m):return 'failed_signal_'+str(size)
  record.append(dict(size=size,correlation=m['correlation'],invalid=m['invalid']))
 if not opaque(hd,c):return 'alpha_other_mip'
 return dict(diffuse=c['key'],normal=n['key'],kind='profile',source_kind='review',
             purpose=category,frames=q['frames'],calls=q['calls'],shader_confirmed=False,
             preserve_alpha=True,opaque_mips=c['mips'],equal_grid=a==b,signals=record,
             priority=bool(strong(signal)),bytes=c['bytes']+n['bytes'])

def generate(hd,inventory,source,signals,batch,prior):
 inv=read(inventory)['items']
 queue=read(source)['items']
 sig=read(signals)['samples']
 cur=read(batch)['items']
 lab=read(prior)['items']
 taken={}
 for r in cur+lab:
  for k in (r['normal'],r['diffuse']):
   if k in taken:raise ValueError('reused baseline map')
   taken[k]='prior_lab' if r in lab else 'prior_'+r['status']
 refs={r['key']:r for r in inv if r['role'] in ('diffuse','normal')}
 spec={r['pair'] for r in inv if r['role']=='specular' and r['ready']}
 results=[];denied=[];seen=set()
 for r in queue:
  d,n=r['diffuse'],r['normal']
  if d==n or seen.intersection([d,n]):raise ValueError('duplicate pair')
  seen.update([d,n])
  if taken.get(d)!=taken.get(n):raise ValueError('mismatched baseline')
  state=taken.get(d) or screen(hd,r,refs[d],refs[n],spec,sig[d])
  if isinstance(state,str):denied.append(dict(diffuse=d,normal=n,reason=state))
  else:results.append(state)
 if not set(taken)<=seen:raise ValueError('baseline incompatible')
 results.sort(key=lambda i:(not i['priority'],-i['frames'],i['diffuse']))
 tasks=material_batch.select({'items':results})
 summary=dict(input_pairs=len(queue),pairs=len(results),files=2*len(results),bytes=sum(t['bytes'] for t in results),
   priority=sum(t['priority'] for t in results),observed=sum(t['frames']>0 for t in results),
   groups=collections.Counter(t['purpose'] for t in results),
   exclusions=collections.Counter(t['reason'] for t in denied))
 return dict(schema=1,lab_only=True,approved_for_game=False,summary=summary,items=results,pairs=tasks), denied

def main():
 parser=argparse.ArgumentParser(description=__doc__)
 for field in ('hd','inventory','source','signals','batch','prior','out'):
  parser.add_argument(field,type=Path)
 args=parser.parse_args()
 root=args.out.resolve()
 if root.exists() or any((p/'.git').exists() for p in root.parents) or root.is_relative_to(args.hd.resolve()):
  parser.error('Choose a fresh private destination outside the repository and input')
 result,denied=generate(args.hd,args.inventory,args.source,args.signals,args.batch,args.prior)
 root.mkdir(mode=0o700)
 for name,obj in [('queue.json',result),('rejected.json',denied)]:
  with (root/name).open('x') as out:json.dump(obj,out,indent=2,allow_nan=False)
 print(result['summary'])

if __name__=='__main__':main()
