"""The picture of blood: 4 x 4 splashes, pools, drips and prints in one texture (run it alone: python blood.py).

Red = how early a spot is covered: the game lets a splash or a pool grow by moving the limit (see AGore).
Green = how thick the blood lies there. Cells, from the top left: 0-5 round splashes, 6-9 splashes that flew to the right,
10-11 pools, 12-13 drips running down, 14 print of a left shoe (toes up), 15 smear.
"""
import os

import numpy as np
from PIL import Image

CELL = 256
rng = np.random.default_rng(7)


def noise(shape, scale, seed):
    from scipy import ndimage
    r = np.random.default_rng(seed)
    n = ndimage.gaussian_filter(r.standard_normal((shape, shape)), scale, mode="wrap")
    return n / n.std()


g = (np.arange(CELL) + 0.5) / CELL * 2 - 1
X, Y = np.meshgrid(g, g)


def blob(cx, cy, rx, ry=None, angle=0.0):
    ry = rx if ry is None else ry
    c, s = np.cos(angle), np.sin(angle)
    u, v = (X - cx) * c + (Y - cy) * s, -(X - cx) * s + (Y - cy) * c
    return 1 - np.hypot(u / rx, v / ry)


def splash(i, flying=False):
    r = np.random.default_rng(100 + i)
    a = np.arctan2(Y, X)
    if flying:
        d = blob(-0.45, 0, 0.36, 0.24)
        for _ in range(46):
            t = r.uniform(0, 1) ** 0.7
            size = r.uniform(0.015, 0.06) * (1.2 - 0.7 * t)
            x, spread = -0.4 + 1.25 * t, 0.12 + 0.5 * t
            y = r.uniform(-1, 1) * spread
            d = np.maximum(d, 0.75 * blob(x, y, size * r.uniform(2, 5), size, np.arctan2(y, x + 0.75)))
    else:
        rays = sum(r.uniform(0.3, 1) * np.cos(k * a + r.uniform(0, 6.3)) for k in (3, 5, 7, 11, 17)) * 0.09
        d = 1 - np.hypot(X, Y) / (0.42 + rays + 0.03 * noise(CELL, 9, i))
        for _ in range(60):
            b, dist = r.uniform(0, 6.283), r.uniform(0.3, 0.92)
            size = r.uniform(0.012, 0.055) * (1.25 - dist)  + 0.006
            d = np.maximum(d, 0.7 * blob(dist * np.cos(b), dist * np.sin(b), size * r.uniform(1, 3.4), size, b))
    return d


def pool(i):
    return 1 - np.hypot(X, Y) / (0.80 + 0.055 * noise(CELL, 34, 300 + i) + 0.02 * noise(CELL, 12, 310 + i))


def drips(i):
    r = np.random.default_rng(500 + i)
    d = blob(0, -0.72, 0.55, 0.22) + 0.05 * noise(CELL, 9, 40 + i)
    for x in np.linspace(-0.42, 0.42, 6) + r.uniform(-0.05, 0.05, 6):
        end = r.uniform(-0.1, 0.92)
        wide = r.uniform(0.022, 0.045)
        way = x + 0.02 * np.sin(Y * 5 + x * 9)
        along = np.clip((Y + 0.75) / (end + 0.75), 0, None)
        line = (1 - np.abs(X - way) / wide) * (Y > -0.75) * (Y < end) * 0.9
        d = np.maximum(d, np.where(line > 0, np.minimum(line + 0.2, 1) * (1 - 0.85 * along), 0))   # runs down slowly
        d = np.maximum(d, 0.25 * blob(way, end, wide * 1.5, wide * 2.4))
    return d


def shoe():
    d = np.maximum(blob(0.02, -0.40, 0.36, 0.50), blob(-0.02, 0.62, 0.27, 0.30))
    d = np.maximum(d, blob(0.05, 0.15, 0.20, 0.52))
    tread = np.sin(Y * 38 + np.abs(X) * 14) > -0.35
    worn = noise(CELL, 7, 77) * 0.13
    return np.where(tread & (np.abs(Y - 0.22) > 0.07) & (d > 0.06), np.clip(d * 2.2, 0, 1) * 0.8 + worn, 0)


def smear():
    streaks = np.random.default_rng(9).standard_normal(CELL)
    streaks = np.convolve(streaks, np.ones(7) / 7, "same")[:, None] * 0.9
    return (1 - np.abs(Y) / 0.62) * (1 - np.abs(X) ** 5) + streaks * (0.25 + 0.3 * (X + 1)) - 0.18 * (X + 1)


cells = [splash(i) for i in range(6)] + [splash(6 + i, True) for i in range(4)] + [pool(0), pool(1), drips(0), drips(1), shoe(), smear()]
img = np.zeros((4 * CELL, 4 * CELL, 3), np.uint8)
for i, d in enumerate(cells):
    edge = np.clip(np.minimum(1 - np.abs(X), 1 - np.abs(Y)) * 14, 0, 1)
    d = np.clip(d, 0, 1) ** 0.6 * edge
    thick = np.clip(0.55 + 0.5 * d + 0.10 * noise(CELL, 5, 900 + i), 0, 1)
    y, x = divmod(i, 4)
    img[y * CELL:(y + 1) * CELL, x * CELL:(x + 1) * CELL] = np.stack([d * 255, thick * 255, 0 * d], -1).astype(np.uint8)
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art", "Textures", "T_Blood.jpg")
Image.fromarray(img).save(out, quality=92, subsampling=0)
