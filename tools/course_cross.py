"""Transverse geometry on the four independent, 3500 mm wide course charts.

The harmonic only locates likely crests. All height and turning measurements
use samples from the mesh. No reference material, wrap or fitted height is
substituted at the two ends of the chart.
"""
import numpy as np


def _row(z):
    # Exclude pinned edges. Fit a shared transverse phase to the body of
    # one course. Symmetry makes the two detrended quadratures orthogonal.
    x = (np.arange(128) - 63.5) / 128
    interior = slice(4, -4)
    u = x[interior]

    def residual(a):
        return (a - a.mean(axis=-1, keepdims=True)
                - u * (a*u).sum(axis=-1, keepdims=True) / (u*u).sum())

    body = residual(z[interior].T)
    mean = body.mean(axis=0)
    k = np.linspace(3., 4., 17)
    angle = 2*np.pi*k[:, None]*u
    c, s = residual(np.cos(angle)), residual(np.sin(angle))
    a = (c*mean).sum(axis=1)/(c*c).sum(axis=1)
    b = (s*mean).sum(axis=1)/(s*s).sum(axis=1)
    fit = ((a[:, None]*c+b[:, None]*s)**2).mean(axis=1)
    j = fit.argmax()
    cycles = k[j]
    wave = np.hypot(a[j], b[j])

    # Fourth difference / 16 has unit gain at Nyquist and <0.0001 gain
    # for 3-4 waves across 128 samples. Its RMS is in millimetres.
    hf = np.diff(z, n=4, axis=0)[2:-2]/16
    ripple = np.sqrt(np.mean(hf*hf))
    if wave < 1.e-8:
        return dict(cycles=0., crests=0, wave_mm=0., coherent_fraction=0.,
                    ripple_mm=float(ripple), crown_mm=0., bend_deg=0., round_fraction=0.)

    # A complete crest needs both shoulders. Only use its inner half-wave
    # so a pair of deep, narrow grooves cannot make a flat top look round.
    crest = (np.arange(-3, 4)+np.arctan2(b[j], a[j])/(2*np.pi))/cycles
    q = crest[:, None] + np.arange(-2, 3)/(8*cycles)
    q = q[(q[:, 0] >= u[0]) & (q[:, -1] <= u[-1])]
    # A short binomial kernel reduces single-sample serrations. The
    # measured curvature is deliberately not inferred from the sinusoid.
    smooth = (z[:-4]+4*z[1:-3]+6*z[2:-2]+4*z[3:-1]+z[4:])/16
    p = 128*q+63.5-2
    i = p.astype(int)
    f = (p-i)[..., None]
    left, lmid, top, rmid, right = ((1-f)*smooth[i]+f*smooth[i+1]).swapaxes(0, 1)
    dl, dr = top-left, top-right
    rise = .5*(dl+dr)
    inner = top-.5*(lmid+rmid)
    span = 3500/(4*cycles)
    turn = np.degrees(np.arctan(dl/span)+np.arctan(dr/span))
    # Parabolic and cosine shoulders give inner/rise = .25 and .293.
    # A flat cap gives 0 and a sharp triangle gives .5. The 1 mm floor
    # is an explicit reporting threshold, not a visibility threshold.
    rounded = ((rise >= 1.) & (dl > 0) & (dr > 0) & (top > lmid) & (top > rmid)
               & (inner >= .10*rise) & (inner <= .45*rise))
    return dict(cycles=float(cycles), crests=len(q), wave_mm=float(wave),
                coherent_fraction=float(min(1., fit[j]/np.mean(body*body))),
                ripple_mm=float(ripple), crown_mm=float(np.median(rise)),
                bend_deg=float(np.median(turn)), round_fraction=float(rounded.mean()))


def cross(z):
    """Return JSON-ready per-phase diagnostics and equally weighted summaries.

    z is course_view.field(...)[0] in mm. T=.16 to .64 spans the shoulder
    and bed within each row. Neither the shifted diagonal nor the different
    lateral offset in --other requires a preselected crest position.
    """
    a = np.asarray(z, dtype=np.float64)
    if a.shape != (512, 257) or not np.isfinite(a).all():
        raise ValueError('Expected finite 512 x 257 roof samples in millimetres')
    phases = [_row(part[:, 160:257]) for part in a.reshape(4, 128, 257)]
    keys = ('wave_mm', 'coherent_fraction', 'crown_mm', 'bend_deg', 'round_fraction')
    result = {key: sum(r[key] for r in phases)/4 for key in keys}
    result['ripple_mm'] = float(np.sqrt(sum(r['ripple_mm']**2 for r in phases)/4))
    return dict(result, phases=phases)


if __name__ == '__main__':
    # Small analytic sections only. No local heightmap or capture is read.
    x = np.arange(128)[:, None]/128
    for k in (3., 3.5, 4.):
        z = 12.+5*np.cos(2*np.pi*k*x+.35)+np.arange(3)
        r = _row(z)
        assert r['cycles'] == k and abs(r['wave_mm']-5.) < 1.e-8
        assert 4.8 < r['crown_mm'] < 5.1 and r['round_fraction'] == 1.
        assert r['ripple_mm'] < .001 and r['bend_deg'] > 0.
        noisy = _row(z+(-1.)**np.arange(128)[:, None])
        assert .99 < noisy['ripple_mm'] < 1.01
        assert abs(noisy['crown_mm']-r['crown_mm']) < .2
        assert _row(np.minimum(z, 12.+np.arange(3)))['round_fraction'] == 0.
    for z in (x*0+12., 3.+x*12):
        r = _row(z)
        assert not any(r[t] for t in ('crown_mm', 'round_fraction', 'bend_deg', 'wave_mm'))
    assert cross(np.broadcast_to(5., (512, 257)))['round_fraction'] == 0.
