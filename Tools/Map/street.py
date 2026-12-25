"""Step 3b: what stands along the streets: lamps, signs, bus stops, benches, bins, hydrants, posts and parked cars.

Every thing gets its height from the finished road surface, and it is left out where that surface is not what it needs
(a lamp stands on a pavement, a parked car on asphalt). So nothing ends up in the middle of a lane.
"""
import pickle

import numpy as np
import shapely
from collections import defaultdict

import roads
from regions import DATA, in_airport, in_pad, in_plots, sample

# The same numbers as in Source/Automechatroniker/Map/IslandData.h
LAMP, BENCH, BIN, SHELTER, SIGN, POST, HYDRANT, PARKING, CAR, BARRIER = range(10)
# signs
GIVE_WAY, LIMIT_50, LIMIT_80, ZEBRA, BUS, WALKING = range(6)
WALK = 2.0  # width of a pavement, see surfaces.py
MAJOR = ("primary", "secondary", "tertiary")
CARS = (0xD9D9D6, 0xD9D9D6, 0x23252A, 0x23252A, 0x23252A, 0x7D8288, 0x7D8288, 0xA9ADB0, 0x8E1B1B, 0x1F3A63, 0x2C4F7C, 0x31513A, 0xC9B458, 0x6B4B35, 0xC25A1E)


GIVE_WAY_START, GIVE_WAY_END, TRACKS_START, TRACKS_END = 1, 2, 4, 8


def road_ends(edges):
    """Per road: how far the junctions reach along it at both ends (no lines there), and who has to wait."""
    arms = defaultdict(list)
    for i, e in enumerate(edges):
        for n, k in ((e["a"], 0), (e["b"], 1)):
            p = e["p"] if k == 0 else e["p"][::-1]
            far = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]
            q = p[min(np.searchsorted(far, 9), len(p) - 1)] - p[0]
            arms[n].append((i, k, q / (np.hypot(*q) + 1e-9)))
    trims, waits = np.zeros((len(edges), 2)), np.zeros(len(edges), int)
    rank = lambda i: roads.KINDS[edges[i]["kind"]][0]
    half = lambda i: roads.KINDS[edges[i]["kind"]][1] / 2
    for l in arms.values():
        kinds = [edges[i]["kind"] for i, _, _ in l]
        tracks = "rail" in kinds
        cars = sum(k != "rail" for k in kinds)
        for i, k, u in l:
            kind = edges[i]["kind"]
            crossed = [(abs(u[0] * v[1] - u[1] * v[0]), j, float(u @ v)) for j, _, v in l if j != i and (edges[j]["kind"] == "rail") != (kind == "rail")]
            if kind == "rail":
                trims[i, k] = max([(half(j) + 2.4) / max(s, .5) + 1 for s, j, _ in crossed], default=0)
                continue
            if tracks:
                trims[i, k] = max(2.1 / max(s, .5) + half(i) * np.sqrt(max(1 - s * s, 0)) + 2.2 for s, _, _ in crossed)
                waits[i] |= (TRACKS_START, TRACKS_END)[k]
            if kind == "motorway":
                if cars == 2 and "motorway" not in [edges[j]["kind"] for j, _, _ in l if j != i]:
                    trims[i, k] = 30.0
                continue
            others = [(abs(u[0] * v[1] - u[1] * v[0]), j, float(u @ v)) for j, _, v in l if j != i and edges[j]["kind"] != "rail"]
            if cars < 3:
                continue
            minor = kind != "ring" and ("ring" in kinds or min(rank(j) for _, j, _ in others) < rank(i))
            through = not minor and any(d < -.8 and edges[j]["kind"] == kind for _, j, d in others)
            side = [half(j) / max(s, .55) for s, j, d in others if d > -.8] or [half(i)]
            trims[i, k] = max(trims[i, k], max(side) + (2.6 if through else 4.6))
            if minor and kind != "link" or kind == "link" and not {"motorway"} & set(kinds):
                waits[i] |= (GIVE_WAY_START, GIVE_WAY_END)[k]
    return trims, waits


class Surface:
    """The triangles of the finished roads, to ask what is at a place."""
    def __init__(self, tiles):
        parts, kinds = [], []
        for _, layers in tiles.values():
            for k in range(5):
                v, tri = layers[k]
                if len(tri):
                    parts.append(v[tri])
                    kinds.append(np.full(len(tri), k))
        self.t, self.kind = np.vstack(parts), np.concatenate(kinds)
        self.tree = shapely.STRtree(shapely.polygons(np.concatenate([self.t[:, :, :2], self.t[:, :1, :2]], 1)))

    def ask(self, q, near):
        """Per point: layer (-1 = no road) and height, of the surface closest to the height `near`."""
        a, b = self.tree.query(shapely.points(q), predicate="intersects")
        t, w = self.t[b], q[a] - self.t[b][:, 0, :2]
        u, v = t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]
        d = u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0]
        ok = np.abs(d) > 1e-6
        a, b, t, w, u, v, d = a[ok], b[ok], t[ok], w[ok], u[ok], v[ok], d[ok]
        z = t[:, 0, 2] + (w[:, 0] * v[:, 1] - w[:, 1] * v[:, 0]) / d * u[:, 2] + (u[:, 0] * w[:, 1] - u[:, 1] * w[:, 0]) / d * v[:, 2]
        order = np.lexsort((np.abs(z - near[a]), a))
        a, b, z = a[order], b[order], z[order]
        first = np.ones(len(a), bool)
        first[1:] = a[1:] != a[:-1]
        kind, height = np.full(len(q), -1), np.full(len(q), np.nan)
        kind[a[first]], height[a[first]] = self.kind[b[first]], z[first]
        return kind, height


class Line:
    """A road by its length."""
    def __init__(self, e):
        self.p, self.z, self.deck = e["p"], e["z"], e["deck"]
        self.far = np.r_[0, np.cumsum(np.hypot(*np.diff(self.p, axis=0).T))]
        self.length = self.far[-1]

    def at(self, s):
        """Point, height, direction (unit), slope, on a bridge?"""
        k = int(np.clip(np.searchsorted(self.far, s) - 1, 0, len(self.p) - 2))
        d = max(self.far[k + 1] - self.far[k], 1e-6)
        f = np.clip((s - self.far[k]) / d, 0, 1)
        u = (self.p[k + 1] - self.p[k]) / d
        return self.p[k] + f * d * u, self.z[k] + f * (self.z[k + 1] - self.z[k]), u, (self.z[k + 1] - self.z[k]) / d, bool(self.deck[k] or self.deck[k + 1])


def build():
    with open(f"{DATA}/surfaces.pkl", "rb") as f:
        made = pickle.load(f)
    ground = np.load(f"{DATA}/ground2.npy")
    rng = np.random.default_rng(8952)  # the postcode of Schlieren
    surface = Surface(made["tiles"])
    edges = [e for e in made["edges"] if e["kind"] != "rail"]
    urban = [u for e, u in zip(made["edges"], made["urban"]) if e["kind"] != "rail"]
    trims, waits = road_ends(made["edges"])
    m = [e["kind"] != "rail" for e in made["edges"]]
    trims, waits = trims[m], waits[m]
    arms = defaultdict(list)
    for i, e in enumerate(edges):
        arms[e["a"]].append(i)
        arms[e["b"]].append(i)

    want = []  # x, y, height of the road, yaw, pitch, kind, variant, colour, where it has to stand, group

    def add(line, s, side, out, kind, variant=0, color=0, on="walk", face=None, group=-1):
        """side: 1 = left of the road, -1 = right. face: +1 looks along the road, -1 against it, None = to the middle of the road"""
        if s < 0 or s > line.length:
            return
        p, z, u, slope, bridge = line.at(s)
        if bridge and kind == BARRIER:
            out -= .63  # on the wall of the bridge
        elif bridge and kind not in (LAMP, SIGN):
            return
        left = np.array([-u[1], u[0]])
        q = p + left * side * out
        if kind in (PARKING, CAR):
            back, pitch = np.array([-u[1], u[0]]) * (face or 1), np.arctan(slope) * (face or 1)
        else:  # its back points away from what it looks at
            back, pitch = (left * side if face is None else -u * face), 0.0
        want.append((*q, z, np.arctan2(-back[0], back[1]), pitch, kind, variant, color, {"walk": 0, "road": 1, "grass": 2}[on], group))

    groups = 0
    for i, (e, town) in enumerate(zip(edges, urban)):
        line, kind = Line(e), e["kind"]
        half, n = roads.KINDS[kind][1] / 2, line.length
        if n < 12 or kind == "ring":
            continue
        trim = trims[i]
        start, stop = trim[0] + 2, n - trim[1] - 2
        major = kind in MAJOR
        back = half + WALK - .3
        if town and kind != "motorway":
            # lamps: on both sides of wide roads, taking turns
            gap = 27.0 if major else 34.0
            count = max(1, int(round((stop - start) / gap)))
            first = int(rng.integers(2))
            if stop > start:
                for k in range(count):
                    side = (1 if (k + first) % 2 else -1) if major else (1 if first else -1)
                    add(line, start + (k + .5) * (stop - start) / count, side, back, LAMP, int(major))
            for s in np.arange(start + rng.uniform(20, 90), stop, 130):
                side = 1 if rng.random() < .5 else -1
                if major:
                    add(line, s, side, half + WALK - .45, BENCH)
                add(line, s + 1.9, side, half + WALK - .4, BIN)
            for s in np.arange(start + rng.uniform(10, 120), stop, 160):
                add(line, s, 1 if rng.random() < .5 else -1, half + WALK - .4, HYDRANT)
            if major and n > 90:
                for s in np.arange(start + rng.uniform(25, 60), stop - 20, 420):
                    for side, shift in ((-1, 0), (1, 24)):  # opposite each other, but not face to face
                        add(line, s + shift, side, half + WALK - .72, SHELTER)
                        add(line, s + shift + 3.4 * -side, side, half + .5, SIGN, BUS, face=side)
            if major:  # blue signs at the yellow crossings (see IslandMesher.cpp)
                for at, need in ((trim[0] + 1.6, trim[0] > 0), (n - trim[1] - 1.6, trim[1] > 0 and (trim[0] <= 0 or n > sum(trim) + 32))):
                    if need and n > sum(trim) + 14:
                        for side in (1, -1):
                            add(line, at + side * 1.9, side, half + .45, SIGN, ZEBRA, face=side)
            if kind == "street" and stop - start > 24:
                s, side = start + 8 + rng.uniform(0, 14), 1 if rng.random() < .5 else -1
                while s < stop - 12:
                    if rng.random() < .55:
                        for _ in range(int(rng.integers(2, 6))):
                            a, b = line.at(s - 3)[2], line.at(s + 3)[2]
                            if s > stop - 8 or a @ b < .992 or abs(line.at(s)[3]) > .14:
                                s += 6.2
                                continue
                            add(line, s, side, half - 1.12, PARKING, on="road", group=groups)
                            if rng.random() < .62:
                                add(line, s + rng.uniform(-.35, .35), side, half - 1.12, CAR, 0, int(rng.choice(CARS)), "road", face=-side, group=groups)
                            groups += 1
                            s += 6.2
                    s += rng.uniform(10, 45)
                    if rng.random() < .4:
                        side = -side
        elif kind != "link":
            # posts with a reflector on both sides of country roads and motorways
            for s in np.arange(max(start, 12), stop - 5, 50.0):
                for side in (1, -1):
                    add(line, s, side, half + .75, POST, on="grass", face=side)
        # give way where the road meets a more important one
        for node, s, way, give, stop_ in ((e["a"], trim[0] + .3, -1, GIVE_WAY_START, TRACKS_START), (e["b"], n - trim[1] - .3, 1, GIVE_WAY_END, TRACKS_END)):
            if waits[i] & stop_:
                add(line, s, -way, half + .75, BARRIER, int(half * 9), on="walk" if town else "grass", face=-way)
            others = [j for j in arms[node] if j != i]
            if waits[i] & give and n > 30:
                add(line, s, -way, half + .5, SIGN, GIVE_WAY, on="walk" if town else "grass", face=-way)
            # 50 where the town begins, 80 where it ends
            if major and not town and len(arms[node]) == 2 and urban[others[0]]:
                at = 5.0 if way < 0 else n - 5.0
                add(line, at, -way, half + .6, SIGN, LIMIT_50, on="grass", face=-way)
                add(line, at, way, half + .6, SIGN, LIMIT_80, on="grass", face=way)
    w = np.array(want, float)
    print(len(w), "wanted")

    # what is really there
    kind, z = surface.ask(w[:, :2], w[:, 2])
    grass = w[:, 8] == 2
    height = np.where(grass & (kind < 0), sample(ground, w[:, 0], w[:, 1]), z)
    ok = np.select([w[:, 8] == 0, w[:, 8] == 1], [np.isin(kind, (1, 4)), np.isin(kind, (0,))], kind < 0)
    ok &= np.abs(height - w[:, 2]) < np.where(grass, 1.0, .7)
    bars = w[:, 5] == BARRIER  # no crossing without them
    height = np.where(bars & ~(np.abs(height - w[:, 2]) < .7), w[:, 2], height)
    ok |= bars
    print("barriers beside the usual ground:", int((bars & (np.where(grass, kind >= 0, ~np.isin(kind, (1, 4))))).sum()))
    ok &= ~in_pad(w[:, 0], w[:, 1], 4) & ~in_airport(w[:, 0], w[:, 1], 4)
    ok &= ~in_plots(w[:, 0], w[:, 1], 5)  # cars drive out there
    # long things need room at both ends too
    for shift_u, shift_v, who, layer in [(a, b, k, l) for k, l, u, v in ((SHELTER, (1, 4), 1.9, .5), (BENCH, (1, 4), .9, .2), (PARKING, (0,), 2.9, .95)) for a in (-u, u) for b in (-v, v)]:
        m = np.flatnonzero(w[:, 5] == who)
        c, s = np.cos(w[m, 3]), np.sin(w[m, 3])
        q = w[m, :2] + np.column_stack([shift_u * c - shift_v * s, shift_u * s + shift_v * c])
        k2, z2 = surface.ask(q, w[m, 2])
        ok[m] &= np.isin(k2, layer) & (np.abs(z2 - height[m]) < 1.0)
    # no car without its parking space
    spaces = np.zeros(groups + 1, bool)
    m = w[:, 5] == PARKING
    spaces[w[m, 9].astype(int)] = ok[m]
    m = w[:, 5] == CAR
    ok[m] &= spaces[w[m, 9].astype(int)]
    # nothing inside something else: important things first
    first = np.array([3, 5, 6, 1, 2, 7, 5, 9, 9, 0])[w[:, 5].astype(int)]
    tree = shapely.STRtree(shapely.points(w[:, :2]))
    size = np.array([.5, 1.3, .5, 2.3, .4, .3, .4, 0, 0, .6])[w[:, 5].astype(int)]
    a, b = tree.query(shapely.points(w[:, :2]), predicate="dwithin", distance=3.7)
    m = (a != b) & (size[a] > 0) & (size[b] > 0) & (np.hypot(*(w[a, :2] - w[b, :2]).T) < size[a] + size[b])
    pairs = sorted(zip(first[a[m]], a[m], b[m]))
    for _, i, j in pairs:
        if ok[i] and ok[j] and (first[i], i) < (first[j], j):
            ok[j] = False
    w, height = w[ok], height[ok]
    # a parked car stands on its wheels, a lamp a little in the ground
    np.savez(f"{DATA}/street.npz", things=np.column_stack([w[:, :2], height, w[:, 3:8]]))
    names = "lamps benches bins shelters signs posts hydrants spaces cars barriers".split()
    print("street:", {n: int((w[:, 5] == k).sum()) for k, n in enumerate(names)}, "of", {n: int((np.array(want)[:, 5] == k).sum()) for k, n in enumerate(names)})


if __name__ == "__main__":
    build()
