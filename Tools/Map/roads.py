"""Step 2: the road and rail network.

Real roads shrunk to a third would lie on top of each other, so they are taken in order of importance:
motorways first, small streets last, and a street only stays where there is room for it.
Then gaps are closed, crossings become junctions or bridges, and the heights are worked out so that
every road can be driven.
"""
import pickle
import time
from collections import defaultdict

import numpy as np
import shapely
from scipy import ndimage
from scipy.spatial import cKDTree
from skimage.graph import MCP_Geometric

from regions import BORDER, CELL, DATA, EXTRA_ROADS, GATES, PAD, REGIONS, SIZE, in_pad, reserved, sample, to_cell
from sources import shapes, table

# kind: (rank, width in m, distance it needs to other roads, steepest climb, shortest piece worth keeping)
KINDS = {
    "motorway": (0, 17.0, 26, 0.09, 150),
    "trunk": (1, 12.0, 26, 0.12, 60),
    "rail": (2, 4.2, 10, 0.10, 120),
    "primary": (3, 11.5, 28, 0.15, 45),
    "link": (4, 6.5, 15, 0.16, 25),
    "secondary": (5, 10.0, 30, 0.16, 45),
    "tertiary": (6, 8.5, 34, 0.18, 45),
    "street": (7, 7.5, 40, 0.20, 40),
}
SAME = {"unclassified": "street", "residential": "street", "living_street": "street", "pedestrian": "street",
        "standard_gauge": "rail", "narrow_gauge": "rail"}
ORDER = sorted(KINDS, key=lambda k: KINDS[k][0])
STEP = 5.0      # distance between road points
REACH = 600     # the island reaches further than the map square in places
CLEARANCE = 6.0


def resample(p, step=STEP, flags=None):
    d = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))])
    if d[-1] < 0.5:
        return (p[:1], None) if flags is not None else p[:1]
    t = np.linspace(0, d[-1], max(2, int(round(d[-1] / step)) + 1))
    q = np.column_stack([np.interp(t, d, p[:, 0]), np.interp(t, d, p[:, 1])])
    return (q, np.interp(t, d, flags) > 0.5) if flags is not None else q


def flagged(row_flags, name, length):
    """Which part (0..1) of a segment carries a flag such as is_bridge."""
    out = []
    for f in row_flags or []:
        if name in (f["values"] or []):
            out.append(tuple(f["between"]) if f["between"] else (0.0, 1.0))
    return out


def load(region, share):
    t = table(region, "seg")
    cls = t["class"].to_pylist()
    keep = [i for i, c in enumerate(cls) if SAME.get(c, c) in KINDS]
    t = t.take(keep)
    cls = [SAME.get(c, c) for c in t["class"].to_pylist()]
    geoms = shapes(region, t["geometry"])
    flags, rail_flags = t["road_flags"].to_pylist(), t["rail_flags"].to_pylist()
    names = t["names"].to_pylist()
    parts = []
    for g, c, f, rf, nm in zip(geoms, cls, flags, rail_flags, names):
        p = np.asarray(g.coords)
        if p[:, 0].max() < -REACH or p[:, 0].min() > SIZE + REACH or p[:, 1].max() < -REACH or p[:, 1].min() > SIZE + REACH:
            continue
        f = (f or []) + (rf or [])
        if flagged(f, "is_link", 1):
            c = "link"
        if g.length > 25 and any(b - a > 0.5 for a, b in flagged(f, "is_tunnel", 1)):
            continue
        d = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))]) / max(g.length, 1e-6)
        bridge = np.zeros(len(p))
        for a, b in flagged(f, "is_bridge", 1):
            bridge[(d >= a - 1e-3) & (d <= b + 1e-3)] = 1
        parts.append((c, p, bridge, (nm or {}).get("primary") or ""))
    return parts


def strokes(parts):
    """Joins short pieces of the same kind into long roads, always taking the straightest way on."""
    ends = defaultdict(list)
    for i, (c, p, _, _) in enumerate(parts):
        for e in (0, 1):
            ends[(c, *np.round(p[-e], 1))].append((i, e))

    def heading(i, e):
        p = parts[i][1]
        v = (p[0] - p[1]) if e == 0 else (p[-1] - p[-2])
        return v / (np.hypot(*v) + 1e-9)
    partner = {}
    for at in ends.values():
        pairs = sorted((float(np.dot(heading(*a), heading(*b))) - (0.3 if parts[a[0]][3] == parts[b[0]][3] else 0), a, b)
                       for k, a in enumerate(at) for b in at[k + 1:] if a[0] != b[0])
        for dot, a, b in pairs:
            if dot < -0.75 and a not in partner and b not in partner:
                partner[a], partner[b] = b, a
    done, out = set(), []
    for start in sorted(range(len(parts)), key=lambda i: ((i, 0) in partner) + ((i, 1) in partner)):
        if start in done:
            continue
        chain, i, e = [], start, 0 if (start, 0) not in partner else 1
        while i not in done:
            done.add(i)
            c, p, b, n = parts[i]
            chain.append((p, b, n) if e == 0 else (p[::-1], b[::-1], n))
            nxt = partner.get((i, 1 - e))
            if nxt is None:
                break
            i, e = nxt
        p = np.vstack([q[0] if k == 0 else q[0][1:] for k, q in enumerate(chain)])
        b = np.concatenate([q[1] if k == 0 else q[1][1:] for k, q in enumerate(chain)])
        name = max(((n, len(q)) for q, _, n in chain), key=lambda v: (bool(v[0]), v[1]))[0]
        out.append((parts[start][0], p, b, name))
    return out


class Taken:
    """All road points so far, for asking how far away the next road is."""
    def __init__(self):
        self.points, self.kind, self.tree, self.fresh = [], [], None, []

    def add(self, p, rail):
        self.fresh.append((p, np.full(len(p), rail)))
        if sum(len(f[0]) for f in self.fresh) > 1500:
            self.settle()

    def settle(self):
        if self.fresh:
            self.points += [f[0] for f in self.fresh]
            self.kind += [f[1] for f in self.fresh]
            self.fresh = []
            allp, k = np.vstack(self.points), np.concatenate(self.kind)
            self.all, self.rail = allp, k
            self.tree = [cKDTree(allp[~k]) if (~k).any() else None, cKDTree(allp[k]) if k.any() else None]

    def nearest(self, p, rail):
        d, q = np.full(len(p), 1e9), np.zeros_like(p)
        sets = []
        if self.tree and self.tree[int(rail)] is not None:
            tr = self.tree[int(rail)]
            dd, ii = tr.query(p)
            sets.append((dd, tr.data[ii]))
        f = [a for a, k in self.fresh if bool(k[0]) == rail]
        if f:
            f = np.vstack(f)
            m = np.hypot(p[:, None, 0] - f[None, :, 0], p[:, None, 1] - f[None, :, 1])
            j = m.argmin(1)
            sets.append((m[np.arange(len(p)), j], f[j]))
        for dd, qq in sets:
            better = dd < d
            d[better], q[better] = dd[better], qq[better]
        return d, q


def runs(mask):
    edge = np.flatnonzero(np.diff(np.concatenate([[0], mask.astype(int), [0]])))
    return list(zip(edge[::2], edge[1::2]))


def choose(all_strokes, taken):
    kept = []
    for kind in ORDER:
        _, _, need, _, shortest = KINDS[kind]
        rail = kind == "rail"
        for c, p, b, name, key, sea in sorted((s for s in all_strokes if s[0] == kind), key=lambda s: -len(s[1])):
            if len(p) < 2:
                continue
            d, q = taken.nearest(p, rail)
            if not rail:  # keep clear of the tracks, but crossing them is fine
                d2, _ = taken.nearest(p, True)
                free = (d > need) & (d2 >= 11)
            else:
                free = d > need
            for a, z in runs(~free):  # crossing another road: keep going
                if a > 0 and z < len(p) and (z - a) * STEP < 3.2 * max(need, 25):
                    free[a:z] = True
            for a, z in runs(free):
                if (z - a) * STEP < shortest:
                    continue
                pts, br = p[a:z], b[a:z]
                # follow the real road until it meets the other one, then close the gap
                for side in (0, 1):
                    i, step = (a - 1, -1) if side == 0 else (z, 1)
                    tail = []
                    last = d[a] if side == 0 else d[z - 1]
                    while 0 <= i < len(p) and d[i] < last and d[i] > 3:
                        tail.append(i)
                        last = d[i]
                        i += step
                    end = tail[-1] if tail else (a if side == 0 else z - 1)
                    extra = p[tail]
                    if d[end] < need * 1.4 and not rail:
                        extra = np.vstack([extra, q[end][None]])
                    elif d[end] < 14:
                        extra = np.vstack([extra, q[end][None]])
                    if len(extra):
                        nb = np.zeros(len(extra), bool)
                        pts, br = (np.vstack([extra[::-1], pts]), np.concatenate([nb, br])) if side == 0 else (np.vstack([pts, extra]), np.concatenate([br, nb]))
                kept.append((kind, pts, br, name))
                taken.add(resample(pts), rail)
        taken.settle()
    return kept


def smooth(p, times=2):
    p = p.copy()
    for _ in range(times):
        if len(p) > 2:
            p[1:-1] = (p[:-2] + 2 * p[1:-1] + p[2:]) / 4
    return p


class Graph:
    """Junctions (nodes) and the roads between them (edges)."""
    def __init__(self):
        self.edges = []  # dict(kind, p, bridge, name)

    @staticmethod
    def build(roads):
        g = Graph()
        lines = [shapely.LineString(p) for _, p, _, _ in roads]
        tree = shapely.STRtree(lines)
        cuts = defaultdict(list)       # road -> points where it is cut
        over = []                      # (upper road, lower road, point)
        a, b = tree.query(lines, predicate="intersects")
        for i, j in zip(a, b):
            if i >= j:
                continue
            x = shapely.intersection(lines[i], lines[j])
            for pt in getattr(x, "geoms", [x]):
                if pt.geom_type == "LineString":
                    pt = shapely.Point(pt.coords[0])
                if pt.geom_type != "Point":
                    continue
                c = np.array([pt.x, pt.y])
                up = Graph.above(roads, i, j, c)
                if up is None:
                    cuts[i].append(c)
                    cuts[j].append(c)
                else:
                    over.append((up, j if up == i else i, c))
        # ends that touch the middle of another road
        for i, ln in enumerate(lines):
            for e in (roads[i][1][0], roads[i][1][-1]):
                for j in tree.query(shapely.Point(e).buffer(7)):
                    if j != i and lines[j].distance(shapely.Point(e)) < 7:
                        cuts[j].append(e)
                        cuts[i].append(e)
        for i, (kind, p, br, name) in enumerate(roads):
            ln = lines[i]
            at = sorted({0.0, ln.length, *(round(ln.project(shapely.Point(c)), 1) for c in cuts[i])})
            d = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))])
            for s, t in zip(at, at[1:]):
                if t - s < 1.0:
                    continue
                m = (d > s + 0.3) & (d < t - 0.3)
                ends = [np.asarray(ln.interpolate(v).coords[0]) for v in (s, t)]
                mid = float(np.interp((s + t) / 2, d, br.astype(float))) > .5
                g.edges.append(dict(kind=kind, p=np.vstack([ends[0], p[m], ends[1]]), bridge=np.concatenate([[mid], br[m], [mid]]), name=name))
        g.over = over
        return g

    @staticmethod
    def above(roads, i, j, c):
        """Which of two crossing roads goes over the other one; None = they meet at a junction."""
        def bridge(k):
            p = roads[k][1]
            n = np.argmin(np.hypot(*(p - c).T))
            near = roads[k][2][max(0, n - 3):n + 4]
            return near.any()
        ki, kj = roads[i][0], roads[j][0]
        ends = [min(np.hypot(*(roads[k][1][e] - c)) for e in (0, -1)) for k in (i, j)]
        if min(ends) < 8:
            return None  # it ends here, so it joins
        bi, bj = bridge(i), bridge(j)
        if "motorway" in (ki, kj):
            if ki == kj:
                return i
            m, o = (i, j) if ki == "motorway" else (j, i)
            return m if bridge(m) and not bridge(o) else o
        if ki == kj == "rail":
            return None
        if bi != bj and (ki in ("primary", "trunk") or kj in ("primary", "trunk") or "rail" in (ki, kj)):
            up = i if bi else j
            return up if roads[up][0] != "street" else None
        return None

    def weld(self, radius):
        """Junctions closer than radius become one; tiny edges disappear."""
        ends = np.array([e["p"][k] for e in self.edges for k in (0, -1)])
        rail = np.repeat([e["kind"] == "rail" for e in self.edges], 2)
        parent = np.arange(len(ends))

        def find(a):
            while parent[a] != a:
                parent[a] = parent[parent[a]]
                a = parent[a]
            return a
        for a, b in cKDTree(ends).query_pairs(radius):
            if rail[a] and rail[b] and np.hypot(*(ends[a] - ends[b])) > 4:
                continue
            parent[find(a)] = find(b)
        root = np.array([find(a) for a in range(len(ends))])
        ids, node = np.unique(root, return_inverse=True)
        centre = np.column_stack([np.bincount(node, ends[:, k]) / np.bincount(node) for k in (0, 1)])
        rank = np.array([KINDS[e["kind"]][0] for e in self.edges for _ in (0, 1)])
        for n in range(len(ids)):  # the more important road keeps its line
            m = np.flatnonzero(node == n)
            if len(m) > 1:
                best = m[rank[m] == rank[m].min()]
                centre[n] = ends[best].mean(0)
        kept, seen = [], {}
        for i, e in enumerate(self.edges):
            a, b = node[2 * i], node[2 * i + 1]
            length = np.hypot(*np.diff(e["p"], axis=0).T).sum()
            if a == b and length < 60:
                continue
            p = e["p"].copy()
            da, db = centre[a] - p[0], centre[b] - p[-1]
            t = np.linspace(0, 1, len(p))
            s = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))])
            wa, wb = np.clip(1 - s / 25, 0, 1), np.clip(1 - (s[-1] - s) / 25, 0, 1)
            if s[-1] < 50:
                wa, wb = 1 - t, t
            p += wa[:, None] * da + wb[:, None] * db
            p[0], p[-1] = centre[a], centre[b]
            key = (min(a, b), max(a, b), round(length / 40), e["kind"] == "rail")
            if key in seen and e["kind"] != "motorway":
                continue
            seen[key] = 1
            e.update(p=p, a=int(a), b=int(b))
            kept.append(e)
        self.edges, self.nodes = kept, centre

    def degree(self):
        d = np.zeros(len(self.nodes), int)
        for e in self.edges:
            d[e["a"]] += 1
            d[e["b"]] += 1
        return d

    def prune(self, shortest):
        """Removes short dead ends."""
        for _ in range(3):
            d = self.degree()
            before = len(self.edges)
            self.edges = [e for e in self.edges if not (min(d[e["a"]], d[e["b"]]) == 1 and
                          shapely.LineString(e["p"]).length < shortest and self.inside(e["p"]) and e["kind"] != "rail")]
            if len(self.edges) == before:
                break

    @staticmethod
    def inside(p):
        return True

    def parts(self, rails=False):
        parent = list(range(len(self.nodes)))

        def find(a):
            while parent[a] != a:
                parent[a] = parent[parent[a]]
                a = parent[a]
            return a
        for e in self.edges:
            if rails or e["kind"] != "rail":
                parent[find(e["a"])] = find(e["b"])
        return np.array([find(a) for a in range(len(self.nodes))])


def length_of(e):
    return float(np.hypot(*np.diff(e["p"], axis=0).T).sum())


class Pathfinder:
    """Finds the gentlest way over the hills, on a 12 m grid."""
    K = 4

    def __init__(self, ground, water, coast):
        k = self.K
        z = ground[::k, ::k]
        gy, gx = np.gradient(z, CELL * k)
        slope = ndimage.maximum_filter(np.hypot(gx, gy), 3)
        self.cost = 1 + (slope / 0.10) ** 2 + 25 * water[::k, ::k]
        a = np.arange(z.shape[0]) * CELL * k - BORDER
        self.cost += np.where(coast[::k, ::k] < 45, 60, 0) + np.where(in_pad(*np.meshgrid(a, a), 14) | reserved(*np.meshgrid(a, a), 12), 2000, 0)

    def cells(self, p):
        c, r = to_cell(p[:, 0], p[:, 1])
        return np.column_stack([np.round(r / self.K), np.round(c / self.K)]).astype(int).clip(0, len(self.cost) - 1)

    def way(self, starts, goals):
        """From any of the start points to the goal that is easiest to reach."""
        mcp = MCP_Geometric(self.cost)
        far, _ = mcp.find_costs([tuple(c) for c in np.unique(self.cells(starts), axis=0)])
        to = self.cells(goals)
        best = int(np.argmin(far[to[:, 0], to[:, 1]]))
        path = np.array(mcp.traceback(tuple(to[best])), float)[:, ::-1] * CELL * self.K - BORDER
        start = starts[np.argmin(np.hypot(*(starts - path[0]).T))]
        path = np.vstack([start, path[1:-1], goals[best]])
        return smooth(resample(smooth(path, 6)), 6)


def inner(edges):
    return np.vstack([e["p"] for e in edges]) if edges else np.zeros((0, 2))


def connect(g, ground, water, coast):
    """New roads between the regions, then one for every piece of the network that still hangs alone."""
    finder = Pathfinder(ground, water, coast)
    added = []
    for name, kind, a, b in EXTRA_ROADS:
        roads = inner([e for e in g.edges if e["kind"] != "rail"])
        spots = [roads[np.argsort(np.hypot(*(roads - np.array(q)).T))[:1]] if snap else np.array([q], float) for q, snap in (a, b)]
        path = finder.way(*spots)
        g.join(kind, path, name)
        added.append((name, round(length_of(dict(p=path)))))
    for (gx, gy), (dx, dy) in GATES:  # the demo street
        gate = np.array([PAD[0] + gx, PAD[1] + gy])
        out = gate + 20 * np.array([dx, dy])
        path = finder.way(out[None], inner([e for e in g.edges if e["kind"] not in ("rail", "motorway", "link")]))
        path = np.vstack([gate, resample(np.vstack([gate + 8 * np.array([dx, dy]), path[1:]]))])
        g.join("tertiary", path, "Bernstrasse")
        added.append(("Bernstrasse", round(length_of(dict(p=path)))))
    # a road along the coast: joins neighbouring dead ends
    d = g.degree()
    ends = {}
    for e in g.edges:
        for n in (e["a"], e["b"]):
            if e["kind"] != "rail" and d[n] == 1 and 0 < sample(coast, *g.nodes[n])[0] < 330:
                ends[n] = g.nodes[n]
    ends = sorted(ends.values(), key=lambda p: np.arctan2(p[1] - SIZE / 2, p[0] - SIZE / 2))
    for a, b in zip(ends, ends[1:] + ends[:1]):
        if 60 < np.hypot(*(a - b)) < 1100:
            path = finder.way(a[None], b[None])
            busy = cKDTree(inner([e for e in g.edges if e["kind"] != "rail"])).query(path)[0] < 26
            if length_of(dict(p=path)) < 2.2 * np.hypot(*(a - b)) + 150 and busy.mean() < max(0.3, 70 / length_of(dict(p=path))):
                g.join("tertiary", path, "Küstenstrasse")
                added.append(("Küstenstrasse", round(length_of(dict(p=path)))))
    for _ in range(90):
        part = g.parts()
        size = defaultdict(float)
        for e in g.edges:
            if e["kind"] != "rail":
                size[part[e["a"]]] += length_of(e)
        order = sorted(size, key=size.get, reverse=True)
        if len(order) < 2:
            break
        small = order[1]
        if size[small] < 260:
            g.edges = [e for e in g.edges if e["kind"] == "rail" or part[e["a"]] == order[0]]
            break
        ok = [e for e in g.edges if e["kind"] not in ("rail", "motorway")]
        mine = [e for e in ok if part[e["a"]] == small] or [e for e in g.edges if part[e["a"]] == small and e["kind"] != "rail"]
        starts, goals = inner(mine), inner([e for e in ok if part[e["a"]] != small])
        if not len(starts):
            g.edges = [e for e in g.edges if e["kind"] == "rail" or part[e["a"]] != small]
            continue
        path = finder.way(starts, goals)
        g.join("tertiary", path, "Verbindigsstrass")
        added.append(("", round(length_of(dict(p=path)))))
    else:
        raise RuntimeError("the road network does not come together")
    return added


def join(self, kind, path, name):
    """Adds one road and makes junctions where it touches others."""
    roads = [(e["kind"], e["p"], e["bridge"], e["name"]) for e in self.edges] + [(kind, path, np.zeros(len(path), bool), name)]
    # only the touched edges need cutting
    new = shapely.LineString(path)
    lines = [shapely.LineString(e["p"]) for e in self.edges]
    keep, touched = [], []
    for e, ln in zip(self.edges, lines):
        (touched if ln.distance(new) < 7 else keep).append(e)
    part = Graph.build([(e["kind"], e["p"], e["bridge"], e["name"]) for e in touched] + [roads[-1]])
    self.edges = keep + part.edges
    self.weld(6)


Graph.join = join


def solve_heights(g, ground, water, level):
    """Heights for all road points: close to the ground, never too steep, with room under bridges."""
    pts, link_a, link_b, link_l, link_s = [g.nodes], [], [], [], []
    count = len(g.nodes)
    half = np.zeros(len(g.nodes))
    halves, flags = [half], [np.zeros(len(g.nodes), bool)]
    for e in g.edges:
        p, b = resample(e["p"], flags=e["bridge"].astype(float))
        if e["kind"] != "rail":
            p[1:-1] = smooth(p, 2)[1:-1]
        e["p"], e["bridge"] = p, b
        ids = np.concatenate([[e["a"]], np.arange(count, count + len(p) - 2), [e["b"]]]).astype(int)
        count += len(p) - 2
        pts.append(p[1:-1])
        w = KINDS[e["kind"]][1] / 2
        halves.append(np.full(len(p) - 2, w))
        flags.append(b[1:-1])
        half[[e["a"], e["b"]]] = np.maximum(half[[e["a"], e["b"]]], w)
        e["ids"] = ids
        link_a.append(ids[:-1])
        link_b.append(ids[1:])
        link_l.append(np.hypot(*np.diff(p, axis=0).T))
        link_s.append(np.full(len(p) - 1, KINDS[e["kind"]][3]))
    pts, half, flag = np.vstack(pts), np.concatenate(halves), np.concatenate(flags)
    a, b, ln, st = map(np.concatenate, (link_a, link_b, link_l, link_s))
    ln = np.maximum(ln, 0.5)
    calm = ndimage.gaussian_filter(ground, 2.2)
    want = sample(calm, pts[:, 0], pts[:, 1])
    wet = sample(water.astype(np.float32), pts[:, 0], pts[:, 1]) > 0.35
    fixed = np.min([np.hypot(*(pts - (PAD[0] + x, PAD[1] + y)).T) for (x, y), _ in GATES], axis=0) < 9
    want = np.where(fixed, PAD[2], want)
    lowest = np.where(wet, sample(ndimage.maximum_filter(level, 5), pts[:, 0], pts[:, 1]) + 2.4, -1e9)
    deck = wet.copy()

    # crossings on two levels: find the closest point of each road
    owner = np.full(count, -1)
    for i, e in enumerate(g.edges):
        owner[e["ids"][1:-1]] = i
    pairs = []
    lines = [shapely.LineString(e["p"]) for e in g.edges]
    tree = shapely.STRtree(lines)
    qa, qb = tree.query(lines, predicate="crosses")
    for i, j in zip(qa, qb):
        if i >= j or {g.edges[i]["a"], g.edges[i]["b"]} & {g.edges[j]["a"], g.edges[j]["b"]}:
            continue
        x = shapely.intersection(lines[i], lines[j])
        for pt in getattr(x, "geoms", [x]):
            if pt.geom_type != "Point":
                continue
            c = np.array([pt.x, pt.y])
            ei, ej = g.edges[i], g.edges[j]
            up = i if ei["bridge"][np.argmin(np.hypot(*(ei["p"] - c).T))] else j if ej["bridge"][np.argmin(np.hypot(*(ej["p"] - c).T))] \
                else i if ej["kind"] == "motorway" else j
            hi, lo = g.edges[up], g.edges[j if up == i else i]
            sin = 0.5
            for k in np.flatnonzero(np.hypot(*(hi["p"] - c).T) < KINDS[lo["kind"]][1] / 2 / sin + 3):
                m = np.argmin(np.hypot(*(lo["p"] - hi["p"][k]).T))
                pairs.append((hi["ids"][k], lo["ids"][m]))
    pairs = np.array(sorted(set(pairs)), int).reshape(-1, 2)
    deck[pairs[:, 0]] = True

    z = np.maximum(want, lowest)
    z[pairs[:, 0]] = np.maximum(z[pairs[:, 0]], z[pairs[:, 1]] + CLEARANCE)
    n = np.maximum(np.bincount(a, minlength=count) + np.bincount(b, minlength=count), 1)
    for it in range(3200):
        if it < 1800:  # neighbours pull each other, the ground pulls too; after that only the limits count
            pull = np.bincount(a, z[b], count) + np.bincount(b, z[a], count)
            z = 0.62 * z + 0.35 * pull / n + 0.03 * want
        for _ in range(3):
            dz = z[b] - z[a]
            extra = np.sign(dz) * np.maximum(np.abs(dz) - st * ln * 0.97, 0) * 0.5
            z += (np.bincount(a, extra, count) - np.bincount(b, extra, count)) / np.sqrt(n)
        z = np.maximum(z, lowest)
        miss = np.maximum(CLEARANCE - (z[pairs[:, 0]] - z[pairs[:, 1]]), 0)
        z = z + np.bincount(pairs[:, 0], miss * .7, count) - np.bincount(pairs[:, 1], miss * .3, count)
        z = np.maximum(z, lowest)
        z[fixed] = PAD[2]
    climb = np.abs(z[b] - z[a]) / ln
    for e in g.edges:
        ids = e["ids"]
        e["z"] = z[ids].copy()
        e["deck"] = deck[ids].copy()
        # a bridge starts where the road is high above the ground
        high = z[ids] - want[ids] > 3.2
        near = ndimage.binary_dilation(e["deck"] | (e["bridge"] & high), iterations=6)
        e["deck"] |= near & high
    g.points, g.z, g.half, g.steep_at = pts, z, half, a
    return climb, ln, np.array([z[p[0]] - z[p[1]] for p in pairs])


def shape_ground(g, ground, water):
    """Cuts and dams: the ground meets every road at the right height."""
    p, z, w = [], [], []
    for e in g.edges:
        solid = ~e["deck"]
        t = np.arange(0, len(e["p"]) - 0.99, 0.34)
        i = np.minimum(t.astype(int), len(e["p"]) - 2)
        f = (t - i)[:, None]
        ok = solid[i] & solid[i + 1]
        p.append(((1 - f) * e["p"][i] + f * e["p"][i + 1])[ok])
        z.append(((1 - f[:, 0]) * e["z"][i] + f[:, 0] * e["z"][i + 1])[ok])
        w.append(np.full(ok.sum(), KINDS[e["kind"]][1] / 2 + (0.6 if e["kind"] in ("rail", "motorway") else 2.2)))
    p, z, w = np.vstack(p), np.concatenate(z), np.concatenate(w)
    c, r = to_cell(p[:, 0], p[:, 1])
    mark = np.ones(ground.shape, bool)
    ri, ci = np.round(r).astype(int), np.round(c).astype(int)
    ok = (ri >= 0) & (ci >= 0) & (ri < mark.shape[0]) & (ci < mark.shape[1])
    mark[ri[ok], ci[ok]] = False
    rows, cols = np.nonzero((ndimage.distance_transform_edt(mark) * CELL < 45) & ~water)
    here = np.column_stack([cols, rows]) * CELL - BORDER
    d, i = cKDTree(p).query(here, k=4, workers=-1)
    edge = d - w[i]
    best = edge.argmin(1)
    k = np.arange(len(here))
    far, zz = np.maximum(edge[k, best] - 2.2, 0), z[i[k, best]] - 0.22
    out = ground.copy()
    keep = in_pad(here[:, 0], here[:, 1], 2)
    rows, cols, far, zz = rows[~keep], cols[~keep], far[~keep], zz[~keep]
    out[rows, cols] = np.clip(ground[rows, cols], zz - far * 0.62, zz + far * 0.85)
    return out


def build():
    clock = time.time()
    t = dict(np.load(f"{DATA}/terrain.npz"))
    wet_field = t["water"].astype(np.float32)
    everything = []
    for r in REGIONS:
        share = t["w_" + r.key]
        for c, p, b, name in strokes(load(r, share)):
            p, b = resample(p, flags=b)
            if len(p) < 3 or b is None:
                continue
            ok = (sample(share, p[:, 0], p[:, 1]) > 0.88) & (p > -REACH).all(1) & (p < SIZE + REACH).all(1)
            ok &= (sample(t["coast"], p[:, 0], p[:, 1]) > 55) & ~in_pad(p[:, 0], p[:, 1], 5) & ~reserved(p[:, 0], p[:, 1], 9 if c != "rail" else 3)
            wet = sample(wet_field, p[:, 0], p[:, 1]) > 0.5
            for s, e in runs(wet):
                if (e - s) * STEP > 130 and not b[s:e].any():  # ferries and roads through a lake
                    ok[s:e] = False
            for s, e in runs(ok):
                if e - s > 3:
                    everything.append((c, p[s:e], b[s:e], name, r.key, 0))
    print("strokes", len(everything), round(time.time() - clock))
    kept = choose(everything, Taken())
    print("kept", len(kept), round(time.time() - clock))
    g = Graph.build([(k, smooth(p, 1), b, n) for k, p, b, n in kept])
    g.weld(9)
    g.prune(28)
    new = connect(g, t["ground"], t["water"], t["coast"])
    print("new connections (m)", len(new), sum(v for _, v in new), round(time.time() - clock))
    g.weld(6)
    climb, ln, gaps = solve_heights(g, t["ground"], t["water"], t["level"])
    print("steepest", climb.max().round(3), "share over 20%", (ln[climb > .205].sum() / ln.sum()).round(5), "bridge gaps", len(gaps), gaps.min().round(2))
    bad = climb > .25
    print("steep pieces", bad.sum(), "of", len(bad), [(*(int(c) for c in v), round(float(s), 2)) for v, s in list(zip(g.points[g.steep_at[bad]], climb[bad]))[::5]])
    ground = shape_ground(g, t["ground"], t["water"])
    with open(f"{DATA}/roads.pkl", "wb") as f:
        pickle.dump(g, f)
    np.save(f"{DATA}/ground2.npy", ground)
    total = defaultdict(float)
    for e in g.edges:
        total[e["kind"]] += length_of(e) / 1000
    print({k: round(v, 1) for k, v in total.items()}, "km;", len(g.edges), "edges", round(time.time() - clock), "s")


if __name__ == "__main__":
    import roads  # so that the saved classes can be loaded from other files
    roads.build()
