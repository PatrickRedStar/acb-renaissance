"""sky.py ВЫХОД.png [высота,азимут[,наклон[,час]]] ...
Небо до купола и таблицы игры. Один кадр sky.hlsl без истории, 24 шага,
три пробы к солнцу. ST задаёт число шагов для проверки с более частой сеткой.
Углы в градусах. Ночью направление указывает на луну.
"""
import os
import struct
import sys
import numpy as np
from PIL import Image

os.nice(15)
path = next(p for p in ('gfx/hd/cloud.bin', '/tmp/acb-lab/cloud.bin') if os.path.exists(p))
with open(path, 'rb') as file:
    magic, N = struct.unpack('<4sI', file.read(8))
    if magic != b'VOL1' or not 16 <= N <= 256:
        raise ValueError('Неверная шапка cloud.bin')
    VOL = np.fromfile(file, np.uint8).reshape(N, N, N, 2).astype(np.float32)/255
# Линейную смесь можно сделать до трилинейной интерполяции.
PUFF = VOL[..., 0] + (VOL[..., 1] - .5)*.42
H0, HT, R = 1.3, 1.7, 6371.  # км
COV = .355
# Цвета и переходы по часам из gfx/sky.h
C = np.array([
    [.030, .040, .075], [.235, .41, .62], [.10, .046, .075],
    [.055, .065, .10], [.72, .80, .875],
    [1, .50, .23], [1, .93, .80],
    [.098, .124, .175], [.73, .79, .87], [.065, -.015, -.045],
    [.065, .079, .12], [.42, .455, .51], [.28, .092, -.008],
    [.13, .16, .22]
], np.float32)


def sat(x):
    return np.clip(x, 0, 1)


def ss(a, b, x):
    t = sat((x-a)/(b-a))
    return t*t*(3-2*t)


def lerp(a, b, t):
    return a+(b-a)*t


def tex3(p, volume):
    q = p*N-.5
    i = np.floor(q).astype(np.int32)
    f = q-i.astype(np.float32)
    x, y, z = (i[..., k] % N for k in range(3))
    X, Y, Z = (x+1) % N, (y+1) % N, (z+1) % N
    fx, fy, fz = (f[..., k] for k in range(3))
    def plane(k):
        a = lerp(volume[k, y, x], volume[k, y, X], fx)
        b = lerp(volume[k, Y, x], volume[k, Y, X], fx)
        return lerp(a, b, fy)
    return lerp(plane(z), plane(Z), fz)


def light(hr, sz=1):
    day = ss(5.6, 8.2, hr)*(1-ss(18.6, 21.6, hr))
    gold = ss(5, 6.3, hr)*(1-ss(7, 8.8, hr)) + ss(17.4, 19.4, hr)*(1-ss(19.6, 20.8, hr))
    lit = ss(5.4, 6.4, hr)*(1-ss(19.5, 20.1, hr))
    wh = ss(6.2, 9, hr)*(1-ss(17.2, 19.6, hr))
    zen = lerp(C[0], C[1], day)+gold*C[2]
    hor = lerp(C[3], C[4], day)
    glow = lerp(C[5], C[6], wh)
    top = lerp(C[7], C[8], day)+gold*C[9]
    bot = lerp(C[10], C[11], day)+gold*C[12]
    cloud_lit = lit*(.68+.32*day)
    sun = glow*cloud_lit + C[13]*.055*(1-cloud_lit)*ss(0, .1, sz)
    return np.array([zen, hor, glow, top, bot, sun], np.float32), np.float32(gold*.8), np.float32(lit)


def air(v, mu, hr, sz=1):
    (zen, hor, glow, top, bot, sun), warmth, lit = light(hr, sz)
    hor = lerp(hor, np.array([.93, .68, .46], np.float32), (warmth*sat(.55+.45*mu))[..., None])
    base = lerp(zen, hor, ((1-np.maximum(v[..., 2], 0))**4)[..., None])
    g = np.maximum(mu, 0)
    base += glow*((g**8*.16 + g**64*.22)*lit)[..., None]
    return base, top, bot, sun


def density(p, s, cov):
    # Семь выборок A8L8 в шейдере. Для контура и его тени изгиб общий.
    region = p*(1/31)
    region[..., 2] = .37
    c = cov+(tex3(region, VOL[..., 0])-.55)*.54
    u, v = p*(1/np.float32(2.15)), p*(1/np.float32(.59))
    x, y = (.65*tex3(u, ch)+.35*tex3(v, ch)-.5 for ch in (VOL[..., 0], VOL[..., 1]))
    p = p+np.stack((x*.15, y*.15, (x-y)*.09), axis=-1)
    uvw = p*(1/7.5)
    def shape(dist):
        ht = (p[..., 2]-H0+s[2]*dist)*(1/np.float32(HT))
        f = sat(ht*8)*np.sqrt(sat((1-ht)*1.52))
        raw = tex3(uvw+s*(dist/7.5), PUFF)
        return sat((raw*f-1+c)/np.maximum(c, .05))
    d = shape(0)
    d = sat((d-(.5-y)*.51*(1-d))*2.85)
    o = shape(.09)*.115 + shape(.29)*.255 + shape(.72)*.53
    return d, np.maximum(o+y*.215-.135, 0)


def sky(W, Hh, fov, pitch, yaw, sun_el, sun_az, time=0, cov=COV, steps=24,
        seed=0, jitter=True, hour=None):
    if hour is None:
        # Старый вызов без часа. По высоте можно лишь приблизить вечерний переход.
        hour = np.interp(sun_el, [-20, -14, -5, 0, 7, 16, 48], [21.6, 21, 20, 19.5, 19, 18.5, 12])
    p, y, e, a = np.radians([pitch, yaw, sun_el, sun_az])
    f = np.array([np.cos(p)*np.sin(y), np.cos(p)*np.cos(y), np.sin(p)])
    r = np.array([np.cos(y), -np.sin(y), 0])
    u = np.cross(r, f)
    T = np.tan(np.radians(fov)/2)
    X, Y = np.meshgrid(np.arange(W, dtype=np.float32)+.5, np.arange(Hh, dtype=np.float32)+.5)
    A, B, C = np.array([f, T*r, T*Hh/W*u], np.float32)
    v = A + (X/W*2-1)[..., None]*B + (1-Y/Hh*2)[..., None]*C
    v *= (1/np.sqrt((v*v).sum(-1)))[..., None]
    s = np.array([np.cos(e)*np.sin(a), np.cos(e)*np.cos(a), np.sin(e)], np.float32)
    mu = (v*s).sum(-1)
    base, top, bot, sun = air(v, mu, hour, s[2])
    z = np.maximum(v[..., 2], .012)
    rz = R*z
    def shell(h):
        # В ps_3_0 sqrt разворачивается в rsq и rcp. Округление заметно у горизонта.
        h = np.float32(h)
        return 1/(1/np.sqrt(rz*rz+2*R*h+h*h))-rz
    t0 = shell(H0)
    dt = np.minimum(shell(H0+HT)-t0, 9)*(1/steps)
    j = (52.9829189*(((X/W*W)*.06711056+(Y/Hh*Hh)*.00583715) % 1)+seed) % 1 if jitter else .5
    x, y = 1.5184-1.44*mu, 1.0324+.36*mu
    phase = np.minimum(np.maximum(.089/x**1.5, .26612/y**1.5)+.1, 1.25)
    wind = np.array([40+time*.012, 17+time*.005, 0], np.float32)
    tr = np.ones_like(z)
    L = np.zeros_like(v)
    ds, ws = 0, .0001
    for i in range(steps):
        t = t0+(i+j)*dt
        p = v*t[..., None]+wind
        p[..., 2] += t*t*((1-z*z)*(1/(2*R)))
        h = sat((p[..., 2]-H0)/HT)
        d, o = density(p, s, cov)
        beer = np.maximum(np.exp(-15*o), np.exp(-3*o)*.42)
        powder = 1-np.exp(-7.6*d-.25)*.75
        a = (1-np.exp(-16*d*dt))*tr
        L += (sun*(beer*powder*phase*7.1)[..., None]+lerp(bot, top, h[..., None])*.74)*a[..., None]
        ds += t*a
        ws += a
        tr -= a
    haze = np.exp(-ds/(ws*25))*ss(.012, .09, v[..., 2])
    light = L/ws[..., None]
    hi = np.maximum(light-1, 0)
    L = 1-np.exp(-1.25*(np.minimum(light, 1)+hi/(1+.58*hi)))
    return lerp(base, L, (haze*(1-tr))[..., None]), 1-tr


if __name__ == '__main__':
    views = [tuple(map(float, s.split(','))) for s in sys.argv[2:]] or [
        (48, 35, 19, 12), (16, 54, 19, 18.75), (5, 20, 19, 20), (26, 45, 19, 0)]
    images = []
    for el, az, *args in views:
        pitch = args[0] if args else 19
        hour = args[1] if len(args) > 1 else None
        c, al = sky(720, 405, 68, pitch, 0, el, az, hour=hour, steps=int(os.getenv('ST', '24')))
        images.append((sat(c)*255+.5).astype(np.uint8))
        print('свет', el, az, 'закрыто %.2f, яркость %.2f' % (al.mean(), c.mean()), flush=True)
    cols = 2 if len(images) % 2 == 0 else 1
    Image.fromarray(np.vstack([np.hstack(images[i:i+cols]) for i in range(0, len(images), cols)])).save(sys.argv[1], quality=94)
