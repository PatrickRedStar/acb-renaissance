#!/usr/bin/env python3
"""Halve the small bumps of a wall height map and keep joints and large chips.

  soften_height.py IN.tex OUT.tex

The input is a game-derived map, so neither file belongs in Git."""
import sys
import numpy as np
from PIL import Image

HEAD, SIDE, MIPS = 20, 1024, 11


def soften(h, size=6, low=22, high=48):
    f = -2*(np.pi*np.hypot(np.fft.fftfreq(h.shape[0])[:, None], np.fft.rfftfreq(h.shape[1])[None]))**2
    blur = lambda a, s: np.fft.irfft2(np.fft.rfft2(a)*np.exp(f*s*s), a.shape)
    d = h-blur(h, size)
    t = np.clip((np.maximum(abs(d), 1.6*abs(blur(d, 2)))-low)/(high-low), 0, 1)
    return h-d*.5*(1-t*t*(3-2*t))


def main(src, dst):
    b = open(src, 'rb').read()
    if b[:4] != b'HD01' or tuple(np.frombuffer(b[4:20], '<u4')) != (SIDE, SIDE, 50, MIPS):
        raise SystemExit('not a 1024 L8 height map: '+src)
    h = np.frombuffer(b, np.uint8, SIDE*SIDE, HEAD).reshape(SIDE, SIDE).astype(float)
    im = Image.fromarray((soften(h).clip(0, 255)+.5).astype(np.uint8))
    out = b[:HEAD]+b''.join(im.resize((SIDE >> m,)*2, Image.BOX).tobytes() for m in range(MIPS))
    if len(out) != len(b):
        raise SystemExit('unexpected size: '+src)
    open(dst, 'wb').write(out)


if __name__ == '__main__':
    main(*sys.argv[1:])
