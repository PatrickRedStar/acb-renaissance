"""Листва, нарисованная по листику: форма веток, цвет и направление берутся из исходной текстуры, поверх неё ложатся чёткие листья с прожилкой."""
import time; import numpy as np; from PIL import Image, ImageDraw, ImageFilter
# ключ: сторона результата, [(область x0 y0 x1 y1, длина листа в долях стороны, ширина/длина, листьев на заполненную точку исходника)]
SPEC = {0x35783006: (2048, [((0, 0, .66, 1), .034, .24, .46)]), 0x0a4416c8: (2048, [((0, 0, 1, 1), .046, .22, .95)]),
        0x9295c956: (4096, [((0, 0, .5, .5), .020, .46, .16)]), 0xdf55fd95: (4096, [((.5, 0, 1, .5), .016, .42, .20)]),
        0x0bbd550d: (4096, [((.5, 0, 1, .5), .017, .46, .18), ((0, .5, .5, 1), .013, .30, .22)]), 0x4a8c2c66: (2048, [((0, .5, .5, 1), .022, .46, .22), ((.5, .5, 1, 1), .016, .40, .25)])}
def gb(q, s):   # размытие по Гауссу для дробных чисел
    R = max(1, int(3*s)); k = np.exp(-.5*(np.arange(-R, R+1)/s)**2); k /= k.sum(); q = np.pad(q.astype(np.float32), R, 'edge')
    q = np.apply_along_axis(np.convolve, 0, q, k, 'valid'); return np.apply_along_axis(np.convolve, 1, q, k, 'valid')
def paint(o, base, N, regs, seed=3, K=2):
    """o — исходник HxWx4, base — уже увеличенная картинка NxNx4 (ветки и стволы остаются из неё)."""
    r = np.random.default_rng(seed); S = N*K; h, w = o.shape[:2]; A = o[..., 3].astype(np.float32); g = np.asarray(Image.fromarray((o[..., :3].mean(-1)*(A/255)).astype(np.uint8)).filter(ImageFilter.GaussianBlur(.7)), np.float32)
    gy, gx = np.gradient(g); bl = lambda q: gb(q, 1.2); th = .5*np.arctan2(2*bl(gx*gy), bl(gx*gx) - bl(gy*gy)) + np.pi/2
    v = (A >= 110); wt = v.astype(np.float32); sm = gb
    col = np.dstack([sm(o[..., i]*wt, .8)/np.maximum(sm(wt, .8), .05) for i in range(3)]); avg = np.dstack([sm(o[..., i]*wt, 9)/np.maximum(sm(wt, 9), .05) for i in range(3)])
    im = Image.fromarray(base[..., :3]).resize((S, S), Image.BICUBIC); al = Image.fromarray(base[..., 3]).resize((S, S), Image.BICUBIC); D, M = ImageDraw.Draw(im), ImageDraw.Draw(al)
    for (x0, y0, x1, y1), L, R, dens in regs:
        X0, Y0, X1, Y1 = (int(round(q*S)) for q in (x0, y0, x1, y1)); q = np.zeros((h, w), bool); q[int(y0*h):int(y1*h), int(x0*w):int(x1*w)] = True; ys, xs = np.nonzero(v & q); n = int(len(xs)*dens)
        reg = im.crop((X0, Y0, X1, Y1)); im.paste(Image.eval(reg, lambda t: int(t*.45)), (X0, Y0)); am = al.crop((X0, Y0, X1, Y1)); al.paste(Image.eval(am.filter(ImageFilter.GaussianBlur(S/w*.8)), lambda t: 255 if t > 205 else 0), (X0, Y0))   # старое мыло остаётся только тёмной глубиной
        i = r.integers(0, len(xs), n); cx, cy = (xs[i] + r.random(n))/w*S, (ys[i] + r.random(n))/h*S; a = th[ys[i], xs[i]]; a = np.where(np.sin(a) < 0, a + np.pi, a) + r.normal(0, .35, n); ln = r.uniform(.65, 1.15, n)*L*S; z = np.sort(r.random(n))
        c = col[ys[i], xs[i]]; m = avg[ys[i], xs[i]]; c = m + (c - m)*.9; c = c*r.normal(1, .10, (n, 1))*(.55 + .6*z[:, None]); hue = r.random(n)[:, None]; c = np.where(hue < .1, c*[1.10, 1.04, .88], np.where(hue > .9, c*[.85, 1, .9], c)); fold = r.uniform(-.25, .25, n); bend = r.normal(0, .25, n)
        u = np.linspace(0, 1, 9); prof = np.sin(np.pi*u**.85)**.8
        for j in range(n):
            t = (u - .5)*ln[j]; b = bend[j]*ln[j]*(u - .5)**2; ca, sa = np.cos(a[j]), np.sin(a[j]); px, py = cx[j] + t*ca - b*sa, cy[j] + t*sa + b*ca
            k = [(int(np.clip(py[e]/S*h, 0, h-1)), int(np.clip(px[e]/S*w, 0, w-1))) for e in (1, 7)]
            if min(A[k[0]], A[k[1]]) < 60 or px.min() < X0+2 or px.max() > X1-2 or py.min() < Y0+2 or py.max() > Y1-2: continue
            W_ = ln[j]*R*.5*prof; lx, ly = px - sa*W_*(1 + fold[j]), py + ca*W_*(1 + fold[j]); rx, ry = px + sa*W_*(1 - fold[j]), py - ca*W_*(1 - fold[j]); f = lambda s: tuple(np.clip(c[j]*s, 0, 255).astype(int).tolist())
            P, Q, C = list(zip(lx, ly)), list(zip(rx, ry)), list(zip(px, py)); s = ln[j]*.045
            D.polygon([(x + s, y + s) for x, y in P + Q[::-1]], fill=f(.6)); D.polygon(P + C[::-1], fill=f(1.07)); D.polygon(Q + C[::-1], fill=f(.93)); D.line(C, fill=f(1.2), width=max(1, int(ln[j]*.022))); M.polygon(P + Q[::-1], fill=255)
    return np.dstack([np.asarray(im.resize((N, N), Image.BOX)), np.asarray(al.resize((N, N), Image.BOX))])
def one(k):
    import build_v4 as b
    t = time.time(); im, f = b.picture(k, plain=True); N, R = SPEC[k]; o = np.load(f"{b.W}/in/{k:08x}.npy").astype(np.uint8); g = o.copy(); g[..., :3] = np.clip(b.leaf(o[..., :3].astype(np.float32)), 0, 255)
    c = paint(g, np.dstack([np.asarray(Image.fromarray(im[..., i]).resize((N, N), Image.LANCZOS)) for i in range(4)]), N, R); c[..., :3] = np.clip(b.bleed(c[..., :3].astype(np.float32), c[..., 3]), 0, 255); np.save(f"{b.W}/leaf_{k:08x}.npy", c); return k, im, c, time.time() - t
if __name__ == "__main__":
    import sys, time; sys.path.insert(0, "ai_textures"); import build_v4 as b; from multiprocessing import Pool
    S = "/tmp/acb-graphics-lab/"; out = Image.new("RGB", (1800, 1200), (70, 90, 130))
    with Pool(6) as p:
        for i, (k, im, c, t) in enumerate(p.imap(one, list(SPEC))):
            (x0, y0, x1, y1) = SPEC[k][1][0][0]; print(hex(k), b.meta[k][0], c.shape, round(t, 1), "с")
            for j, q in enumerate((im, c)):
                n = q.shape[0]; e = Image.fromarray(q).crop((int((x0+(x1-x0)*.25)*n), int((y0+(y1-y0)*.3)*n), int((x0+(x1-x0)*.75)*n), int((y0+(y1-y0)*.8)*n))).resize((298, 298), Image.LANCZOS); out.paste(e, ((i % 3)*600 + j*300, (i//3)*300), e.split()[3])
            e = Image.fromarray(c).resize((298, 298), Image.LANCZOS); out.paste(e, ((i % 6)*300, 600), e.split()[3])
    out.save(S + "leaves.jpg", quality=92)
