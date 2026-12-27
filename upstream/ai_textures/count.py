import sys, collections; sys.path.insert(0, "ai_textures")
from tex import T, hdr
C = [x for x in T if x[0] == "DataPC_ACFE_Constantinople.forge" and x[6].endswith("DiffuseMap") and hdr(x)[3] in (2,3,5) and 256 <= min(hdr(x)[:2]) and max(hdr(x)[:2]) <= 1024]
u = {x[3]: x for x in C}; print("copies", len(C), "uniq", len(u), "entries", len({x[1] for x in C}))
p = collections.defaultdict(list)
for x in u.values(): p[x[6].split("_")[0]].append(x)
for k, v in sorted(p.items(), key=lambda a: -len(a[1])): print(k, len(v), f"{sum(x[9] for x in v)/1e6:.0f}MB", f"{sum(hdr(x)[0]*hdr(x)[1] for x in v)/1e6:.1f}Mpx", [x[6][:38] for x in v[:4]])
