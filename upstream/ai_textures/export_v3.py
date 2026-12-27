"""v3: рельеф и пропущенные поверхности окружения, интерфейс, плитки карты. Источник — оригиналы из бэкапа."""
import os, sys, io, re, zlib, pickle, collections; os.environ["AC"] = "acb"; sys.path.insert(0, "ai_textures")
import numpy as np; from PIL import Image
from tex import T, hdr; from select_acb import ENV, NO; from forge import entries; from datafile import chunks; from repack import *
SRC, W, PAD = "backup_brotherhood/", "ai_textures/work_v3", 16
UI = re.compile(r"^(xbox_btn|btn-XBOX|btn_|PC_icon|PC_mouse|HUD_(?!Control|bgBar|memory)|Icon_(LifeBar|faction)|weapon_|minimap_icon|Minimap_LKP|Lifebar|menu_icon|logo(?!_Triangle_Glow|Animus_glow)|ButtonArrow|buttonIn|buttonOut)")
TILE = re.compile(r"^(rome|Venezia|Firenze|Viana|Villa|EXO_\d+_\w+?|Spain)_\d+_\d+_\d+_Map$")
LOW = re.compile(r"low_?atlas|ultralow", re.I)   # текстуры дальних моделей зданий
def kind(x):
    n, (w, h), f = x[6], hdr(x)[:2], hdr(x)[3]
    if UI.search(n) and n.endswith("_Map") and f in (0, 4, 5) and max(w, h) <= 512: return "ui", 4
    if TILE.search(n) and f == 5: return "tile", 2
    if LOW.search(n) and n.endswith("DiffuseMap") and f in (2, 3, 4, 5) and 128 <= min(w, h) and max(w, h) <= 1024: return "dif", 2
    if not ENV.match(n) or NO.search(n) or min(w, h) < 128: return None
    z = 4 if n.startswith("RMA_VS_Arena_Door") else 2
    if n.endswith("DiffuseMap") and f == 4 and max(w, h) <= 1024: return "dif", z
    if n.endswith("NormalMap") and f in (2, 5) and max(w, h) <= 512: return "nrm", z
def pixels(r):
    b, w, h, f, m, s = parse(r); p = r[b+D:b+D+s]
    a = np.frombuffer(p[:w*h*4], np.uint8).reshape(h, w, 4)[..., [2, 1, 0, 3]] if f == 0 else np.asarray(Image.open(io.BytesIO(dds(w, h, m, FOURCC[f], p))).convert("RGBA"))
    return a, w, h, f, m
if __name__ == "__main__":
    for d in ("rgb", "alp", "o_rgb", "o_alp", "in", "forge"): os.makedirs(f"{W}/{d}", exist_ok=True)
    by = collections.defaultdict(list); meta = {}
    for x in T:
        if kind(x): by[(x[0], x[1])].append(x)
    for fn in sorted({k[0] for k in by}):
        f, e, _ = entries(SRC + fn)
        for o, i, s in e:
            if (fn, i) not in by: continue
            f.seek(o); d = chunks(f.read(0x1b8 + s))[1][1]
            for x in by[(fn, i)]:
                r = d[x[8]:x[8]+x[9]]; k = zlib.crc32(r)
                if k in meta: continue
                a, w, h, fmt, m = pixels(r); kd, z = kind(x); mode = "edge" if kd in ("ui", "tile") else "wrap"
                c = a[..., :3]; al = a[..., 3]
                if kd == "nrm":
                    xy = np.dstack([al, a[..., 1]] if fmt == 5 else [a[..., 0], a[..., 1]]).astype(np.float32)/127.5 - 1
                    zc = np.sqrt(np.clip(1 - (xy**2).sum(-1), 0, 1)); c = ((np.dstack([xy, zc]) + 1)*127.5).round().astype(np.uint8)
                if kd == "ui" and al.min() == 0 and al.max() > 0:   # цвет под прозрачностью: растянуть с видимых пикселей
                    v = al > 0; q = c.astype(np.float32)*v[..., None]; n = v.astype(np.float32); c = c.copy()
                    for _ in range(PAD):
                        if n.all(): break
                        P = lambda t: np.pad(t, [(1, 1), (1, 1)] + [(0, 0)]*(t.ndim-2)); S = lambda t: sum(np.roll(P(t), (y, x_), (0, 1))[1:-1, 1:-1] for y in (-1, 0, 1) for x_ in (-1, 0, 1))
                        sn, sq = S(n), S(q); g = (n == 0) & (sn > 0); q[g] = sq[g]/sn[g][:, None]; n[g] = 1
                    c = q.round().astype(np.uint8)
                pd = lambda t: np.pad(t, [(PAD, PAD), (PAD, PAD)] + [(0, 0)]*(t.ndim-2), mode)
                Image.fromarray(pd(c)).save(f"{W}/rgb/{k:08x}.png")
                if kd != "nrm" and al.min() != al.max(): Image.fromarray(pd(al)).convert("RGB").save(f"{W}/alp/{k:08x}.png")
                np.save(f"{W}/in/{k:08x}.npy", np.dstack([c, al])); meta[k] = (x[6], w, h, fmt, m, kd, z, x[0])
    pickle.dump(meta, open(W + "/meta.pkl", "wb")); print(len(meta), collections.Counter((m[5], m[3]) for m in meta.values()), round(sum(m[1]*m[2] for m in meta.values())/1e6, 1), "Mpx")
    print(sorted({re.sub(r"\d+", "#", m[0]) for m in meta.values() if m[5] == "dif"})[:40]); print(sorted({re.sub(r"\d+", "#", m[0]) for m in meta.values() if m[5] == "tile"}))
