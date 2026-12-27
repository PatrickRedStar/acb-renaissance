"""grade.py ПАПКА_ВЫХОДА кадр... — сравнение после игровой LUT, до интерфейса.

Вход и выход — sRGB [0,1]. Расчёт в линейном RGB. Все цвета ниже заданы
отношениями R/G, 1, B/G. Маску неба из глубины можно передать в grade().
"""
import os
import sys

import numpy as np
from PIL import Image

LW = np.array([.2126, .7152, .0722], np.float32)
K_DEFAULT = .89
SH = np.array([.99, 1, 1.18], np.float32)
HI = np.array([1.115, 1, .825], np.float32)
SKY_SH = np.array([.68, 1, 1.35], np.float32)
SKY_HI = np.array([1.34, 1, .69], np.float32)


def lin(a):
    return np.where(a <= .04045, a / 12.92, ((a + .055) / 1.055) ** 2.4).astype(np.float32)


def srgb(a):
    a = np.clip(a, 0, 1)
    return np.where(a <= .0031308, a * 12.92, 1.055 * a ** (1 / 2.4) - .055)


def smooth(lo, hi, x):
    t = np.clip((x - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


def illum(l, previous=None, step=8):
    """Приглушаем чёрное и пересветы. На пустом кадре держим прежний баланс."""
    p = l[::step, ::step].reshape(-1, 3)
    y = p @ LW
    w = np.clip((y - .004) / .02, 0, 1) * np.clip((.9 - y) / .2, 0, 1)
    # При делении на зелёный сумма весов сокращается.
    m = np.sum(p * (w / (y + .02))[:, None], axis=0, dtype=np.float64)
    if m[1] < 1e-5:
        return np.ones(3, np.float32) if previous is None else previous
    return (m / m[1]).astype(np.float32)


def gains(I, K, sh, hi):
    """Один раз на кадр, по сглаженному I. На точку передаём две пары дельт и вес неба."""
    strength = K * (1 - smooth(.53, .755, I[2]))
    rb = np.maximum(I[[0, 2]], 1e-5)

    def delta(target):
        ratio = np.asarray(target, np.float32)[[0, 2]] / rb
        return np.clip(ratio, [.78, 1], [1.08, 2.20]).astype(np.float32) ** strength - 1

    return delta(sh), delta(hi), .90 * strength


def grade(a, K=K_DEFAULT, V=0., il=None, sh=SH, hi=HI, near=None, sky=None):
    """il — баланс всего кадра, near — необязательная локальная Y, sky — покрытие неба 0..1."""
    l = lin(a)
    y = l @ LW
    I = illum(l) if il is None else np.asarray(il, np.float32)
    ds, dh, sky_weight = gains(I, K, sh, hi)

    # На точку нужны линейный RGB, Y = dot(RGB, LW) и константы из gains.
    s = y if near is None else np.maximum(near, 0)
    t = smooth(.28, .75, np.sqrt(s))
    dr = ds[0] + (dh[0] - ds[0]) * t
    db = ds[1] + (dh[1] - ds[1]) * t

    # Ослабляем коррекцию на коже, красном и уже холодных поверхностях.
    R, G, B = l[..., 0], l[..., 1], l[..., 2]
    inv = 1 / np.maximum(y, 1e-5)
    red = np.maximum(R - G, 0) * inv
    yellow = (G - B) * inv
    f = np.clip(2.8 * yellow - .90 * red, 0, 1) * np.clip(1.32 - 1.08 * red, 0, 1)
    # Вода и дымка бедны красным. В бликах на коже R часто уже равен 1.
    dr = np.maximum(dr, -.125 * (1 - t * t) - .55 * red)
    f *= 1 - .30 * np.clip((y - .55) * 3, 0, 1)
    r = l.copy()
    r[..., 0] *= 1 + f * dr
    r[..., 2] *= 1 + f * db

    if sky is not None:
        u = smooth(.205, .515, y)
        cloud = SKY_SH + (SKY_HI - SKY_SH) * u[..., None]
        r += (cloud * y[..., None] - r) * (np.asarray(sky, np.float32) * sky_weight)[..., None]

    # Возвращаем Y. Если канал вышел за 1, сжимаем цвет к серому той же Y.
    r *= (y / np.maximum(r @ LW, 1e-10))[..., None]
    if V:  # Только для старых проб в Python. При V=0 эту ветку в HLSL опустить.
        mx = r.max(-1)
        r = y[..., None] + (r - y[..., None]) * (1 + V * r.min(-1) / np.maximum(mx, 1e-5))[..., None]
    fit = np.minimum(1, (1 - y) / np.maximum(r.max(-1) - y, 1e-7))
    r = y[..., None] + (r - y[..., None]) * fit[..., None]
    # При округлении в sRGB8 почти белые блики не должны стать чистым белым.
    keep = np.clip((y - .945) * 20, 0, 1)
    r += (l - r) * keep[..., None]
    return srgb(r), I


if __name__ == '__main__':
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for path in sys.argv[2:]:
        with Image.open(path) as src:
            rgb = src.convert('RGB')
            sample = np.asarray(rgb)[::8, ::8].astype(np.float32) / 255
            I = illum(lin(sample), step=1)
            a = np.asarray(rgb.resize((1280, 720), Image.LANCZOS), np.float32) / 255
        r, I = grade(a, il=I)
        n = os.path.basename(path)[5:11]
        pair = np.concatenate([a, r], 1)
        Image.fromarray((pair * 255 + .5).astype(np.uint8)).save(f'{out}/g_{n}.jpg', quality=94)
        print(n, 'оттенок кадра R/G %.3f B/G %.3f' % (I[0], I[2]))
