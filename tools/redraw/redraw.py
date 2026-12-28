"""Turn one newly painted flat surface into the game's colour, normal and height maps.

redraw.py --paint new.png --old DIR --colour KEY --normal KEY --out DIR [--depth N] [--tone 0..1]
--old holds the current HD01 files. Block positions come from the current height map, so the
painting must keep the layout. Textures stay with the owner and never enter Git."""
import argparse, io, struct, subprocess
from pathlib import Path
import numpy as np
from PIL import Image


def read(path):
    b = path.read_bytes()
    if b[:4] != b'HD01': raise ValueError('Not HD01: %s' % path)
    w, h, code, n = struct.unpack('<4I', b[4:20])
    if code == 50: return np.frombuffer(b, np.uint8, w*h, 20).reshape(h, w), 'L8'
    cc = struct.pack('<I', code)
    if cc not in (b'DXT1', b'DXT5'): raise ValueError('Unexpected format')
    dds = struct.pack('<4s7I44x2I4s5I4I4x', b'DDS ', 124, 0x81007, h, w, 0, 0, 1, 32, 4, cc, 0, 0, 0, 0, 0, 0x1000, 0, 0, 0)
    return np.asarray(Image.open(io.BytesIO(dds+b[20:])).convert('RGBA')), cc.decode()


def fit(a, w, h):
    return np.stack([np.asarray(Image.fromarray(a[..., i].astype(np.float32), 'F').resize((w, h), 3)) for i in range(a.shape[2])], 2)


def blur(a, sigma):
    """Periodic Gaussian: tile edges stay continuous."""
    y, x = np.fft.fftfreq(a.shape[0])[:, None], np.fft.rfftfreq(a.shape[1])[None]
    return np.fft.irfft2(np.fft.rfft2(a)*np.exp(-2*np.pi**2*sigma**2*(x*x+y*y)), a.shape)


def seamless(a, part=.06):
    """Spread the wrap-around step over a narrow border on both sides, in each direction."""
    for axis in (0, 1):
        a = np.moveaxis(a, axis, 0).copy(); n = len(a); k = max(2, int(n*part))
        gap = (a[0]-a[-1])/2; ramp = (1-np.arange(k)/k)[:, None, None]
        # Only the low frequencies are shifted; the grain is left alone.
        gap = np.stack([np.fft.irfft(np.fft.rfft(gap[:, c])*np.exp(-(np.fft.rfftfreq(len(gap))*40)**2), len(gap)) for c in range(gap.shape[1])], 1)
        a[:k] -= gap*ramp; a[-k:] += (gap*ramp)[::-1]
        a = np.moveaxis(a, 0, axis)
    return a


def mips(a, normal=None):
    out = [a]
    while max(a.shape[:2]) > 1:
        h, w = a.shape[:2]
        a = a[:h//2*2 or 1, :w//2*2 or 1]
        a = a.reshape(max(1, h//2), min(2, h), max(1, w//2), min(2, w), -1).mean((1, 3))
        out.append(a)
    return out


def encode(tool, path, mode, levels):
    h, w = levels[0].shape[:2]
    raw = b''.join(np.clip(l+.5, 0, 255).astype(np.uint8).tobytes() for l in levels)
    path.write_bytes(subprocess.run([str(tool), mode, str(w), str(h), str(len(levels))], input=raw, stdout=subprocess.PIPE, check=True).stdout)


def make(paint, old, colour, normal, out, tool, depth=5., tone=.6, layout=.75, atlas=False):
    was, cformat = read(old/(colour+'.tex')); norm, nformat = read(old/(normal+'.tex'))
    high, _ = read(old/('w_'+colour+'.tex'))
    h, w = was.shape[:2]
    c = fit(np.asarray(Image.open(paint).convert('RGB')).astype(float), w, h)
    if not atlas: c = seamless(c)
    # Drop broad blotches which would show the repeat, then meet part of the old mean:
    # the engine tints these maps, so an absolute colour jump would be multiplied twice.
    for i in range(0 if atlas else 3):
        broad = blur(c[..., i], w/7); c[..., i] += (c[..., i].mean()-broad)*.75
    mean, target = c.mean((0, 1)), was[..., :3].reshape(-1, 3).mean(0)
    c *= (mean*tone+target*(1-tone))/mean*(target.mean()/(mean*tone+target*(1-tone)).mean())
    # Height: big shapes from the existing map, everything finer from the new painting.
    lum = c@np.array([.3, .59, .11]); side = max(w, h); broad = blur(lum, side/64)
    # The finest octave of a painting is noise: as relief it reads as worms, so it stays in colour only.
    fine = np.tanh((blur(lum, 2.4*side/2048)-broad)/60)   # fixed scale: calm plaster stays calm
    base = fit(high[..., None].astype(float), w, h)[..., 0]; base = (base-base.mean())/(3*base.std()+1e-6)
    z = np.clip(layout*base+(1-layout)*fine, -1, 1)
    # Slopes: old broad direction plus the slopes of the new detail.
    x, y = (norm[..., 3], norm[..., 1]) if nformat == 'DXT5' else (norm[..., 0], norm[..., 1])
    x, y = fit(x[..., None], w, h)[..., 0]/127.5-1, fit(y[..., None], w, h)[..., 0]/127.5-1
    bias = x.mean(), y.mean()
    f = fine*depth*side/2048
    # Signs shared by the shipped maps, see WSV in walls.h. Flat plaster is too weak to measure.
    sx, sy = 1, -1
    keep = min(1, layout/.5)   # a poor old relief must not show through the new one
    x = bias[0]+(blur(x, 1.5)-bias[0])*1.25*keep+sx*(np.roll(f, 1, 1)-np.roll(f, -1, 1))/2
    y = bias[1]+(blur(y, 1.5)-bias[1])*1.25*keep+sy*(np.roll(f, 1, 0)-np.roll(f, -1, 0))/2
    k = np.maximum(1, np.hypot(x, y)/.92); x, y = x/k, y/k
    if not np.isfinite([c.sum(), x.sum(), y.sum(), z.sum()]).all(): raise ValueError('Not finite')
    alpha = was[..., 3:].astype(float)
    encode(tool, out/(colour+'.tex'), 'bc3' if cformat == 'DXT5' else 'bc1', mips(np.concatenate([c, alpha], 2)))
    full = np.full((h, w), 255.); X, Y = (x+1)*127.5, (y+1)*127.5
    n = np.stack([full, Y, Y, X] if nformat == 'DXT5' else [X, Y, full, full], 2)
    encode(tool, out/(normal+'.tex'), 'bc3n' if nformat == 'DXT5' else 'bc1', mips(n))
    side = high.shape[1], high.shape[0]
    z = fit(((z+1)*127.5)[..., None], *side)[..., 0]
    z += high.mean()-z.mean()
    levels = mips(np.clip(z, 0, 255)[..., None])
    (out/('w_'+colour+'.tex')).write_bytes(b'HD01'+struct.pack('<4I', *side, 50, len(levels))+
        b''.join(np.clip(l+.5, 0, 255).astype(np.uint8).tobytes() for l in levels))
    return {'mean': np.round(c.mean((0, 1)), 1).tolist(), 'std_old': float(was[..., :3].std()), 'std_new': float(c.std())}


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for n in ('paint', 'old', 'out', 'tool'): p.add_argument('--'+n, required=True, type=Path)
    for n in ('colour', 'normal'): p.add_argument('--'+n, required=True)
    p.add_argument('--depth', type=float, default=5); p.add_argument('--tone', type=float, default=.6)
    p.add_argument('--layout', type=float, default=.75, help='share of the old height map; low for flat plaster')
    p.add_argument('--atlas', action='store_true', help='not a tile: keep borders and broad colour as painted')
    a = p.parse_args(); a.out.mkdir(parents=True, exist_ok=True)
    print(a.colour, make(a.paint, a.old, a.colour, a.normal, a.out, a.tool, a.depth, a.tone, a.layout, a.atlas))
