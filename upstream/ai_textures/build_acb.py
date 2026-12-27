"""Шаг 3: x4 -> x2, вернуть цвет оригинала, сжать в DXT с mip-уровнями и собрать НОВЫЙ forge. Игру не трогает."""
import sys, os, io, zlib, struct, pickle, shutil, ctypes, collections; sys.path.insert(0, "ai_textures")
from multiprocessing import Pool
import numpy as np; from PIL import Image, ImageFilter
from game import W; from forge import entries; from datafile import MAGIC, chunks, lzo; from repack import *
PAD = 16
meta = pickle.load(open(W + "/meta.pkl", "rb"))

def half(im, w, h, fmt):
    """Уменьшенная копия. RGBA.resize в PIL взвешивает цвет по альфе: верно для вырезок (fmt 3), но чернит цвет, где альфа — блеск/свечение."""
    return im.resize((w, h), Image.BOX) if fmt == 3 else Image.merge("RGBA", [c.resize((w, h), Image.BOX) for c in im.split()])
def cover(a, top):
    """1-битная альфа с той же долей непрозрачных точек, что у полного размера: иначе листва вдали редеет."""
    al = a[..., 3].astype(np.float32); s = (top[..., 3] >= 128).mean(); n = round(s*al.size)
    if s >= 1: a[..., 3] = 255; return a
    m = np.zeros(al.size, bool); m[np.argsort(-al, axis=None, kind="stable")[:n]] = True; m &= al.ravel() > 0
    a[..., 3] = m.reshape(al.shape)*255; return a
def make(rid):
    name, w, h, fmt = meta[rid][:4]; o = np.load(f"{W}/in/{rid:08x}.npy"); W2, H2 = 2*w, 2*h
    up = Image.open(f"{W}/out/{rid:08x}.png").convert("RGB").resize((2*(w+2*PAD), 2*(h+2*PAD)), Image.LANCZOS)
    org = Image.fromarray(np.pad(o[..., :3], ((PAD,PAD),(PAD,PAD),(0,0)), "wrap"))
    lo = lambda im: np.asarray(im.filter(ImageFilter.GaussianBlur(3)), np.float32)
    dn = up.resize(org.size, Image.BOX); g = lo(org) - lo(dn)         # сдвиг цвета
    d = g + 0.75 * (np.asarray(org, np.float32) - np.asarray(dn, np.float32) - g)   # + родное зерно, которое сеть замылила
    d = np.stack([np.asarray(Image.fromarray(d[..., c]).resize(up.size, Image.BICUBIC)) for c in range(3)], -1)
    rgb = np.clip(np.asarray(up, np.float32) + d, 0, 255)[2*PAD:-2*PAD, 2*PAD:-2*PAD]
    al = np.pad(o[..., 3], PAD, "wrap"); al = np.asarray(Image.fromarray(al).resize(up.size, Image.LANCZOS), np.float32)[2*PAD:-2*PAD, 2*PAD:-2*PAD]
    if fmt == 3: al = (al >= 128) * 255.0
    im = np.dstack([rgb, al]).round().astype(np.uint8); assert im.shape == (H2, W2, 4)
    pf = {2: "DXT1", 3: "DXT1", 5: "DXT5"}[fmt]; out = b""; cur = Image.fromarray(im); ww, hh = W2, H2; mips = max(W2, H2).bit_length()
    for _ in range(mips):
        t = cur if (ww, hh) == cur.size else half(cur, ww, hh, fmt)
        if fmt == 3: t = Image.fromarray(cover(np.asarray(t).copy(), im))
        if fmt == 2: t = t.convert("RGB")
        b = io.BytesIO(); c = Image.new(t.mode, (max(ww,4), max(hh,4))) if min(ww, hh) < 4 else t
        if c is not t: c = t.resize(c.size, Image.NEAREST)
        c.save(b, "DDS", pixel_format=pf); n = ((max(ww,4)+3)//4)*((max(hh,4)+3)//4)*(16 if pf == "DXT5" else 8)
        e = b.getvalue()[128:]; assert len(e) == n, (name, ww, hh, len(e), n); out += e; ww, hh = max(ww//2, 1), max(hh//2, 1)
    Image.fromarray(im[..., :3]).save(f"{W}/final/{name}_{rid:08x}.jpg", quality=92)
    return rid, out, mips

def newres(r, data, mips):
    b, w, h, fmt, m0, size = parse(r); t = b + D + size; tail = bytearray(r[t:]); r2 = bytearray(r[:b+D]) + data
    assert struct.unpack_from("<2I", tail, 8) == (w, h) and struct.unpack_from("<I", tail, 20)[0] == m0, "хвост"
    struct.pack_into("<2I", r2, b+10, 2*w, 2*h); struct.pack_into("<I", r2, b+0x22, mips); struct.pack_into("<I", r2, b+0x56, len(data))
    struct.pack_into("<2I", tail, 8, 2*w, 2*h); struct.pack_into("<I", tail, 20, mips)
    d = len(data) - size; struct.pack_into("<I", r2, 4, struct.unpack_from("<I", r, 4)[0] + d); return bytes(r2 + tail)

def patch(src, dst, new):
    shutil.copyfile(src, dst)
    f, e, nm = entries(src); idx = {}
    g = open(dst, "r+b"); head = g.read(0x1000000); done = 0; cnt = collections.Counter()
    # положение таблиц индекса и имён (одна таблица у города >5000 записей => несколько)
    f.seek(13); pos, = struct.unpack("<Q", f.read(8)); f.seek(pos + 0x20); pos, = struct.unpack("<Q", f.read(8)); k = 0
    while pos not in (0, 0xFFFFFFFFFFFFFFFF):
        f.seek(pos); n, _z, ip, nx, _a, _b, np_ = struct.unpack("<IIQQIIQ", f.read(40))
        for j in range(n): idx[k] = (ip + 16*j, np_ + 0xBC*j); k += 1
        pos = nx
    for k, (o, i, s) in enumerate(e):
        f.seek(o); raw = f.read(0x1b8 + s)
        if raw[:8] != b"FILEDATA": continue
        raw = raw[:0x1b8 + s]; c = chunks(raw)
        if len(c) != 2: continue
        h, d = bytearray(c[0][1]), c[1][1]; q = 0; parts = []; hit = False
        for r in range(struct.unpack_from("<H", h)[0]):
            rid, sz = struct.unpack_from("<II", h, 2 + 10*r); res = d[q:q+sz]; q += sz
            key = zlib.crc32(res) if struct.unpack_from("<I", res)[0] == 0xA2B7E917 else None
            if key in new:
                res = newres(res, *new[key]); struct.pack_into("<I", h, 2 + 10*r + 4, len(res)); hit = True; cnt[key] += 1
            parts.append(res)
        if not hit: continue
        assert q == len(d); p1 = raw.find(MAGIC); rec = bytearray(raw[:p1]) + pack(bytes(h)) + pack(b"".join(parts)); ns = len(rec) - 0x1b8
        assert struct.unpack_from("<I", raw, 0x18b)[0] == s; struct.pack_into("<I", rec, 0x18b, ns)
        g.seek(0, 2); no = g.tell(); g.write(rec); a, b = idx[k]
        f.seek(a); assert struct.unpack("<QII", f.read(16)) == (o, i, s);
        g.seek(a); g.write(struct.pack("<QII", no, i, ns)); g.seek(b); g.write(struct.pack("<I", ns)); done += 1
    g.close(); z = os.path.getsize(dst); assert z < 2**31 - 1, z; print(os.path.basename(dst), "entries", done, "copies", sum(cnt.values()), "tex", len(cnt), "size MB", z//1000000)

if __name__ == "__main__":
    with Pool(12) as P: new = {k: (d, m) for k, d, m in P.imap_unordered(make, meta, 4)}
    print("encoded", len(new), sum(len(d) for d, _ in new.values())//1000000, "MB")
    for src in sys.argv[2:]: patch(src, os.path.join(sys.argv[1], os.path.basename(src)), new)
