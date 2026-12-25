"""Step 3: turns road lines into real surfaces.

All roads together become one shape, so a junction is one clean piece of asphalt with round corners. Pavements run around it.
Bridges are shapes of their own. The ground is dug out below the roads and river banks are smoothed.
"""
import multiprocessing
import pickle
import time
from collections import defaultdict

import numpy as np
import shapely
from scipy import ndimage
from scipy.spatial import cKDTree

import airport
import roads
import start as home_plan
from regions import AIRPORT_Z, BORDER, CELL, DATA, N, PAD, PAD_RECT, SEA, grid, in_airport, in_pad, sample, to_cell
from street import road_ends
from terrain import TOWN, WORKS

WALK = 2.0         # width of a pavement
TILE = 64 * CELL   # see IslandData.h
SNAP = 0.01
SLOPE = 1.4        # soft edge between road and grass
WALL = 1.2         # deeper than this it becomes a wall
SOFT = 3.0 * np.array([[np.cos(a), np.sin(a)] for a in np.arange(6) * np.pi / 3])
WORKERS = -1
BEND = 0.025       # a triangle may miss the real height of the road by this much
PAVED = ("primary", "secondary", "tertiary", "street", "ring", "trunk")


class Heights:
    """Height of the road surface anywhere near some roads: on the road its own, where roads meet a mix of both."""
    def __init__(self, pieces):
        """pieces: (points, heights, half width)"""
        at, z, half, who, way, climb = [], [], [], [], [], []
        for i, (p, h, w) in enumerate(pieces):
            ln = np.hypot(*np.diff(p, axis=0).T)
            for k in range(len(p) - 1):
                n = max(1, int(np.ceil(ln[k])))
                t = (np.arange(n) + .5) / n
                at.append(p[k] + t[:, None] * (p[k + 1] - p[k]))
                z.append(h[k] + t * (h[k + 1] - h[k]))
                u = (p[k + 1] - p[k]) / max(ln[k], 1e-6)
                way.append(np.repeat(u[None], n, 0))
                climb.append(np.full(n, (h[k + 1] - h[k]) / max(ln[k], 1e-6)))
                half.append(np.full(n, w))
                who.append(np.full(n, i))
        self.at, self.z, self.half, self.who = np.vstack(at), np.concatenate(z), np.concatenate(half), np.concatenate(who)
        self.way, self.climb = np.vstack(way), np.concatenate(climb)
        self.tree = cKDTree(self.at)

    def ask(self, q, count=56, reach=24.0, beside=False):
        """Per point and road nearby: (point index, distance beyond the road's edge, height).
        beside: only roads that pass right next to the point, not those that end before it."""
        d, i = self.tree.query(q, k=min(count, len(self.at)), distance_upper_bound=reach, workers=WORKERS)
        d, i = d.reshape(len(q), -1), i.reshape(len(q), -1)
        n, k = np.nonzero(np.isfinite(d))
        i = i[n, k]
        off = q[n] - self.at[i]
        on = (off * self.way[i]).sum(1)
        if beside:
            ok = np.abs(on) < 1.5
            n, i, off, on = n[ok], i[ok], off[ok], on[ok]
        beyond = np.maximum(np.abs(on) - .6, 0)
        climb = np.clip(on, -8, 8) * self.climb[i]  # a road that ends here goes on in thought, so that slopes pass junctions without a kink
        on = np.clip(on, -.6, .6)
        away = np.hypot(*(off - on[:, None] * self.way[i]).T)
        order = np.lexsort((away, self.who[i], n))
        n, i, climb, beyond, away = n[order], i[order], climb[order], beyond[order], away[order]
        first = np.ones(len(n), bool)
        first[1:] = (n[1:] != n[:-1]) | (self.who[i][1:] != self.who[i][:-1])
        n, i, climb, beyond, away = n[first], i[first], climb[first], beyond[first], away[first]
        edge = away - self.half[i]
        return n, np.where(beyond > 0, np.maximum(edge, 0) + beyond, edge), self.z[i] + climb

    def __call__(self, q, own=None, about=None, count=200, reach=24.0):
        """All points of all roads nearby count, the close ones most. Taking only the closest point of each road would
        make a ledge wherever that point changes over from one arm of a bend to the other.
        own: the heights of one level (see Level); other roads only count where they are about as high as that.
        about: roughly the height to expect. Roads far above or below it do not count: next to a motorway that can be
        the road that comes down from the bridge over it."""
        out = np.zeros(len(q))
        for s in range(0, len(q), 50000):
            part = q[s:s + 50000]
            d, i = self.tree.query(part, k=min(count, len(self.at)), distance_upper_bound=reach, workers=WORKERS)
            d, i = d.reshape(len(part), -1), i.reshape(len(part), -1)
            n, k = np.nonzero(np.isfinite(d))
            d, i = d[n, k], i[n, k]
            on = ((part[n] - self.at[i]) * self.way[i]).sum(1)
            z = self.z[i] + np.clip(on, -8, 8) * self.climb[i]
            w = (1 - (d / reach) ** 2) ** 2 / (np.maximum(d - self.half[i], 0) + 2.5) ** 4
            if own is not None:
                has = own.has[self.who[i]]
                if about is None:
                    rough = np.bincount(n, w * w * has * z, len(part)) / np.maximum(np.bincount(n, w * w * has, len(part)), 1e-15)
                else:
                    rough = about[s:s + 50000]
                mine = w * has * np.clip((3.5 - np.abs(z - rough[n])) / 2, 0, 1)
                weight = np.bincount(n, mine, len(part))
                first = np.bincount(n, mine * z, len(part)) / np.maximum(weight, 1e-12)
                if (weight < 1e-9).any():
                    first[weight < 1e-9] = own(part[weight < 1e-9]) if about is None else rough[weight < 1e-9]
                first = first[n]
                w = np.where(has, mine, w * np.clip((1.5 - np.abs(z - first)) / .9, 0, 1))
            total = np.bincount(n, w, len(part))
            z = np.bincount(n, w * z, len(part)) / np.maximum(total, 1e-12)
            lost = total < 1e-9
            if lost.any():
                z[lost] = self.z[self.tree.query(part[lost])[1]] if about is None else about[s:s + 50000][lost]
            out[s:s + 50000] = z
        return out


class Level:
    """Height of one bridge, or of all roads on the ground. Where two levels meet, both ask the same roads and so get the same height."""
    def __init__(self, field, start, crossings):
        self.own, self.start, self.crossings = Heights(field), start, crossings
        self.every = None  # all roads of all levels: see join
        self.steps = None  # for bridges: how much the road on the ground is higher at places where the two meet

    def join(self, every, count):
        self.every = every
        self.own.has = np.zeros(count, bool)
        self.own.has[self.start:self.start + self.own.who.max() + 1] = True

    def meet(self, places, ground):
        step = ground(places) - self(places)
        self.places, self.steps = cKDTree(places), np.where(np.abs(step) < .3, step, 0)

    def __call__(self, q):
        # the middle of a small circle: so a slope goes over into the next one softly, and the car does not hit the ground there
        z = self.every(q, self.own)
        z = (z + self.every(np.concatenate([q + r for r in SOFT]), self.own, np.tile(z, len(SOFT))).reshape(len(SOFT), len(q)).sum(0)) / (len(SOFT) + 1)
        if self.steps is not None:  # exactly as high as the road on the ground where the two meet
            d, i = self.places.query(q, k=6)
            share = np.clip((14 - d[:, 0]) / 12, 0, 1)
            w = 1 / (d + .3) ** 3
            z = z + (w * self.steps[i]).sum(1) / w.sum(1) * share * share * (3 - 2 * share)
        d, tracks = self.crossings(q)
        flat = np.clip((7 - d) / 5.4, 0, 1)  # the road lies flat across the rails
        return z + np.where(np.abs(tracks - z) < 1.5, (tracks - z) * flat * flat * (3 - 2 * flat), 0)


class Crossings:
    """The tracks where roads cross them."""
    def __init__(self):
        self.lines = []
        self.tree = None

    def add(self, p, z):
        self.lines.append((p, z))
        at, up = zip(*self.lines)
        self.tree, self.up = cKDTree(np.vstack(at)), np.concatenate(up)

    def __call__(self, q):
        if self.tree is None:
            return np.full(len(q), 1e9), np.zeros(len(q))
        d, i = self.tree.query(q, k=2)
        w = 1 / (d + 1e-3) ** 2
        return d[:, 0], (w * self.up[i]).sum(1) / w.sum(1)


def settle_tracks(edges, trims, height, crossings):
    """Tracks come to a crossing exactly as high as the road there."""
    for e, trim in zip(edges, trims):
        if e["kind"] != "rail":
            continue
        far = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(e["p"], axis=0).T))])
        for k, reach in enumerate(trim):
            if reach > 0:
                s = far if k == 0 else far[-1] - far
                end = 0 if k == 0 else -1
                e["z"] = e["z"] + (height(e["p"][[end]])[0] - e["z"][end]) * np.clip(1 - s / min(60, far[-1]), 0, 1)
        for k, reach in enumerate(trim):
            if reach > 0:
                t = np.arange(0, min(reach + 3, far[-1]), .25)
                t = t if k == 0 else far[-1] - t
                crossings.add(np.column_stack([np.interp(t, far, e["p"][:, 0]), np.interp(t, far, e["p"][:, 1])]), np.interp(t, far, e["z"]))


def ribbon(p, half):
    """One four-cornered piece of road per pair of points; neighbours share their corners."""
    u = np.diff(p, axis=0)
    u /= np.hypot(*u.T)[:, None] + 1e-9
    m = np.vstack([u[:1], u[:-1] + u[1:], u[-1:]])
    m /= np.hypot(*m.T)[:, None] + 1e-9
    stretch = 1 / np.maximum((m * np.vstack([u[:1], u])).sum(1), .75)
    side = np.column_stack([-m[:, 1], m[:, 0]]) * (stretch * half)[:, None]
    a, b = p + side, p - side
    quads = np.stack([b[:-1], b[1:], a[1:], a[:-1]], 1)
    return shapely.convex_hull(shapely.multipoints(np.round(quads, 2)))


def polygons(g):
    return [p for p in shapely.get_parts(g) if p.geom_type == "Polygon" and p.area > .05] if g is not None and not g.is_empty else []


def without(shape_, other):
    return shapely.multipolygons(polygons(shapely.difference(shape_, other, grid_size=SNAP)))


def wedge(some, other=0.0):
    """The tips between the motorway and its slip roads, up to about 3.6 m wide. other: how much wider than the lines both roads are."""
    fast = {k: [ribbon(e["p"][s:stop + 1], half[s:stop + 1] - .4 + other) for e, _, half, s, stop in some if e["kind"] == k] for k in ("motorway", "link")}
    if not all(fast.values()):
        return []
    a, b = (shapely.union_all(np.concatenate(l), grid_size=SNAP) for l in fast.values())
    both = shapely.union(a, b, grid_size=SNAP)
    tips = shapely.difference(shapely.buffer(shapely.buffer(both, 2.2 - other), other - 2.2), both, grid_size=SNAP)
    near = shapely.buffer(a, 1), shapely.buffer(b, 1)
    return [q for q in polygons(tips) if q.area > 3 and all(shapely.intersects(q, n) for n in near)]


def hatched(tip, line):
    """Slanting white stripes in a tip between two roads."""
    x, y = tip.centroid.coords[0]
    s = line.project(shapely.Point(x, y))
    (x0, y0), (x1, y1) = (line.interpolate(v).coords[0] for v in (max(s - 5, 0), s + 5))
    u = np.array([x1 - x0, y1 - y0]) / max(np.hypot(x1 - x0, y1 - y0), 1e-6)
    side = np.array([-u[1], u[0]])
    left = 1 if (np.array([x, y]) - line.interpolate(s).coords[0]) @ side > 0 else -1
    across = (u + left * side) / np.sqrt(2)
    inner = shapely.buffer(shapely.buffer(tip, -.45), .35)
    out = []
    for k in np.arange(-40, 40, 2.2):
        a = np.array([x, y]) + u * k
        out += polygons(shapely.intersection(shapely.LineString([a - across * 9, a + across * 9]).buffer(.3, cap_style="flat"), inner))
    return [q for q in out if q.area > .1]


def widths(e, g, ends):
    """The end of a motorway narrows to the road behind it."""
    half = np.full(len(e["p"]), roads.KINDS[e["kind"]][1] / 2)
    if e["kind"] in ("motorway", "trunk"):
        far = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(e["p"], axis=0).T))])
        for n, d in ((e["a"], far), (e["b"], far[-1] - far)):
            other = [roads.KINDS[k][1] / 2 for i, k in ends[n] if i is not e and k != "rail"]
            if other and "motorway" not in [k for i, k in ends[n] if i is not e]:
                half = np.minimum(half, max(other) + d / 45 * half[0])
    return half


def even(shapes_, laps):
    """Only those that lie between roads of the same height."""
    keep = []
    for p in shapes_:
        q = shapely.get_coordinates(shapely.segmentize(p.exterior, 2.0))
        n, edge, z = laps.ask(q, 140, 24.0, beside=True)
        near = edge < 9.5
        low, high = np.full(len(q), 1e9), np.full(len(q), -1e9)
        np.minimum.at(low, n[near], z[near])
        np.maximum.at(high, n[near], z[near])
        if (high - low).max() < 0.7:
            keep.append(p)
    return keep


def laps(pieces, every=24):
    """The same roads cut into short pieces: so the bends of a pass road count as different roads."""
    out = []
    for p, h, w in pieces:
        for s in range(0, len(p) - 1, every):
            out.append((p[s:s + every + 1], h[s:s + every + 1], w))
    return Heights(out)


def shape(pieces, paved, joints, discs, height):
    """Asphalt, pavement and green islands of one level."""
    asphalt = shapely.union_all(np.concatenate(pieces + discs[0]), grid_size=SNAP)
    # round corners, and no slits between roads
    closed = shapely.buffer(shapely.buffer(asphalt, 4.5, quad_segs=3), -4.5, quad_segs=3)
    fill = [p for p in polygons(shapely.difference(closed, asphalt, grid_size=SNAP)) if p.area > .4 and (p.area < 900) and joints.query(np.array(p.centroid.coords[0]))[0] < 32]
    asphalt = shapely.union_all([asphalt] + even(fill, height), grid_size=SNAP)
    green, solid = [], []
    for p in polygons(asphalt):
        holes = []
        for ring in p.interiors:
            hole = shapely.Polygon(ring)
            if hole.area < 30:
                continue
            holes.append(ring)
            if hole.area < 420:
                green.append(hole)
        solid.append(shapely.Polygon(p.exterior, holes))
    asphalt = shapely.multipolygons(solid)
    walk = None
    if paved or discs[1]:
        walk = shapely.union_all(np.concatenate(paved + discs[1]), grid_size=SNAP)
        smooth = shapely.buffer(shapely.buffer(walk, 3, quad_segs=3), -3, quad_segs=3)
        more = [p for p in polygons(shapely.difference(smooth, walk, grid_size=SNAP)) if .3 < p.area < 300]
        walk = shapely.union_all([walk] + even(more, height), grid_size=SNAP)
        walk = shapely.difference(walk, shapely.union_all([asphalt] + green), grid_size=SNAP)
        walk = shapely.buffer(shapely.buffer(walk, -.12, join_style="mitre"), .12, join_style="mitre")  # no thread-thin strips
        walk = shapely.multipolygons([p for p in polygons(walk) if p.area > 3 and shapely.buffer(p, -.35).area > 1])
    return asphalt, walk, green


def bent(a, b, height):
    """Which straight edges miss the real height by more than BEND, and their middles."""
    middle = np.round((a + b) / 2, 2)
    todo = np.flatnonzero(np.hypot(*(a - b).T) > 1.6)
    out = np.zeros(len(a), bool)
    if len(todo):
        a, b = a[todo], b[todo]
        # also at a quarter of the way: in a double bend the middle is right by chance
        q, back = np.unique(np.vstack([a, b, middle[todo], np.round(a * .75 + b * .25, 2), np.round(a * .25 + b * .75, 2)]), axis=0, return_inverse=True)
        h = height(q)[back.ravel()].reshape(5, -1)
        miss = [h[2] - (h[0] + h[1]) / 2, h[3] - h[0] * .75 - h[1] * .25, h[4] - h[0] * .25 - h[1] * .75]
        out[todo] = np.abs(miss).max(0) > BEND
    return out, middle


def finer(c, height, rounds=4):
    """Splits triangles where the road twists. Whether an edge is split depends on that edge alone, so neighbours fit."""
    done = []
    for _ in range(rounds):
        a, b = c.reshape(-1, 2), np.roll(c, -1, 1).reshape(-1, 2)
        ends = np.round(np.sort(np.column_stack([a[:, 0] * 1e5 + a[:, 1], b[:, 0] * 1e5 + b[:, 1]]), 1), 2)
        _, first, back = np.unique(ends, axis=0, return_index=True, return_inverse=True)
        cut, middle = bent(a[first], b[first], height)
        cut, middle = cut[back.ravel()].reshape(-1, 3), middle[back.ravel()].reshape(-1, 3, 2)
        count = cut.sum(1)
        done.append(c[count == 0])
        new = []
        m = count == 3
        p, q = c[m], middle[m]
        new += [np.stack([p[:, 0], q[:, 0], q[:, 2]], 1), np.stack([q[:, 0], p[:, 1], q[:, 1]], 1), np.stack([q[:, 2], q[:, 1], p[:, 2]], 1), q]
        for k in range(3):
            turn_ = [k, (k + 1) % 3, (k + 2) % 3]
            m = (count == 1) & cut[:, k]  # the edge from corner k is split
            p, q = c[m][:, turn_], middle[m][:, k]
            new += [np.stack([p[:, 0], q, p[:, 2]], 1), np.stack([q, p[:, 1], p[:, 2]], 1)]
            m = (count == 2) & ~cut[:, k]  # all but that one
            p, q = c[m][:, turn_], middle[m][:, turn_]
            new += [np.stack([p[:, 2], q[:, 2], q[:, 1]], 1), np.stack([p[:, 0], p[:, 1], q[:, 1]], 1), np.stack([p[:, 0], q[:, 1], q[:, 2]], 1)]
        c = np.vstack(new)
        if not len(c):
            break
    return np.vstack(done + [c])


def spread(work, items):
    """The same work for many items, on all processors."""
    global job
    job = work
    with multiprocessing.get_context("fork").Pool() as pool:
        return dict(zip(items, pool.map(run_job, items, chunksize=8)))


def run_job(item):
    global WORKERS
    WORKERS = 1
    return job(item)


def in_tiles(part, x0, y0, x1, y1):
    """Cuts a shape along the tile borders, always in halves: that is fast for huge shapes."""
    if x1 - x0 == 1 and y1 - y0 == 1:
        for p in polygons(part):
            yield x0, y0, p
        return
    boxes = [(x0, y0, (x0 + x1) // 2, y1), ((x0 + x1) // 2, y0, x1, y1)] if x1 - x0 >= y1 - y0 else [(x0, y0, x1, (y0 + y1) // 2), (x0, (y0 + y1) // 2, x1, y1)]
    for b in boxes:
        half = shapely.intersection(part, shapely.box(*(np.array(b) * TILE - BORDER)), grid_size=SNAP)
        half = polygons(half)
        if half:
            yield from in_tiles(shapely.multipolygons(half), *b)


def mesh(shape_, height, lift, out, layer):
    """Cuts a shape into tiles and triangles."""
    side = (N - 1) // 64
    x0, y0, x1, y1 = np.floor((np.array(shape_.bounds) + BORDER) / TILE).astype(int).clip(0, side - 1)
    for tx, ty, q in in_tiles(shape_, x0, y0, x1 + 1, y1 + 1):
        tri = shapely.get_parts(shapely.constrained_delaunay_triangles(shapely.segmentize(q, 6.0)))
        if not len(tri):
            continue
        c = shapely.get_coordinates(tri).reshape(-1, 4, 2)[:, :3]
        u, v = c[:, 1] - c[:, 0], c[:, 2] - c[:, 0]
        area = u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0]
        c[area < 0] = c[area < 0][:, ::-1]
        c = c[np.abs(area) > 2e-3]
        if len(c):
            out[ty * side + tx][layer].append((c, height, lift))


def border(shape_, skip, height, out, layer, lift=0.0, drop=0.55, wide=SLOPE, ground=None):
    """The outline as pieces (start, end, and the same two points further out and lower). Outside is on the right.
    ground: (shape, height) of the roads on the ground. No border where the shape runs into them, but there is one where it passes above."""
    if ground is not None:
        shapely.prepare(ground[0])
    if skip is not None:
        shapely.prepare(skip)
    for part in polygons(shape_):
        for ring in [shapely.geometry.polygon.orient(part).exterior] + list(shapely.geometry.polygon.orient(part).interiors):
            p = np.asarray(ring.coords)[:-1]
            if len(p) < 3 or shapely.Polygon(ring).area < 30:
                continue
            p = np.asarray(shapely.segmentize(ring, 6.0).coords)[:-1]
            for _ in range(4):  # the same corners as the surface has
                cut, middle = bent(p, np.roll(p, -1, 0), height)
                if not cut.any():
                    break
                p = np.insert(p, np.flatnonzero(cut) + 1, middle[cut], axis=0)
            u = np.roll(p, -1, 0) - p
            u /= np.hypot(*u.T)[:, None] + 1e-9
            m = u + np.roll(u, 1, 0)
            m /= np.hypot(*m.T)[:, None] + 1e-9
            normal = np.column_stack([m[:, 1], -m[:, 0]]) / np.maximum((m * u).sum(1), .6)[:, None]
            z = height(p) + lift
            far = p + normal * wide
            a, b = np.arange(len(p)), np.roll(np.arange(len(p)), -1)
            middle = (p[a] + p[b]) / 2
            ok = np.ones(len(p), bool)
            if skip is not None:
                ok &= ~shapely.intersects(shapely.points(middle), skip)
            if ground is not None:
                k = np.flatnonzero(ok & shapely.intersects(shapely.points(middle), ground[0]))
                if len(k):
                    ok[k] = np.abs(ground[1](middle[k]) - height(middle[k])) > 2
            for i in np.flatnonzero(ok):
                j = b[i]
                tx, ty = ((middle[i] + BORDER) // TILE).astype(int)
                out[ty * ((N - 1) // 64) + tx][layer].append(np.array([[*p[i], z[i]], [*p[j], z[j]], [*far[j], z[j] - drop], [*far[i], z[i] - drop]]))


def walls(sides, ground):
    """On steep slopes the soft edge reaches down to the ground. Where that is deep, a wall stands under the edge of the road instead, with a railing on top."""
    far = sides[:, 2:]
    far[..., 2] = np.minimum(far[..., 2], sample(ground, far[..., 0].ravel(), far[..., 1].ravel()).reshape(-1, 2) - .1)
    steep = sides[:, :2, 2].min(1) - far[..., 2].min(1) > WALL
    rails = sides[steep].copy()
    if len(rails):
        near, away = rails[:, [1, 0]], rails[:, 2:]
        way = (away - near)[..., :2]
        away[..., :2] = near[..., :2] + way * (.24 / np.maximum(np.hypot(way[..., 0], way[..., 1]), .1))[..., None]
        low = np.minimum(sample(ground, near[..., 0].ravel(), near[..., 1].ravel()).reshape(-1, 2), far[steep][..., 2]) - .3
        sides[steep, 2:] = np.dstack([near[..., :2] + way * .01, low])
        away[..., 2] = near[..., 2]
    return rails


def town(e, cover):
    c = sample(cover, e["p"][:, 0], e["p"][:, 1], order=0)
    return e["kind"] in PAVED and np.isin(c, (TOWN, WORKS)).mean() > .4


def shape_ground(all_edges, urban, ground, water, level, whole, height):
    """Cuts and dams: the ground meets every road a little below the asphalt and never sticks through it."""
    pieces, under = [], []
    for e, u in zip(all_edges, urban):
        wide = roads.KINDS[e["kind"]][1] / 2 + (WALK if u else 0)
        for s, t in roads.runs(~(e["deck"][:-1] & e["deck"][1:])):
            pieces.append((e["p"][s:t + 1], e["z"][s:t + 1], wide))
        for s, t in roads.runs(e["deck"][:-1] & e["deck"][1:]):
            under.append((e["p"][s:t + 1], e["z"][s:t + 1], wide))
    out = ground.copy()
    mark = np.ones(ground.shape, bool)
    high = laps(pieces, 8)
    c, r = to_cell(high.at[:, 0], high.at[:, 1])
    ri, ci = np.round(r).astype(int), np.round(c).astype(int)
    ok = (ri >= 0) & (ci >= 0) & (ri < N) & (ci < N)
    mark[ri[ok], ci[ok]] = False
    rows, cols = np.nonzero((ndimage.distance_transform_edt(mark) * CELL < 48) & ~water)
    here = np.column_stack([cols, rows]) * CELL - BORDER
    keep = ~in_pad(here[:, 0], here[:, 1], 2) & ~in_airport(here[:, 0], here[:, 1], 0)
    rows, cols, here = rows[keep], cols[keep], here[keep]
    FLAT = 4.6  # more than the diagonal of a cell
    lowest, best, zz = np.full(len(here), 1e9), np.full(len(here), 1e9), np.zeros(len(here))
    for s in range(0, len(here), 200000):
        q = here[s:s + 200000]
        n, edge, z = high.ask(q, 110, 60.0, beside=True)
        d, i = high.tree.query(q)  # always at least the closest one
        n, edge, z = np.concatenate([n, np.arange(len(q))]), np.concatenate([edge, d - high.half[i]]), np.concatenate([z, high.z[i]])
        np.minimum.at(lowest, n[edge < FLAT] + s, z[edge < FLAT] - .2)
        order = np.lexsort((edge, n))
        n, edge, z = n[order], edge[order], z[order]
        first = np.concatenate([[True], n[1:] != n[:-1]])
        best[n[first] + s], zz[n[first] + s] = edge[first], z[first] - .2
    # everything below a surface, also the middle of a roundabout
    shapely.prepare(whole)
    m = np.flatnonzero(best < 24)
    m = m[shapely.contains_xy(whole, here[m, 0], here[m, 1])]
    lowest[m] = np.minimum(lowest[m], height(here[m]) - .2)
    far = np.maximum(best - FLAT, 0)
    old = ground[rows, cols]
    new = np.clip(old, zz - far * .62, zz + far * .85)
    near = lowest < 1e8
    new = np.where(near, np.minimum(lowest, new), new)
    out[rows, cols] = new
    road = np.zeros(ground.shape, bool)
    road[rows[near], cols[near]] = True
    # river banks and the coast: a smooth line instead of steps
    inside, outside = ndimage.distance_transform_edt(water), None
    outside, nearest = ndimage.distance_transform_edt(~water, return_indices=True)
    shore = level[nearest[0], nearest[1]]
    line = ndimage.gaussian_filter((np.minimum(outside, 6) - np.minimum(inside, 6)).astype(np.float32), 1.5) * CELL
    bank = shore + np.where(line > 0, line * .16, line * .3)
    share = np.clip((9 - np.abs(line)) / 5, 0, 1) * ~road * ~in_pad(*grid(), 4) * ~in_airport(*grid(), 8)
    steep = np.where(line > 0, np.clip((shore + 4 - out) / 3, 0, 1), 1)  # cliffs stay
    out = out * (1 - share * steep) + bank * share * steep
    # below bridges there is always some air, except where they start
    if under:
        q = laps(under, 8)
        d, _ = q.tree.query(here, distance_upper_bound=20)
        m = np.flatnonzero(np.isfinite(d))
        n, edge, z = q.ask(here[m], 110, 24.0)
        roof = np.full(len(m), 1e9)
        np.minimum.at(roof, n[edge < FLAT], z[edge < FLAT] - np.where(near[m][n[edge < FLAT]], .2, 1.1))
        out[rows[m], cols[m]] = np.minimum(out[rows[m], cols[m]], roof)
    return out.astype(np.float32), road


MOUNDS = []


def mound(shape_, height):
    """Height of the grass in the middle of a roundabout: a low hill between the lanes, instead of a crease where the lanes on both sides meet."""
    ring = shape_.exterior
    if shape_.area < 25 or shape_.area > 3000 or 12.57 * shape_.area / ring.length ** 2 < .72:
        return height
    edge = shapely.get_coordinates(shapely.line_interpolate_point(ring, np.arange(0, ring.length, .8)))
    tops = height(edge)

    def rise(p):
        w = 1 / (((p[:, None] - edge[None]) ** 2).sum(-1) + 1e-6) ** 1.5
        d = np.minimum(shapely.distance(shapely.points(p), ring), 7)
        return (w * tops).sum(1) / w.sum(1) + d * (.13 - .005 * d)
    MOUNDS.append((shapely.centroid(shape_).coords[0], round(shape_.area), round(np.ptp(tops), 2)))
    return rise


def clear(ground, out, joins):
    """Last look: wherever the ground still sticks through a road or a bridge, it is taken away."""
    tree = cKDTree(joins[:, :2])
    for deck, layers in ((False, (0, 1, 2)), (True, (3, 4))):
        groups = defaultdict(list)
        for parts in out.values():
            for k in layers:
                for c, h, lift in parts[k]:
                    groups[id(h)].append((c, h))
        for l in groups.values():
            c = np.vstack([q[0] for q in l])
            p = np.unique(np.round(np.vstack([c.reshape(-1, 2), c.mean(1), (c[:, 0] + c[:, 1]) / 2, (c[:, 1] + c[:, 2]) / 2, (c[:, 2] + c[:, 0]) / 2]), 1), axis=0)
            top = l[0][1](p) - .15
            if deck:
                top -= np.where(tree.query(p)[0] < 14, 0, .5)
            for _ in range(2):
                m = sample(ground, p[:, 0], p[:, 1]) > top
                if not m.any():
                    break
                col, row = to_cell(p[m, 0], p[m, 1])
                for dr in (0, 1):
                    for dc in (0, 1):
                        r, c_ = (np.floor(v).astype(int).clip(0, N - 2) + d for v, d in ((row, dr), (col, dc)))
                        np.minimum.at(ground, (r, c_), (top[m] - .05).astype(ground.dtype))


def build():
    clock = time.time()
    t = dict(np.load(f"{DATA}/terrain.npz"))
    water, ground = np.load(f"{DATA}/water2.npy"), np.load(f"{DATA}/solid.npy")
    with open(f"{DATA}/roads.pkl", "rb") as f:
        g = pickle.load(f)
    ends = defaultdict(list)
    for e in g.edges:
        ends[e["a"]].append((e, e["kind"]))
        ends[e["b"]].append((e, e["kind"]))
    # a junction on a bridge is on the bridge with all its arms
    lifted = {n for e in g.edges for n, k in ((e["a"], 0), (e["b"], -1)) if e["deck"][k] and e["kind"] != "rail"
              and len(e["deck"]) > 2 and e["deck"][1 if k == 0 else -2] and sum(k2 != "rail" for _, k2 in ends[n]) > 1}
    for e in g.edges:
        if e["kind"] == "rail":
            continue
        if e["a"] in lifted:
            e["deck"][:4] = True
        if e["b"] in lifted:
            e["deck"][-4:] = True
        if e["deck"].mean() > .7:
            e["deck"][:] = True
    for e in g.edges:  # ... and the other way round, no ground road starts on a deck
        if e["kind"] != "rail":
            for n, k in ((e["a"], slice(0, 4)), (e["b"], slice(-4, None))):
                if any(o["deck"][0 if o["a"] == n else -1] and o["deck"][1 if o["a"] == n else -2] for o, k2 in ends[n] if k2 != "rail"):
                    e["deck"][k] = True
    normal = [e for e in g.edges if e["kind"] != "rail"]
    # where another road or a railway passes closely below, the ground can't hold the upper one: that is a bridge too
    every = Heights([(e["p"], e["z"], roads.KINDS[e["kind"]][1] / 2) for e in g.edges])
    more = 0
    for e in g.edges:
        n, edge, z = every.ask(e["p"], 110, 24.0)
        below = np.zeros(len(e["p"]), bool)
        below[n[(edge < roads.KINDS[e["kind"]][1] / 2 + 1.5) & (e["z"][n] - z > 2.4)]] = True
        below = ndimage.binary_dilation(below, iterations=1) & ~e["deck"]
        more += int(below.sum())
        e["deck"] |= below
    print("points on new bridges", more)
    urban = [town(e, t["cover"]) for e in normal]
    in_town = {n for e, u in zip(normal, urban) if u for n in (e["a"], e["b"])}
    urban = [u or (e["kind"] == "ring" and bool({e["a"], e["b"]} & in_town)) for e, u in zip(normal, urban)]
    degree = {n: sum(k != "rail" for _, k in l) for n, l in ends.items()}
    joints = cKDTree(np.array([g.nodes[n] for n, d in degree.items() if d > 2]))
    edges_ = 6  # layers with triangles, then soft edges and railings
    out = defaultdict(lambda: [[] for _ in range(edges_ + 2)])
    pad = shapely.box(PAD[0] + PAD_RECT[0], PAD[1] + PAD_RECT[1], PAD[0] + PAD_RECT[2], PAD[1] + PAD_RECT[3])

    # the runs of every road on the ground and on bridges
    level_runs = {False: [], True: []}
    for e, u in zip(normal, urban):
        half = widths(e, g, ends)
        up = e["deck"][:-1] & e["deck"][1:]
        for s, stop in roads.runs(~up):
            level_runs[False].append((e, u, half, s, stop))
        for s, stop in roads.runs(up):
            level_runs[True].append((e, u, half, s, stop))

    seams = []
    # points where a road goes over from the ground to a bridge
    joins = [(*e["p"][k], half[k]) for e, _, half, s, stop in level_runs[True] for k, more in
             ((s, s > 0 or degree[e["a"]] > 1), (stop, stop < len(e["p"]) - 1 or degree[e["b"]] > 1)) if more]

    def turn_at(e, k, out_):
        """Tangent of the angle by which the road behind the end of a bridge turns away."""
        if 0 < k < len(e["p"]) - 1:
            ways = [e["p"][k + 1] - e["p"][k], e["p"][k - 1] - e["p"][k]]
        else:
            n = e["a"] if k == 0 else e["b"]
            ways = [o["p"][1] - o["p"][0] if o["a"] == n else o["p"][-2] - o["p"][-1] for o, kind in ends[n] if kind != "rail" and o is not e]
        c = max((float(w @ out_) / np.hypot(*w) for w in ways), default=1.0)
        return np.sqrt(max(1 - c * c, 0)) / max(c, .4)

    def parts(some, bridge=False, round_ends=True):
        pieces, paved, field, discs = [], [], [], ([], [])
        for e, u, half, s, stop in some:
            p = e["p"][s:stop + 1]
            long = p
            if bridge:  # reaches a little over the road behind it, so that there is no gap
                long = p.copy()
                for k, inner, open_ in ((s, 1, s > 0 or degree[e["a"]] > 1), (stop, -1, stop < len(e["p"]) - 1 or degree[e["b"]] > 1)):
                    if not open_:
                        continue
                    end = 0 if inner == 1 else -1
                    out_ = p[end] - p[end + inner]
                    out_ = out_ / np.hypot(*out_)
                    # further where the road turns right there: the outer edge has a longer way to the next piece
                    r = out_ * (.4 + min((half[k] + WALK) * turn_at(e, k, out_), 3.0))
                    long[end] = p[end] + r
                    seams.append((ribbon(np.array([p[end] + r, p[end] - out_ * .4]), np.full(2, half[k] + WALK + .3)), p[end], e["z"][k]))
            pieces.append(ribbon(long, half[s:stop + 1]))
            if u:
                paved.append(ribbon(long, half[s:stop + 1] + WALK))
            field.append((p, e["z"][s:stop + 1], half[0]))
            for n, k in ((e["a"], 0), (e["b"], len(e["p"]) - 1)):
                if k in (s, stop) and e["kind"] != "ring" and round_ends:
                    gate = min(np.hypot(*(g.nodes[n] - (PAD[0] + x, PAD[1] + y))) for (x, y), _ in roads.GATES) < 3
                    if degree[n] != 2 and not gate:
                        r = half[k] + (3.2 if degree[n] == 1 else 0)  # room to turn at dead ends
                        discs[0].append(np.array([shapely.buffer(shapely.Point(np.round(e["p"][k], 2)), r, quad_segs=5)]))
                        if u:
                            discs[1].append(np.array([shapely.buffer(shapely.Point(np.round(e["p"][k], 2)), r + WALK, quad_segs=5)]))
        tips = [polygons(q.buffer(.5)) for q in wedge(some)]
        pieces += [np.array(q) for q in tips if q]
        return pieces, paved, field, discs
    # bridges: one shape per group that hangs together
    parent = list(range(len(level_runs[True])))

    def find(a):
        while parent[a] != a:
            a = parent[a]
        return a
    at = defaultdict(list)
    for i, (e, _, _, s, stop) in enumerate(level_runs[True]):
        for n, k in ((e["a"], 0), (e["b"], len(e["p"]) - 1)):
            if k in (s, stop):
                at[n].append(i)
    for l in at.values():
        for i in l[1:]:
            parent[find(i)] = find(l[0])
    groups = defaultdict(list)
    for i, r in enumerate(level_runs[True]):
        groups[find(i)].append(r)
    # a road that passes above another one of its own group is a bridge of its own
    levels, meet = [], []
    for some in groups.values():
        first, mine = len(levels), {}
        for i, a in enumerate(some):
            pa, za = a[0]["p"][a[3]:a[4] + 1], a[0]["z"][a[3]:a[4] + 1]
            used = set()
            for j, b in enumerate(some[:i]):
                pb, zb = b[0]["p"][b[3]:b[4] + 1], b[0]["z"][b[3]:b[4] + 1]
                far = np.hypot(*(pa[:, None] - pb[None]).transpose(2, 0, 1))
                if ((far < a[2].max() + b[2].max() + 3) & (np.abs(za[:, None] - zb[None]) > 2.2)).any():
                    used.add(mine[j])
            mine[i] = min(set(range(i + 1)) - used)
        for k in sorted(set(mine.values())):
            levels.append(([a for i, a in enumerate(some) if mine[i] == k], k == 0))
        if len(levels) - first > 1:
            meet += [shapely.buffer(shapely.Point(g.nodes[n]), 9) for a in some for n in (a[0]["a"], a[0]["b"])]
    decks, fields, crossings = [], [], Crossings()

    def level_of(field):
        fields.append(field)
        return Level(field, sum(map(len, fields[:-1])), crossings)
    heights = []
    for some, lowest in levels:
        pieces, paved, field, discs = parts(some, True, lowest)
        height = level_of(field)
        heights.append(height)
        a, w, islands = shape(pieces, paved, joints, discs, laps(field))
        if lowest:
            start = len(decks)
        else:  # where it meets the bridge below, only one of them has the surface, and no pavement runs across
            mouth = shapely.union_all([shapely.buffer(shapely.Point(g.nodes[n]), 16) for e, *_ in some for n in (e["a"], e["b"])])
            for k in range(start, len(decks)):
                a2, w2, i2, h2 = decks[k]
                a, both = without(a, shapely.intersection(a2, mouth)), shapely.intersection(shapely.union_all([a, a2]), mouth)
                w = w and without(w, both)
                decks[k] = a2, w2 and without(w2, both), i2, h2
        decks.append((a, w, islands, height))
    pieces, paved, field, discs = parts(level_runs[False])
    height = level_of(field)
    every_road = Heights(sum(fields, []))
    for h in heights + [height]:
        h.join(every_road, sum(map(len, fields)))
    across = []  # five places across the road wherever it goes over to a bridge
    for e, _, half, s, stop in level_runs[True]:
        for k in (s, stop):
            d, i = height.own.tree.query(e["p"][k])
            if d > 1.5 or abs(height.own.z[i] - e["z"][k]) > 1:
                continue  # goes on as a bridge
            u = e["p"][min(k + 1, len(e["p"]) - 1)] - e["p"][max(k - 1, 0)]
            side = np.array([-u[1], u[0]]) / np.hypot(*u) * half[k]
            across += [e["p"][k] + side * o for o in (-.9, -.45, 0, .45, .9)]
    for h in heights:
        h.meet(np.array(across), height)
    settle_tracks(g.edges, road_ends(g.edges)[0], height, crossings)
    # the lines take over the height of the finished surface: the game paints the markings along them
    top = {}
    for h, runs_ in [(height, level_runs[False])] + [(h, some) for h, (some, _) in zip(heights, levels)]:
        for e, _, _, s, stop in runs_:
            top.setdefault(id(e), e["z"].copy())[s:stop + 1] = h(e["p"][s:stop + 1])
    for e in normal:
        e["z"] = top[id(e)]
    asphalt, walk, green = shape(pieces, paved, joints, discs, laps(field))
    flat = shapely.buffer(airport.asphalt(), 0)
    cut = shapely.union_all([pad, flat])
    asphalt, walk = without(asphalt, cut), without(walk, cut)
    # where a bridge meets the ground, no pavement of one runs across the lanes of the other
    gates = shapely.union_all([shapely.buffer(shapely.Point(x, y), 14) for x, y, _ in joins])
    lanes = shapely.intersection(asphalt, gates)
    # ... which does not go for a road that passes below the bridge right there
    strips = [ribbon(e["p"][s:stop + 1], half[s:stop + 1] + WALK + .2) for e, _, half, s, stop in level_runs[False]]
    middles = np.vstack([(e["p"][s:stop] + e["p"][s + 1:stop + 1]) / 2 for e, _, _, s, stop in level_runs[False]])
    tops = np.concatenate([(e["z"][s:stop] + e["z"][s + 1:stop + 1]) / 2 for e, _, _, s, stop in level_runs[False]])
    strips = np.concatenate(strips)
    tree = shapely.STRtree(strips)
    crossed = []
    for a, w, i, h in decks:
        k = tree.query(a, predicate="intersects")
        crossed.append(shapely.union_all(strips[k[h(middles[k]) - tops[k] > 2.2]]) if len(k) else shapely.Polygon())
    walk = without(walk, shapely.intersection(shapely.union_all([shapely.difference(d[0], c) for d, c in zip(decks, crossed)]), gates))
    decks = [(a, w and without(w, shapely.difference(lanes, c)), i, h) for (a, w, i, h), c in zip(decks, crossed)]

    # the demo street where Hasan starts: everything at one height
    def start_of(q):
        return np.full(len(q), PAD[2])

    def boxes(parts):
        return shapely.union_all([shapely.box(PAD[0] + x0 / 100, PAD[1] + y0 / 100, PAD[0] + x1 / 100, PAD[1] + y1 / 100) for x0, x1, y0, y1 in parts])
    paved_ = boxes(home_plan.ring(0) + home_plan.EXITS + home_plan.YARDS)
    mesh(paved_, start_of, 0.0, out, 0)
    mesh(shapely.difference(boxes(home_plan.ring(home_plan.PAVE)), paved_), start_of, 0.0, out, 1)

    def field_of(q):
        return np.full(len(q), AIRPORT_Z)
    mesh(flat, field_of, 0.0, out, 0)
    border(flat, None, field_of, out, edges_, drop=0.3)
    for q in sum(airport.paint(), []):
        mesh(q, field_of, 0.035, out, 5)
    print("shapes", round(time.time() - clock), "s; bridges", len(decks), "green islands", len(green))

    # pavements come down to the rails
    strip = shapely.union_all([shapely.buffer(shapely.LineString(p), 1.7, cap_style="flat") for p, _ in crossings.lines])

    def pave(shape_, h, layer):
        def low(q):
            return h(q) - .1 * np.clip((3.2 - crossings(q)[0]) / 1.4, 0, 1)
        for part in (shapely.difference(shape_, strip, grid_size=SNAP), shapely.intersection(shape_, strip, grid_size=SNAP)):
            if polygons(part):
                mesh(shapely.multipolygons(polygons(part)), low, 0.1, out, layer)
    mesh(asphalt, height, 0.0, out, 0)
    pave(walk, height, 1)
    axis = shapely.union_all([shapely.LineString(e["p"]) for e in normal if e["kind"] == "motorway"])
    axis = shapely.line_merge(axis) if axis.geom_type != "LineString" else axis
    axes = list(shapely.get_parts(axis))
    for some, h in [(level_runs[False], height)] + [(some, h) for h, (some, _) in zip(heights, levels)]:
        for tip in wedge(some):
            for q in hatched(tip, min(axes, key=lambda l: l.distance(tip))):
                mesh(q, h, 0.065, out, 5)
    for q in green:
        mesh(q, mound(q, height), 0.16, out, 2)
    print("roundabouts", len(MOUNDS), MOUNDS[:12])
    whole = shapely.union_all([asphalt, walk] + green, grid_size=SNAP)
    places, tops = np.array([p for _, p, _ in seams]), np.array([z for *_, z in seams])

    def seams_of(h):
        """Ends of bridges at the height of one level. A bridge that ends above or below it has nothing to do with it."""
        return list(np.concatenate([seams[k][0] for k in np.flatnonzero(np.abs(h(places) - tops) < 1.5)] or [[shapely.Polygon()]]))
    border(whole, shapely.union_all([shapely.buffer(pad, .06)] + seams_of(height)), height, out, edges_)
    print("ground cut", round(time.time() - clock), "s")
    for a, w, islands, h in decks:
        mesh(a, h, 0.0, out, 3)
        if w is not None:
            pave(w, h, 4)
        for q in islands:
            mesh(q, h, 0.16, out, 4)
        both = shapely.union_all([a] + ([w] if w is not None else []) + islands, grid_size=SNAP)
        # railings everywhere but where the bridge meets the road on the ground (or another bridge)
        # ... and never across the lanes of another bridge that goes on at the same height
        near = shapely.intersection(shapely.buffer(both, .5), gates)
        level = [(q, o[3]) for o in decks if o[0] is not a for q in polygons(shapely.intersection(o[0], near))]
        level = [shapely.buffer(q, .06) for q, other in level
                 if np.ptp([f(np.array(q.representative_point().coords)[:, :2])[0] for f in (h, other)]) < 1.2]
        nearly = [shapely.buffer(shapely.union_all(seams_of(h)), .3)] + meet  # never across the end of a bridge
        border(both, shapely.union_all(nearly + level), h, out, edges_ + 1, drop=0.0, wide=0.24, ground=(shapely.buffer(whole, .06), height))
    new, road = shape_ground(g.edges, [town(e, t["cover"]) for e in g.edges], ground, water, np.load(f"{DATA}/level2.npy"), whole, height)
    clear(new, out, np.array(joins))
    new[in_pad(*grid())] = PAD[2] - 0.02  # the lawns of the demo street
    np.save(f"{DATA}/ground2.npy", new)
    np.save(f"{DATA}/roadcells.npy", road)

    # heights for all corners at once, then packed per tile
    def pack(tile):
        layers = out[tile]
        origin = np.array([tile % ((N - 1) // 64) * TILE - BORDER, tile // ((N - 1) // 64) * TILE - BORDER])
        packed = []
        for k in range(edges_):
            groups_ = defaultdict(list)
            for c, h, lift in layers[k]:
                groups_[id(h), lift].append((c, h, lift))
            verts, tris, base = [], [], 0
            for l in groups_.values():
                c = np.vstack([q[0] for q in l])
                if k < 5:
                    c = finer(c, l[0][1])
                flat = c.reshape(-1, 2)
                grid_ = np.round((flat - origin) * 100).astype(np.int64)
                _, first, back = np.unique(grid_[:, 0] * 100000 + grid_[:, 1], return_index=True, return_inverse=True)
                xyz = np.column_stack([flat[first], l[0][1](flat[first]) + l[0][2]])
                tri = back.reshape(-1, 3)
                tri = tri[(tri[:, 0] != tri[:, 1]) & (tri[:, 1] != tri[:, 2]) & (tri[:, 0] != tri[:, 2])]
                verts.append(xyz)
                tris.append(tri + base)
                base += len(xyz)
            packed.append((np.vstack(verts), np.vstack(tris)) if verts else (np.zeros((0, 3)), np.zeros((0, 3), int)))
        for k in (edges_, edges_ + 1):
            sides = np.array(layers[k]).reshape(-1, 4, 3)
            if k == edges_:
                rails = walls(sides, new)
            else:
                sides = np.concatenate([sides, rails])
            packed.append(sides)
        return origin, packed
    tiles = spread(pack, list(out))
    size = [sum(len(p[k][1]) if k < edges_ else len(p[k]) for _, p in tiles.values()) for k in range(edges_ + 2)]
    with open(f"{DATA}/surfaces.pkl", "wb") as f:
        pickle.dump(dict(tiles=tiles, urban=[town(e, t["cover"]) for e in g.edges], edges=g.edges), f)
    print("triangles: asphalt, pavement, green, deck, deck pavement, paint; edges: soft, railing", size, round(time.time() - clock), "s")


if __name__ == "__main__":
    build()
