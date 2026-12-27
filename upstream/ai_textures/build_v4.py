"""v4: пакет HD-текстур для прослойки d3d9: gfx/hd/<ключ>.tex = 'HD01',w,h,FourCC,mips + данные; index.bin = пары (crc уровня 0 в игре, ключ).
build_v4.py [--only regex] [--jobs N]. Готовые файлы пропускаются."""
import os, sys, io, re, struct, pickle, zlib, time; os.environ["AC"] = "acb"; sys.path.insert(0, "ai_textures")
from multiprocessing import Pool
import numpy as np; from PIL import Image, ImageFilter
from export_v4 import have, W, PAD; import build_v3 as V, build_acb as B; from grass import blades; from leaves import SPEC
OUT, CAP = "gfx/hd", 4096
meta = pickle.load(open(W + "/meta.pkl", "rb"))
GRASS = re.compile(r"^(GEN_Grass_01A|AC2_GEN_N_Grass_02a|AC2_OUT_Grass_01A|EXO_01_out_grass_02a|lgs_309_grass_01a|LGS_GEN_Grass_01A|VPA_Grass_01A|RMA_CS_FieldsAlpha_01A)_DiffuseMap$")
F = lambda i: np.asarray(i, np.float32); lo = lambda i, r=3: F(i.filter(ImageFilter.GaussianBlur(r)))
def bleed(c, a):   # цвет под прозрачностью берётся с соседних листьев, иначе по краям тёмная кайма
    v = (a >= 128).astype(np.float32); n, q = v, c*v[..., None]; pyr = []
    while min(n.shape) > 1:
        pyr.append((q, n)); h, w = n.shape; n2 = n[:h//2*2, :w//2*2].reshape(h//2, 2, w//2, 2).sum((1, 3)); q2 = q[:h//2*2, :w//2*2].reshape(h//2, 2, w//2, 2, 3).sum((1, 3)); q, n = q2, n2
    col = q/np.maximum(n, 1e-6)[..., None]
    for q, n in reversed(pyr):
        up = np.repeat(np.repeat(col, 2, 0), 2, 1); up = np.pad(up, ((0, max(0, n.shape[0]-up.shape[0])), (0, max(0, n.shape[1]-up.shape[1])), (0, 0)), "edge")[:n.shape[0], :n.shape[1]]
        t = np.minimum(n, 1)[..., None]; col = q/np.maximum(n, 1e-6)[..., None]*t + up*(1-t)
    return col
def leaf(c):   # серо-бурый лист -> живой зелёный; кора, цветы и сено (не зелёные) остаются
    r, g, b = c[..., 0], c[..., 1], c[..., 2]; m = np.clip((g - np.maximum(r, b) + 7)/8, 0, 1)*np.clip((g - b + 1)/7, 0, 1)*np.clip(1 - ((c.max(-1) - c.min(-1))/np.maximum(c.max(-1), 24) - .28)/.3, .15, 1); m = F(Image.fromarray((m*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(16)))[..., None]/255
    y = c.mean(-1, keepdims=True); s = (y + (c - y)*1.15)*[1.02, 1.19, .74]; return c*(1-m) + s*m
def picture(k, plain=False):
    if not plain and os.path.exists(f"{W}/leaf_{k:08x}.npy"): return np.load(f"{W}/leaf_{k:08x}.npy"), 5
    n, w, h, f, mp, kd = meta[k][:6]; o = np.load(f"{W}/in/{k:08x}.npy"); z = min(4, CAP//max(w, h)); T = (z*w, z*h)
    if GRASS.match(n) and w == h == 512:
        c, _ = blades(o[..., :3], 4096, seed=7); a = F(Image.fromarray(np.pad(o[..., 3], 32, "wrap")).resize((8*(w+64),)*2, Image.BICUBIC))[256:-256, 256:-256]; return np.dstack([c, a.clip(0, 255)]).astype(np.uint8), 5
    p = lambda t: Image.fromarray(np.pad(t, [(PAD, PAD), (PAD, PAD)] + [(0, 0)]*(t.ndim-2), "wrap")); S = (z*(w+2*PAD), z*(h+2*PAD)); cut = np.s_[z*PAD:-z*PAD, z*PAD:-z*PAD]
    u4 = Image.open(have(k)).convert("RGB"); assert u4.size == (4*(w+2*PAD), 4*(h+2*PAD)), (n, u4.size); up = u4 if z == 4 else u4.resize(S, Image.LANCZOS); src = p(o[..., :3]); dn = u4.resize(src.size, Image.BOX)
    d = lo(src) - lo(dn)
    if kd == "dif": d = d + .5*(F(src) - F(dn) - d)
    c = np.clip(F(up) + np.dstack([F(Image.fromarray(d[..., i]).resize(S, Image.BICUBIC)) for i in range(3)]), 0, 255)[cut]
    if kd == "nrm":
        xy = c[..., :2]/127.5 - 1; mu = o[..., :2].reshape(-1, 2).mean(0)/127.5 - 1; return V.pack_n(mu + (xy - mu)*V.RELIEF, f), f
    a = next((q for q in (f"ai_textures/work_v3/o_alp/{k:08x}.png", f"{W}/o_alp/{k:08x}.png") if os.path.exists(q)), None)
    if kd == "veg" and a and o[..., 3].min() < 128:
        A = Image.open(a).convert("L"); sa = p(o[..., 3]); da = lo(sa, 2) - lo(A.resize(sa.size, Image.BOX), 2); al = np.clip(F(A.resize(S, Image.LANCZOS)) + F(Image.fromarray(da).resize(S, Image.BICUBIC)), 0, 255)[cut]
        t = np.sort(al, None)[int(al.size*(o[..., 3] < 128).mean())] if (o[..., 3] < 128).any() else 128; al = np.clip((al - t)*2.2 + 128, 0, 255)      # та же площадь листвы, край в 1-2 точки
        c = np.clip(leaf(bleed(c, al)), 0, 255); f = 5
    else: al = F(p(o[..., 3]).resize(S, Image.BICUBIC))[cut].clip(0, 255); al = np.where(al >= 128, 255, 0) if f == 3 else al
    return np.dstack([c, al]).round().astype(np.uint8), f
def mips(im, f, kd):
    H, X = im.shape[:2]; out = []; n = max(H, X).bit_length(); cov = (im[..., 3] >= 128).mean()
    base = [Image.fromarray(im[..., i]) for i in range(4)]
    for l in range(n):
        w, h = max(X >> l, 1), max(H >> l, 1); base = base if l == 0 else [b.resize((w, h), Image.BOX) for b in base]; a = np.dstack([np.asarray(b) for b in base]).copy()
        if kd == "nrm" and l: a = V.pack_n(V.unpack_n(a, f), f)
        if kd == "veg" and l and 0 < cov < 1:   # листва вдали не редеет: порог 128 отсекает ту же долю точек
            al = a[..., 3].astype(np.float32); t = max(np.sort(al, None)[min(al.size-1, int(round(al.size*(1-cov))))], 1); a[..., 3] = np.clip(al*128/t, 0, 255)
        if f == 3: a = B.cover(a, im)
        t = Image.fromarray(a).resize((max(w, 4), max(h, 4)), Image.NEAREST) if min(w, h) < 4 else Image.fromarray(a); b = io.BytesIO(); (t.convert("RGB") if f == 2 else t).save(b, "DDS", pixel_format={2: "DXT1", 3: "DXT1", 5: "DXT5"}[f]); out.append(b.getvalue()[128:])
    return out
def make(k):
    p = f"{OUT}/{k:08x}.tex"
    if os.path.exists(p): return k, 0
    if not have(k) and not GRASS.match(meta[k][0]): return k, -1
    n, w, h, f, mp, kd = meta[k][:6]
    if not V.valid.__globals__["np"] or (kd == "nrm" and (np.sqrt(((np.load(f"{W}/in/{k:08x}.npy")[..., :2].astype(np.float32)/127.5 - 1)**2).sum(-1)) > 1.05).mean() >= .02): return k, -2
    im, f = picture(k); f = 5 if f == 4 else f; ms = [b for b in mips(im, f, kd)]
    if mp == 1: ms = ms[:1]
    d = b"HD01" + struct.pack("<2I4sI", im.shape[1], im.shape[0], b"DXT1" if f in (2, 3) else b"DXT5", len(ms)) + b"".join(ms); open(p + ".tmp", "wb").write(d); os.replace(p + ".tmp", p); return k, len(d)
if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True); os.nice(10); a = sys.argv; rx = re.compile(a[a.index("--only")+1], re.I) if "--only" in a else None; t = time.time()
    ks = [k for k, m in meta.items() if not rx or rx.search(m[0])]; r = []
    with Pool(int(a[a.index("--jobs")+1]) if "--jobs" in a else 10, maxtasksperchild=40) as P: r = list(P.imap_unordered(make, ks, 2))
    print(len(ks), "готово", sum(x[1] >= 0 for x in r), "нет сети", sum(x[1] == -1 for x in r), "не рельеф", sum(x[1] == -2 for x in r), round(sum(max(x[1], 0) for x in r)/1e9, 2), "ГБ", round(time.time()-t), "с")
    if not rx:   # ключи: и оригинал, и то, что сейчас стоит в архивах v3
        new = pickle.load(open("ai_textures/work_v3/new.pkl", "rb")); ix = {}
        for k, x in r:
            if x < 0: continue
            n, w, h, f = meta[k][:4]; ix[meta[k][6]] = k
            if k in new: d, _, z = new[k]; ix[zlib.crc32(d[:((z*w+3)//4)*((z*h+3)//4)*(8 if f in (2, 3) else 16)])] = k
        ix[0xE7159D43] = 0x5AD0A01E; open(OUT + "/5ad0a01e.tex", "wb").write(b"HD01" + struct.pack("<2I4sI", 64, 64, b"DXT1", 1) + struct.pack("<2HI", 0xFC00, 0xFC00, 0)*256)   # шум теней -> постоянное направление
        open(OUT + "/index.bin", "wb").write(b"".join(struct.pack("<2I", *t) for t in sorted(ix.items()))); print("ключей", len(ix))
