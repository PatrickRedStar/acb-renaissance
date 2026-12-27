"""Шаг 1: выгрузить текстуры города (без людей, неба, эффектов и световых карт) с запасом по краям против швов."""
import sys, os, io, re, pickle, collections; sys.path.insert(0, "ai_textures")
from tex import T, G, hdr; from forge import entries; from datafile import chunks; from repack import *
import numpy as np; from PIL import Image
FORGE = "DataPC_ACFE_Constantinople.forge"; PAD = 16
OK = re.compile(r"^(CON|GEN|gen|EXO\d*|CAP|MAS|RMA|ACB|BAD)_"); NO = re.compile(r"light ?map|sky|cloud|gfx|fog|smoke|fire|glow|noise|flare|water|ocean|mousquet|shadow", re.I)
sel = {x[3]: x for x in T if x[0] == FORGE and x[6].endswith("DiffuseMap") and hdr(x)[3] in (2,3,5) and 256 <= min(hdr(x)[:2]) and max(hdr(x)[:2]) <= 1024 and OK.match(x[6]) and not NO.search(x[6])}
if __name__ == "__main__":
    W = "ai_textures/work"; os.makedirs(W + "/in", exist_ok=True); os.makedirs(W + "/out", exist_ok=True)
    f, e, _ = entries(G + FORGE); E = {i: (o, s) for o, i, s in e}; by = collections.defaultdict(list)
    for x in sel.values(): by[x[1]].append(x)
    meta = {}
    for eid, xs in by.items():
        o, s = E[eid]; f.seek(o); d = chunks(f.read(0x1b8 + s))[1][1]
        for x in xs:
            r = d[x[8]:x[8]+x[9]]; b, w, h, fmt, mips, size = parse(r)
            a = np.asarray(Image.open(io.BytesIO(dds(w, h, mips, FOURCC[fmt], r[b+D:b+D+size]))).convert("RGBA"))
            Image.fromarray(np.pad(a[..., :3], ((PAD, PAD), (PAD, PAD), (0, 0)), "wrap")).save(f"{W}/in/{x[3]:08x}.png", compress_level=1)
            np.save(f"{W}/in/{x[3]:08x}.npy", a); meta[x[3]] = (x[6], w, h, fmt, mips)
    pickle.dump(meta, open(W + "/meta.pkl", "wb")); print(len(meta), "textures", sum(m[1]*m[2] for m in meta.values())/1e6, "Mpx"); print(sorted(m[0][:-11] for m in meta.values()))
