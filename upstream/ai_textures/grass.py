"""Трава, нарисованная по травинке: цвет каждой берётся из исходной текстуры в её точке, плитка бесшовная."""
import numpy as np; from PIL import Image, ImageDraw, ImageFilter
SEG = 5
def noise(r, n, S):   # бесшовный гладкий шум -1..1
    a = r.random((n, n)); a = np.pad(a, 2, "wrap"); k = S//n; i = Image.fromarray((a*255).astype(np.uint8)).resize(((n+4)*k,)*2, Image.BICUBIC); return np.asarray(i, np.float32)[2*k:2*k+n*k, 2*k:2*k+n*k]/127.5 - 1
def blades(rgb, N, seed=1, n=230000, L=(.012, .036), K=2, dry=False):
    """rgb — исходник HxWx3, N — сторона результата. Возвращает цвет NxNx3 и высоту NxN (0..1)."""
    r = np.random.default_rng(seed); S = N*K; h, w = rgb.shape[:2]
    t = np.asarray(Image.fromarray(np.tile(rgb, (3, 3, 1))).filter(ImageFilter.GaussianBlur(h/90)), np.float32); lo = t[h:2*h, w:2*w]; g0 = lo.mean((0, 1))
    im = Image.fromarray((np.asarray(Image.fromarray(lo.astype(np.uint8)).resize((S, S), Image.BICUBIC), np.float32)*.3).astype(np.uint8)); hm = Image.new("L", (S, S), 10); D, H = ImageDraw.Draw(im), ImageDraw.Draw(hm)
    p = r.random((n, 2)); fld = noise(r, 16, 1024); th = fld[(p[:, 1]*1023).astype(int), (p[:, 0]*1023).astype(int)]*3.2 + r.normal(0, .75, n)
    ln = r.uniform(*L, n)*S; bd = r.normal(0, .28, n); wd = r.uniform(.00045, .00095, n)*S; z = np.sort(r.random(n)); q = r.random(n)
    c = lo[(p[:, 1]*h).astype(int) % h, (p[:, 0]*w).astype(int) % w]; c = g0 + (c - g0)*1.25
    if not dry: c = c*[.95, 1.04, .82]
    c = c*r.normal(1, .16, (n, 1)); c = np.where(q[:, None] < .08, c*[1.35, 1.15, .85], np.where(q[:, None] > .93, c*[.8, .95, .8], c)); c = c*(.35 + .85*z[:, None]**.8)
    u = np.linspace(0, 1, SEG+1); a = th[:, None] + bd[:, None]*np.arange(SEG)*.7; X = np.concatenate([np.zeros((n, 1)), np.cumsum(np.cos(a), 1)], 1)*ln[:, None]/SEG + p[:, :1]*S; Y = np.concatenate([np.zeros((n, 1)), np.cumsum(np.sin(a), 1)], 1)*ln[:, None]/SEG + p[:, 1:]*S
    aa = np.concatenate([a, a[:, -1:]], 1); W = wd[:, None]*(1 - u**2.2); NX, NY = -np.sin(aa)*W, np.cos(aa)*W; e = S*.0007
    for i in range(n):
        x, y = X[i], Y[i]; nx, ny = NX[i], NY[i]; col = c[i]; x0, x1, y0, y1 = x.min(), x.max(), y.min(), y.max()
        for ox in (0, -S, S):
            if x1+ox < -9 or x0+ox > S+9: continue
            for oy in (0, -S, S):
                if y1+oy < -9 or y0+oy > S+9: continue
                xx, yy = x+ox, y+oy; f = lambda k: tuple(np.clip(col*k, 0, 255).astype(int).tolist())
                P = list(zip((xx+nx).tolist(), (yy+ny).tolist())); Q = list(zip((xx-nx).tolist(), (yy-ny).tolist())); M = list(zip(xx.tolist(), yy.tolist()))
                D.line([(a_+e, b_+e) for a_, b_ in M], fill=f(.28), width=max(1, int(wd[i]*2)))
                D.polygon(P + Q[::-1], fill=f(.8)); D.polygon(P[2:] + M[::-1][:SEG-1], fill=f(1.3)); D.polygon(P[:3] + M[2::-1], fill=f(1.02))
                for g in range(SEG): H.polygon([P[g], P[g+1], Q[g+1], Q[g]], fill=int((30 + 220*z[i])*(.45 + .55*(g+1)/SEG)))   # от корня к кончику выше
    o = np.asarray(im.resize((N, N), Image.BOX), np.float32); tgt = rgb.reshape(-1, 3).mean(0)*([1, 1, 1] if dry else [.97, 1.04, .88])
    return np.clip(o*(tgt/o.mean((0, 1))), 0, 255).astype(np.uint8), np.asarray(hm.resize((N, N), Image.BOX), np.float32)/255
if __name__ == "__main__":
    import time; t = time.time(); a = np.load("ai_textures/work_v4/in/329d5179.npy"); c, h = blades(a[..., :3], 4096); print(round(time.time()-t, 1), "с"); S = "/tmp/acb-graphics-lab/"
    o = Image.new("RGB", (1500, 1500)); i = Image.fromarray(c); q = Image.fromarray(a[..., :3])
    o.paste(q.crop((128, 128, 256, 256)).resize((750, 750), Image.BICUBIC), (0, 0)); o.paste(i.crop((1024, 1024, 2048, 2048)).resize((750, 750), Image.LANCZOS), (750, 0)); o.paste(q.resize((750, 750)), (0, 750)); o.paste(i.resize((750, 750), Image.LANCZOS), (750, 750)); o.save(S+"grass.jpg", quality=92)
