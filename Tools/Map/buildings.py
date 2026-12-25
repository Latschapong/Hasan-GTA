"""Step 3: buildings, landmarks and trees.

The real footprints say how dense, how high and how big the houses are at every spot. The game houses are
nearly full size and line the game roads, because real ones shrunk to a third would be doll's houses.
"""
import pickle

import numpy as np
import pyarrow.parquet as pq
from scipy import ndimage
from scipy.spatial import cKDTree

import airport
import roads
import start as home_plan
from regions import AIRPORT_Z, BORDER, BY_KEY, CELL, DATA, N, PAD, REGIONS, RESERVED, TO_REAL, in_airport, in_pad, sample
from terrain import FOREST, GRASS, PARK, SNOW, TOWN, VINEYARD, WORKS

FINE = 1.5                       # grid for "is this spot still free"
M = int((N - 1) * CELL / FINE) + 1
# style: 0 old town, 1 city block, 2 apartment block, 3 house, 4 hall, 5 glass tower, 6 landmark stone, 7 plain, 8 wooden bridge with a roof, 9 Wasserturm
# roof: 0 flat, 1 gable, 2 pyramid
TILE, SLATE, COPPER = 0xA4553B, 0x5A5B60, 0x6F9C86
WALLS = {
    0: [0xE8DCC0, 0xDCC49A, 0xD9B9A0, 0xC9D0C0, 0xEDE6D6, 0xD8A98A],
    1: [0xD8CDB8, 0xC9BDA8, 0xE0D8C8, 0xB9B4AA, 0xD9C3A0],
    2: [0xC9BFA8, 0xB8B4AB, 0xD1B98E, 0xC4C0B8, 0xB9A58D, 0xBCC4C6],
    3: [0xEFE9DC, 0xE6D8BC, 0xD8D8D2, 0xF0E2C8, 0xC8B090],
    4: [0xB9BDC0, 0xA9ADB0, 0xC8C2B4, 0x8E9AA4],
    5: [0x6F8794, 0x7C8F99],
}


def real_houses():
    """What the real footprints look like around every grid point."""
    shape = (N, N)
    cover, tall, count, big = (np.zeros(shape, np.float32) for _ in range(4))
    large = []
    t = np.load(f"{DATA}/terrain.npz")
    for r in REGIONS:
        tab = pq.read_table(f"{DATA}/{r.files}_bld.parquet")
        b = tab["bbox"].combine_chunks()
        x0, x1, y0, y1 = (b.field(k).to_numpy(zero_copy_only=False).astype(float) for k in ("xmin", "xmax", "ymin", "ymax"))
        e, n = TO_REAL.transform((x0 + x1) / 2, (y0 + y1) / 2)
        w, d = (x1 - x0) * 75500, (y1 - y0) * 111200
        h = tab["height"].to_numpy(zero_copy_only=False).astype(float)
        f = tab["num_floors"].to_numpy(zero_copy_only=False).astype(float)
        h = np.where(np.isfinite(h), h, f * 3)
        x, y = r.to_game(e, n)
        ok = (x > -BORDER + 5) & (y > -BORDER + 5) & (x < N * CELL - BORDER - 9) & (y < N * CELL - BORDER - 9)
        ok &= sample(t["w_" + r.key], x, y) > 0.6
        x, y, w, d, h = x[ok], y[ok], w[ok], d[ok], h[ok]
        area = w * d * 0.62  # the box around a house is bigger than the house
        c, q = ((v + BORDER) / CELL for v in (x, y))
        at = np.round(q).astype(int), np.round(c).astype(int)
        np.add.at(cover, at, area / r.scale ** 2)
        known = np.isfinite(h)
        np.add.at(tall, tuple(a[known] for a in at), (h * area)[known])
        np.add.at(count, tuple(a[known] for a in at), area[known])
        np.add.at(big, at, area * area)
        m = area > 1500
        large.append(np.column_stack([x, y, np.maximum(w, d), np.minimum(w, d), np.where(known, h, 10)])[m])
    s = 26 / CELL
    share = ndimage.gaussian_filter(cover, s) / CELL ** 2
    height = ndimage.gaussian_filter(tall, s) / np.maximum(ndimage.gaussian_filter(count, s), 1e-6)
    size = ndimage.gaussian_filter(big, s) / np.maximum(ndimage.gaussian_filter(cover, s) * 9, 1e-6)
    return share, np.where(height > 2, height, 9), size, np.vstack(large)


class Town:
    def __init__(self, g, t, ground):
        self.t, self.ground = t, ground
        self.rng = np.random.default_rng(8952)
        self.taken = np.zeros((M, M), bool)
        self.out = []
        up = lambda a: np.repeat(np.repeat(a, 2, 0), 2, 1)[:M, :M]
        self.wet = up(t["water"])
        self.taken |= up(t["water"] | (t["coast"] < 22))
        for e in g.edges:
            half = roads.KINDS[e["kind"]][1] / 2 + (2.5 if e["kind"] in ("rail", "motorway", "link") else 1.8)
            p = roads.resample(e["p"], 1.5)
            self.stamp(p, half)
        for q in g.rings:
            self.stamp(np.array([q]), 19)
        degree = g.degree()
        self.stamp(g.nodes[degree > 2], 9)
        a = np.arange(M) * FINE - BORDER
        self.taken |= in_airport(*np.meshgrid(a, a), 0)
        self.taken |= in_pad(*np.meshgrid(a, a), 9)

    def stamp(self, p, radius):
        k = int(radius / FINE) + 1
        o = np.arange(-k, k + 1)
        ox, oy = np.meshgrid(o, o)
        c = np.round((p + BORDER) / FINE).astype(int)
        disc = np.hypot(ox, oy) * FINE <= radius
        cc, rr = c[:, 0, None] + ox[disc][None], c[:, 1, None] + oy[disc][None]
        ok = (cc >= 0) & (rr >= 0) & (cc < M) & (rr < M)
        self.taken[rr[ok], cc[ok]] = True

    def spots(self, x, y, yaw, w, d, margin=0.0):
        u = np.arange(-w / 2 - margin, w / 2 + margin + 0.75, 1.4)
        v = np.arange(-d / 2 - margin, d / 2 + margin + 0.75, 1.4)
        u, v = (q.ravel() for q in np.meshgrid(u, v))
        c, s = np.cos(yaw), np.sin(yaw)
        px, py = x + u * c - v * s, y + u * s + v * c
        return np.round((py + BORDER) / FINE).astype(int).clip(0, M - 1), np.round((px + BORDER) / FINE).astype(int).clip(0, M - 1)

    def put(self, x, y, yaw, w, d, h, style, roof=0, rise=0.0, wall=None, top=None, margin=1.0, force=False, base=None, limit=5.5, hangs=False):
        rows, cols = self.spots(x, y, yaw, w, d, margin)
        if not force and self.taken[rows, cols].any():
            return False
        gz = self.ground[rows // 2, cols // 2]
        if not force and np.ptp(gz) > limit:
            return False
        rows, cols = self.spots(x, y, yaw, w, d)
        self.taken[rows, cols] = True
        z = float(np.percentile(gz, 80)) if base is None else base
        sink = max(1.0, z - float(gz.min()) + 1.0)
        if wall is None:
            wall = int(self.rng.choice(WALLS[style]))
        if top is None:
            top = TILE if roof and self.rng.random() < .8 else SLATE
        if hangs:
            sink = 0.05
        self.out.append((x, y, z, yaw, w, d, h, sink, rise, style, roof, wall, top))
        return True


# Simple shapes for the places everybody knows: name, region, LV95 point, yaw in degrees, then boxes:
# (along, across, width, depth, height, style, roof, roof height, wall colour, roof colour, base above ground)
STONE, WHITE = 0xB8AD98, 0xE8E4DA
LANDMARKS = [
    ("Prime Tower", "zh", (2681480, 1248930), 25, [(0, 0, 30, 22, 82, 5, 0, 0, 0x4F7F78, SLATE, 0)]),
    ("Zürich HB", "zh", (2683080, 1248050), -20, [(0, 0, 90, 34, 14, 6, 1, 7, STONE, SLATE, 0), (47, 0, 10, 40, 19, 6, 0, 0, STONE, SLATE, 0)]),
    ("Grossmünster", "zh", (2683560, 1247060), 100, [(0, 0, 26, 14, 15, 6, 1, 7, STONE, TILE, 0), (-16, -5, 7, 7, 34, 6, 2, 9, STONE, 0x4A4C50, 0), (-16, 5, 7, 7, 34, 6, 2, 9, STONE, 0x4A4C50, 0)]),
    ("Fraumünster", "zh", (2683300, 1246950), 10, [(0, 0, 24, 11, 14, 6, 1, 7, WHITE, TILE, 0), (-14, 0, 6, 6, 26, 6, 2, 26, WHITE, COPPER, 0)]),
    ("St. Peter", "zh", (2683230, 1247190), 0, [(0, 0, 20, 12, 12, 6, 1, 6, WHITE, TILE, 0), (-12, 0, 8, 8, 30, 6, 2, 20, WHITE, 0x7A4334, 0)]),
    ("Bank Zollinger", "zh", (2683010, 1247080), 5, [(0, 0, 34, 24, 24, 6, 0, 0, 0xCFC4A8, SLATE, 0), (0, 0, 20, 14, 29, 6, 2, 5, 0xCFC4A8, COPPER, 0)]),
    ("Uetliberg-Turm", "zh", (2679376, 1245310), 0, [(0, 0, 7, 7, 78, 7, 2, 38, 0xD8D8D4, 0xB3271E, 0), (0, 0, 13, 13, 8, 7, 0, 0, 0xD8D8D4, 0xB3271E, 52), (0, 26, 26, 12, 9, 3, 1, 5, WHITE, TILE, 0)]),
    ("Gasometer Schlieren", "zh", (2676900, 1250550), 0, [(0, 0, 34, 34, 22, 7, 2, 6, 0x8D6F5B, 0x5A4A40, 0)]),
    ("Wasserturm", "lu", (2666190, 1211560), 0, [(0, 0, 9, 9, 22, 9, 2, 12, STONE, TILE, -3)]),
    ("Hofkirche", "lu", (2666750, 1211930), 0, [(0, 0, 26, 14, 14, 6, 1, 8, WHITE, SLATE, 0), (-16, -5, 6, 6, 28, 6, 2, 22, STONE, SLATE, 0), (-16, 5, 6, 6, 28, 6, 2, 22, STONE, SLATE, 0)]),
    ("KKL", "lu", (2666480, 1211270), 10, [(0, 0, 52, 30, 17, 5, 0, 0, 0x54707C, SLATE, 0), (0, 0, 70, 46, 1.6, 7, 0, 0, 0x3A3E44, 0x3A3E44, 18)]),
    # Hasan's Berufsschule: a long concrete school with a lower wing
    ("TBZ", "zh", (2682797, 1248638), 25, [(0, 5, 58, 16, 24, 2, 0, 0, 0xB9B4A8, SLATE, 0), (-14, -9, 28, 14, 9, 5, 0, 0, 0x5E7C86, SLATE, 0), (22, 5, 9, 18, 28, 6, 0, 0, 0xB3271E, SLATE, 0)]),
    ("Winterthur HB", "wi", (2696840, 1261850), 62, [(0, 0, 62, 18, 13, 6, 1, 6, STONE, SLATE, 0), (0, 0, 16, 22, 17, 6, 1, 6, STONE, SLATE, 0)]),
    ("Stadtkirche Winterthur", "wi", (2697195, 1261695), 0, [(2, 0, 30, 15, 14, 6, 1, 8, WHITE, TILE, 0), (-13, -7, 7, 7, 30, 6, 2, 16, STONE, COPPER, 0), (19, 6, 7, 7, 30, 6, 2, 16, STONE, COPPER, 0)]),
    ("Wintower", "wi", (2696452, 1261780), 20, [(0, 0, 26, 15, 66, 5, 0, 0, 0x6E8791, SLATE, 0)]),
    ("Roter Turm", "wi", (2697126, 1262257), 0, [(0, 0, 18, 18, 58, 6, 0, 0, 0xA03A2C, SLATE, 0), (0, 0, 22, 22, 4, 7, 0, 0, 0xA03A2C, SLATE, 56)]),
    ("Casino Winterthur", "wi", (2696203, 1261443), 0, [(0, 0, 40, 26, 14, 6, 0, 0, 0xE6C869, 0xB3271E, 0), (0, 0, 22, 14, 21, 6, 2, 8, 0xE6C869, 0xB3271E, 0)]),
    ("Villa Zollinger", "zh", (2686350, 1241750), 20, [(0, 0, 30, 15, 9, 6, 1, 6, 0xF4F0E6, SLATE, 0), (18, 8, 10, 10, 13, 6, 2, 7, 0xF4F0E6, SLATE, 0)]),
    ("Fort Steinbock", "gh", (2687300, 1164700), 40, [(0, 0, 34, 16, 6, 7, 0, 0, 0x7E7F78, 0x6E7068, 0), (0, 0, 10, 10, 10, 7, 0, 0, 0x7E7F78, 0x6E7068, 0)]),
]


# The wooden bridge with a roof, past the Wasserturm. Its bend is where the tower stands
# x, y, and the floor of the piece that ends there: the northern bank is higher, three steps lead up to it and under the edge of its pavement
KAPELLBRUECKE = [(1161.0, 1604.0, 0), (1155.0, 1637.0, 36.05), (1148.94, 1696.0, 36.05), (1148.52, 1700.1, 36.3), (1148.13, 1703.9, 36.58), (1147.75, 1707.6, 36.85)]


def landmarks(town):
    placed = []
    for name, key, real, yaw, parts in LANDMARKS:
        x0, y0 = (float(v) for v in BY_KEY[key].to_game(*real))
        yaw = np.radians(yaw)
        c, s = np.cos(yaw), np.sin(yaw)
        w = max(abs(p[0]) + p[2] / 2 for p in parts) * 2
        d = max(abs(p[1]) + p[3] / 2 for p in parts) * 2
        wet_ok = name == "Wasserturm"
        best = None
        for r in range(0, 200, 4):  # the closest free spot
            for a in np.linspace(0, 2 * np.pi, max(1, r), endpoint=False):
                x, y = x0 + r * np.cos(a), y0 + r * np.sin(a)
                rows, cols = town.spots(x, y, yaw, w, d, 0.5)
                if wet_ok or (r <= 40 and name in RESERVED and not town.wet[town.spots(x, y, yaw, w, d, 3)].any()) or (not town.taken[rows, cols].any() and np.ptp(town.ground[rows // 2, cols // 2]) < 9):
                    best = x, y
                    break
            if best:
                break
        if not best:
            print("no room for", name)
            continue
        x, y = best
        rows, cols = town.spots(x, y, yaw, w, d)
        base = float(np.percentile(town.ground[rows // 2, cols // 2], 60))
        if wet_ok:
            base = float(sample(town.t["level"], x, y)[0])
        for u, v, pw, pd, h, style, roof, rise, wall, top, up in parts:
            town.put(x + u * c - v * s, y + u * s + v * c, yaw, pw, pd, h, style, roof, rise, wall, top, force=True, base=base + up, hangs=up > 5)
        town.taken[town.spots(x, y, yaw, w, d, 3)] = True
        placed.append((name, x, y))
    for name, x, y, parts in airport.HOUSES:
        for u, v, pw, pd, h, style, roof, rise, wall, top, up in parts:
            town.put(x + u, y + v, 0.0, pw, pd, h, style, roof, rise, wall, top, force=True, base=AIRPORT_Z + up, hangs=up > 5)
        placed.append((name, x, y))
    for (x, y, _), (x1, y1, floor) in zip(KAPELLBRUECKE, KAPELLBRUECKE[1:]):
        w = float(np.hypot(x1 - x, y1 - y)) + .5
        town.put((x + x1) / 2, (y + y1) / 2, float(np.arctan2(y1 - y, x1 - x)), w, 3.6, 2.9, 8, 1, 1.3, 0x6B4A32, TILE, force=True, base=floor)
    placed.append(("Kapellbrücke", *KAPELLBRUECKE[1][:2]))
    for x, y, w, d, floors, color, *_ in home_plan.BLOCKS:  # around Garage Bünzli
        town.put(PAD[0] + x / 100, PAD[1] + y / 100, 0.0, w / 100, d / 100, floors * 2.9 + .9, 2, wall=int(color[1:], 16), force=True, base=PAD[2])
    return placed


def fill(town, g, share, tall, size, large):
    rng, t = town.rng, town.t
    cover = t["cover"]
    pts, ang, kinds = [], [], []
    for e in g.edges:
        if e["kind"] in ("rail", "motorway", "link", "trunk") or len(e["p"]) < 3:
            continue
        p = roads.resample(e["p"], 2.0)
        v = np.gradient(p, axis=0)
        pts.append(p)
        ang.append(np.arctan2(v[:, 1], v[:, 0]))
        kinds.append(np.full(len(p), roads.KINDS[e["kind"]][1] / 2))
    tree, angle = cKDTree(np.vstack(pts)), np.concatenate(ang)

    # 1. the real big ones: schools, halls, hospitals, at their real spots
    for x, y, w, d, h in large[np.argsort(-large[:, 2] * large[:, 3])]:
        dist, i = tree.query((x, y))
        k = 0.62 if w < 90 else 0.45
        w, d = np.clip(w * k, 14, 70), np.clip(d * k, 11, 38)
        tower = h > 38
        hall = not tower and (h < 13)
        for move in (0, 6, -6, 12, -12):
            a = angle[i]
            q = x - np.sin(a) * move, y + np.cos(a) * move
            if town.put(*q, a, w * (.5 if tower else 1), d * (.8 if tower else 1), np.clip(h * (.75 if tower else .9), 5, 70), 5 if tower else 4 if hall else 2, limit=4, margin=2):
                break

    # 2. houses along every street
    order = rng.permutation(len(pts))
    for i in order:
        p, a, half = pts[i], ang[i], kinds[i][0]
        for side in (1, -1):
            s = 5.0
            total = 2.0 * (len(p) - 1)
            while s < total - 4:
                j = int(s / 2)
                x, y = p[j]
                nx, ny = -np.sin(a[j]) * side, np.cos(a[j]) * side
                look = x + nx * (half + 12), y + ny * (half + 12)
                dens, high, big = (float(sample(f, *look)[0]) for f in (share, tall, size))
                if not np.isfinite(dens) or dens < 0.012 or rng.random() > 0.3 + dens * 9:
                    s += rng.uniform(6, 14)
                    continue
                r, c = (int(round((v + BORDER) / CELL)) for v in (look[1], look[0]))
                ground = cover[r, c]
                floor = 3.1
                if dens > 0.21 and high > 10.5 and ground != WORKS:
                    style = 0 if high < 17 and big < 1100 else 1
                    w, d, gap, back = rng.uniform(9, 14) if style == 0 else rng.uniform(14, 22), rng.uniform(11, 13.5), 0.0, 3.2
                    floors = int(np.clip(round(high / 3.2 + rng.normal(0, .5)), 3, 7))
                    roof, rise = 1, rng.uniform(3.4, 4.8)
                elif ground == WORKS or big > 1500:
                    style = 4 if rng.random() < .65 else 2
                    w, d, gap, back = rng.uniform(20, 38), rng.uniform(14, 24), 8, 6
                    floors, roof, rise = int(rng.integers(2, 4)) if style == 4 else int(np.clip(high / 3.1, 3, 8)), 0, 0
                elif high > 10.5 or (big > 420 and dens > 0.1):
                    style, w, d, gap, back = 2, rng.uniform(16, 27), rng.uniform(10.5, 13), 7, 6
                    floors = int(np.clip(round(high / 3.0 + rng.normal(0, 1)), 3, 9))
                    roof, rise = (1, 3.6) if rng.random() < .35 else (0, 0)
                else:
                    style, w, d, gap, back = 3, rng.uniform(9, 13.5), rng.uniform(8, 10.5), rng.uniform(5, 10), 5
                    floors, roof, rise = int(rng.integers(2, 4)), 1, rng.uniform(3, 4.6)
                    floor = 2.8
                m = min(int((s + w / 2) / 2), len(p) - 1)
                x, y = p[m]
                yaw = a[m]
                nx, ny = -np.sin(yaw) * side, np.cos(yaw) * side
                off = half + back + d / 2
                turn = yaw + (np.pi if side > 0 else 0)
                if town.put(x + nx * off, y + ny * off, turn, w, d, floors * floor + (0.8 if style != 3 else .3), style, roof, rise, margin=0.0 if gap == 0 else 1.2):
                    s += w + gap
                    if dens > 0.14 and style in (1, 2):  # a second row in the yard
                        off2 = off + d + rng.uniform(9, 13)
                        town.put(x + nx * off2, y + ny * off2, turn, w * rng.uniform(.7, 1), d, max(2, floors - 1) * 3.0 + .8, 2, 0, 0, margin=2.5)
                else:
                    s += 2.5


def trees(town, g):
    """Forests, parks and gardens: x, y, height, kind (1 leafy, otherwise a fir; 2 more for those that are often seen from close by)."""
    rng, t = town.rng, town.t
    step = 7.5
    a = np.arange(-BORDER + 6, N * CELL - BORDER - 9, step)
    x, y = (v.ravel() + rng.uniform(-3.2, 3.2, v.size) for v in np.meshgrid(a, a))
    c, r = np.round((x + BORDER) / CELL).astype(int), np.round((y + BORDER) / CELL).astype(int)
    cover, z = t["cover"][r, c], town.ground[r, c]
    chance = np.select([cover == FOREST, cover == PARK, cover == VINEYARD, cover == GRASS, cover == SNOW], [0.8, 0.10, 0.12, 0.012, 0], 0.0)
    town_share = np.isin(cover, [TOWN, WORKS])
    chance = np.where(town_share, 0.11, chance)
    rows, cols = (np.round((v + BORDER) / FINE).astype(int).clip(1, M - 2) for v in (y, x))
    grown = ndimage.binary_dilation(town.taken, iterations=1)
    ok = (rng.random(len(x)) < chance) & ~grown[rows, cols] & (z < 330)
    x, y, z, cover = x[ok], y[ok], z[ok], cover[ok]
    fir = np.where(cover == FOREST, rng.random(len(x)) < np.clip(0.35 + z / 260, 0, .97), rng.random(len(x)) < .15)
    h = np.where(fir, rng.uniform(11, 20, len(x)), rng.uniform(8, 14, len(x))) * np.where(cover == FOREST, 1, .75)
    near = cKDTree(np.vstack([e["p"] for e in g.edges if e["kind"] != "rail"])).query(np.column_stack([x, y]))[0]
    close = (near < 32) | (cover != FOREST)
    home = np.array(home_plan.TREES) / 100 + PAD[:2]
    home = np.column_stack([home, rng.uniform(7, 11, len(home)), np.where(np.arange(len(home)) % 6 == 5, 2, 3)])
    return np.vstack([np.column_stack([x, y, h, ~fir + 2 * close]), home])


def lawns(out, share):
    """Cells of the ground in towns that are green: paving stones lie only around old houses, blocks with shops, halls and landmarks."""
    paved = np.full((N, N), np.inf)
    for styles, reach in (((0,), 9.0), ((1, 4, 5, 6), 6.0)):
        full = np.zeros((N, N), bool)
        for x, y, yaw, w, d in out[np.isin(out[:, 9], styles)][:, [0, 1, 3, 4, 5]]:
            u, v = (q.ravel() for q in np.meshgrid(np.linspace(-w / 2, w / 2, int(w / 2) + 2), np.linspace(-d / 2, d / 2, int(d / 2) + 2)))
            col, row = x + u * np.cos(yaw) - v * np.sin(yaw), y + u * np.sin(yaw) + v * np.cos(yaw)
            full[tuple(np.round((q + BORDER) / CELL).astype(int).clip(0, N - 1) for q in (row, col))] = True
        paved = np.minimum(paved, ndimage.distance_transform_edt(~full) * CELL / reach)
    return (share < 0.24) | (paved > 1)


def build():
    t = dict(np.load(f"{DATA}/terrain.npz"))
    t["water"], t["level"] = np.load(f"{DATA}/water2.npy"), np.load(f"{DATA}/level2.npy")
    ground = np.load(f"{DATA}/ground2.npy")
    with open(f"{DATA}/roads.pkl", "rb") as f:
        g = pickle.load(f)
    share, tall, size, large = real_houses()
    t["cover"] = np.where((t["cover"] == TOWN) & (share < 0.24), PARK, t["cover"])  # gardens between the houses
    town = Town(g, t, ground)
    places = landmarks(town)
    fill(town, g, share, tall, size, large)
    woods = trees(town, g)
    out = np.array(town.out)
    print(len(out), "buildings by style", np.bincount(out[:, 9].astype(int)), len(woods), "trees", len(places), "landmarks")
    np.savez(f"{DATA}/buildings.npz", buildings=out, trees=woods, gardens=lawns(out, share), landmarks=np.array(places, dtype=object), allow_pickle=True)


if __name__ == "__main__":
    build()
