"""Hats and glasses for Hasan. In the space of his model (hasan.py), so the game only has to move them along with his head."""
import numpy as np

import sdf
from hasan import HEAD_PIVOT, HEAD_SCALE, scaled, skull
from lowpoly import Model
from sdf import V, carve, ellipsoid, join, mirror, noise


def place(p):
    p = np.asarray(p, float)
    return tuple(HEAD_PIVOT + (p - HEAD_PIVOT) * HEAD_SCALE)


def sculpt(m, shape, lo, hi, step, count, color):
    """One colour, melted together. The shape is in the big space of the head"""
    v, f = sdf.mesh(scaled(shape), lo, hi, step, count)
    m.add([tuple(p) for p in v], [tuple(int(i) for i in t) for t in f], color, smooth=True, closed=False)


def around(turn, h, rx, ry, back, x=-1.0):
    """A place on a ring around the head. h: above the edge of the hat, back: how much deeper it sits in the neck"""
    px = x + rx * np.cos(turn)
    return place((px, ry * np.sin(turn), 172.2 + back * px + h))


def turned(m, profile, back, n=40, x=-1.0, ribs=0, depth=0.0, cap0=False, cap1=True):
    """profile: (height, half length, half width, colour from here up). Clean lines between the colours"""
    rings = []
    for h, rx, ry, _ in profile:
        ring = []
        for i in range(n):
            turn = 2 * np.pi * i / n
            grow = depth * np.cos(turn * ribs) * min(1.0, rx / 6) if ribs else 0.0
            ring.append(around(turn, h, rx + grow, ry + grow, back, x))
        rings.append(ring)
    m.loft(rings, lambda r, s_: profile[r][3], smooth=True, cap0=cap0, cap1=cap1)


def dome(low, high, rx, ry, color, steps=6):
    """The upper end of a profile: a quarter of an ellipse"""
    out = []
    for i in range(1, steps + 1):
        a = np.pi / 2 * i / steps
        out.append((low + (high - low) * np.sin(a), max(0.25, rx * np.cos(a)), max(0.25, ry * np.cos(a)), color))
    return out


BOX = (-16, -14, 162), (22, 14, 184)


def rim(p, back=0.13):
    """>0 above the edge of a hat: deep in the neck, higher on the forehead"""
    return p[..., 2] - 172.2 - back * p[..., 0]


def cap():
    m = Model("HatCap")
    blue, red = "#20386b", "#c8372d"

    def crown(p):
        q = mirror(p)
        d = np.maximum(skull(q) - 1.75, -rim(p))
        return np.maximum(join(d, ellipsoid(q, (-1.0, 0, 176.0), (10.8, 8.9, 7.6)), 2), -rim(p))

    def visor(p):
        q = mirror(p)
        top = 173.9 - 0.045 * q[..., 1] ** 2 - 0.10 * (p[..., 0] - 9)
        plate = np.maximum(np.abs(p[..., 2] - top) - 0.34, np.hypot((p[..., 0] - 8.0) / 10.2, q[..., 1] / 8.1) * 8.1 - 8.1)
        return np.maximum(plate, 6.0 - p[..., 0])
    sculpt(m, crown, *BOX, 0.4, 1500, blue)
    sculpt(m, visor, (3, -10, 168), (20, 10, 180), 0.24, 1100, red)
    sculpt(m, lambda p: ellipsoid(p, (-1.0, 0, 184.0), (1.0, 1.0, 0.7)), (-4, -3, 177), (2, 3, 184), 0.2, 80, red)
    # the badge of the garage follows the forehead of the cap
    for size, color, lift in ((2.9, "#d6a53a", 0.22), (2.4, "#f0ede4", 0.34)):
        disc = []
        for i in range(20):
            y, z = size * np.cos(np.pi * i / 10), 178.4 + size * np.sin(np.pi * i / 10)
            x = 11.0
            for _ in range(30):
                x -= float(crown(np.array([[x, y, z]]))[0]) * 0.8
            disc.append(place((x + lift, y, z)))
        mid = np.mean(disc, axis=0) + V(0.3, 0, 0.1)
        for i in range(20):
            m.quad([tuple(mid), disc[i], disc[(i + 1) % 20]], color, (1, 0, 0.4))
    for a, b, w in (((-1.3, 177.5), (1.3, 179.3), .55), ((-1.75, 177.2), (-1.1, 177.7), 1.0), ((1.1, 179.1), (1.75, 179.6), 1.0)):
        m.beam(*[place((9.86 - 0.02 * y * y - 0.42 * (z - 178.4), y, z)) for y, z in (a, b)], 0.25, w, blue, up=(0, -0.6, 1))
    return m


def beanie():
    m = Model("HatBeanie")
    red, white = "#b3262c", "#f0ede4"
    fold = [(-1.4, 10.6, 9.2, white), (-1.2, 11.3, 9.9, white), (2.4, 11.5, 10.1, white), (2.9, 11.1, 9.7, white), (3.0, 10.7, 9.3, red)]
    body = [(5.2, 10.6, 9.2, white), (7.2, 10.1, 8.8, red)]
    turned(m, fold + body + dome(7.2, 14.4, 10.1, 8.8, red, 7), 0.17, 72, -1.3, ribs=24, depth=0.16)

    def pompom(p):
        return ellipsoid(p, (-3.6, 0, 187.2), (2.8, 2.8, 2.6)) - 0.7 * noise(p, 1.0, 5, 1)
    sculpt(m, pompom, (-8, -5, 179), (3, 5, 188), 0.26, 700, white)
    return m


def bucket():
    m = Model("HatBucket")
    green, band = "#666b3e", "#33361f"
    turned(m, [(-3.6, 15.6, 14.0, "#565a33"), (-3.3, 15.9, 14.3, green), (-1.5, 13.2, 11.6, green), (0.2, 10.9, 9.5, band), (1.9, 10.7, 9.3, green), (8.0, 9.5, 8.2, green), (8.8, 9.0, 7.7, green), (9.0, 8.0, 6.8, green)], 0.10, 40)
    turned(m, [(0.1, 10.4, 9.0, "#3c3f24"), (-3.6, 15.6, 14.0, "#3c3f24")], 0.10, 40, cap1=False)
    return m


def cowboy():
    m = Model("HatCowboy")
    leather, band = "#7d5733", "#2a1c12"

    def crown(p):
        q = mirror(p)
        h = rim(p, 0.06)
        x, y = p[..., 0] + 1.0, q[..., 1]
        d = np.maximum(np.hypot(x / 1.2, y) - (9.7 - 0.16 * h), np.maximum(h - 11.0 - 0.05 * x, -h))
        d = carve(d, ellipsoid(q, (-1.0, 0, 185.4), (12.0, 2.6, 3.2)), 1.6)
        return carve(d, ellipsoid(q, (9.5, 5.6, 181.5), (4.0, 2.2, 4.5)), 1.6)

    def brim(p):
        h = rim(p, 0.06)
        x, y = p[..., 0] + 1.0, np.abs(p[..., 1])
        out = np.hypot(x / 1.32, y)
        lift = 0.052 * np.maximum(y - 7, 0) ** 2 - 0.018 * np.maximum(np.abs(x) - 9, 0) ** 2
        return np.maximum(np.abs(h - lift) - 0.40, np.maximum(out - 16.8, 8.0 - out))
    sculpt(m, crown, (-16, -14, 162), (14, 14, 186), 0.42, 1300, leather)
    sculpt(m, brim, (-24, -19, 160), (24, 19, 182), 0.34, 2400, leather)
    turned(m, [(0.3, 11.9, 9.95, band), (2.7, 11.45, 9.6, band)], 0.06, 40, cap1=False)
    m.rbox(place((10.95, 0, 174.4)), (0.7, 3.2, 2.3), "#c9ccd0", 0.3)
    m.rbox(place((11.3, 0, 174.4)), (0.6, 1.5, 1.1), band, 0.2)
    return m


def herdsman():
    """The little round cap of the Alps, black velvet with a ribbon of flowers"""
    m = Model("HatHerdsman")

    def at(turn, h, grow=0.0):
        out = 1.0 if h < 4.4 else np.sqrt(max(0.0, 1 - ((h - 4.4) / 4.4) ** 2)) * 0.98
        x, y = -2.0 + (10.35 * out + grow) * np.cos(turn), (8.95 * out + grow) * np.sin(turn)
        return place((x, y, 174.4 + 0.24 * x + h))

    n = 30
    heights = [(0, "#c0282c"), (0.7, "#17171a"), (3.7, "#c0282c"), (4.4, "#17171a"), (5.8, "#17171a"), (7.2, "#17171a"), (8.2, "#17171a"), (8.75, "#17171a")]
    rings = [[at(2 * np.pi * i / n, h) for i in range(n)] for h, _ in heights]
    m.loft(rings, lambda r, s_: heights[r][1], smooth=True, cap0=False)
    for k in range(11):             # an edelweiss, and again, and again
        turn = 2 * np.pi * (k + 0.5) / 11
        out = V(np.cos(turn), np.sin(turn), 0)
        star = [at(turn + (0.085 if i % 2 == 0 else 0.045) * 1.25 * np.cos(np.pi * i / 6), 2.2 + (1.3 if i % 2 == 0 else 0.7) * np.sin(np.pi * i / 6), 0.14) for i in range(12)]
        m.quad(star, "#f3f1ea", tuple(out))
        m.quad([at(turn + 0.035 * np.cos(np.pi * i / 3), 2.2 + 0.36 * np.sin(np.pi * i / 3), 0.2) for i in range(6)], "#e0b32c", tuple(out))
    return m


# ---------------------------------------------------------------- glasses
def bow(y):
    """How far in front of the face a lens is"""
    return 10.55 - 0.052 * y ** 2


def frame(m, outline, frame_color, lens_color, thick=0.32, lens=True):
    """outline: (y, z) of the left lens, all around"""
    for s in (1, -1):
        ring = [place((bow(y), s * y, z)) for y, z in outline]
        for a, b in zip(ring, ring[1:] + ring[:1]):
            m.beam(a, b, thick, thick, frame_color, up=(1, 0, 0.2))
        if lens:
            m.quad([place((bow(y) + 0.02, s * y, z)) for y, z in outline], lens_color, (1, 0, 0))
        outer = max(outline, key=lambda q: q[0])
        path = [(bow(outer[0]), outer[0], outer[1]), (7.9, 7.1, 169.0), (3.6, 8.35, 169.0), (-1.4, 8.75, 169.1), (-3.0, 8.5, 167.0)]
        path = [place((x, s * y, z)) for x, y, z in path]
        for a, b in zip(path, path[1:]):
            m.beam(a, b, thick, thick * 1.5, frame_color)
    inner = min(outline, key=lambda q: q[0] - 0.1 * q[1])
    m.beam(place((bow(inner[0]), inner[0], inner[1])), place((bow(0) + 0.3, 0, inner[1] + 0.25)), thick, thick * 1.4, frame_color)
    m.beam(place((bow(inner[0]), -inner[0], inner[1])), place((bow(0) + 0.3, 0, inner[1] + 0.25)), thick, thick * 1.4, frame_color)


def sunglasses():
    m = Model("GlassesSun")
    frame(m, [(0.95, 169.3), (1.4, 169.75), (5.3, 169.95), (6.15, 169.4), (5.95, 167.4), (5.0, 166.2), (2.6, 166.1), (1.4, 167.2)], "#141416", "#0d0e10", 0.42)
    return m


def hearts():
    m = Model("GlassesHeart")
    out = []
    for i in range(16):
        t = 2 * np.pi * i / 16
        out.append((3.5 + 2.65 * np.sin(t) ** 3, 168.05 + 0.165 * (13 * np.cos(t) - 5 * np.cos(2 * t) - 2 * np.cos(3 * t) - np.cos(4 * t))))
    frame(m, out, "#e8327c", "#8c1746", 0.42)
    return m


def goggles():
    """From the workshop. Nobody has ever seen them clean"""
    m = Model("GlassesGoggles")
    out = [(0.55, 168.4), (1.0, 169.9), (3.4, 170.4), (6.0, 169.9), (6.9, 168.4), (6.2, 166.3), (3.4, 165.6), (1.3, 166.3)]
    frame(m, out, "#d98a1e", "#56665c", 0.75)
    strap = []
    for i in range(15):
        a = np.pi * (0.27 + 1.46 * i / 14)
        strap.append(place((-1.3 + 11.1 * np.cos(a), 9.35 * np.sin(a), 169.0 + 1.2 * np.exp(-((i - 7) / 4) ** 2))))
    for a, b in zip(strap, strap[1:]):
        m.beam(a, b, 0.35, 1.7, "#1c1c1f")
    return m


def build_all():
    return [cap(), beanie(), bucket(), cowboy(), herdsman(), sunglasses(), hearts(), goggles()]
