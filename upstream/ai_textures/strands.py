"""Карты прядей для слоёв волос: gfx/hd/s_<ключ>.tex (L8, 1024). Яркость = высота волоска: полосы вдоль нарисованных прядей (LIC) x маска волос.
Маска у голов: цвет не как у кожи + общее для всей развёртки место волос; у отдельных причёсок: альфа. strands.py [--sheet]"""
import os, re, sys, struct, pickle; sys.path.insert(0, "ai_textures"); os.nice(19)
from multiprocessing import Pool
import numpy as np; from PIL import Image; import ndlite as nd
W, OUT, N = "ai_textures/work_v4", "gfx/hd", 1024; meta = pickle.load(open(W + "/meta.pkl", "rb"))
BAD = re.compile(r"cross|ac2mp|id2\d_|Minerva|Juno|Apollo|HeadBoard|FaceBook|Pythogoras|Horse|HatHair|Mercenary|Arms|Bagpack|blade|Jaket|Pants|shirt|DLCHair|facial_hair|Octavian_Hair_x", re.I)
HEAD = re.compile(r"^(CR_(FA|FO|MA)_(?!.*Hair)|cr_fa_|MA_.*Head(_|$)|MT_.*Head|R_CU_.*head|UA_Ezio_Head|C[RU]_U?_?.*(head|face)(_|$)|cr_u_.*head)", re.I); HAIR = re.compile(r"hair|beard", re.I)
def names():
    H, C = [], []
    for k, v in meta.items():
        n = v[0]
        if not n.endswith("_DiffuseMap") or BAD.search(n) or not os.path.exists(f"{OUT}/{k:08x}.tex") or v[1] < 128: continue
        b = n[:-11]
        if HEAD.search(b) and not re.search(r"head_hair|hair_|_hair$", b, re.I) and v[1] == v[2]: H.append(k)
        elif HAIR.search(b): C.append(k)
    return sorted(H), sorted(C)
def img(k, s): a = Image.fromarray(np.load(f"{W}/in/{k:08x}.npy").astype(np.uint8)); return np.asarray(a.resize((s, s), Image.BICUBIC), np.float32)
def feat(k, s=256):   # признаки точки: цвет относительно кожи этой же головы
    a = img(k, s)[..., :3]; L = np.log1p(a); y = L.mean(-1); c = np.dstack([y, L[..., 0] - L[..., 1], L[..., 1] - L[..., 2]]); sk = c[int(.36*s):int(.52*s), int(.17*s):int(.30*s)].reshape(-1, 3)
    d = (c - np.median(sk, 0))/(sk.std(0) + [.10, .05, .05]); g = nd.gaussian_filter(y, 1) - nd.gaussian_filter(y, 5); t = np.sqrt(np.maximum(nd.gaussian_filter(g*g, 3), 0)); flat = nd.gaussian_filter((np.abs(g) < .004).astype(np.float32), 2)
    return np.dstack([d, t*12]), flat, y
def mask0(k): f, flat, y = feat(k); return ((np.abs(f[..., :3]).max(-1) > 2.6) & (flat < .6)).astype(np.float32)
def zone(s):   # где на общей развёртке вообще могут быть волосы: ниже бровей и правее уха
    v, u = np.mgrid[0:s, 0:s]/s; return (v > .70) | (v > .42) & ((u > .57) | (u < .13))
def mask(a):
    k, P = a; f, flat, y = feat(k); z = zone(256); lp = np.log(np.clip(P, .02, .98)/(1 - np.clip(P, .02, .98)))*1.3; r = P > .5
    for _ in range(6):   # два облака признаков (волосы и кожа) поверх общей карты мест
        if r.sum() < 50 or (~r & z).sum() < 50: break
        ll = []
        for q in (r & z, ~r & (z | (np.mgrid[0:256, 0:256][0] < 170)) & (y > .5)): x = f[q]; m, sd = x.mean(0), x.std(0) + .25; ll.append(-.5*(((f - m)/sd)**2).clip(0, 16).sum(-1) - np.log(sd).sum())
        r = (.5*(ll[0] - ll[1]) + lp > 0) & z
    r = r & (flat < .75); r = nd.binary_opening(nd.binary_closing(r, iterations=2), iterations=2); r = nd.drop_small(r, 250)
    if not re.search(r"_F[AO]_", meta[k][0], re.I):   # лысеют мужчины и с макушки: гладкое пятно в стороне от неё — просто гладкие волосы
        q = scalp(k); top = np.zeros_like(q); top[200:236, 40:140] = top[218:, 150:250] = True; c = q & top
        while (n := nd.gaussian_filter(c.astype(np.float32), 2) > .02).any() and (n & q).sum() > c.sum(): c = n & q
        if (c & r).sum() > 1500:
            crown = c[205:236, 45:135].mean() > .6; r = r & ~c; r[215:, 40:140] &= not crown; r = nd.drop_small(nd.binary_opening(r, iterations=2), 1500)   # на стыке развёртки остаётся ободок
            if r.sum() < 4500: r[:] = False   # бритая голова
    return nd.gaussian_filter(r.astype(np.float32), 1.5)
def scalp(k):   # лысина и бритая голова: цвет близок к лбу и нет рисунка волос; у блондинок цвет тоже близок, но рисунок есть
    a = img(k, 256)[..., :3]; L = np.log1p(a); y = L.mean(-1); c = np.dstack([L[..., 0] - L[..., 1], L[..., 1] - L[..., 2]]); w = (slice(120, 165), slice(60, 125))
    g = nd.gaussian_filter(y, .8) - nd.gaussian_filter(y, 4); t = np.sqrt(np.maximum(nd.gaussian_filter(g*g, 5), 0)); y5 = nd.gaussian_filter(y, 4); f0 = np.median(y5[w])
    q = (y5 > f0 - .75) & (t < .055); q = nd.gaussian_filter(q.astype(np.float32), 3) > .5; return nd.drop_small(q, 200)
def nd_blur(c, s): return np.dstack([nd.gaussian_filter(c[..., i], s) for i in range(3)])
def strands(k, m, head):
    a = img(k, N)[..., :3].mean(-1); g = nd.gaussian_filter(a, 1.2); gx, gy = nd.sobel(g, 1), nd.sobel(g, 0); s = 34 if head else 14; xx, yy, xy = (nd.gaussian_filter(q, s) for q in (gx*gx, gy*gy, gx*gy))
    th = .5*np.arctan2(2*xy, xx - yy) + np.pi/2; vx, vy = np.cos(th), np.sin(th); rng = np.random.default_rng(k)
    n = np.dstack([nd.gaussian_filter(rng.random((N, N)), q) for q in (.6, 4)]); acc = n.copy();   # волоски и сгустки отдельно: при размазывании крупное иначе забивает тонкое
    v, u = np.mgrid[0:N, 0:N].astype(np.float32); cnt = 1
    for sg in (1, -1):   # размазываем шум вдоль прядей: получаются волоски
        x, y, dx, dy = u.copy(), v.copy(), vx*sg, vy*sg
        for _ in range(46):
            x += dx*1.8; y += dy*1.8; xi, yi = np.clip(x, 0, N-1).astype(int), np.clip(y, 0, N-1).astype(int); acc += n[yi, xi]; cnt += 1; tx, ty = vx[yi, xi], vy[yi, xi]; f = np.where(tx*dx + ty*dy < 0, -1, 1); dx, dy = tx*f, ty*f
    rank = lambda q: (lambda r: (r.__setitem__(q.argsort(None), np.linspace(0, 1, N*N, dtype=np.float32)), r.reshape(N, N))[1])(np.empty(N*N, np.float32))
    r = rank(.68*rank(acc[..., 0]) + .32*rank(acc[..., 1])); det = a - nd.gaussian_filter(a, 9); det = det/(det[m > .5].std() + 1e-3) if (m > .5).any() else det
    h = np.clip(r + .10*np.clip(det, -2, 2), 0, 1); e = nd.gaussian_filter((m > .5).astype(np.float32), 9); return np.clip((.12 + .88*h)*np.clip((np.minimum(m, e) - .35)/.55, 0, 1), 0, 1)   # внутри волос не ниже .12: по этому слой отличает просвет от кожи
def make(a):
    k, P = a; m = np.asarray(Image.fromarray(mask((k, P))).resize((N, N), Image.BICUBIC)) if P is not None else (img(k, N)[..., 3]/255 if meta[k][3] != 2 else np.ones((N, N), np.float32))
    if P is None:   # ленты, заколки и золото из волос убираем: цвет далеко от основного
        c = nd_blur(img(k, N)[..., :3], 4); q = c/(c.sum(-1, keepdims=True) + 12); md = np.median(q[m > .5], 0) if (m > .5).any() else q.mean((0, 1)); m = m*(np.abs(q - md).max(-1) < .13)
    h = (strands(k, m, P is not None)*255).round().astype(np.uint8); i = Image.fromarray(h); b = b""; n = 11
    for l in range(n): b += np.asarray(i.resize((N >> l,)*2, Image.BOX) if l else i).tobytes()
    open(f"{OUT}/s_{k:08x}.tex.tmp", "wb").write(b"HD01" + struct.pack("<4I", N, N, 50, n) + b); os.replace(f"{OUT}/s_{k:08x}.tex.tmp", f"{OUT}/s_{k:08x}.tex"); return k, float((m > .5).mean())
if __name__ == "__main__":
    H, C = names(); print("голов", len(H), "причёсок", len(C))
    with Pool(5) as P:
        pr = nd.gaussian_filter(np.mean(P.map(mask0, H), 0)*zone(256), 2)
        r = dict(P.imap_unordered(make, [(k, pr) for k in H] + [(k, None) for k in C], 2))
    low = [(meta[k][0], round(r[k], 3)) for k in H if not .06 < r[k] < .5]; print("доля волос у голов", round(np.mean([r[k] for k in H]), 3), "подозрительные", low)
    if "--sheet" in sys.argv:
        S = sys.argv[sys.argv.index("--sheet")+1]; ks = H + C; w = 14; o = Image.new("RGB", (w*140, (len(ks)+w-1)//w*140))
        for i, k in enumerate(ks):
            a = img(k, 140)[..., :3]; h = np.asarray(Image.frombytes("L", (N, N), open(f"{OUT}/s_{k:08x}.tex", "rb").read(20 + N*N)[20:]).resize((140, 140), Image.BOX), np.float32)/255; a = a*(1 - .75*np.minimum(h*2, 1))[..., None] + np.array([0, 255, 80])*(.75*np.minimum(h*2, 1))[..., None]; o.paste(Image.fromarray(a.clip(0, 255).astype(np.uint8)), (i % w*140, i//w*140))
        o.save(S, quality=85)
    def arr(n, l): return f"static const DWORD {n}[] = {{ " + ", ".join(f"0x{k:08x}" for k in l) + " };\n"
    open("gfx/strand_keys.h", "w").write("/* головы с нарисованными волосами и отдельные причёски, для которых есть карта прядей s_<ключ>.tex; пишет ai_textures/strands.py */\n" + arr("SHEAD", [k for k in H if r[k] > .03]) + arr("SHAIR", C))
