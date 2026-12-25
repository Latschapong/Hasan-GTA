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
from scipy import ndimage, sparse
from scipy.sparse.linalg import splu
from scipy.spatial import cKDTree
from skimage.graph import MCP_Geometric

from regions import AIRPORT_Z, BORDER, CELL, DATA, EXTRA_ROADS, GATES, PAD, REGIONS, SIZE, in_airport, in_pad, reserved, sample, to_cell
from sources import shapes, table
import tidy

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
    "ring": (2.5, 7.0, 0, 0.05, 0),  # roundabouts, made by tidy.py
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
                        if (roads[i][0] == "rail") != (roads[j][0] == "rail") and Graph.above(roads, i, j, e) is not None:
                            continue  # tracks that end or part on a bridge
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
        bi, bj = bridge(i), bridge(j)
        if min(ends) < 8 and not ((ki == "rail") != (kj == "rail") and bi != bj):
            return None  # it ends here, so it joins
        if "motorway" in (ki, kj):
            if ki == kj:
                return i
            m, o = (i, j) if ki == "motorway" else (j, i)
            if roads[o][0] == "rail":
                return o if bridge(o) and not bridge(m) else m
            return m if bridge(m) and not bridge(o) else o
        if ki == kj == "rail":
            return None
        if "rail" in (ki, kj):  # see cross_rails
            return None if bi == bj else i if bi else j
        if bi != bj and (ki == "primary" or kj == "primary"):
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


def untie(e):
    """A road that crosses itself becomes several roads that meet at a junction."""
    line = shapely.LineString(e["p"])
    if line.is_simple:
        return [e]
    p = e["p"]
    for i in range(len(p) - 1):
        for j in range(i + 2, len(p) - 1):
            x = shapely.intersection(shapely.LineString(p[i:i + 2]), shapely.LineString(p[j:j + 2]))
            if x.geom_type != "Point" or (i == 0 and j == len(p) - 2) or e["bridge"][i] or e["bridge"][j]:
                continue
            x = np.array([[x.x, x.y]])
            parts = [(np.vstack([p[:i + 1], x]), e["bridge"][:i + 2]), (np.vstack([x, p[i + 1:j + 1], x]), e["bridge"][i:j + 2]), (np.vstack([x, p[j + 1:]]), e["bridge"][j:])]
            return [q for points, bridge in parts for q in untie(dict(e, p=points, bridge=bridge)) if length_of(q) > 1]
    return [e]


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


def follow_banks(g, water, level, ground):
    """A road along a lake or river stays on the bank: the water makes room. Only real crossings become bridges."""
    water, ground, level = water.copy(), ground.copy(), level.copy()
    spots = []
    for e in g.edges:
        p = e["p"]
        if len(p) < 3:
            continue
        wet = sample(water.astype(np.float32), p[:, 0], p[:, 1]) > 0.35
        way = np.gradient(p, axis=0)
        side = np.column_stack([-way[:, 1], way[:, 0]]) / (np.hypot(*way.T) + 1e-9)[:, None]
        for a, b in runs(wet):
            m = np.arange(a, b)
            dry = []
            for sign in (-1, 1):
                far = [sample(water.astype(np.float32), *(p[m] + side[m] * sign * off).T) < .5 for off in (8, 14, 20)]
                dry.append(np.mean(np.any(far, axis=0)))
            # land right beside it, over a longer stretch: it follows the bank
            if (b - a) * STEP > 45 and max(dry) > .7 or (b - a) * STEP > 25 and max(dry) > .9 and min(dry) < .5:
                spots.append((p[max(0, a - 2):b + 2], KINDS[e["kind"]][1] / 2 + 6))
    if spots:
        q = np.vstack([p for p, _ in spots])
        w = np.concatenate([np.full(len(p), r) for p, r in spots])
        rows, cols = np.nonzero(water)
        here = np.column_stack([cols, rows]) * CELL - BORDER
        d, i = cKDTree(q).query(here)
        hit = d < w[i] + 1
        ground[rows[hit], cols[hit]] = level[rows[hit], cols[hit]] + 1.6
        water[rows[hit], cols[hit]] = False
    # crumbs of land in the river, and puddles
    parts, count = ndimage.label(~water)
    size = np.bincount(parts.ravel(), minlength=count + 1)
    crumb = (size[parts] < 170) & ~water
    _, near = ndimage.distance_transform_edt(~water, return_indices=True)
    ground[crumb] = level[near[0], near[1]][crumb] - 1.5
    level[crumb] = level[near[0], near[1]][crumb]
    water |= crumb
    parts, count = ndimage.label(water)
    drop = water & (np.bincount(parts.ravel(), minlength=count + 1)[parts] < 25)
    ground[drop], water[drop] = level[drop] + .8, False
    print("roads along the water", len(spots))
    return water, ground, level


def solve_heights(g, ground, water, level):
    """Heights for all road points, all at once: close to the ground, without bumps, flat at junctions,
    never too steep, and with room under bridges."""
    pts, link_a, link_b, link_l, link_s = [g.nodes], [], [], [], []
    count = len(g.nodes)
    half = np.zeros(len(g.nodes))
    halves = [half]
    bends, weight, hump = [], [], []  # hump: how much steeper the road may get over 5 m
    for e in g.edges:
        ids = np.concatenate([[e["a"]], np.arange(count, count + len(e["p"]) - 2), [e["b"]]]).astype(int)
        count += len(e["p"]) - 2
        pts.append(e["p"][1:-1])
        w = KINDS[e["kind"]][1] / 2
        halves.append(np.full(len(e["p"]) - 2, w))
        half[[e["a"], e["b"]]] = np.maximum(half[[e["a"], e["b"]]], w)
        e["ids"] = ids
        link_a.append(ids[:-1])
        link_b.append(ids[1:])
        link_l.append(np.maximum(np.hypot(*np.diff(e["p"], axis=0).T), 0.5))
        link_s.append(np.full(len(ids) - 1, KINDS[e["kind"]][3]))
        for k in range(1, len(ids) - 1):
            bends.append((ids[k - 1], ids[k], ids[k + 1], link_l[-1][k - 1], link_l[-1][k]))
            weight.append({"motorway": 3, "rail": 2.5, "trunk": 2, "primary": 2, "secondary": 1.6}.get(e["kind"], 1.2))
            hump.append({"motorway": .025, "rail": .03, "trunk": .035, "primary": .04, "secondary": .045, "tertiary": .05}.get(e["kind"], .06))
    pts, half = np.vstack(pts), np.concatenate(halves)
    a, b, ln, st = map(np.concatenate, (link_a, link_b, link_l, link_s))
    calm = ndimage.gaussian_filter(ground, 2.5)
    want = sample(calm, pts[:, 0], pts[:, 1])
    wet = sample(water.astype(np.float32), pts[:, 0], pts[:, 1]) > 0.35
    fixed = np.min([np.hypot(*(pts - (PAD[0] + x, PAD[1] + y)).T) for (x, y), _ in GATES], axis=0) < 9
    want = np.where(fixed, PAD[2], want)
    port = in_airport(pts[:, 0], pts[:, 1], 26)  # the road in front of the terminal is as flat as the airport
    fixed, want = fixed | port, np.where(port, AIRPORT_Z, want)
    lowest = np.where(wet, sample(ndimage.maximum_filter(level, 5), pts[:, 0], pts[:, 1]) + 2.4, -1e9)
    deck = wet.copy()
    # beside the water a road stays above it
    away, near = ndimage.distance_transform_edt(~water, return_indices=True)
    beside = (sample(away.astype(np.float32), pts[:, 0], pts[:, 1]) * CELL < 14) & ~wet & ~fixed
    lowest = np.where(beside, sample(level[near[0], near[1]], pts[:, 0], pts[:, 1], order=0) + 0.9, lowest)

    # crossings on two levels: find the closest point of each road
    pairs = []
    lines = [shapely.LineString(e["p"]) for e in g.edges]
    tree = shapely.STRtree(lines)
    qa, qb = tree.query(lines, predicate="crosses")
    for i, j in zip(qa, qb):
        if i >= j:
            continue
        x = shapely.intersection(lines[i], lines[j])
        shared = {g.edges[i]["a"], g.edges[i]["b"]} & {g.edges[j]["a"], g.edges[j]["b"]}
        for pt in getattr(x, "geoms", [x]):
            if pt.geom_type != "Point":
                continue
            c = np.array([pt.x, pt.y])
            if any(np.hypot(*(g.nodes[n] - c)) < 1 for n in shared):
                continue
            ei, ej = g.edges[i], g.edges[j]
            up = i if ei["bridge"][np.argmin(np.hypot(*(ei["p"] - c).T))] else j if ej["bridge"][np.argmin(np.hypot(*(ej["p"] - c).T))] \
                else i if ej["kind"] == "motorway" else j
            hi, lo = g.edges[up], g.edges[j if up == i else i]
            for k in np.flatnonzero(np.hypot(*(hi["p"] - c).T) < KINDS[lo["kind"]][1] + 3):
                m = np.argmin(np.hypot(*(lo["p"] - hi["p"][k]).T))
                pairs.append((hi["ids"][k], lo["ids"][m]))
    pairs = np.array(sorted(set(pairs)), int).reshape(-1, 2)
    pairs = pairs[pairs[:, 0] != pairs[:, 1]]
    deck[pairs[:, 0]] = True

    # the rules, as lines of a big sparse system
    rows, cols, vals, goal = [], [], [], []
    size = 0

    def rule(ids, factors, target, strength):
        """ids and factors: one row per rule."""
        nonlocal size
        ids, factors = np.atleast_2d(ids), np.atleast_2d(factors) * np.reshape(strength, (-1, 1))
        n, m = ids.shape
        rows.append(np.repeat(np.arange(size, size + n), m))
        cols.append(ids.ravel())
        vals.append(np.broadcast_to(factors, ids.shape).ravel())
        goal.append(np.broadcast_to(target, n) * np.broadcast_to(strength, n))
        size += n
    free = deck.copy()
    rule(np.arange(count)[:, None], np.ones((count, 1)), want, np.where(fixed, 300.0, np.where(free, 0.004, 0.15)))

    arms = defaultdict(list)
    for e in g.edges:
        for n, s in ((e["a"], 1), (e["b"], -1)):
            q, i = e["p"][::s], e["ids"][::s]
            far = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(q, axis=0).T))])
            m = min(np.searchsorted(far, 7), len(q) - 1)
            arms[n].append((KINDS[e["kind"]][0], (q[m] - q[0]) / max(far[m], .5), i, far, e["kind"]))
    for e in g.edges:
        if e["kind"] == "ring":  # roundabouts are level
            rule(np.column_stack([e["ids"][:-1], e["ids"][1:]]), [[1.0, -1.0]], 0.0, 9.0)
    for n, l in arms.items():
        if len(l) < 2:
            continue
        ring = any(q[4] == "ring" for q in l)
        best = min(((q[0] + r[0] + 2 * float(q[1] @ r[1]), i, j) for i, q in enumerate(l) for j, r in enumerate(l[:i]) if q[1] @ r[1] < -0.5), default=None)
        for i, (_, way, ids, far, kind) in enumerate(l):
            if kind == "ring":
                continue
            for k in (0, 1):  # the first metres of every arm lie in the plane of the main road
                if k + 1 >= len(ids):
                    break
                step = far[k + 1] - far[k]
                f = STEP / max(step, .5)
                if ring or best is None:
                    rule([[ids[k + 1], ids[k]]], [[f, -f]], 0.0, 12.0 if k == 0 else 2.5)
                else:
                    q, r = l[best[1]], l[best[2]]
                    line = (r[1] - q[1]) / (np.hypot(*(r[1] - q[1])) + 1e-9)
                    slope = STEP / (q[3][1] + r[3][1]) * float(way @ line)
                    rule([[ids[k + 1], ids[k], r[2][1], q[2][1]]], [[f, -f, -slope, slope]], 0.0, 14.0 if k == 0 else 2.5)
        if best is not None and not ring:  # straight on without a bump
            q, r = l[best[1]], l[best[2]]
            bends.append((q[2][1], n, r[2][1], max(q[3][1], .5), max(r[3][1], .5)))
            weight.append(1.5)
            hump.append(.05)
    # two roads that lie on each other before they part have the same height there
    crossing = defaultdict(list)
    for i, j in zip(qa, qb):
        x = shapely.intersection(lines[i], lines[j])
        crossing[i, j] = [np.array([q.x, q.y]) for q in getattr(x, "geoms", [x]) if q.geom_type == "Point"
                          and all(np.hypot(*(g.nodes[n] - (q.x, q.y))) > 1 for n in (g.edges[i]["a"], g.edges[i]["b"]))]
    owner = np.concatenate([np.full(len(e["p"]), i) for i, e in enumerate(g.edges)])
    place = np.concatenate([np.arange(len(e["p"])) for e in g.edges])
    every = np.vstack([e["p"] for e in g.edges])
    close = cKDTree(every).query_pairs(20, output_type="ndarray")
    close = close[owner[close[:, 0]] != owner[close[:, 1]]]
    close = np.vstack([close, close[:, ::-1]])
    close = close[np.lexsort((np.hypot(*(every[close[:, 0]] - every[close[:, 1]]).T), owner[close[:, 1]], close[:, 0]))]
    first = np.concatenate([[True], (np.diff(close[:, 0]) != 0) | (np.diff(owner[close[:, 1]]) != 0)])
    level_ids, level_factors, level_strength = [], [], []
    for p, q in close[first]:
        i, j = owner[p], owner[q]
        e, o, m = g.edges[i], g.edges[j], place[q]
        if "rail" in (e["kind"], o["kind"]) or e["ids"][place[p]] in (o["a"], o["b"]):
            continue
        c = every[p]
        if any(np.hypot(*(x - c)) < 35 for x in crossing.get((i, j), []) + crossing.get((j, i), [])):
            continue
        best_ = None
        for k in (m - 1, m):
            if 0 <= k < len(o["p"]) - 1:
                w = o["p"][k + 1] - o["p"][k]
                f = float(np.clip((c - o["p"][k]) @ w / max(w @ w, 1e-6), 0, 1))
                d = np.hypot(*(o["p"][k] + f * w - c))
                if best_ is None or d < best_[0]:
                    best_ = d, k, f
        d, k, f = best_
        both = (KINDS[e["kind"]][1] + KINDS[o["kind"]][1]) / 2
        if {e["kind"], o["kind"]} == {"motorway", "link"}:
            both += 5  # a slip road stays level with the motorway until the striped wedge between them ends
        if d < both + .5 and 0 < k + f < len(o["p"]) - 1:
            level_ids.append((e["ids"][place[p]], o["ids"][k], o["ids"][k + 1]))
            level_factors.append((1.0, f - 1, -f))
            level_strength.append((5.0 if "link" in (e["kind"], o["kind"]) else 2.5) * min(1.0, (both + 1 - d) / 2))
    print("points where roads lie side by side", len(level_ids))
    rule(np.array(level_ids), np.array(level_factors), 0.0, np.array(level_strength))
    v = np.array(bends)
    ids3, l1, l2 = v[:, :3].astype(int), v[:, 3], v[:, 4]
    rule(ids3, np.column_stack([STEP / l1, -STEP / l1 - STEP / l2, STEP / l2]), 0.0, np.array(weight))
    base = sparse.csr_matrix((np.concatenate(vals), (np.concatenate(rows), np.concatenate(cols))), (size, count))
    aim = np.concatenate(goal)
    square, side = (base.T @ base).tocsc(), base.T @ aim

    # The limits. They pull and push until everything fits (ADMM)
    k = STEP / ln
    slope = sparse.csr_matrix((np.concatenate([k, -k]), (np.tile(np.arange(len(ln)), 2), np.concatenate([b, a]))), (len(ln), count))
    high = np.flatnonzero(wet | beside)
    above = sparse.csr_matrix((np.ones(len(high)), (np.arange(len(high)), high)), (len(high), count))
    over = sparse.csr_matrix((np.repeat([1.0, -1.0], len(pairs)), (np.tile(np.arange(len(pairs)), 2), pairs.T.ravel())), (len(pairs), count))
    crest = sparse.csr_matrix((np.concatenate([STEP / l1, -STEP / l1 - STEP / l2, STEP / l2]), (np.tile(np.arange(len(ids3)), 3), ids3.T.ravel())), (len(ids3), count))
    limits = sparse.vstack([slope, crest, above, over]).tocsr()
    top = st * STEP * 0.96
    round_off = np.array(hump) * STEP
    least = np.concatenate([-top, -round_off, lowest[high], np.full(len(pairs), CLEARANCE + .1)])
    most = np.concatenate([top, round_off, np.full(len(high) + len(pairs), 1e9)])
    force = np.concatenate([np.full(len(ln), 3.0), np.full(len(ids3), 6.0), np.full(len(high), .6), np.full(len(pairs), .6)])
    solver = splu((square + limits.T @ sparse.diags(force) @ limits).tocsc(), permc_spec="MMD_AT_PLUS_A", options=dict(SymmetricMode=True), diag_pivot_thresh=0.01)
    z = want.copy()
    value = np.clip(limits @ z, least, most)
    debt = np.zeros(len(value))
    turned = limits.T.tocsr()
    for it in range(1500):
        z = solver.solve(side + turned @ (force * value - debt))
        now = 1.6 * (limits @ z) - 0.6 * value
        new = np.clip(now + debt / force, least, most)
        debt += force * (now - new)
        moved = np.abs(new - value).max()
        value = new
        if it % 50 == 49:
            miss = limits @ z
            miss = np.maximum(np.maximum(least - miss, miss - most), 0).max()
            if miss < 0.04 and moved < 0.01:
                break
    miss = limits @ z
    miss = np.maximum(np.maximum(least - miss, miss - most), 0)
    names = ["slope"] * len(ln) + ["crest"] * len(ids3) + ["above water"] * len(high) + ["bridge"] * len(pairs)
    where = np.concatenate([a, ids3[:, 1], high, pairs[:, 0]])
    shown = []
    for i in np.argsort(-miss)[:400]:
        if miss[i] > .12 and all(np.hypot(*(pts[where[i]] - q)) > 80 for q in shown):
            shown.append(pts[where[i]])
            print("  does not fit:", names[i], round(float(miss[i]), 2), pts[where[i]].round().astype(int))
    print("heights settled after", it + 1, "rounds, worst miss", round(float(miss.max()), 3))
    climb = np.abs(z[b] - z[a]) / ln
    for e in g.edges:
        ids = e["ids"]
        e["z"] = z[ids].copy()
        e["deck"] = deck[ids].copy()
        # Dams carry the road up to 4 m above the ground, a bridge takes over from there.
        # Away from water and crossings only high places get one
        above = z[ids] - want[ids]
        core = e["deck"] | (above > 6.5)
        core = ndimage.binary_propagation(core, mask=core | (above > 4.0))
        core = ndimage.binary_closing(np.pad(core, 8), iterations=5)[8:-8] | core  # no short dams between two bridges
        e["deck"] = core & ((above > 1.5) | e["deck"])
        for s, t in runs(e["deck"]):
            if t - s < 3 and not wet[ids[s:t]].any() and above[s:t].max() < 5:
                e["deck"][s:t] = False
    g.points, g.z, g.half, g.steep_at = pts, z, half, a
    return climb, ln, np.array([z[p[0]] - z[p[1]] for p in pairs])


def calm_rails(g, clean):
    """The tracks: long pieces only, in gentle curves."""
    net = tidy.Net([e for e in g.edges if e["kind"] == "rail"])
    net.gates = set()
    for _ in range(3):
        net.melt()
        at = net.spots()
        for i, (_, p, _, _) in list(net.roads.items()):
            if min(len(at[tidy.key(p[0])]), len(at[tidy.key(p[-1])])) == 1 and tidy.along(p)[-1] < 170:
                del net.roads[i]
    net.flow()
    # where the valley is too narrow for both, the road wins
    lines = [shapely.LineString(e["p"]) for e in clean]
    half = np.array([KINDS[e["kind"]][1] / 2 for e in clean])
    tree = shapely.STRtree(lines)
    for i, (kind, p, b, name) in list(net.roads.items()):
        way = np.gradient(p, axis=0)
        way /= np.hypot(*way.T)[:, None] + 1e-9
        over, slip = np.zeros(len(p), bool), np.zeros(len(p), bool)
        who, which = tree.query(shapely.points(p).tolist(), predicate="dwithin", distance=13)
        for a, j in zip(who, which):
            pt = shapely.Point(p[a])
            if lines[j].distance(pt) < half[j] + 4.5:
                s = lines[j].project(pt)
                q = np.subtract(lines[j].interpolate(s + 4).coords[0], lines[j].interpolate(max(s - 4, 0)).coords[0])
                over[a] |= abs(way[a] @ q) / (np.hypot(*q) + 1e-9) > .8
                slip[a] |= clean[j]["kind"] == "link"
        bad = ndimage.binary_dilation(slip, iterations=2)  # no tracks through an exit of the motorway
        for a, z in runs(ndimage.binary_closing(over, iterations=3)):
            if z - a > 4:
                bad[max(0, a - 2):z + 2] = True
        if bad.any():
            del net.roads[i]
            for a, z in runs(~bad):
                if (z - a) * STEP > 170:
                    net.add(kind, p[a:z], b[a:z], name)
    return [dict(kind=k, p=p, bridge=b, name=n) for k, p, b, n in net.roads.values()]


def cross_rails(rails, clean):
    """Where a railway meets a road: a bridge at main roads, slanted ones and close to junctions; a level crossing with barriers elsewhere."""
    # tight loops and short pieces that hang on nothing are no railway
    rails = [r for r in rails if np.hypot(*(r["p"][0] - r["p"][-1])) > 40 or length_of(r) > 420]
    ends = defaultdict(list)
    for i, r in enumerate(rails):
        for k in (0, -1):
            ends[tuple(np.round(r["p"][k], 1))].append(i)
    group = list(range(len(rails)))
    for _ in range(40):
        for l in ends.values():
            low = min(group[i] for i in l)
            for i in l:
                group[i] = low
    size = defaultdict(float)
    for i, r in enumerate(rails):
        size[group[i]] += length_of(r)
    rails = [dict(r, p=r["p"].copy()) for i, r in enumerate(rails) if size[group[i]] > 420]
    lines = [shapely.LineString(e["p"]) for e in clean]
    tree = shapely.STRtree(lines)
    for r in rails:  # a track that ends in or right behind a road ends in front of it
        for side in (1, -1):
            p = r["p"][::side]
            if len(ends[tuple(np.round(p[0], 1))]) > 1:
                continue
            n = next((n for n in range(min(9, len(p) - 1), -1, -1) if tree.query(shapely.LineString(p[max(0, n - 1):n + 2]), predicate="dwithin", distance=9).size), None)
            if n is not None and len(p) - n > 6:
                r["p"] = p[n + 1:][::side]
    degree = defaultdict(int)
    for e in clean:
        for k in (0, -1):
            degree[tuple(np.round(e["p"][k], 1))] += 1
    count, everything = defaultdict(int), []
    for r in rails:
        ln = shapely.LineString(r["p"])
        r["bridge"] = np.zeros(len(r["p"]), bool)
        found = []
        for j in tree.query(ln, predicate="intersects"):
            e = clean[j]
            x = shapely.intersection(ln, lines[j])
            for q in getattr(x, "geoms", [x]):
                if q.geom_type != "Point":
                    continue
                s, t = ln.project(q), lines[j].project(q)
                u = np.subtract(ln.interpolate(s + 6).coords[0], ln.interpolate(max(s - 6, 0)).coords[0])
                v = np.subtract(lines[j].interpolate(t + 6).coords[0], lines[j].interpolate(max(t - 6, 0)).coords[0])
                square = abs(u[0] * v[1] - u[1] * v[0]) / (np.hypot(*u) * np.hypot(*v) + 1e-9)
                room = [t, lines[j].length - t]
                found.append(dict(s=s, t=t, e=e, square=square, room=min(room), kind=e["kind"], q=np.array([q.x, q.y])))
        for f in found:
            main = f["kind"] in ("primary", "secondary")
            f["way"] = "level"
            if f["kind"] in ("motorway", "link"):
                f["way"] = "road"
            elif sum(abs(o["s"] - f["s"]) < 1 for o in found) > 1 or f["square"] < .72 or f["room"] < 17 or f["kind"] == "ring" or main:
                f["way"] = "road" if main and f["room"] > 85 and f["square"] > .5 else "rail"
        for _ in range(3):  # beside a high bridge the track is still up in the air
            for f in found:
                if f["way"] == "level" and any(o["way"] == "rail" and abs(o["s"] - f["s"]) < 130 for o in found):
                    f["way"] = "rail"
        everything.append((r, found))
    # tracks side by side cross a road all in the same way
    beside = [f for _, found in everything for f in found if f["kind"] not in ("motorway", "link")]
    for _ in range(3):
        for f in beside:
            near = [o for o in beside if np.hypot(*(o["q"] - f["q"])) < 75 and (o["e"] is f["e"] or o["e"]["name"] and o["e"]["name"] == f["e"]["name"])]
            if len({o["way"] for o in near}) > 1 or len(near) > 2:
                road = min(min(o["t"] for o in near), min(o["room"] for o in near)) > 55 and f["kind"] != "ring"
                for o in near:
                    o["way"] = "road" if road else "rail"
        for r, found in everything:
            for f in found:
                if f["way"] == "level" and any(o["way"] == "rail" and abs(o["s"] - f["s"]) < 130 for o in found):
                    f["way"] = "rail"
    for r, found in everything:
        for f in found:
            count[f["way"]] += 1
            f["e"]["bridge"] = np.array(f["e"]["bridge"], bool)
            near = np.hypot(*(f["e"]["p"] - f["q"]).T) < 13
            mine = np.hypot(*(r["p"] - f["q"]).T) < 13
            if f["way"] == "road" and f["kind"] not in ("motorway", "link"):
                f["e"]["bridge"][near] = True
            else:
                f["e"]["bridge"][near] = False
            if f["way"] == "rail":
                r["bridge"][mine] = True
    print("railways cross roads", dict(count))
    return rails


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
    clean, rings = tidy.tidy([e for e in g.edges if e["kind"] != "rail"], t["ground"], t["water"], t["coast"], [e["p"] for e in g.edges if e["kind"] == "rail"])
    print("tidied up", round(time.time() - clock))
    clean = [part for e in clean for part in untie(e)]
    g = Graph.build([(e["kind"], e["p"], e["bridge"], e["name"]) for e in clean + cross_rails(calm_rails(g, clean), clean)])
    g.weld(6)
    g.rings = rings
    with open(f"{DATA}/flat.pkl", "wb") as f:  # for trying out the heights alone
        pickle.dump(g, f)
    for e in g.edges:
        if e["kind"] != "ring":
            e["p"], e["bridge"] = resample(e["p"], flags=e["bridge"].astype(float))
    water, solid, level = follow_banks(g, t["water"], t["level"], t["ground"])
    climb, ln, gaps = solve_heights(g, solid, water, level)
    print("steepest", climb.max().round(3), "share over 20%", (ln[climb > .205].sum() / ln.sum()).round(5), "bridge gaps", len(gaps), gaps.min().round(2))
    bad = climb > .25
    print("steep pieces", bad.sum(), "of", len(bad), [(*(int(c) for c in v), round(float(s), 2)) for v, s in list(zip(g.points[g.steep_at[bad]], climb[bad]))[::5]])
    np.save(f"{DATA}/solid.npy", solid)
    np.save(f"{DATA}/level2.npy", level)
    np.save(f"{DATA}/water2.npy", water)
    with open(f"{DATA}/roads.pkl", "wb") as f:
        pickle.dump(g, f)
    total = defaultdict(float)
    for e in g.edges:
        total[e["kind"]] += length_of(e) / 1000
    print({k: round(v, 1) for k, v in total.items()}, "km;", len(g.edges), "edges", round(time.time() - clock), "s")


if __name__ == "__main__":
    import roads  # so that the saved classes can be loaded from other files
    roads.build()
