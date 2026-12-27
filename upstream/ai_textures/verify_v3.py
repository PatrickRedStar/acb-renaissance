"""Сверка архива v3 с оригиналом: всё, кроме выбранных текстур, байт в байт; цвет/альфа сверяются на полном размере И на дальних копиях."""
import sys, os, io, struct, zlib, pickle; os.environ["AC"] = "acb"; sys.path.insert(0, "ai_textures"); os.nice(5)
import numpy as np; from PIL import Image
from forge import entries; from datafile import chunks; from repack import *
from concurrent.futures import ThreadPoolExecutor
M = {k: ("dif",) + v for k, v in pickle.load(open("ai_textures/work_acb/meta.pkl", "rb")).items()}; M.update({k: (v[5],) + v for k, v in pickle.load(open("ai_textures/work_v3/meta.pkl", "rb")).items()})
def res(raw):
    c = chunks(raw); h, d = c[0][1], c[1][1]; q = 0; r = []
    for k in range(struct.unpack_from("<H", h)[0]): rid, sz = struct.unpack_from("<II", h, 2+10*k); r.append((rid, h[10+10*k:12+10*k], d[q:q+sz])); q += sz
    assert q == len(d); return r
def level(d, P, l):
    b, w, h, f, m, s = P; o = b + D
    for _ in range(l): o += w*h*4 if f == 0 else ((max(w, 4)+3)//4)*((max(h, 4)+3)//4)*(8 if f in (2, 3) else 16); w, h = max(w//2, 1), max(h//2, 1)
    return np.asarray(Image.frombytes("RGBA", (w, h), d[o:o+w*h*4], "raw", "BGRA") if f == 0 else Image.open(io.BytesIO(dds(w, h, 1, FOURCC[f], d[o:b+D+s]))).convert("RGBA"), np.float32)
def shrink(a, w, h): return np.dstack([np.asarray(Image.fromarray(a[..., c]).resize((w, h), Image.BOX)) for c in range(4)])
n = sys.argv[1]; f, a, _ = entries("backup_brotherhood/" + n); g, b, _ = entries("ai_textures/work_v3/forge/" + n); assert [x[1] for x in a] == [x[1] for x in b]
same = tex = 0; todo = {}
for (o, i, s), (o2, _, s2) in zip(a, b):
    f.seek(o); x = f.read(0x1b8+s); g.seek(o2); y = g.read(0x1b8+s2)
    if (o, s) == (o2, s2): assert x == y; same += 1; continue
    assert struct.unpack_from("<I", y, 0x18b)[0] == s2; ra, rb = res(x), res(y); assert len(ra) == len(rb)
    for (i1, t1, d1), (i2, t2, d2) in zip(ra, rb):
        assert (i1, t1) == (i2, t2)
        if d1 == d2: continue
        k = zlib.crc32(d1); assert k in M; tex += 1; todo[k] = (d1, d2)
def check(k):
    d1, d2 = todo[k]; kd, nm = M[k][:2]; A, B = parse(d1), parse(d2); z = B[1]//A[1]; assert z in (2, 4) and B[1:4] == (z*A[1], z*A[2], A[3]) and len(d2) - len(d1) == struct.unpack_from("<I", d2, 4)[0] - struct.unpack_from("<I", d1, 4)[0]
    out = []
    for l in ([0, 2, 3] if A[4] > 4 else [0]):
        p = level(d1, A, l); q = level(d2, B, l + z.bit_length() - 1) if B[4] > 1 else shrink(level(d2, B, 0), A[1], A[2]); v = p[..., 3] > 8 if A[3] in (0, 3) else np.ones(p.shape[:2], bool)
        if not v.any(): continue
        c = float(np.abs(p[..., :3][v].mean(0) - q[..., :3][v].mean(0)).max()); cov = float(abs(p[..., 3].mean() - q[..., 3].mean())); out.append((c, cov, nm, l))
    return kd, out
with ThreadPoolExecutor(3) as T: R = list(T.map(check, todo))
S = [t for _, o in R for t in o]; S.sort(reverse=True); al = sorted(S, key=lambda t: -t[1])
print(n, "нетронуто", same, "текстур", tex, "| сдвиг цвета:", [(round(c, 1), m, l) for c, _, m, l in S[:3]], "| альфы:", [(round(c, 1), m, l) for _, c, m, l in al[:3]], "ВЕРНО")
