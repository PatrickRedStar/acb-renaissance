"""Дальние башни: в атласах «UltraLow» кладка нарисована в 1-2 точки. Поверх увеличенной картинки кладём мелкий рельеф настоящей кладки/досок той же игры."""
import numpy as np; from PIL import Image, ImageFilter
ATLAS = (0x8d26013a, 0x721d8250); STONE, WOOD = 0x4357bdf1, 0x004f3a50
F = lambda i: np.asarray(i, np.float32); B = lambda q, s: F(Image.fromarray(np.clip(q, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(s)))
def detail(im, W):
    """im NxNx4 -> 2Nx2N с добавленной кладкой"""
    N = im.shape[0]*2; up = np.dstack([F(Image.fromarray(im[..., i]).resize((N, N), Image.LANCZOS)) for i in range(4)])   # по каналам: иначе цвет под прозрачностью чернеет
    c = up[..., :3]; y = c.mean(-1); mx, mn = c.max(-1), c.min(-1); sat = (mx - mn)/np.maximum(mx, 1)
    warm = np.clip((c[..., 0] - c[..., 2] - 12)/14, 0, 1)*np.clip((.52 - sat)/.12, 0, 1)*np.clip((y - 45)/25, 0, 1); grey = np.clip((14 - (mx - mn))/6, 0, 1)*np.clip((y - 30)/20, 0, 1)*np.clip((150 - y)/30, 0, 1)
    soft = lambda m: B(B(m*255, 10), 6)/255
    out = c.copy()
    for k, m, rep, amp in ((STONE, soft(warm), 8, .6), (WOOD, soft(grey), 16, .6)):
        t = np.load(f"{W}/in/{k:08x}.npy")[..., :3].astype(np.float32).mean(-1); s = N//rep; t = np.tile(t, (3, 3)); n = t.shape[0]//3; hp = np.log((t + 8)/(B(t, n/14) + 8))[n:2*n, n:2*n]; hp = F(Image.fromarray(hp).resize((s, s), Image.BICUBIC)); hp = np.tile(hp, (rep, rep))
        out *= np.exp(np.clip(hp, -.7, .5)*amp*m)[..., None]
    out *= np.clip(B(y, 6)/np.maximum(B(out.mean(-1), 6), 1), .7, 1.5)[..., None]      # средняя яркость прежняя
    return np.dstack([np.clip(out, 0, 255), np.clip(up[..., 3], 0, 255)]).astype(np.uint8)
if __name__ == "__main__":
    import sys; sys.path.insert(0, "ai_textures"); import build_v4 as b; S = "/tmp/acb-graphics-lab/"; o = Image.new("RGB", (1600, 1600))
    for i, k in enumerate(ATLAS):
        im, f = b.picture(k, plain=True); d = detail(im, b.W); np.save(f"{b.W}/leaf_{k:08x}.npy", d); print(b.meta[k][0], im.shape, d.shape, "формат", f); N = d.shape[0]
        q = (int(.42*N), int(.52*N), int(.62*N), int(.72*N)) if i == 0 else (0, 0, N//5, N//5); o.paste(Image.fromarray(im[..., :3]).crop([v//2 for v in q]).resize((800, 800), Image.BICUBIC), (0, i*800)); o.paste(Image.fromarray(d[..., :3]).crop(q).resize((800, 800), Image.LANCZOS), (800, i*800))
    o.save(S + "walls.jpg", quality=90)
