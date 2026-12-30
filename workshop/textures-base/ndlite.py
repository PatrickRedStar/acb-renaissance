"""Замена нужных функций scipy.ndimage на numpy/PIL."""
import numpy as np
from PIL import Image, ImageFilter
def gaussian_filter(a, s):
    sy, sx = np.broadcast_to(s, 2); a = np.asarray(a, np.float32); p = int(3*max(sy, sx)) + 1; q = np.pad(a, p, "edge"); h, w = q.shape; g = np.exp(-2*(np.pi*sy*np.fft.fftfreq(h))**2); r = np.exp(-2*(np.pi*sx*np.fft.rfftfreq(w))**2)
    return np.fft.irfft2(np.fft.rfft2(q)*g[:, None]*r[None], q.shape)[p:-p, p:-p].astype(np.float32)
def sobel(a, ax): return np.gradient(a, axis=ax)
def morph(m, n, grow): i = Image.fromarray((m*255).astype(np.uint8)); return np.asarray(i.filter((ImageFilter.MaxFilter if grow else ImageFilter.MinFilter)(2*n + 1))) > 127
def binary_closing(m, iterations=1): return morph(morph(m, iterations, 1), iterations, 0)
def binary_opening(m, iterations=1): return morph(morph(m, iterations, 0), iterations, 1)
def drop_small(m, area):
    """Убирает острова меньше area точек."""
    m = m.copy(); seen = np.zeros_like(m); h, w = m.shape
    for y0, x0 in zip(*np.nonzero(m)):
        if seen[y0, x0]: continue
        st, isl = [(y0, x0)], []; seen[y0, x0] = 1
        while st:
            y, x = st.pop(); isl.append((y, x))
            for a, b in ((y+1, x), (y-1, x), (y, x+1), (y, x-1)):
                if 0 <= a < h and 0 <= b < w and m[a, b] and not seen[a, b]: seen[a, b] = 1; st.append((a, b))
        if len(isl) < area: m[tuple(zip(*isl))] = 0
    return m
if __name__ == "__main__":
    a = np.zeros((64, 80), np.float32); a[30, 40] = 1; g = gaussian_filter(a, 3); assert abs(g.sum() - 1) < 1e-3 and g.argmax() == 30*80 + 40 and abs(gaussian_filter(np.ones((40, 40)), 5) - 1).max() < 1e-4
    m = np.zeros((40, 40), bool); m[5:20, 5:20] = 1; m[30, 30] = 1; assert drop_small(m, 5).sum() == 225 and binary_opening(m, 1).sum() == 225; print("ок")
