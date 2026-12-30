import re,sys,glob,collections
files=sorted(glob.glob('*.h')+['blades.c'])
mine=[f for f in files if f.startswith('stone_') or f.startswith('plaster')]
def strip(s):
    s=re.sub(r'/\*.*?\*/',' ',s,flags=re.S); s=re.sub(r'//[^\n]*',' ',s); s=re.sub(r'"(\\.|[^"\\])*"','""',s); return s
defs=collections.defaultdict(set)
for f in files:
    if f in('shade_sh.h','wall_keys.h'): pass
    s=strip(open(f,encoding='utf-8',errors='replace').read())
    for m in re.finditer(r'#\s*define\s+([A-Za-z_]\w*)',s): defs[m.group(1)].add((f,'macro'))
    # top-level-ish statics: static ... name[ ( = ; ,
    for m in re.finditer(r'\bstatic\s+(?:inline\s+)?(?:const\s+)?(?:volatile\s+)?(?:struct\s+\w+\s*|struct\s*\{[^{}]*(?:\{[^{}]*\}[^{}]*)*\}\s*|unsigned\s+\w+\s+|unsigned\s+|[A-Za-z_]\w*\s+)(?:const\s+)?([^;{=(]*?)([A-Za-z_]\w*)\s*(\(|\[|=|;|,)',s):
        defs[m.group(2)].add((f,'static'))
    for m in re.finditer(r'\benum\s*\w*\s*\{([^}]*)\}',s):
        for n in re.findall(r'([A-Za-z_]\w*)\s*(?:=[^,}]*)?(?:,|$)',m.group(1)): defs[n].add((f,'enum'))
    for m in re.finditer(r'\}\s*([A-Za-z_]\w*)\s*;',s): defs[m.group(1)].add((f,'typedef/var'))
    for m in re.finditer(r'\btypedef\s+[^;{]*?([A-Za-z_]\w*)\s*(?:\[[^\]]*\])*\s*;',s): defs[m.group(1)].add((f,'typedef'))
for n,v in sorted(defs.items()):
    fs={f for f,_ in v}
    if len(fs)>1 and any(f in mine for f in fs): print(n,sorted(v))
