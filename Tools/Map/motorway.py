"""One motorway that joins all the towns: a closed ring around the island, and a branch into the south of Zürich.

The real motorways end where one real region meets the next. So they are taken out, and a new line is searched that uses
their old course where it can. Towns are reached over real exits: a road crosses the motorway on another level,
and four slip roads lead up and down. Nothing else touches the motorway.
"""
import numpy as np
import shapely
from scipy import ndimage, sparse
from scipy.sparse.csgraph import dijkstra
from scipy.spatial import cKDTree

from regions import BORDER, CELL, in_pad, reserved, sample, to_cell

STEP = 8            # height cells per cell of the search
RADIUS = 125.0      # tightest curve
# the ring passes near these points, in this order
RING = [(2260, 5275), (1540, 5730), (1080, 5765), (810, 5480), (650, 5030), (890, 4200), (1530, 3420), (1700, 2830), (1420, 2330), (1330, 1960),
        (2050, 1960), (3330, 1760), (4230, 1960), (4980, 2230), (5180, 2950), (5080, 3700), (4940, 4180), (4860, 4900), (4720, 5700), (4400, 5800),
        (3500, 5760), (2900, 5330)]
BRANCH = [(3268, 3990), (3270, 3780), (3200, 3400), (3345, 3060), (3480, 2720), (3640, 2480), (3745, 2240), (4040, 2165)]


class Search:
    def __init__(self, ground, water, coast, streets, old):
        k = STEP
        self.z = ndimage.gaussian_filter(ground, 9)[::k, ::k]
        n = self.n = len(self.z)
        a = np.arange(n) * CELL * k - BORDER
        x, y = np.meshgrid(a, a)
        wet = ndimage.maximum_filter(water, 5)[::k, ::k]
        lake = ndimage.binary_opening(water, iterations=14)[::k, ::k]
        cost = 1 + 1.5 * wet + 25 * lake
        busy = np.zeros((n, n))
        c = np.vstack(streets)
        np.add.at(busy, tuple(self.cell(c).T), 1)
        cost += 1.6 * np.minimum(ndimage.gaussian_filter(busy, 1), 4)
        cost += np.where(coast[::k, ::k] < 75, 40, 0) + np.where(in_pad(x, y, 45) | reserved(x, y, 40), 3000, 0)
        if len(old):
            d = cKDTree(np.vstack(old)).query(np.column_stack([x.ravel(), y.ravel()]))[0].reshape(n, n)
            cost = np.where(d < 20, 1 + (cost - 1) * .15, cost)
        self.cost = cost
        rows, cols, vals = [], [], []
        idx = np.arange(n * n).reshape(n, n)
        for dr, dc in ((0, 1), (1, 0), (1, 1), (1, -1), (1, 2), (2, 1), (1, -2), (2, -1), (1, 3), (3, 1), (1, -3), (3, -1)):
            r0, c0, c1 = np.s_[:n - dr], np.s_[max(0, -dc):n - max(0, dc)], np.s_[max(0, dc):n - max(0, -dc)]
            a_, b_ = idx[r0, c0], idx[dr:, c1]
            ln = np.hypot(dr, dc) * CELL * k
            grade = np.abs(self.z.ravel()[a_] - self.z.ravel()[b_]) / ln
            v = ln * ((cost.ravel()[a_] + cost.ravel()[b_]) / 2 + (grade / .055) ** 2)
            rows.append(a_.ravel()), cols.append(b_.ravel()), vals.append(v.ravel())
        self.graph = sparse.csr_matrix((np.concatenate(vals), (np.concatenate(rows), np.concatenate(cols))), (n * n, n * n))

    def cell(self, p):
        c, r = to_cell(p[..., 0], p[..., 1])
        return np.stack([np.round(r / STEP), np.round(c / STEP)], -1).astype(int).clip(0, self.n - 1)

    def way(self, points):
        c = self.cell(np.array(points, float))
        ids = c[:, 0] * self.n + c[:, 1]
        out = []
        for a, b in zip(ids, ids[1:]):
            _, before = dijkstra(self.graph, directed=False, indices=a, return_predecessors=True)
            path = [b]
            while path[-1] != a:
                path.append(before[path[-1]])
            out += path[::-1][:-1]
        out.append(ids[-1])
        out = np.array(out)
        return np.column_stack([out % self.n, out // self.n]) * float(CELL * STEP) - BORDER


def even_steps(p, step=5.0):
    d = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))])
    t = np.linspace(0, d[-1], int(round(d[-1] / step)) + 1)
    return np.column_stack([np.interp(t, d, p[:, k]) for k in (0, 1)])


def bend(p, closed):
    """Radius of the curve at every point."""
    u = np.roll(p, -1, 0) - p
    v = p - np.roll(p, 1, 0)
    a = np.abs((np.arctan2(u[:, 1], u[:, 0]) - np.arctan2(v[:, 1], v[:, 0]) + np.pi) % (2 * np.pi) - np.pi)
    if not closed:
        a[[0, -1]] = 0
    return np.hypot(*u.T) / np.maximum(a, 1e-6)


def rounded(p, closed, radius=RADIUS):
    """Wide curves: smoothed all over, and more where it is still too tight."""
    p = even_steps(p)
    if closed:
        p = p[:-1]
    mode = "wrap" if closed else "nearest"
    ends = p[[0, -1]].copy()
    p = ndimage.gaussian_filter1d(p, 9, axis=0, mode=mode)
    if not closed:
        p[0], p[-1] = ends
    for _ in range(4000):
        r = bend(ndimage.gaussian_filter1d(p, 1.0, axis=0, mode=mode), closed)
        tight = r < radius
        if not closed:
            tight[:2] = tight[-2:] = False
        if not tight.any():
            break
        w = ndimage.gaussian_filter1d(ndimage.binary_dilation(tight, iterations=6).astype(float), 3, mode=mode)[:, None]
        q = ndimage.gaussian_filter1d(p, 3, axis=0, mode=mode)
        if not closed:
            q[[0, -1]] = p[[0, -1]]
        p = p + w * (q - p)
    return even_steps(np.vstack([p, p[:1]]) if closed else p)


def lines(ground, water, coast, streets, old):
    s = Search(ground, water, coast, streets, old)
    ring = rounded(s.way(RING + RING[:1]), True)
    branch = rounded(s.way(BRANCH), False)
    return ring, branch


# ---- Exits and crossings ----

# name on the signs, and about where. The best road that crosses there gets the slip roads
EXITS = [("Zürich Altstetten", (2420, 5230)), ("Schlieren / Dietikon", (800, 5400)), ("Birmensdorf", (1080, 3870)),
         ("Mettmenstetten / Knonau / Maschwanden", (1650, 3020)), ("Luzern", (1620, 2110)), ("Göschenen / Andermatt", (3990, 1930)),
         ("Goldküste", (5010, 2640)), ("Zollikon", (4930, 3700)), ("Winterthur", (4920, 4400)), ("Flughafen / Oerlikon", (4500, 5830)),
         ("Zürich Nord", (3900, 6030))]
BRANCH_EXITS = [("Zürich Wollishofen / Adliswil", (3400, 2960))]
AWAY = 21.0         # other roads stay this far from the middle of the motorway, unless they cross it
SLIP = 175.0        # a slip road leaves the motorway this far before the crossing
LANE = 11.5         # middle of the lane for speeding up and slowing down
OUT = 44.0          # and meets the other road this far beside the motorway
RANK = {"primary": 0, "secondary": 1, "tertiary": 2, "street": 3.2}


class Course:
    """The motorway as a ruler: s = metres along it, l = metres to the left."""
    def __init__(self, p, closed):
        self.p, self.closed = p, closed
        self.line = shapely.LineString(p)
        self.length = self.line.length
        self.d = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))])

    def at(self, s, l=0.0):
        s = np.asarray(s, float) % self.length if self.closed else np.clip(np.asarray(s, float), 0, self.length)
        here, ahead, behind = (np.column_stack([np.interp(v, self.d, self.p[:, k]) for k in (0, 1)]) for v in (np.atleast_1d(s), np.minimum(np.atleast_1d(s) + 3, self.length), np.maximum(np.atleast_1d(s) - 3, 0)))
        u = ahead - behind
        u /= np.hypot(*u.T)[:, None]
        return here + np.column_stack([-u[:, 1], u[:, 0]]) * np.reshape(l, (-1, 1))

    def apart(self, a, b):
        d = abs(a - b)
        return min(d, self.length - d) if self.closed else d

    def piece(self, a, b):
        """From a to b, going forward."""
        n = max(2, int(round(((b - a) % self.length if self.closed else b - a) / 5)) + 1)
        return self.at(a + np.linspace(0, (b - a) % self.length if self.closed else b - a, n))


def crossings(net, course):
    """Where other roads cross: [s, squareness (1 = right angle), rank, road, metres along that road]"""
    out = []
    for i, (kind, p, _, name) in net.roads.items():
        if kind not in RANK:
            continue
        ln = shapely.LineString(p)
        x = shapely.intersection(ln, course.line)
        for q in getattr(x, "geoms", [x]):
            if q.geom_type != "Point":
                continue
            s, t = course.line.project(q), ln.project(q)
            u = np.subtract(ln.interpolate(min(t + 12, ln.length)).coords[0], ln.interpolate(max(t - 12, 0)).coords[0])
            v = (course.at(s + 6) - course.at(s - 6))[0]
            out.append([s, abs(u[0] * v[1] - u[1] * v[0]) / (np.hypot(*u) * np.hypot(*v) + 1e-9), RANK[kind], i, t])
    return sorted(out)


def install(net, course, exits, report=print):
    """Clears the way for the motorway, then builds it with its exits."""
    found = crossings(net, course)
    kept, spots = [], []
    for name, at in exits:
        want = course.line.project(shapely.Point(at))
        near = [(c[2] * 90 + course.apart(c[0], want) + (1 - c[1]) * 150, c) for c in found
                if course.apart(c[0], want) < 520 and all(course.apart(c[0], s) > 2 * SLIP + 60 for _, s in spots)
                and (course.closed or SLIP + 20 < c[0] < course.length - SLIP - 20)
                and min(c[4], shapely.LineString(net.roads[c[3]][1]).length - c[4]) > 25]
        if not near:
            report("NO ROAD FOR THE EXIT", name)
            continue
        c = min(near, key=lambda q: q[0])[1]
        spots.append((name, c[0]))
        kept.append((c, True))
        report("exit", name, course.at(c[0])[0].round().astype(int), net.roads[c[3]][0], net.roads[c[3]][3], "square", round(c[1], 2))
    for c in sorted(found, key=lambda c: (c[2] - c[1], c[0])):
        if any(c is k for k, _ in kept) or c[1] < .5:
            continue
        gap = min([course.apart(c[0], k[0]) - (SLIP - 40 if exit_ else 0) for k, exit_ in kept] + [1e9])
        if gap > (75 if c[2] < 3 else 130):
            kept.append((c, False))
    # many crossings close together: the motorway runs on pillars above the town
    places = np.sort([c[0] for c, _ in kept])
    dense = {float(s) for s in places if sum(course.apart(s, o) < 330 for o in places) >= 4}
    # new courses of the other roads
    cuts = {}
    for c, exit_ in kept:
        cuts.setdefault(c[3], []).append((c, exit_))
    zones = shapely.union_all([shapely.LineString(course.piece(s - SLIP - 15, s + SLIP + 15)).buffer(OUT + 16, cap_style="flat") for _, s in spots]) if spots else shapely.Point(-1e6, 0)
    strip = course.line.buffer(AWAY, cap_style="flat")
    ways = []
    for i, (kind, p, b, name) in list(net.roads.items()):
        if kind not in RANK:
            continue
        ln = shapely.LineString(p)
        if not ln.intersects(strip) and not ln.intersects(zones):
            continue
        d = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))])
        b = np.zeros(len(b), bool)
        free = ~shapely.contains_xy(shapely.union(strip, zones), p[:, 0], p[:, 1])
        if any(exit_ for _, exit_ in cuts.get(i, [])):  # the road of an exit goes on right behind it
            free = shapely.distance(shapely.points(p), course.line) > OUT + 8
        joined = []
        for c, exit_ in cuts.get(i, []):
            # straight across, at a right angle
            reach = OUT + 10 if exit_ else 26.0
            side = np.sign(float(course_side(course, p, d, c[4])))
            a, z = c[4], c[4]
            l = np.array([course.line.distance(shapely.Point(q)) for q in p])
            k = np.searchsorted(d, c[4])
            left = [n for n in range(k - 1, -1, -1) if l[n] > reach + 14]
            right = [n for n in range(k, len(p)) if l[n] > reach + 14]
            a, z = (left[0] if left else -1), (right[0] if right else len(p))
            mid = course.at(np.full(3, c[0]), np.array([-1, 0, 1]) * reach * side)
            joined.append((a, z, mid, c[0] in dense))
        joined.sort(key=lambda j: j[0])
        del net.roads[i]
        course_, flags, last = [], [], 0

        def close():
            if len(course_) > 1 and shapely.LineString(np.array(course_)).length > 12:
                ways.append((kind, np.array(course_), np.array(flags), name))
        n = 0
        while n < len(p):
            j = next((j for j in joined if j[0] + 1 == n or (j[0] < n < j[1])), None)
            if j:
                joined.remove(j)
                for q in j[2]:
                    course_.append(q), flags.append(not j[3])
                n = max(j[1], n)
                continue
            if free[n]:
                course_.append(p[n]), flags.append(False)
            else:
                close()
                course_, flags = [], []
            n += 1
        close()
    for w in ways:
        net.add(*w)
    # the motorway itself
    nodes = sorted(((s + d * SLIP) % course.length if course.closed else s + d * SLIP) for _, s in spots for d in (-1, 1))
    ends = list(zip(nodes, nodes[1:] + nodes[:1])) if course.closed else list(zip([0.0] + nodes, nodes + [course.length]))
    for a, z in ends:
        p = course.piece(a, z)
        s = np.array([course.line.project(shapely.Point(q)) for q in p])
        high = np.zeros(len(p), bool)
        for c in dense:
            high |= np.array([course.apart(v, c) < 32 for v in s])
        net.add("motorway", p, high, "Autobahn")
    for name, s in spots:
        for ahead in (-1, 1):
            for left in (-1, 1):
                # out to the lane beside the motorway, along it for a while, then away in a curve
                far = np.linspace(0, SLIP, 71)
                l = LANE * soft(far / 40) + (OUT - LANE) * soft((far - 90) / (SLIP - 90))
                q = course.at(s + ahead * (SLIP - far), left * l)
                net.add("link", q, np.zeros(len(q), bool), name)
        for left in (-1, 1):  # the crossing road gets a junction where the slip roads arrive
            q = course.at(s, left * OUT)[0]
            i = min((i for i, r in net.roads.items() if r[0] in RANK), key=lambda i: shapely.LineString(net.roads[i][1]).distance(shapely.Point(q)))
            gap = shapely.LineString(net.roads[i][1]).distance(shapely.Point(q))
            if gap > 3:
                report("slip road misses its road by", round(gap, 1), name)
            m = net.split(i, q)
            for j, r in net.roads.items():
                if r[0] == "link" and np.hypot(*(r[1][-1] - q)) < 1:
                    r[1][-1] = m
    report("crossings kept", len(kept), "of", len(found), "on pillars above", len(dense))
    return spots


def soft(t):
    t = np.clip(t, 0, 1)
    return t * t * (3 - 2 * t)


def course_side(course, p, d, t):
    """+1 if the road crosses from the right of the motorway to its left."""
    a, b = (np.array([np.interp(v, d, p[:, k]) for k in (0, 1)]) for v in (max(t - 8, 0), min(t + 8, d[-1])))
    s = course.line.project(shapely.Point((a + b) / 2))
    v = (course.at(s + 6) - course.at(s - 6))[0]
    w = b - a
    return v[0] * w[1] - v[1] * w[0]


def build(net, ground, water, coast):
    old = [r[1] for r in net.roads.values() if r[0] == "motorway"]
    for i, r in list(net.roads.items()):
        if r[0] in ("motorway", "link"):
            del net.roads[i]
        elif r[0] == "trunk":
            r[0] = "primary"
    ring, branch = lines(ground, water, coast, [r[1] for r in net.roads.values()], old)
    install(net, Course(ring, True), EXITS)
    install(net, Course(branch, False), BRANCH_EXITS)
    return [branch[0], branch[-1]]
