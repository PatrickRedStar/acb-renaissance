"""Small temporal luma detector for ACB. Emits candidates, never a diagnosis."""
from collections import deque

import numpy as np


def _tiles(a):
    # 10x10 tiles at 320x180. int32 avoids overflows for luma sums.
    return a.reshape(18, 10, 32, 10).sum((1, 3), dtype=np.int32)


def _translation(a, b):
    """Integer shift for sampling a in b's coordinates, plus residual error."""
    # Only a sparse central patch is searched. Avoid the HUD and extreme edges.
    q = b[35:150:6, 40:281:6]

    def error(y, x):
        p = a[35+y:150+y:6, 40+x:281+x:6]
        return int(np.abs(p - q).sum(dtype=np.int32))

    err = error(0, 0)
    if err < 2 * q.size:
        return 0, 0, err / q.size
    zero = err
    target = (err, 0, 0)
    # Small motion is common. A zero displacement wins ties.
    for step in (1, 4, 2, 1):
        cy, cx = target[1:]
        for dy in (-step, 0, step):
            for dx in (-step, 0, step):
                if dy or dx:
                    y, x = cy + dy, cx + dx
                    e = error(y, x)
                    if e < target[0]:
                        target = (e, y, x)
        if target[0] < q.size * 2:
            break
    err, y, x = target
    if err > 25 * q.size:
        # A repetitive high-frequency view may have trapped the local search.
        # Search the same 17x17 displacement range on a sparser grid.
        windows = np.lib.stride_tricks.sliding_window_view(a, (17, 17))
        candidates = windows[27:142:12, 32:273:12]
        costs = np.abs(candidates - q[::2, ::2, None, None]).sum((0, 1))
        vy, vx = np.unravel_index(costs.argmin(), costs.shape)
        vy, vx = int(vy) - 8, int(vx) - 8
        fine = error(vy, vx)
        if fine < err:
            err, y, x = fine, vy, vx
    if zero - err < max(.6 * q.size, .07 * zero):
        return 0, 0, zero / q.size
    return y, x, err / q.size


def _sample(a, dy, dx):
    if not dy and not dx:
        return a
    return np.roll(a, (-dy, -dx), (0, 1))


def _envelope(a, op):
    # A single pixel jitter near an edge should not look like a local flash.
    b = a.copy()
    b[:, 1:-1] = op(op(a[:, :-2], a[:, 1:-1]), a[:, 2:])
    b[1:-1] = op(op(b[:-2], b[1:-1]), b[2:])
    return b


class Detector:
    """feed(gray_180x320, monotonic_seconds) -> None or one JSON-ready event."""

    def __init__(self):
        self.frames = deque(maxlen=5)
        self.recent = deque(maxlen=10)
        self.last = -1e10
        self.last_input = -1e10

    def feed(self, gray, t):
        if gray.shape != (180, 320) or gray.dtype != np.uint8:
            raise ValueError("Detector expects uint8 luma, shape (180, 320)")
        t = float(t)
        if not np.isfinite(t):
            raise ValueError("Non-finite timestamp")
        if t <= self.last_input or t - self.last_input > .20:
            self.frames.clear()
            self.recent.clear()
            self.last = -1e10
        self.last_input = t
        g = gray.astype(np.int16)
        y = x = 0
        if self.frames:
            a = self.frames[-1][0]
            if np.array_equal(a, g):
                # Preserve the onset time, but never bridge a long still image.
                if t - self.frames[-1][1] > .18:
                    self.frames.clear()
                    self.recent.clear()
                else:
                    return None
            else:
                y, x, err = _translation(a, g)
                if err > 25:  # hard cut, violent pan, load screen
                    self.frames.clear()
                    self.recent.clear()
                    y = x = 0
        self.frames.append((g, t, y, x))
        if len(self.frames) < 3:
            return None
        a, b, c = list(self.frames)[-3:]
        if c[1] - a[1] > .28:
            return None
        # The middle sample is the suspected fault, so wait for the recovery.
        left = _sample(a[0], b[2], b[3])
        right = _sample(c[0], -c[2], -c[3])
        hit = self._inspect(left, b[0], right, b[1], 1)
        if hit or len(self.frames) < 5:
            return hit
        # Also recognize a two-frame excursion, even with imperfect duplicates.
        d, e = self.frames[0], self.frames[1]
        if c[1] - d[1] > .30 or e[1] < self.last:
            return None
        if max(abs(j) for f in (e, a, b, c) for j in f[2:]) > 4:
            return None
        left = _sample(d[0], e[2] + a[2], e[3] + a[3])
        right = _sample(c[0], -b[2] - c[2], -b[3] - c[3])
        return self._inspect(left, a[0], right, a[1], 2)

    def _inspect(self, left, mid, right, t, lag):
        # A-B-A: B must leave the range spanned by the aligned endpoints.
        lo = np.minimum(left, right)
        hi = np.maximum(left, right)
        raw = np.maximum(lo - mid, mid - hi)
        guard = (hi - lo) <= 11
        if np.count_nonzero((raw > 10) & guard) < 8:
            return None
        # Compare against a 3x3 neighbourhood to suppress scrolling textures.
        diff = np.maximum(_envelope(lo, np.minimum) - mid,
                          mid - _envelope(hi, np.maximum))
        active = (diff > 10) & guard
        # If both endpoints match, a texture swapping between two patterns
        # may be confined to their original luminance envelope.
        same = _tiles(hi - lo) < 190
        raw_a = self.frames[-1 - 2*lag][0]
        raw_c = self.frames[-1][0]
        moving = left is not raw_a or right is not raw_c
        if moving:
            # During a smooth pan, screen resampling can alternate bright and
            # dark pixels along a detailed edge with nearly zero net change.
            # Do not let those pixels bypass the spatial guard via "same".
            signed = _tiles((mid * 2 - left - right) * guard)
            same &= np.abs(signed) > 1000
        beyond = _tiles(active)
        detail = _tiles((raw >= 20) & guard)
        pixels = np.maximum(beyond, np.where(same, detail, 0))
        strong = np.maximum(_tiles((diff >= 19) & guard),
                            np.where(same, detail, 0))
        if np.count_nonzero(pixels > 15) > 102:
            self.recent.clear()
            return None  # global exposure change
        pixels[:3] = 0
        pixels[:6, :5] = 0
        pixels[12:, 25:] = 0
        pixels[-1] = 0
        pixels[:, (0, -1)] = 0
        strong = np.minimum(strong, pixels)
        hot = pixels >= 10
        if lag == 1:
            self.recent.append((t, hot))
        if not hot.any():
            return None
        repeats = sum((h.astype(np.int16) for stamp, h in self.recent
                       if 0 <= t - stamp <= .45), np.zeros_like(pixels))
        repeated = hot & (repeats >= 3)
        once = (strong >= 28) | (pixels >= 58)
        valid = repeated | once
        if not valid.any():
            return None
        # Fast isolated sprites can clear one tile in a single frame. If the
        # A and C surroundings keep changing, this is likely an occlusion.
        changed = _tiles((hi - lo) > 16)
        side = 2 * lag + 1
        neighborhood = np.lib.stride_tricks.sliding_window_view(
            np.pad(changed, lag), (side, side)).sum((2, 3))
        valid &= neighborhood < (150 if lag == 1 else 250)
        if not valid.any():
            return None
        # Parallax: the estimated scene motion may shift a static/differently
        # moving object. Reject a near-identical local match in either native
        # endpoint within two pixels, before choosing the strongest tile.
        if moving:
            for iy, ix in zip(*np.nonzero(valid)):
                y, x = int(iy) * 10, int(ix) * 10
                tile = mid[y:y+10, x:x+10]
                for end in (raw_a, raw_c):
                    region = end[y-2:y+12, x-2:x+12]
                    patches = np.lib.stride_tricks.sliding_window_view(region, (10, 10))
                    misses = (np.abs(patches - tile) > 10).sum((2, 3))
                    if misses.min() < 7:
                        valid[iy, ix] = False
                        break
            if not valid.any():
                return None
        # Select the strongest tile then expand to adjacent affected tiles.
        strength = pixels + strong + np.minimum(repeats, 6) * 8
        iy, ix = np.unravel_index(np.argmax(strength * valid), valid.shape)
        y, x = int(iy), int(ix)
        rep = int(repeats[y, x])
        kind = 'shimmer' if repeated[y, x] else 'flash'
        if t - self.last < (.09 if kind == 'shimmer' else .05):
            return None
        self.last = t
        yy, xx = np.nonzero(hot[max(y-2, 0):y+3, max(x-2, 0):x+3])
        y0, x0 = max(y-2, 0) + int(yy.min()), max(x-2, 0) + int(xx.min())
        h, w = int(np.ptp(yy)) + 1, int(np.ptp(xx)) + 1
        score = min(1., .17 + float(strength[y, x]) / 245 + .08 * min(rep, 3))
        return dict(t=float(t), box=[x0*10, y0*10, w*10, h*10],
                    score=round(score, 3), kind=kind,
                    detail=f"tile={x},{y} changed={int(pixels[y,x])}/100 "
                           f"strong={int(strong[y,x])} repeats={rep} lag={lag}")
