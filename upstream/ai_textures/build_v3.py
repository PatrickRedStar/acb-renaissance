"""v3 = прежние поверхности (v2) + рельеф, интерфейс, карта, дальние модели. Пишет НОВЫЕ архивы в work_v3/forge, игру не трогает."""
import os, sys, io, struct, pickle, collections; os.environ["AC"] = "acb"; sys.path.insert(0, "ai_textures")
from multiprocessing import Pool
import numpy as np; from PIL import Image, ImageFilter
import build_acb as B; from repack import *
W, PAD, RELIEF = "ai_textures/work_v3", 16, 1.5
meta = pickle.load(open(W + "/meta.pkl", "rb")); PF = {2: "DXT1", 3: "DXT1", 4: "DXT3", 5: "DXT5"}

def scale(m): return (4 if max(m[1], m[2]) <= 32 else 2) if m[5] == "ui" else m[6]
def encode(im, f, mips, nrm):
    out = b""; H, X = im.shape[:2]; base = Image.fromarray(im)
    for l in range(mips):
        w, h = max(X >> l, 1), max(H >> l, 1); a = np.asarray(base if l == 0 else B.half(base, w, h, f)).copy()
        if nrm and l: a = pack_n(unpack_n(a, f), f)
        if f == 3: a = B.cover(a, im)
        if f == 0: out += a[..., [2, 1, 0, 3]].tobytes(); continue
        t = Image.fromarray(a).resize((max(w, 4), max(h, 4)), Image.NEAREST); b = io.BytesIO()
        (t.convert("RGB") if f == 2 else t).save(b, "DDS", pixel_format=PF[f]); e = b.getvalue()[128:]
        if f == 4:   # альфу DXT3 PIL пишет с рябью; формат простой — 4 бита на точку
            q = (np.asarray(t)[..., 3].astype(np.uint16) + 8)//17; H4, W4 = -(-q.shape[0]//4)*4, -(-q.shape[1]//4)*4; q = np.pad(q, ((0, H4-q.shape[0]), (0, W4-q.shape[1])), "edge")
            q = q.reshape(H4//4, 4, W4//4, 4).transpose(0, 2, 1, 3).reshape(-1, 4, 4); q = np.ascontiguousarray((q[..., 0] | q[..., 1] << 4 | q[..., 2] << 8 | q[..., 3] << 12).astype("<u2"))
            x = np.frombuffer(e, np.uint8).reshape(-1, 16).copy(); x[:, :8] = q.view(np.uint8).reshape(-1, 8); e = x.tobytes()
        assert len(e) == ((max(w, 4)+3)//4)*((max(h, 4)+3)//4)*(8 if f in (2, 3) else 16); out += e
    return out
def unpack_n(a, f): return np.dstack([a[..., 3], a[..., 1]] if f == 5 else [a[..., 0], a[..., 1]]).astype(np.float32)/127.5 - 1
def pack_n(xy, f):
    L = np.sqrt((xy**2).sum(-1, keepdims=True)); xy = xy*np.minimum(1, .97/np.maximum(L, 1e-6)); z = np.sqrt(1 - (xy**2).sum(-1))
    q = lambda t: np.clip((t + 1)*127.5, 0, 255).round().astype(np.uint8); x, y = q(xy[..., 0]), q(xy[..., 1]); o = np.full_like(x, 255)
    return np.dstack([o, y, y, x] if f == 5 else [x, y, q(z), o])
def make(k):
    m = meta[k]; n, w, h, f, mp, kd = m[:6]; z = scale(m); o = np.load(f"{W}/in/{k:08x}.npy"); S = (z*(w+2*PAD), z*(h+2*PAD)); cut = np.s_[z*PAD:-z*PAD, z*PAD:-z*PAD]
    src = Image.open(f"{W}/rgb/{k:08x}.png").convert("RGB"); up = Image.open(f"{W}/o_rgb/{k:08x}.png").convert("RGB").resize(S, Image.LANCZOS)
    F = lambda i: np.asarray(i, np.float32); lo = lambda i: F(i.filter(ImageFilter.GaussianBlur(3))); dn = up.resize(src.size, Image.BOX); d = lo(src) - lo(dn)
    if kd == "dif": d = d + .75*(F(src) - F(dn) - d)
    d = np.dstack([F(Image.fromarray(d[..., c]).resize(S, Image.BICUBIC)) for c in range(3)]); c = np.clip(F(up) + d, 0, 255)[cut]
    if kd == "nrm":   # усиливается отклонение от среднего наклона, сам наклон остаётся
        xy = c[..., :2]/127.5 - 1; mu = o[..., :2].reshape(-1, 2).mean(0)/127.5 - 1; im = pack_n(mu + (xy - mu)*RELIEF, f)
    else:
        p = f"{W}/o_alp/{k:08x}.png"; al = np.full((z*h, z*w), o[0, 0, 3], np.float32)
        if os.path.exists(p):
            ua = Image.open(p).convert("L"); sa = Image.open(f"{W}/alp/{k:08x}.png").convert("L"); da = lo(sa) - lo(ua.resize(sa.size, Image.BOX))
            al = np.clip(F(ua.resize(S, Image.LANCZOS)) + F(Image.fromarray(da).resize(S, Image.BICUBIC)), 0, 255)[cut]; al = np.where(al < 6, 0, np.where(al > 249, 255, al)) 
        im = np.dstack([c, al]).round().clip(0, 255).astype(np.uint8)
    assert im.shape == (z*h, z*w, 4), n
    mips = 1 if mp == 1 else max(z*w, z*h).bit_length(); return k, encode(im, f, mips, kd == "nrm"), mips, z
def valid(k):   # не карты рельефа, хоть и названы так: векторы длиннее единицы
    if meta[k][5] != "nrm": return True
    xy = np.load(f"{W}/in/{k:08x}.npy")[..., :2].astype(np.float32)/127.5 - 1; return (np.sqrt((xy**2).sum(-1)) > 1.05).mean() < .02
def old(k): return B.make(k) + (2,)

def newres(r, data, mips, z):
    b, w, h, f, m0, size = parse(r); t = b + D + size; tail = bytearray(r[t:]); r2 = bytearray(r[:b+D]) + data
    assert struct.unpack_from("<2I", tail, 8) == (w, h) and struct.unpack_from("<I", tail, 20)[0] == m0, "хвост"
    struct.pack_into("<2I", r2, b+10, z*w, z*h); struct.pack_into("<I", r2, b+0x22, mips); struct.pack_into("<I", r2, b+0x56, len(data))
    struct.pack_into("<2I", tail, 8, z*w, z*h); struct.pack_into("<I", tail, 20, mips)
    struct.pack_into("<I", r2, 4, struct.unpack_from("<I", r, 4)[0] + len(data) - size); return bytes(r2 + tail)

if __name__ == "__main__":
    B.newres = newres; os.makedirs(W + "/forge", exist_ok=True)
    os.nice(10)
    ks = [k for k in meta if valid(k)]; print("пропущено", sorted({meta[k][0] for k in set(meta) - set(ks)}))
    if "--reuse" in sys.argv: new = {k: v for k, v in pickle.load(open(W + "/new.pkl", "rb")).items() if k not in meta}
    with Pool(12) as P:
        if "--reuse" not in sys.argv: new = {k: t for k, *t in P.imap_unordered(old, B.meta, 4)}
        new.update({k: t for k, *t in P.imap_unordered(make, ks, 4)})
    pickle.dump(new, open(W + "/new.pkl", "wb")); print("готово", len(new), sum(len(v[0]) for v in new.values())//10**6, "МБ")
