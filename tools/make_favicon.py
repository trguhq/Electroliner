#!/usr/bin/env python3
"""The page's tab icon: the Electroliner alone, cut out of a render, on a clear background.

    web/favicon.png            32 x 32   the browser tab
    web/favicon-48.png         48 x 48
    web/favicon-192.png        192 x 192 (a home-screen shortcut, a high-density tab strip)
    web/apple-touch-icon.png   180 x 180, on the page's dark colour (iOS shows no transparency), a margin round the train

In each the whole train lies in the square, the nose at the left filling most of it and the cars running away to the right.

The renderer draws opaque pictures, so the cut-out is worked out, not keyed by colour (the livery is green and orange:
any key colour would bite into it). `ELPIC_ALONE` (tools/shot.cpp) draws nothing but the train, with no ground, track,
wire, sky or haze, once on black (K) and once on white (W). A pixel the train covers by the fraction a with colour C shows
K = a C and W = a C + (1 - a), so a = 1 - (W - K) and C = K / a: the true alpha and the true colour of every pixel, the
glass included, with nothing of either backdrop left in it. It draws both again without the glow of the headlight and the
markers. The icon takes its alpha from the pair without the glow and its colour from the pair with it: the headlight
burns, and its halo and its beam are kept only where they lie over the train, not round it.

The renderer has no anti-aliasing: the picture is made large (3072 px square, the train some 1900 px long in it) and scaled
down, which gives the edges their fractions. The scaling is done in linear light on colour premultiplied by alpha, so
that the red stripes on the green average to the colour the eye would mix from them and no dark or light fringe forms
at the outline; then a light unsharp mask on the small sizes, all four channels alike. The two large files are reduced
to a palette of 255 colours with alpha. Nothing is drawn by hand.

    python3 tools/make_favicon.py [WORKDIR]     (WORKDIR: where the four renders are kept, default build/favicon;
                                                 they are rendered with ./build/shot if they are not there)
"""
import os, subprocess, sys
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# The view: a southbound train on the straight of the North Side 'L' between Berwyn and Argyle (third rail: the poles hooked
# down, nothing standing up from the roof), at 9.30 on a June morning, the sun a little south of east and about 45 degrees
# up, on the side we see and on the round of the nose. The eye is 4.6 m ahead of the nose, 3 m to the left of the track's
# centre line and 1.1 m above the rail, looking back along the train at a point 3 m behind the nose: low and close, the
# nose large, the cars running away.
# (Chosen from five views tried, 22 December 2026: see docs/DATA.md.)
VIEW = dict(ELPIC='1', ELPIC_ALONE='1', ELPIC_OUT='icon', ELPIC_S='21800', ELPIC_DIR='-1', ELPIC_HOUR='9.5',
            ELPIC_CAM='-4.6,-3.0,1.1,3.0,0,2.1', SHOT_W='3072', SHOT_H='3072')
PAGE_DARK = (0x10, 0x12, 0x14)     # the page's background (web/index.html)

def to_lin(c): return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
def to_srgb(l): return np.where(l <= 0.0031308, l * 12.92, 1.055 * np.maximum(l, 1e-9) ** (1 / 2.4) - 0.055)

def cutout(stem):
    """The train's colour (linear light, premultiplied by its alpha) and its alpha, from the four pictures of ELPIC_ALONE."""
    L = lambda t: np.asarray(Image.open('%s_%s.png' % (stem, t)).convert('RGB'), np.float64) / 255
    k, w, kb, wb = L('k'), L('w'), L('kb'), L('wb')
    # the difference is the same in all three channels, or the two pictures are not of one scene (to 1/255 for the train;
    # to 4/255 where the glow's layers lie over one another, each blend rounding each channel down on its own)
    for d, tol in ((w - k, 6.5), (wb - kb, 2.5)):
        assert (d.max(axis=2) - d.min(axis=2)).max() <= tol / 255 and d.min() >= -1.5 / 255, 'the black and the white picture disagree'
    aa = np.clip(1 - (w - k).mean(axis=2), 0, 1)       # train and glow
    ab = np.clip(1 - (wb - kb).mean(axis=2), 0, 1)     # the train alone
    col = np.where(aa[..., None] > 1e-6, k / np.maximum(aa, 1e-6)[..., None], 0)     # the true colour of train and glow together
    return (to_lin(np.clip(col, 0, 1)) * ab[..., None]).astype(np.float32), ab.astype(np.float32)

def bbox(a):
    ys, xs = np.nonzero(a > 0.004)
    return int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1

def scaled(P, a, box, size):
    """The square box (x0, y0, side) of the premultiplied picture, scaled to size x size: premultiplied linear RGBA."""
    x0, y0, side = [int(v) for v in box]
    H, W = a.shape
    full = np.zeros((side, side, 4), np.float32)
    sx0, sy0, sx1, sy1 = max(x0, 0), max(y0, 0), min(x0 + side, W), min(y0 + side, H)
    full[sy0 - y0:sy1 - y0, sx0 - x0:sx1 - x0, :3] = P[sy0:sy1, sx0:sx1]
    full[sy0 - y0:sy1 - y0, sx0 - x0:sx1 - x0, 3] = a[sy0:sy1, sx0:sx1]
    out = np.zeros((size, size, 4), np.float32)
    # (the plain average over each icon pixel's area: the exact share of it the train covers, and no ringing, which a
    # sharper filter leaves as a faint ghost of the outline two pixels outside it and as specks of clearness inside)
    for c in range(4): out[..., c] = np.asarray(Image.fromarray(full[..., c], 'F').resize((size, size), Image.BOX))
    return out

def sharpen(q, amount):
    """A light unsharp mask (a 3 x 3 binomial blur), all four premultiplied channels alike."""
    if amount <= 0: return q
    p = np.pad(q, ((1, 1), (1, 1), (0, 0)), mode='edge')
    blur = (p[:-2, :-2] + p[:-2, 2:] + p[2:, :-2] + p[2:, 2:] + 2 * (p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:]) + 4 * p[1:-1, 1:-1]) / 16
    return q + (q - blur) * amount

def to_image(q):
    """Premultiplied linear RGBA floats to an 8-bit sRGB picture with plain (not premultiplied) alpha."""
    q = np.clip(q, 0, 1); a = q[..., 3:4]
    rgb = np.where(a > 1e-4, np.minimum(q[..., :3], a) / np.maximum(a, 1e-4), 0)
    return Image.fromarray((np.concatenate([to_srgb(rgb), a], axis=2) * 255 + 0.5).astype(np.uint8), 'RGBA')

def icon(P, a, box, size, amount=None):
    if amount is None: amount = 0.6 if size <= 32 else 0.45 if size <= 64 else 0.0      # the large sizes are sharp enough as they come
    return to_image(sharpen(scaled(P, a, box, size), amount))

def icon_box(a, inset=0.0):
    """The crop for the icon: the square the whole train just fills from side to side (it is a little longer in the
    picture than it is high), the train in the middle of its height; `inset`: that much of the square clear all round."""
    x0, y0, x1, y1 = bbox(a); w, h = x1 - x0, y1 - y0; side = int(round(max(w, h) / (1 - 2 * inset)))
    return (x0 - (side - w) // 2, y0 - (side - h) // 2, side)

def kmeans(pts, cnt, n, rng, rounds=80):
    """n centres for the points (each counted cnt times): started far apart from one another (k-means++), then moved to
    the mean of the points nearest each until they stay."""
    if len(pts) <= n: return pts.copy()
    cen = [pts[rng.choice(len(pts), p=cnt / cnt.sum())]]; d2 = ((pts - cen[0]) ** 2).sum(axis=1)
    for _ in range(1, n):
        p = d2 * cnt; k = rng.choice(len(pts), p=p / p.sum()); cen.append(pts[k]); d2 = np.minimum(d2, ((pts - pts[k]) ** 2).sum(axis=1))
    cen = np.array(cen, np.float64)
    for _ in range(rounds):
        near = ((pts[:, None, :] - cen[None, :, :]) ** 2).sum(axis=2).argmin(axis=1); moved = 0.0
        for j in range(n):
            m = near == j
            if m.any(): c = (pts[m] * cnt[m, None]).sum(axis=0) / cnt[m].sum(); moved = max(moved, np.abs(c - cen[j]).max()); cen[j] = c
        if moved < 0.02: break
    return cen

def palette(im, colours=255, dither=0.6):
    """The picture with at most `colours` colours, as a palette picture with per-entry alpha: a 192 px icon in a third of
    the bytes. The clear pixels, the part-clear ones of the outline and the solid ones are given their own entries
    (one, up to 40, and the rest), so that what is solid stays wholly solid and what is clear wholly clear. The solid
    pixels are dithered (Floyd and Steinberg's way, six tenths of the error passed on): without it the shading of the
    skirt and of the forehead under the headlight shows steps."""
    px = np.asarray(im.convert('RGBA'), np.float64); h, w, _ = px.shape
    v = np.round(np.concatenate([px[..., :3] * px[..., 3:4] / 255, px[..., 3:4]], axis=2))      # premultiplied
    rng = np.random.default_rng(1950)
    kind = np.where(v[..., 3] == 0, 0, np.where(v[..., 3] == 255, 2, 1)); n_part = min(40, colours // 5)
    cen = np.zeros((0, 4)); first = [0, 0, 0, 0]
    for g, n in ((0, 1), (1, n_part), (2, colours - 1 - n_part)):       # (clear first, solid last: a short tRNS chunk)
        m = kind == g
        if m.any(): u, c = np.unique(v[m], axis=0, return_counts=True); cen = np.concatenate([cen, kmeans(u, c.astype(np.float64), n, rng)])
        first[g + 1] = len(cen)
    idx = np.zeros((h, w), np.uint8); work = v.copy()
    for y in range(h):
        for x in range(w):
            g = kind[y, x]; lo, hi = first[g], first[g + 1]
            k = lo + int(((cen[lo:hi] - work[y, x]) ** 2).sum(axis=1).argmin()); idx[y, x] = k
            if dither > 0 and g == 2:
                e = (work[y, x] - cen[k]) * dither
                for dx, dy, share in ((1, 0, 7 / 16), (-1, 1, 3 / 16), (0, 1, 5 / 16), (1, 1, 1 / 16)):
                    if 0 <= x + dx < w and y + dy < h and kind[y + dy, x + dx] == 2: work[y + dy, x + dx] += e * share
    al = np.clip(np.round(cen[:, 3]), 0, 255)
    rgb = np.where(al[:, None] > 0, np.clip(np.round(cen[:, :3] * 255 / np.maximum(al[:, None], 1)), 0, 255), 0).astype(np.uint8)
    out = Image.fromarray(idx, 'P'); out.putpalette(rgb.reshape(-1).tolist())
    if (al < 255).any(): out.info['transparency'] = bytes(al[:int(np.nonzero(al < 255)[0].max()) + 1].astype(np.uint8).tolist())
    return out

def render(work):
    os.makedirs(work, exist_ok=True)
    if all(os.path.exists(os.path.join(work, 'icon_%s.png' % t)) for t in ('k', 'w', 'kb', 'wb')): return
    subprocess.run([os.path.join(ROOT, 'build', 'shot'), work, 'zzzz'], cwd=ROOT, env=dict(os.environ, **VIEW), check=True)

def touch_icon(P, a, size=180, inset=0.09):
    """For iOS: the train on the page's dark colour, clear of the icon's rounded corners."""
    q = scaled(P, a, icon_box(a, inset), size)
    q[..., :3] += (1 - q[..., 3:4]) * to_lin(np.array(PAGE_DARK) / 255.0); q[..., 3] = 1
    return to_image(q).convert('RGB')

def main():
    work = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'build', 'favicon')
    render(work)
    P, a = cutout(os.path.join(work, 'icon'))
    box = icon_box(a); x0, y0, x1, y1 = bbox(a)
    part = ((a > 0.004) & (a < 0.996)).sum() / max((a > 0.004).sum(), 1)
    print('train %d x %d px in the render, crop %s; %.2f%% of it is glass with nothing behind (part clear)' % (x1 - x0, y1 - y0, box, part * 100))
    web = os.path.join(ROOT, 'web')
    for name, size in (('favicon.png', 32), ('favicon-48.png', 48), ('favicon-192.png', 192)):
        im = icon(P, a, box, size)
        assert im.getpixel((size - 1, 0))[3] == 0 and im.getpixel((size - 1, size - 1))[3] == 0, 'the corners away from the train are not clear'
        assert im.getpixel((size // 3, size // 2))[3] == 255, 'the nose is not solid'
        if size > 64: im = palette(im)
        im.save(os.path.join(web, name), optimize=True)
        print('%s %d x %d, %d bytes' % (name, size, size, os.path.getsize(os.path.join(web, name))))
    im = palette(touch_icon(P, a))
    im.save(os.path.join(web, 'apple-touch-icon.png'), optimize=True)
    print('apple-touch-icon.png 180 x 180, %d bytes' % os.path.getsize(os.path.join(web, 'apple-touch-icon.png')))

if __name__ == '__main__': main()
