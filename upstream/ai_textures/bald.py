"""Головы, у которых в зоне волос на самом деле кожа: цвет зоны против цвета лба."""
import numpy as np, sys; from PIL import Image, ImageDraw
import strands as t
def gap(k):
    a = t.img(k, 256)[..., :3]; b = np.frombuffer(open(f"{t.OUT}/s_{k:08x}.tex", "rb").read(20 + t.N**2)[20:], np.uint8).reshape(t.N, t.N); h = np.asarray(Image.fromarray(b).resize((256, 256), Image.BOX), np.float32) > 40
    skin = np.median(a[120:165, 60:125].reshape(-1, 3), 0); hair = np.median(a[h], 0) if h.any() else skin; det = np.std((a.mean(-1) - np.asarray(Image.fromarray(a.mean(-1).astype(np.uint8)).resize((64, 64), Image.BOX).resize((256, 256), Image.BICUBIC), np.float32))[h]) if h.any() else 0
    return float(np.abs(skin - hair).max()), float(det)
if __name__ == "__main__":
    H, _ = t.names(); g = sorted((*gap(k), k) for k in H); pr = t.nd.gaussian_filter(np.mean([t.mask0(k) for k in H], 0)*t.zone(256), 2); o = Image.new("RGB", (8*240, 3*260))
    for i, (d, s, k) in enumerate(g[:48:2] if len(sys.argv) > 2 else g[:24]):
        a = t.img(k, 256)[..., :3]; m = t.mask((k, pr))[..., None]*.6; p = Image.fromarray((a*(1 - m) + np.array([0, 255, 80])*m).clip(0, 255).astype(np.uint8)).resize((240, 240)); ImageDraw.Draw(p).text((4, 4), f"{t.meta[k][0][:26]} {d:.0f} {s:.1f}", fill=(0, 255, 0)); o.paste(p, (i % 8*240, i//8*260))
    o.save(sys.argv[1], quality=88); print([round(x[0]) for x in g[:40]])
