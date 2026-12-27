"""v4: ВСЕ цветные текстуры и карты рельефа игры (и люди тоже) -> work_v4. Что уже увеличено раньше, берётся готовым (ключ = crc ресурса)."""
import os, sys, re, zlib, pickle, collections; os.environ["AC"] = "acb"; sys.path.insert(0, "ai_textures")
from multiprocessing import Pool
import numpy as np; from PIL import Image
from tex import T, hdr; from forge import entries; from datafile import chunks; from repack import *
from export_v3 import pixels, PAD
SRC, W = "backup_brotherhood/", "ai_textures/work_v4"
NO = re.compile(r"light ?map|sky|cloud|gfx|fog|smoke|glow|noise|flare|shadow|cookie|gobo|_spot_|_test_|reticule|losenge|logo|animus|hud|font|Prototype|Optimized", re.I)
VEG = re.compile(r"cypr|bush|leaf|leaves|plants_|olivier|olive_?branch|branch_olive|vines|veget|VEG_Branches|faketree|treefruit|_hay_|flower|ivy|cedre(?!_wood)", re.I)
def kind(x):
    n, (w, h), f = x[6], hdr(x)[:2], hdr(x)[3]
    if NO.search(n) or min(w, h) < 64 or max(w, h) > 2048 or f not in (2, 3, 4, 5): return None
    if n.endswith("DiffuseMap"): return "veg" if VEG.search(n) and f != 2 else "dif"
    if n.endswith("NormalMap") and f in (2, 5): return "nrm"
def one(a):
    fn, i, xs = a; f, e, _ = entries(SRC + fn); o, _, s = next(t for t in e if t[1] == i); f.seek(o); d = chunks(f.read(0x1b8 + s))[1][1]; f.close(); out = {}
    for x in xs:
        r = d[x[8]:x[8]+x[9]]; k = zlib.crc32(r)
        if k in out: continue
        b, w, h, fm, m, sz = parse(r); kd = kind(x); l0 = ((w+3)//4)*((h+3)//4)*(8 if fm in (2, 3) else 16)
        out[k] = (x[6], w, h, fm, m, kd, zlib.crc32(r[b+D:b+D+l0]), fn)
        if os.path.exists(f"{W}/in/{k:08x}.npy"): continue
        a, *_ = pixels(r); c = a[..., :3]; al = a[..., 3]
        if kd == "nrm":
            xy = np.dstack([al, a[..., 1]] if fm == 5 else [a[..., 0], a[..., 1]]).astype(np.float32)/127.5 - 1
            c = ((np.dstack([xy, np.sqrt(np.clip(1 - (xy**2).sum(-1), 0, 1))]) + 1)*127.5).round().astype(np.uint8)
        pd = lambda t: np.pad(t, [(PAD, PAD), (PAD, PAD)] + [(0, 0)]*(t.ndim-2), "wrap")
        if not have(k): Image.fromarray(pd(c)).save(f"{W}/rgb/{k:08x}.png")
        if kd == "veg" and al.min() != al.max() and not os.path.exists(f"ai_textures/work_v3/o_alp/{k:08x}.png"): Image.fromarray(pd(al)).convert("RGB").save(f"{W}/alp/{k:08x}.png")
        np.save(f"{W}/in/{k:08x}.npy", np.dstack([c, al]))
    return out
def have(k): return next((p for p in (f"ai_textures/work_v3/o_rgb/{k:08x}.png", f"ai_textures/work_acb/out/{k:08x}.png", f"{W}/o_rgb/{k:08x}.png") if os.path.exists(p)), None)
if __name__ == "__main__":
    for d in ("rgb", "alp", "o_rgb", "o_alp", "in"): os.makedirs(f"{W}/{d}", exist_ok=True)
    by = collections.defaultdict(list)
    for x in T:
        if kind(x) and os.path.exists(SRC + x[0]): by[(x[0], x[1])].append(x)
    jobs = [(a, b, v) for (a, b), v in by.items()]; print("записей", len(jobs), flush=True); meta = {}
    with Pool(12) as P:
        for m in P.imap_unordered(one, jobs, 4): meta.update(m)
    pickle.dump(meta, open(W + "/meta.pkl", "wb")); print(len(meta), collections.Counter(m[5] for m in meta.values()))
    new = [m for k, m in meta.items() if not have(k)]; print("считать заново", len(new), round(sum((m[1]+32)*(m[2]+32) for m in new)/1e6), "Mpx")
