"""Turns the raw road network into one that makes sense to drive on.

Shrinking the real map leaves ends that just miss the next road, streets that run into the motorway, kinks and
needle-sharp corners. Here every road is followed from junction to junction and put right:
main roads flow, side roads meet them squarely, dead ends reach the next road, and real roundabouts are round.
"""
from collections import defaultdict

import numpy as np
import shapely
from scipy import ndimage
from scipy.spatial import cKDTree

import airport
import motorway
from regions import BORDER, CELL, GATES, PAD, REGIONS, SIZE, in_pad, reserved, sample, to_cell
from sources import table, shapes

RANK = {"motorway": 0, "trunk": 1, "primary": 2, "link": 2.5, "secondary": 3, "tertiary": 4, "street": 5, "ring": 1.5, "rail": 2}
RADIUS = {"motorway": 70, "trunk": 35, "primary": 24, "secondary": 20, "tertiary": 16, "street": 11, "link": 22, "ring": 5, "rail": 45}
FAST = ("motorway", "link")
APART = 32.0      # junctions on one road are at least this far apart
RING = 12.5       # roundabout, from its middle to the middle of the lane


def steps(p):
    return np.hypot(*np.diff(p, axis=0).T)


def along(p):
    return np.concatenate([[0], np.cumsum(steps(p))])


def respace(p, b, step=5.0):
    d = along(p)
    t = np.linspace(0, d[-1], max(2, int(round(d[-1] / step)) + 1))
    return np.column_stack([np.interp(t, d, p[:, 0]), np.interp(t, d, p[:, 1])]), np.interp(t, d, b.astype(float)) > .5


def unit(v):
    return v / (np.hypot(*v) + 1e-9)


def cross(a, b):
    return float(a[0] * b[1] - a[1] * b[0])


def leave(p, reach=12.0):
    """Direction in which a road leaves its first point."""
    d = along(p)
    k = np.searchsorted(d, reach)
    return unit(p[min(k, len(p) - 1)] - p[0])


def turn(p):
    """Radius of the curve at every inner point."""
    u = np.diff(p, axis=0)
    ln = np.hypot(*u.T) + 1e-9
    u = u / ln[:, None]
    bend = np.arccos(np.clip((u[:-1] * u[1:]).sum(1), -1, 1))
    return (ln[:-1] + ln[1:]) / 2 / np.maximum(bend, 1e-6)


def fair(p, radius, pinned, rounds=400):
    """Irons out bends that are tighter than the radius (one value per point); pinned points stay."""
    p = p.copy()
    if len(p) < 3:
        return p
    for _ in range(rounds):
        tight = np.zeros(len(p), bool)
        tight[1:-1] = turn(p) < radius[1:-1]
        if not (tight & ~pinned).any():
            near = ndimage.binary_dilation(tight, iterations=1)
            if not (near & ~pinned).any():
                break
        move = ndimage.binary_dilation(tight, iterations=2) & ~pinned
        q = p.copy()
        q[1:-1] = (p[:-2] + 2 * p[1:-1] + p[2:]) / 4
        p[move] = q[move]
    return p


def key(q):
    return round(float(q[0]), 1), round(float(q[1]), 1)


class Net:
    """Roads from junction to junction. Two roads meet where their end points are the same."""
    def __init__(self, edges):
        self.roads = {}
        self.count = 0
        self.circles = []  # roundabouts that have to be
        for e in edges:
            self.add(e["kind"], e["p"], e["bridge"], e["name"])
        self.gates = {key((PAD[0] + x, PAD[1] + y)) for (x, y), _ in GATES}

    def add(self, kind, p, b, name, number=None):
        p = np.array(p, float)
        p[0], p[-1] = np.round(p[0], 1), np.round(p[-1], 1)
        if len(p) < 2 or (key(p[0]) == key(p[-1]) and along(p)[-1] < 90):
            return None
        q, f = respace(p, np.asarray(b))
        q[0], q[-1] = p[0], p[-1]
        if number is None:
            self.count += 1
            number = self.count
        self.roads[number] = [kind, q, f, name]
        return number

    def spots(self):
        """Junction -> the road ends there, as (road, side); side 0 = start."""
        out = defaultdict(list)
        for i, (_, p, _, _) in self.roads.items():
            out[key(p[0])].append((i, 0))
            out[key(p[-1])].append((i, 1))
        return out

    def seen_from(self, i, side):
        p = self.roads[i][1]
        return p if side == 0 else p[::-1]

    def replace(self, i, side, p, b=None):
        """New course of a road, given as seen from one side."""
        kind, _, _, name = self.roads.pop(i)
        b = np.zeros(len(p), bool) if b is None else b
        return self.add(kind, p if side == 0 else p[::-1], b if side == 0 else b[::-1], name, i)

    def flags(self, i, side):
        b = self.roads[i][2]
        return b if side == 0 else b[::-1]

    def split(self, i, q):
        """Cuts a road at the point next to q and returns that point (or an end, if it is close)."""
        kind, p, b, name = self.roads[i]
        ln = shapely.LineString(p)
        s = ln.project(shapely.Point(q))
        if s < 6:
            return p[0]
        if s > ln.length - 6:
            return p[-1]
        d = along(p)
        m = np.round(np.asarray(ln.interpolate(s).coords[0]), 1)
        k = np.searchsorted(d, s)
        del self.roads[i]
        self.add(kind, np.vstack([p[:k], m]), np.append(b[:k], b[min(k, len(b) - 1)]), name)
        self.add(kind, np.vstack([m, p[k:]]), np.append(b[min(k, len(b) - 1)], b[k:]), name)
        return m

    def move(self, old, new, bend=45.0):
        """Moves a junction; the roads there bend along."""
        new = np.round(np.asarray(new, float), 1)
        for i, side in list(self.spots()[old]):
            if i not in self.roads:
                continue
            for s in (0, 1):
                p = self.seen_from(i, s) if i in self.roads else None
                if p is not None and key(p[0]) == old:
                    p = p.copy()
                    far = along(p)
                    reach = min(bend, far[-1])
                    p += np.clip(1 - far / reach, 0, 1)[:, None] * (new - p[0])
                    b = self.flags(i, s)
                    i = self.replace(i, s, p, b)
                    if i is None:
                        break


    def clear(self, zone):
        """Removes the streets that lie in a rectangle."""
        x0, y0, x1, y1 = zone
        for i, (kind, p, _, _) in list(self.roads.items()):
            if kind in ("street", "tertiary") and ((p > (x0, y0)) & (p < (x1, y1))).all(1).mean() > .4:
                del self.roads[i]
        self.melt()

    def lay(self, kind, points, name):
        """A road drawn by hand, from the road next to its first point to the road next to its last one."""
        p = np.array(points, float)
        for k in (0, -1):
            here = shapely.Point(p[k])
            i = min((i for i, r in self.roads.items() if r[0] not in ("motorway", "link")), key=lambda i: shapely.LineString(self.roads[i][1]).distance(here))
            p[k] = self.split(i, p[k])
        for _ in range(3):  # rounder
            p = np.vstack([p[:1], np.stack([.75 * p[:-1] + .25 * p[1:], .25 * p[:-1] + .75 * p[1:]], 1).reshape(-1, 2)[1:-1], p[-1:]])
        self.add(kind, p, np.zeros(len(p), bool), name)
        ends = self.spots()  # what is left over behind the new junctions
        for q in (p[0], p[-1]):
            for i, side in ends[key(q)]:
                other = self.seen_from(i, 1 - side)[0]
                if len(ends[key(other)]) == 1 and along(self.roads[i][1])[-1] < 70:
                    del self.roads[i]
        self.melt()

    def parts(self):
        parent = {}

        def find(a):
            parent.setdefault(a, a)
            while parent[a] != a:
                parent[a] = parent[parent[a]]
                a = parent[a]
            return a
        for _, p, _, _ in self.roads.values():
            parent[find(key(p[0]))] = find(key(p[-1]))
        return {i: find(key(r[1][0])) for i, r in self.roads.items()}

    def needed(self, i):
        """Would the network fall apart without this road?"""
        road = self.roads.pop(i)
        a, b = key(road[1][0]), key(road[1][-1])
        links = defaultdict(list)
        for _, p, _, _ in self.roads.values():
            links[key(p[0])].append(key(p[-1]))
            links[key(p[-1])].append(key(p[0]))
        seen, todo = {a}, [a]
        while todo and b not in seen:
            for n in links[todo.pop()]:
                if n not in seen:
                    seen.add(n)
                    todo.append(n)
        self.roads[i] = road
        return b not in seen

    # ---- Steps ----

    def melt(self):
        """Two roads that meet end to end are one road."""
        while True:
            for at, l in self.spots().items():
                if len(l) != 2 or l[0][0] == l[1][0] or at in self.gates:
                    continue
                (i, s), (j, t) = l
                a, b = self.roads[i], self.roads[j]
                if ("motorway" in (a[0], b[0])) and a[0] != b[0]:
                    continue
                p, q = self.seen_from(i, 1 - s), self.seen_from(j, t)
                if key(p[0]) == key(q[-1]) and along(p)[-1] + along(q)[-1] < 130:
                    continue
                f = np.concatenate([self.flags(i, 1 - s), self.flags(j, t)[1:]])
                kind = a[0] if along(a[1])[-1] > along(b[1])[-1] else b[0]
                name = a[3] if along(a[1])[-1] > along(b[1])[-1] else b[3]
                del self.roads[i], self.roads[j]
                self.add(kind, np.vstack([p, q[1:]]), f, name)
                break
            else:
                return


    def together(self, shortest=APART):
        """Junctions that are almost at the same spot become one."""
        for _ in range(3000):
            at = self.spots()
            best = None
            for i, (kind, p, _, _) in self.roads.items():
                a, b = key(p[0]), key(p[-1])
                ln = along(p)[-1]
                if a == b or ln >= shortest or len(at[a]) < 3 or len(at[b]) < 3 or kind in FAST or {a, b} & self.gates:
                    continue
                if best is None or ln < best[0]:
                    best = ln, i, a, b
            if best is None:
                return
            _, i, a, b = best
            rank = [min(RANK[self.roads[j][0]] for j, _ in at[n] if j != i) for n in (a, b)]
            to = np.array(a if rank[0] < rank[1] else b if rank[1] < rank[0] else (np.array(a) + b) / 2)
            del self.roads[i]
            self.move(a, to)
            self.move(b, to)
            self.twins()

    def twins(self):
        """Two roads between the same junctions, side by side: one is enough."""
        seen = defaultdict(list)
        for i, (_, p, _, _) in self.roads.items():
            seen[tuple(sorted((key(p[0]), key(p[-1]))))].append(i)
        for l in seen.values():
            l.sort(key=lambda i: (RANK[self.roads[i][0]], along(self.roads[i][1])[-1]))
            for k, i in enumerate(l[1:], 1):
                for j in l[:k]:
                    if j in self.roads and shapely.hausdorff_distance(shapely.LineString(self.roads[i][1]), shapely.LineString(self.roads[j][1])) < 24:
                        self.roads.pop(i, None)
                        break

    def flow(self):
        """Main roads run through junctions without a kink. Junctions move with the most important road."""
        spots = self.spots()
        partner = {}
        for at, l in spots.items():
            pairs = []
            for n, a in enumerate(l):
                for b in l[n + 1:]:
                    if a[0] == b[0]:
                        continue
                    ra, rb = RANK[self.roads[a[0]][0]], RANK[self.roads[b[0]][0]]
                    dot = float(leave(self.seen_from(*a), 20) @ leave(self.seen_from(*b), 20))
                    if dot < -0.35:
                        pairs.append((max(ra, rb) + abs(ra - rb) + dot, a, b))
            for _, a, b in sorted(pairs):
                if a not in partner and b not in partner:
                    partner[a], partner[b] = b, a
        done, chains = set(), []
        for i in sorted(self.roads, key=lambda i: ((i, 0) in partner) + ((i, 1) in partner)):
            if i in done:
                continue
            chain, j, s = [], i, 0 if (i, 0) not in partner else 1
            while j not in done:
                done.add(j)
                chain.append((j, s))
                nxt = partner.get((j, 1 - s))
                if nxt is None:
                    break
                j, s = nxt
            chains.append(chain)
        chains.sort(key=lambda c: (min(RANK[self.roads[j][0]] for j, _ in c), -sum(len(self.roads[j][1]) for j, _ in c)))
        fixed = {g: np.array(g) for g in self.gates}
        new = {}
        for chain in chains:
            pts, rad, cuts = [], [], [0]
            for j, s in chain:
                p = self.seen_from(j, s).copy()
                far = along(p)
                for end, at in ((0, key(p[0])), (1, key(p[-1]))):
                    if at in fixed:
                        d = far if end == 0 else far[-1] - far
                        shift = fixed[at] - (p[0] if end == 0 else p[-1])
                        p += np.clip(1 - d / min(45, max(far[-1], 1)), 0, 1)[:, None] * shift
                pts.append(p if not pts else p[1:])
                rad += [RADIUS[self.roads[j][0]]] * len(pts[-1])
                cuts.append(cuts[-1] + len(p) - 1)
            p = np.vstack(pts)
            names = [key(self.seen_from(*chain[0])[0])] + [key(self.seen_from(j, s)[-1]) for j, s in chain]
            pinned = np.zeros(len(p), bool)
            pinned[[0, -1]] = True
            for c, n in zip(cuts, names):
                pinned[c] |= n in fixed
            p = fair(p, np.array(rad, float), pinned)
            for c, n in zip(cuts, names):
                fixed.setdefault(n, np.round(p[c], 1))
            for (j, s), a, b in zip(chain, cuts, cuts[1:]):
                new[j, s] = p[a:b + 1]
        for (j, s), p in new.items():
            p = p.copy()
            old = self.seen_from(j, s)
            p[0], p[-1] = fixed[key(old[0])], fixed[key(old[-1])]
            self.replace(j, s, p, self.flags(j, s))

    def square(self, sharp=56):
        """Side roads that leave at a needle-sharp angle are led to the main road squarely, a bit further on."""
        limit = np.cos(np.radians(sharp))
        failed = set()
        for _ in range(600):
            best = None
            for at, l in self.spots().items():
                if at in self.gates or len(l) < 3:
                    continue
                ways = [leave(self.seen_from(*q), 14) for q in l]
                for m in range(len(l)):
                    for n in range(len(l)):
                        (i, s), (j, t) = l[m], l[n]
                        if i == j or (at, i, s) in failed or ways[m] @ ways[n] < limit:
                            continue
                        ri, rj = RANK[self.roads[i][0]], RANK[self.roads[j][0]]
                        if self.roads[i][0] in FAST and self.roads[j][0] in FAST:
                            continue
                        # the one that goes straight on at this junction stays
                        on = [max([-(ways[k] @ w) for w in ways]) for k in (m, n)]
                        if (ri, -on[0]) < (rj, -on[1]):
                            continue
                        best = at, i, s, j, t
                        break
                    if best:
                        break
                if best:
                    break
            if best is None:
                return
            at, i, s, j, t = best
            if not self.lead(i, s, j, t):
                failed.add((at, i, s))

    def crowded(self):
        """At most four roads meet at a junction, if one of the small ones can go."""
        for at in list(self.spots()):
            while True:
                l = self.spots().get(at, [])
                small = sorted((along(self.roads[i][1])[-1], i) for i, _ in l if self.roads[i][0] == "street" and along(self.roads[i][1])[-1] < 260)
                small = [i for _, i in small if not self.needed(i)]
                if len(l) <= 4 or not small:
                    break
                del self.roads[small[0]]

    def off_motorway(self, close=20.0, away=36.0):
        """No junction on top of a motorway: it moves to the side where most of its roads are."""
        lines = [shapely.LineString(r[1]) for r in self.roads.values() if r[0] == "motorway"]
        moved = 0
        for at, l in list(self.spots().items()):
            kinds = {self.roads[i][0] for i, _ in l}
            if len(l) < 3 or at in self.gates or kinds & {"motorway", "link", "ring"}:
                continue
            here = shapely.Point(at)
            line = min(lines, key=here.distance)
            s = line.project(here)
            if here.distance(line) > close or not 30 < s < line.length - 30:
                continue
            foot = np.asarray(line.interpolate(s).coords[0])
            way = unit(np.asarray(line.interpolate(s + 5).coords[0]) - np.asarray(line.interpolate(s - 5).coords[0]))
            left = np.array([-way[1], way[0]])
            ends = [shapely.LineString(self.seen_from(*q)).interpolate(70).coords[0] for q in l]
            side = 1 if sum(np.sign((np.asarray(e) - foot) @ left) for e in ends) >= 0 else -1
            self.move(at, foot + left * side * away, 110.0)
            moved += 1
            print("junction moved off the motorway", at, "to", (foot + left * side * away).round())
        return moved

    def bend_in(self, least=74):
        """Side roads swing round in front of the junction and meet the main road (almost) squarely, as real ones do."""
        moved = 0
        for at, l in self.spots().items():
            kinds = [self.roads[i][0] for i, _ in l]
            if len(l) < 3 or at in self.gates or "ring" in kinds or "motorway" in kinds or len({i for i, _ in l}) < len(l):
                continue
            ways = [leave(self.seen_from(*q), 14) for q in l]
            angle = np.degrees([np.arctan2(w[1], w[0]) for w in ways]) % 360
            pairs = [(RANK[kinds[a]] + RANK[kinds[b]] + 2 * float(ways[a] @ ways[b]) - 3 * (kinds[a] == kinds[b] == "link"), a, b)
                     for a in range(len(l)) for b in range(a) if ways[a] @ ways[b] < -.5]
            main = set(min(pairs)[1:]) if pairs else {int(np.argmin([RANK[k] for k in kinds]))}
            goal = angle.copy()
            for _ in range(80):  # they push each other apart, the main road does not give way
                push = np.zeros(len(l))
                order = np.argsort(goal % 360)
                need = min(least, 350 / len(l))
                for a, b in zip(order, np.roll(order, -1)):
                    lack = need - (goal[b] - goal[a]) % 360
                    if lack > 0:
                        push[a] -= lack / 2
                        push[b] += lack / 2
                push[list(main)] = 0
                goal += push * .6
            for k, (i, s) in enumerate(l):
                turn_ = (goal[k] - angle[k] + 180) % 360 - 180
                if k in main or abs(turn_) < 6 or abs(turn_) > 80 or kinds[k] == "link":
                    continue
                p, f = self.seen_from(i, s), self.flags(i, s)
                far = along(p)
                reach = min(20 + abs(turn_) * .45, far[-1] - 12)
                if reach < 18:
                    continue
                n = int(np.searchsorted(far, reach))
                out = np.array([np.cos(np.radians(goal[k])), np.sin(np.radians(goal[k]))])
                back = unit(p[min(n + 2, len(p) - 1)] - p[max(n - 2, 0)])
                a, b = p[0] + out * 9, p[n]  # straight for a car's length, then a curve
                size = np.hypot(*(b - a))
                t = np.linspace(0, 1, 9)[:, None]
                curve = (1 - t) ** 3 * a + 3 * t * (1 - t) ** 2 * (a + out * size * .35) + 3 * t ** 2 * (1 - t) * (b - back * size * .35) + t ** 3 * b
                new = np.vstack([p[0], p[0] + out * 4.5, curve, p[n + 1:]])
                line = shapely.LineString(new)
                near = [r[1] for j, r in self.roads.items() if j != i and np.abs(r[1] - p[0]).max(1).min() < 60]
                before = shapely.LineString(p)
                if not line.is_simple or any(shapely.get_num_geometries(shapely.intersection(line, shapely.LineString(q))) > shapely.get_num_geometries(shapely.intersection(before, shapely.LineString(q))) for q in near):
                    continue
                b_ = np.zeros(len(new), bool)
                if len(p) > n + 1:
                    b_[-(len(p) - n - 1):] = f[n + 1:]
                self.replace(i, s, new, b_)
                moved += 1
        return moved

    def lead(self, i, s, j, t):
        side, main = self.seen_from(i, s), self.seen_from(j, t)
        ln = shapely.LineString(main)
        gap = shapely.distance(shapely.points(side), ln)
        far = along(side)
        away = np.flatnonzero(gap > 21)
        if not len(away) or far[-1] - far[away[0]] < 12:
            if not self.needed(i) and far[-1] < 400 and np.median(gap) < 21:
                del self.roads[i]
                return True
            return False
        k = away[0]
        d = ln.project(shapely.Point(side[k]))
        if d < APART * .8 or d > ln.length - APART * .8:
            return False
        foot = np.asarray(ln.interpolate(d).coords[0])
        if self.roads[j][0] in FAST:
            return False
        flags = self.flags(i, s)[k:]
        foot = self.split(j, foot)
        course = [foot]
        way = unit(side[k] - foot)
        course += [foot + way * r for r in (5, 10)]
        p = np.vstack([course, side[k:]])
        q, _ = respace(p, np.zeros(len(p), bool))
        pinned = np.zeros(len(q), bool)
        pinned[[0, 1, -1]] = True
        q = fair(q, np.full(len(q), RADIUS[self.roads[i][0]], float), pinned)
        b = np.zeros(len(q), bool)
        m = min(len(b), len(flags))
        b[-m:] = flags[-m:]
        self.replace(i, s, q, b)
        return True

    def doubled(self):
        """A lesser road right beside another one adds nothing."""
        for i in sorted(self.roads, key=lambda i: (-RANK[self.roads[i][0]], len(self.roads[i][1]))):
            kind, p, _, _ = self.roads[i]
            if kind in FAST or kind == "primary" or len(p) < 6:
                continue
            others = [r for j, r in self.roads.items() if j != i and r[0] != "motorway"]
            q = np.vstack([r[1] for r in others])
            near = np.abs(q - p.mean(0)).max(1) < np.ptp(p, axis=0).max() + 30
            if not near.any():
                continue
            d = cKDTree(q[near]).query(p)[0]
            far = along(p)
            inner = (far > 25) & (far < far[-1] - 25)
            if inner.sum() > 3 and (d[inner] < 17).mean() > .45 and not self.needed(i):
                del self.roads[i]

    def handles(self):
        """A street that leaves a road and comes straight back leads nowhere."""
        for i in sorted(self.roads, key=lambda i: len(self.roads[i][1])):
            kind, p, _, _ = self.roads[i]
            if kind != "street" or along(p)[-1] > 230 or self.needed(i):
                continue
            a, b = p[0], p[-1]
            if np.hypot(*(a - b)) < 5:
                loop = p
            else:
                back = [r[1] for j, r in self.roads.items() if j != i and {key(r[1][0]), key(r[1][-1])} == {key(a), key(b)}]
                if not back:
                    continue
                q = min(back, key=lambda q: along(q)[-1])
                loop = np.vstack([p, q if key(q[0]) == key(b) else q[::-1]])
            if abs(shapely.Polygon(loop).buffer(0).area) < 3600:
                del self.roads[i]



    def finish(self, finder, q):
        """The end of a motorway goes on as a main road, up to a roundabout on the next one."""
        i = min((i for i, r in self.roads.items() if r[0] == "motorway"), key=lambda i: min(np.hypot(*(self.roads[i][1][k] - q)) for k in (0, -1)))
        s = 0 if np.hypot(*(self.roads[i][1][0] - q)) < np.hypot(*(self.roads[i][1][-1] - q)) else 1
        p = self.seen_from(i, s)
        goals = [r[1] for r in self.roads.values() if r[0] in ("primary", "secondary", "tertiary")]
        goals = np.vstack(goals)
        goals = goals[np.hypot(*(goals - (p[0] + 90 * unit(p[0] - p[6]))).T) < 260]
        way, goal = finder.path(p[:1], goals, 420, finder.roads(self))
        course = finder.cut(self, i, finder.polish(way, p[0], goal))
        j = min((j for j, r in self.roads.items() if r[0] not in FAST), key=lambda j: shapely.LineString(self.roads[j][1]).distance(shapely.Point(course[-1])))
        course[-1] = self.split(j, course[-1])
        self.add("primary", course, np.zeros(len(course), bool), "Autobahnzubringer")
        self.circles.append(course[-1])
        print("the motorway ends at", course[-1].round(), "after", round(along(course)[-1]), "m")

    def stubs(self, finder, coast):
        """Dead ends: reach the next road, or go, or (streets only) stay as a quiet cul-de-sac."""
        for _ in range(3):
            self.melt()
            changed = 0
            for at, l in list(self.spots().items()):
                if len(l) != 1 or at in self.gates or l[0][0] not in self.roads:
                    continue
                i, s = l[0]
                if key(self.seen_from(i, s)[0]) != at:
                    continue
                kind, _, _, name = self.roads[i]
                p, f = self.seen_from(i, s), self.flags(i, s)
                # a pier out into the water leads nowhere
                dry = np.flatnonzero(sample(finder.wet, p[:, 0], p[:, 1]) < .4)
                if kind != "motorway" and len(dry) and 0 < dry[0] < len(p) - 5:
                    self.replace(i, s, p[dry[0] + 2:], f[dry[0] + 2:])
                    changed += 1
                    continue
                size = along(p)[-1]
                if kind == "street" and size < 45 or kind == "link" and size < 160:
                    del self.roads[i]
                    changed += 1
                    continue
                limit = {"street": 130, "tertiary": 420, "link": 260}.get(kind, 900)
                q = finder.reach(self, i, p, limit, coast)
                if q is not None:
                    new = np.vstack([q[::-1], p[1:]])
                    hit = q[-1]
                    j = min((j for j in self.roads if j != i and self.roads[j][0] not in ("motorway", "link")),
                            key=lambda j: shapely.LineString(self.roads[j][1]).distance(shapely.Point(hit)))
                    new[0] = self.split(j, hit)
                    flags = np.concatenate([np.zeros(len(q) - 1, bool), f])
                    if kind == "motorway":
                        self.add("primary", new[:len(q)], flags[:len(q)], "Autobahnanschluss")
                    else:
                        self.replace(i, s, new, flags)
                    changed += 1
                elif size < 80 and kind != "motorway":
                    del self.roads[i]
                    changed += 1
            if not changed:
                break
        self.melt()

    def one_piece(self, finder, coast):
        """Everything is connected in the end."""
        for _ in range(200):
            part = self.parts()
            size = defaultdict(float)
            for i, (kind, p, _, _) in self.roads.items():
                size[part[i]] += along(p)[-1]
            order = sorted(size, key=size.get, reverse=True)
            if len(order) < 2:
                return
            small = order[1]
            mine = [i for i in self.roads if part[i] == small]
            ok = [i for i in mine if self.roads[i][0] not in FAST]
            q = None
            if size[small] > 260 and ok:
                q = finder.between(self, ok, [i for i in self.roads if part[i] != small and self.roads[i][0] not in FAST])
            if q is None:
                for i in mine:
                    del self.roads[i]
                continue
            path, i, j = q
            path[0] = self.split(i, path[0])
            path[-1] = self.split(j, path[-1])
            self.add("tertiary", path, np.zeros(len(path), bool), "Verbindigsstrass")
        raise RuntimeError("the road network does not come together")

    def roundabouts(self, real, tracks):
        """Real roundabouts, big enough to drive around."""
        made = []
        tracks = [q for q in tracks if len(q) > 1]
        if not len(real):
            return made
        for c in real:
            at = self.spots()
            names = [n for n, l in at.items() if len(l) >= 3 and n not in self.gates]
            d = np.hypot(*(np.array(names) - c).T)
            n = names[int(np.argmin(d))]
            if d.min() > 40 or any(np.hypot(*(np.array(n) - m)) < 90 for m in made):
                continue
            arms = at[n]
            if len(arms) > 6 or any(self.roads[i][0] in ("motorway", "ring") for i, _ in arms) or len({i for i, _ in arms}) < len(arms):
                continue
            middle = np.array(n)
            mine = {i for i, _ in arms}
            if any(along(self.roads[i][1])[-1] < 46 for i in mine):
                continue
            clear = min(shapely.LineString(r[1]).distance(shapely.Point(middle)) for i, r in self.roads.items() if i not in mine)
            clear = min([clear] + [shapely.LineString(q).distance(shapely.Point(middle)) + 8 for q in tracks])
            if clear < 34 or in_pad(*middle, 40):
                continue
            ends = []
            for i, s in arms:
                p, f = self.seen_from(i, s), self.flags(i, s)
                r = np.hypot(*(p - middle).T)
                k = int(np.flatnonzero(r > RING + 16)[0]) if (r > RING + 16).any() else -1
                if k < 0:
                    ends = None
                    break
                ends.append([np.arctan2(*(p[k] - middle)[::-1]), i, s, p[k:], f[k:]])
            if ends is None:
                continue
            ends.sort(key=lambda e: e[0])
            angle = np.array([e[0] for e in ends])
            for _ in range(60):  # the arms need some room between them
                gap = np.diff(np.append(angle, angle[0] + 2 * np.pi))
                push = np.maximum(np.radians(50) - gap, 0) / 2
                angle += np.roll(push, 1) - push
            if np.diff(np.append(angle, angle[0] + 2 * np.pi)).min() < np.radians(42):
                continue
            on = [np.round(middle + RING * np.array([np.cos(a), np.sin(a)]), 1) for a in angle]
            for (_, i, s, p, f), a, q in zip(ends, angle, on):
                out = np.array([np.cos(a), np.sin(a)])
                course = np.vstack([q, q + out * 5, q + out * 10, p])
                bent, _ = respace(course, np.zeros(len(course), bool), 4)
                pinned = np.zeros(len(bent), bool)
                pinned[[0, 1, 2, -1]] = True
                bent = fair(bent, np.full(len(bent), RADIUS[self.roads[i][0]], float), pinned)
                b = np.zeros(len(bent), bool)
                m = min(len(b), len(f))
                b[-m:] = f[-m:]
                self.replace(i, s, bent, b)
            for k in range(len(on)):
                a, b = angle[k], angle[(k + 1) % len(on)] + (2 * np.pi if k == len(on) - 1 else 0)
                t = np.linspace(a, b, max(3, int((b - a) * RING / 2.5)))
                ring = middle + RING * np.column_stack([np.cos(t), np.sin(t)])
                ring[0], ring[-1] = on[k], on[(k + 1) % len(on)]
                self.count += 1
                self.roads[self.count] = ["ring", ring, np.zeros(len(ring), bool), "Kreisel"]
            made.append(middle)
        return made


class Scout:
    """Looks for the best line for a new piece of road: gentle, dry and not on top of other roads."""
    K = 3

    def __init__(self, ground, water, coast):
        k = self.K
        self.wet = water.astype(np.float32)
        z = ndimage.gaussian_filter(ground, 1.5)[::k, ::k]
        gy, gx = np.gradient(z, CELL * k)
        self.cost = 1 + (np.hypot(gx, gy) / 0.13) ** 2 + 9 * water[::k, ::k]
        a = np.arange(z.shape[0]) * CELL * k - BORDER
        x, y = np.meshgrid(a, a)
        self.cost += np.where(coast[::k, ::k] < 40, 200, 0) + np.where(in_pad(x, y, 14) | reserved(x, y, 12), 5000, 0)

    def cell(self, p):
        c, r = to_cell(p[..., 0], p[..., 1])
        return np.stack([np.round(r / self.K), np.round(c / self.K)], -1).astype(int).clip(0, len(self.cost) - 1)

    def roads(self, net, skip=()):
        busy = np.zeros(self.cost.shape, np.float32)
        for i, (kind, p, _, _) in net.roads.items():
            if i not in skip:
                c = self.cell(p)
                busy[c[:, 0], c[:, 1]] = 6 if kind not in FAST else 90
        return ndimage.maximum_filter(busy, 3)

    def path(self, start, goals, reach, busy):
        from skimage.graph import MCP_Geometric
        s = self.cell(start)
        k = int(reach / (CELL * self.K)) + 4
        lo = np.maximum(s.min(0) - k, 0)
        hi = np.minimum(s.max(0) + k + 1, len(self.cost))
        c = self.cell(goals)
        ok = ((c >= lo) & (c < hi)).all(1)
        if not ok.any():
            return None
        c, goals = c[ok] - lo, goals[ok]
        box = np.s_[lo[0]:hi[0], lo[1]:hi[1]]
        mcp = MCP_Geometric(self.cost[box] + busy[box])
        far, _ = mcp.find_costs([tuple(v) for v in np.unique(s - lo, axis=0)])
        cost = far[c[:, 0], c[:, 1]]
        n = int(np.argmin(cost))
        if not np.isfinite(cost[n]) or cost[n] > 2000:
            return None
        way = (np.array(mcp.traceback(tuple(c[n]))) + lo)[:, ::-1] * CELL * self.K - BORDER
        return way.astype(float), goals[n]

    @staticmethod
    def polish(way, a, b, first=None):
        p = np.vstack([a, way[1:-1], b])
        p, _ = respace(p, np.zeros(len(p), bool))
        for _ in range(12):
            p[1:-1] = (p[:-2] + 2 * p[1:-1] + p[2:]) / 4
        return fair(p, np.full(len(p), 16.0), np.isin(np.arange(len(p)), (0, len(p) - 1)))

    def cut(self, net, i, p):
        """Stops at the first other road on the way."""
        ln = shapely.LineString(p)
        best = None
        for j, (kind, q, _, _) in net.roads.items():
            if kind in FAST:
                continue
            x = shapely.intersection(ln, shapely.LineString(q))
            for pt in getattr(x, "geoms", [x]):
                if pt.geom_type == "Point":
                    s = ln.project(pt)
                    if s > 6 and (best is None or s < best):
                        best = s
        if best is None:
            return p
        d = along(p)
        return np.vstack([p[d < best - .5], np.asarray(ln.interpolate(best).coords[0])])

    def reach(self, net, i, p, limit, coast):
        goals = [r[1] for j, r in net.roads.items() if j != i and r[0] not in FAST and np.abs(r[1] - p[0]).max(1).min() < limit]
        # its own beginning is no goal, but the far part of a long road may be
        if not goals:
            return None
        goals = np.vstack(goals)
        goals = goals[np.hypot(*(goals - p[0]).T) < limit]
        if not len(goals):
            return None
        found = self.path(p[:1], goals, limit, self.roads(net, (i,)))
        if found is None:
            return None
        way, goal = found
        q = self.polish(way, p[0], goal)
        q = self.cut(net, i, q)
        far = along(q)[-1]
        if far > limit * 1.3 or far < 3:
            return None
        return q

    def between(self, net, mine, others):
        a = np.vstack([net.roads[i][1] for i in mine])
        b = np.vstack([net.roads[i][1] for i in others])
        d, _ = cKDTree(b).query(a)
        found = self.path(a[d < d.min() + 150], b, 1500, self.roads(net, mine) * .3)
        if found is None:
            return None
        way, goal = found
        start = a[np.argmin(np.hypot(*(a - way[0]).T))]
        p = self.polish(way, start, goal)

        def owner(q, ids):
            return min(ids, key=lambda i: shapely.LineString(net.roads[i][1]).distance(shapely.Point(q)))
        return p, owner(start, mine), owner(goal, others)


def real_roundabouts():
    """Small round loops of road in the real data, on the game map."""
    out = []
    for r in REGIONS:
        t = table(r, "seg").select(["subtype", "class", "geometry"])
        cls = np.array([c or "" for c in t["class"].to_pylist()])
        ok = np.isin(cls, ["primary", "secondary", "tertiary", "residential", "unclassified", "trunk"])
        lines = shapes(r, t["geometry"].filter(ok))
        faces = shapely.get_parts(shapely.polygonize(list(shapely.get_parts(shapely.node(shapely.multilinestrings(list(lines)))))))
        area, edge = shapely.area(faces) * r.scale ** 2, shapely.length(faces) * r.scale
        good = (area > 120) & (area < 3200) & (4 * np.pi * area / edge ** 2 > .88) & (shapely.get_num_coordinates(faces) > 8)
        c = shapely.get_coordinates(shapely.centroid(faces[good]))
        x0, y0, x1, y1 = r.area or (0, 0, SIZE, SIZE)
        inside = (c[:, 0] > max(x0, 0)) & (c[:, 0] < min(x1, SIZE)) & (c[:, 1] > max(y0, 0)) & (c[:, 1] < min(y1, SIZE))
        out.append(c[inside][np.argsort(-area[good][inside])])
    return np.vstack(out)


def tidy(edges, ground, water, coast, tracks, keep=None):
    net = Net(edges)
    scout = Scout(ground, water, coast)
    net.melt()
    ends = motorway.build(net, ground, water, coast)
    for q in ends:  # the branch ends at a roundabout on the next main road
        net.finish(scout, q)
    for turn_no in range(4):
        net.stubs(scout, coast)
        net.one_piece(scout, coast)
        net.melt()
        net.together(APART if turn_no < 3 else 26)
        net.doubled()
        net.melt()
        net.handles()
        net.melt()
        net.flow()
        net.square()
        net.melt()
    net.clear(airport.ROAD_ZONE)
    net.one_piece(scout, coast)
    net.flow()
    net.lay("primary", airport.ROAD, "Flughafenstrasse")
    net.flow()
    net.crowded()
    net.melt()
    net.off_motorway()
    print("side roads bent in", net.bend_in(), net.bend_in())
    if keep:
        keep(net)
    real = np.vstack([net.circles, real_roundabouts()])
    rings = net.roundabouts(real, tracks)
    print("real roundabouts", len(real), "built", len(rings))
    return [dict(kind=k, p=p, bridge=b, name=n) for k, p, b, n in net.roads.values()], rings
