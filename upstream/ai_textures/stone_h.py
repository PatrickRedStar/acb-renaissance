"""Карты высоты камней дорожек: gfx/hd/h_<ключ>.tex из альфа-канала оригинала (там её оставили разработчики), края камней скруглены."""
import sys, io, struct, pickle; import numpy as np; from PIL import Image, ImageFilter
W = "ai_textures/work_v4"; F = lambda i: np.asarray(i, np.float32)
for k in (0x63a77228, 0x584b42e4, 0x6b26fbfc, 0xf7a68476):
    a = np.load(f"{W}/in/{k:08x}.npy")[..., 3].astype(np.uint8); n = a.shape[0]; p = 32; b = lambda q, s: F(Image.fromarray(np.pad(q, p, "wrap").astype(np.uint8)).filter(ImageFilter.GaussianBlur(s)))
    lo, hi = np.percentile(a, [6, 80]); m = np.clip((a.astype(np.float32) - lo)/max(hi - lo, 1)*255, 0, 255); m = F(Image.fromarray(np.pad(m, p, "wrap").astype(np.uint8)).filter(ImageFilter.MedianFilter(5)))[p:-p, p:-p]
    e = np.minimum(b(m, n/300), b(m, n/110)*1.12); N = 2048; z = N//n; h = F(Image.fromarray(np.clip(e, 0, 255).astype(np.uint8)).resize((N + 2*p*z,)*2, Image.BICUBIC))[p*z:-p*z, p*z:-p*z]
    q = np.quantile(h[::4, ::4], np.linspace(0, 1, 129)); h = .5*h/255 + .5*np.interp(h, q, np.linspace(0, 1, 129)); im = Image.fromarray((h.clip(0, 1)*255).astype(np.uint8)); ms = []
    for l in range(12):
        s = N >> l; c = im if l == 0 else c.resize((s, s), Image.BOX); t = c.resize((max(s, 4),)*2, Image.NEAREST); g = Image.new("L", t.size, 128); o = io.BytesIO(); Image.merge("RGBA", (g, g, g, t)).save(o, "DDS", pixel_format="DXT5"); ms.append(o.getvalue()[128:])
    open(f"gfx/hd/h_{k:08x}.tex", "wb").write(b"HD01" + struct.pack("<2I4sI", N, N, b"DXT5", 12) + b"".join(ms)); im.crop((0, 0, 700, 700)).resize((300, 300)).save(f"/tmp/acb-graphics-lab/h_{k:08x}.png"); print(f"{k:08x}", h.mean().round(2))
