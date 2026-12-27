/* RT0 pixel history for the single render thread. Include after O, Dev and
   px_result. Call pix_begin once per selected frame, bracket only the final
   O.Draw* call, and pix_end before O.Present. Call pix_reset before O.Reset.

   Up to 128 attempts/frame, including failed attempts. No Set*, extra draws,
   resource locks on game surfaces or per-draw readbacks. An 8x8 source tile
   maps 1:1 into a private, single-sample 128x128 atlas. MSAA uses a partial
   resolve; a driver refusing this operation returns an error, never a fake
   "no change". Do not fall back to resolving the whole render target.

   On success changed counts pixels with a nonzero RGB delta. maxDelta is the
   largest absolute difference of one channel in the tile. x,y are coordinates
   in RT0 of the strongest pixel (nearest to the requested point on ties).
   Colors are 0xffRRGGBB, alpha ignored. A zero delta reports the requested
   point. On failure all color/delta fields are zero; see status below.
   The caller owns frame count, draw selection and output buffering. */
#ifndef ACB_WATCH_PIXELS_H
#define ACB_WATCH_PIXELS_H

/* Other nonzero statuses are the HRESULT returned by D3D9. */
#define PX_UNSUPPORTED  0xe9a10001u  /* RT is not A8R8G8B8 or X8R8G8B8 */
#define PX_MISMATCH     0xe9a10002u  /* RT format differs from frame atlas */
#define PX_BAD_SIZE     0xe9a10003u  /* width or height outside 8..65535 */
#define PX_UNPAIRED     0xe9a10004u  /* no matching pix_after */
#define PX_ABORTED      0xe9a10005u  /* reset or next frame before pix_end */
#define PX_DEVICE       0xe9a10006u  /* device changed during capture */
#define PX_BAD_BUFFER   0xe9a10007u  /* missing object or invalid pitch */

typedef struct {
    DWORD draw, rt, w, h, fmt, status;
    DWORD x, y, changed, delta, before, after;
    RECT tile;
} PixSample;

static struct {
    Dev *device;                       /* borrowed, valid only during frame */
    IDirect3DSurface9 *atlas, *source;
    DWORD frameId, x, y, fmt, cap, count, completed, allocError;
    PixSample samples[128];
} pixState;

static void pix_drop_source(void) {
    if (pixState.source) {
        IDirect3DSurface9_Release(pixState.source);
        pixState.source = 0;
    }
}

static void pix_finish(DWORD error) {
    pix_drop_source();
    if (pixState.atlas) IDirect3DSurface9_Release(pixState.atlas);
    pixState.atlas = 0;
    pixState.device = 0;
    for (DWORD i = 0; i < pixState.count; ++i) {
        PixSample *p = &pixState.samples[i];
        DWORD status = p->status ? p->status : error;
        px_result(pixState.frameId, p->draw, p->rt, p->w, p->h, p->fmt, status,
                  status ? 0 : p->changed, status ? 0 : p->delta,
                  status ? 0 : p->before, status ? 0 : p->after, p->x, p->y);
    }
    pixState.count = 0;
}

static void pix_reset(void) {
    if (pixState.device) pix_finish(PX_ABORTED);
}

static void pix_begin(Dev *d, DWORD frameId, DWORD x, DWORD y, DWORD format, DWORD cap) {
    pix_reset();
    if (!d || !cap) return;
    pixState.device = d;
    pixState.frameId = frameId;
    pixState.x = x > 65535 ? 65535 : x;
    pixState.y = y > 65535 ? 65535 : y;
    pixState.fmt = format;
    pixState.cap = cap > 128 ? 128 : cap;
    pixState.completed = pixState.allocError = 0;
}

static LONG pix_origin(DWORD center, DWORD size) {
    DWORD left = center < 4 ? 0 : center - 4;
    return (LONG)(left + 8 > size ? size - 8 : left);
}

static DWORD pix_copy(Dev *d, DWORD index, DWORD after) {
    LONG x = (LONG)((index % 8) * 16 + after * 8);
    LONG y = (LONG)((index / 8) * 8);
    RECT dst = {x, y, x + 8, y + 8};
    HRESULT hr = O.StretchRect((void *)d, pixState.source,
                               &pixState.samples[index].tile,
                               pixState.atlas, &dst, D3DTEXF_NONE);
    return FAILED(hr) ? (DWORD)hr : 0;
}

static void pix_before(Dev *d, DWORD drawId) {
    if (!pixState.device) return;
    pix_drop_source();                 /* unfinished pair stays PX_UNPAIRED */
    if (pixState.count >= pixState.cap) return;
    DWORD index = pixState.count++;
    PixSample *p = &pixState.samples[index];
    memset(p, 0, sizeof *p);
    p->draw = drawId;
    if (d != pixState.device) { p->status = PX_DEVICE; return; }
    IDirect3DSurface9 *src = 0;
    HRESULT hr = O.GetRenderTarget((void *)d, 0, &src);
    if (FAILED(hr) || !src) {
        p->status = FAILED(hr) ? (DWORD)hr : PX_BAD_BUFFER;
        return;
    }
    pixState.source = src;
    p->rt = (DWORD)(UINT_PTR)src;
    D3DSURFACE_DESC info;
    hr = IDirect3DSurface9_GetDesc(src, &info);
    if (FAILED(hr)) { p->status = (DWORD)hr; goto fail; }
    p->w = info.Width;
    p->h = info.Height;
    p->fmt = (DWORD)info.Format;
    if (p->w < 8 || p->h < 8 || p->w > 65535 || p->h > 65535) {
        p->status = PX_BAD_SIZE; goto fail;
    }
    p->x = (pixState.x * (p->w - 1) + 32767) / 65535;
    p->y = (pixState.y * (p->h - 1) + 32767) / 65535;
    p->tile.left = pix_origin(p->x, p->w);
    p->tile.top = pix_origin(p->y, p->h);
    p->tile.right = p->tile.left + 8;
    p->tile.bottom = p->tile.top + 8;
    if (info.Format != D3DFMT_A8R8G8B8 && info.Format != D3DFMT_X8R8G8B8) {
        p->status = PX_UNSUPPORTED; goto fail;
    }
    if (!pixState.fmt) pixState.fmt = p->fmt;
    if (p->fmt != pixState.fmt) { p->status = PX_MISMATCH; goto fail; }
    if (!pixState.atlas && !pixState.allocError) {
        hr = O.CreateRenderTarget((void *)d, 128, 128, info.Format,
            D3DMULTISAMPLE_NONE, 0, FALSE, &pixState.atlas, 0);
        if (FAILED(hr) || !pixState.atlas)
            pixState.allocError = FAILED(hr) ? (DWORD)hr : PX_BAD_BUFFER;
    }
    if (pixState.allocError) { p->status = pixState.allocError; goto fail; }
    p->status = pix_copy(d, index, 0);
    if (p->status) goto fail;
    p->status = PX_UNPAIRED;
    return;
fail:
    pix_drop_source();
}

static void pix_after(Dev *d) {
    if (!pixState.source) return;
    DWORD index = pixState.count - 1;
    PixSample *p = &pixState.samples[index];
    p->status = d == pixState.device ? pix_copy(d, index, 1) : PX_DEVICE;
    if (!p->status) ++pixState.completed;
    pix_drop_source();
}

static void pix_measure(DWORD index, const D3DLOCKED_RECT *lock) {
    PixSample *p = &pixState.samples[index];
    if (p->status) return;
    DWORD best = 128, cx = p->x, cy = p->y;
    for (DWORD j = 0; j < 8; ++j) {
        const BYTE *row = (const BYTE *)lock->pBits +
            (index / 8 * 8 + j) * (DWORD)lock->Pitch;
        const DWORD *pair = (const DWORD *)row + index % 8 * 16;
        for (DWORD i = 0; i < 8; ++i) {
            DWORD a = pair[i], b = pair[i + 8], delta = 0;
            for (DWORD shift = 0; shift < 24; shift += 8) {
                DWORD u = (a >> shift) & 255, v = (b >> shift) & 255;
                DWORD diff = u > v ? u - v : v - u;
                if (diff > delta) delta = diff;
            }
            if (delta) ++p->changed;
            DWORD x = (DWORD)p->tile.left + i, y = (DWORD)p->tile.top + j;
            int dx = (int)x - (int)cx, dy = (int)y - (int)cy;
            DWORD dist = (DWORD)(dx * dx + dy * dy);
            if (delta > p->delta || (delta == p->delta && dist < best)) {
                best = dist;
                p->delta = delta;
                p->x = x;
                p->y = y;
                p->before = a | 0xff000000u;
                p->after = b | 0xff000000u;
            }
        }
    }
}

static void pix_end(Dev *d) {
    if (!pixState.device) return;
    pix_drop_source();
    if (d != pixState.device) { pix_finish(PX_DEVICE); return; }
    if (!pixState.completed) { pix_finish(0); return; }
    IDirect3DSurface9 *cpu = 0;
    HRESULT hr = O.CreateOffscreenPlainSurface((void *)d, 128, 128,
        (D3DFORMAT)pixState.fmt, D3DPOOL_SYSTEMMEM, &cpu, 0);
    if (FAILED(hr) || !cpu) {
        pix_finish(FAILED(hr) ? (DWORD)hr : PX_BAD_BUFFER);
        return;
    }
    hr = O.GetRenderTargetData((void *)d, pixState.atlas, cpu);
    if (SUCCEEDED(hr)) {
        D3DLOCKED_RECT lock;
        hr = IDirect3DSurface9_LockRect(cpu, &lock, 0, D3DLOCK_READONLY);
        if (SUCCEEDED(hr)) {
            int valid = lock.pBits && lock.Pitch >= 128 * 4;
            if (valid)
                for (DWORD i = 0; i < pixState.count; ++i) pix_measure(i, &lock);
            hr = IDirect3DSurface9_UnlockRect(cpu);
            if (!valid) hr = (HRESULT)PX_BAD_BUFFER;
        }
    }
    IDirect3DSurface9_Release(cpu);
    pix_finish(FAILED(hr) ? (DWORD)hr : 0);
}

#endif
