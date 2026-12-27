"""Независимая проверка собранного forge: всё, кроме выбранных текстур, должно совпадать байт в байт."""
import sys, struct, io, os, random, collections; sys.path.insert(0, "ai_textures")
import numpy as np; from PIL import Image
from forge import entries; from datafile import chunks; from repack import *; from game import W; import pickle, zlib; meta = pickle.load(open(W + '/meta.pkl', 'rb'))
def res(raw):
    c = chunks(raw)
    if len(c) != 2: return None
    h, d = c[0][1], c[1][1]; q = 0; r = []
    for k in range(struct.unpack_from("<H", h)[0]):
        rid, sz = struct.unpack_from("<II", h, 2+10*k); r.append((rid, h[2+10*k+8:2+10*k+10], d[q:q+sz])); q += sz
    assert q == len(d); return r
f, a, _ = entries(sys.argv[1]); g, b, _ = entries(sys.argv[2]); assert [x[1] for x in a] == [x[1] for x in b]
same = chg = tex = 0; psnr = []; seen = set()
for (o, i, s), (o2, _, s2) in zip(a, b):
    f.seek(o); x = f.read(0x1b8+s); g.seek(o2); y = g.read(0x1b8+s2)
    if (o, s) == (o2, s2): assert x == y; same += 1; continue
    chg += 1; assert struct.unpack_from("<I", y, 0x18b)[0] == s2; ra, rb = res(x), res(y); assert len(ra) == len(rb)
    for (i1, t1, d1), (i2, t2, d2) in zip(ra, rb):
        assert (i1, t1) == (i2, t2)
        if d1 == d2: continue
        i1 = zlib.crc32(d1); assert i1 in meta; tex += 1; A, B = parse(d1), parse(d2); assert B[1:4] == (2*A[1], 2*A[2], A[3]) and struct.unpack_from("<I", d2, 4)[0] - struct.unpack_from("<I", d1, 4)[0] == len(d2) - len(d1)
        if i1 in seen: continue
        seen.add(i1); im = [np.asarray(Image.open(io.BytesIO(dds(P[1], P[2], P[4], FOURCC[P[3]], d[P[0]+D:P[0]+D+P[5]]))).convert("RGBA"), np.float32) for P, d in ((A, d1), (B, d2))]
        lo = np.asarray(Image.fromarray(im[1].astype(np.uint8)).resize((A[1], A[2]), Image.BOX), np.float32); m = im[0][..., 3] > 8 if A[3] != 2 else np.ones(lo.shape[:2], bool)
        psnr.append((float(10*np.log10(65025/max(((lo-im[0])[..., :3][m]**2).mean(), 1e-3))), float(np.abs(lo[...,3]-im[0][...,3]).mean()), meta[i1][0]))
print(os.path.basename(sys.argv[2]), "entries same", same, "changed", chg, "textures written", tex, "unique", len(seen), "psnr min/alpha max", round(min(p[0] for p in psnr), 1), round(max(p[1] for p in psnr), 1)); psnr.sort(); print("worst colour match", psnr[:6]); print("worst alpha", sorted(psnr, key=lambda p: -p[1])[:4]); print("VERIFIED")
