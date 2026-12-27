"""Выгрузка окружения Brotherhood. Ключ = crc32 всего ресурса: один ID бывает с разным содержимым."""
import sys, os, io, zlib, pickle, collections; sys.path.insert(0, "ai_textures")
from select_acb import C, NO; from game import G, W; from forge import entries; from datafile import chunks; from repack import *
import numpy as np; from PIL import Image
PAD = 16
for d in ("in", "a", "b", "c", "out", "final"): os.makedirs(f"{W}/{d}", exist_ok=True)
by = collections.defaultdict(list); meta = {}
for x in C: by[(x[0], x[1])].append(x)
for fn in sorted({k[0] for k in by}):
    f, e, _ = entries(G + fn)
    for o, i, s in e:
        if (fn, i) not in by: continue
        f.seek(o); d = chunks(f.read(0x1b8 + s))[1][1]
        for x in by[(fn, i)]:
            r = d[x[8]:x[8]+x[9]]; k = zlib.crc32(r)
            if k in meta: assert meta[k][0] == x[6]; continue
            b, w, h, fmt, mips, size = parse(r)
            a = np.asarray(Image.open(io.BytesIO(dds(w, h, mips, FOURCC[fmt], r[b+D:b+D+size]))).convert("RGBA"))
            Image.fromarray(np.pad(a[..., :3], ((PAD, PAD), (PAD, PAD), (0, 0)), "wrap")).save(f"{W}/{'abc'[len(meta)%3]}/{k:08x}.png", compress_level=1)
            np.save(f"{W}/in/{k:08x}.npy", a); meta[k] = (x[6], w, h, fmt, mips, x[0])
pickle.dump(meta, open(W + "/meta.pkl", "wb")); print(len(meta), "textures", round(sum(m[1]*m[2] for m in meta.values())/1e6, 1), "Mpx")
