"""rev.py FAMILY ok|fix|drop KEY[=reason[|holds]]...  update REVIEW.tsv (one row per key, last word wins)"""
import sys
from pathlib import Path
p=Path(__file__).resolve().parent/'REVIEW.tsv';L=p.read_text().split('\n');r={l.split('\t')[0]:l for l in L[1:] if l};f,v=sys.argv[1:3];assert v in('ok','fix','drop')
for a in sys.argv[3:]:k,_,w=a.partition('=');w,_,z=w.partition('|');old=r.get(k,'').split('\t');r[k]='\t'.join((k,f,v,w,z or (old[4] if len(old)>4 else '')))
p.write_text('\n'.join([L[0],*sorted(r.values(),key=lambda l:l.split('\t')[1])])+'\n')
