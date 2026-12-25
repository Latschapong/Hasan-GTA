"""Check after step 3: follows both lanes of every road on the finished surface and lists the ledges, holes and railings a car would hit.

A ledge is a jump in height that the slope before and behind it does not explain. A car's body sits about 31 cm above the road.
"""
import pickle
import sys

import numpy as np
import shapely

import roads
from regions import DATA, in_airport, in_pad, sample

STEP = 0.25
HALF, RUN = 2, 6  # steps: half a ledge's length, and the stretch before and behind it that gives the slope
LIMIT = 0.05
LEVELS = 1.8  # surfaces further away from the road's height are another road


class Surface:
    """Everything a wheel can stand on, as triangles."""
    def __init__(self, tiles):
        self.tri, self.layer = [], []
        for _, layers in tiles.values():
            for k in range(5):
                v, f = layers[k]
                if len(f):
                    self.tri.append(np.asarray(v, float)[f])
                    self.layer.append(np.full(len(f), k))
        self.tri, self.layer = np.vstack(self.tri), np.concatenate(self.layer)
        self.tree = shapely.STRtree(shapely.polygons(self.tri[:, [0, 1, 2, 0], :2]))

    def top(self, q, near):
        """Highest surface around the height the road should have, and its layer. NaN and -1 where there is none."""
        a, b = self.tree.query(shapely.points(q), predicate="intersects")
        t = self.tri[b]
        u, v, w = t[:, 1] - t[:, 0], t[:, 2] - t[:, 0], q[a] - t[:, 0, :2]
        det = u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0]
        f, g = (w[:, 0] * v[:, 1] - w[:, 1] * v[:, 0]) / det, (u[:, 0] * w[:, 1] - u[:, 1] * w[:, 0]) / det
        z = t[:, 0, 2] + f * u[:, 2] + g * v[:, 2]
        ok = np.abs(z - near[a]) < LEVELS
        a, b, z = a[ok], b[ok], z[ok]
        order = np.lexsort((z, a))
        height, layer = np.full(len(q), np.nan), np.full(len(q), -1)
        height[a[order]], layer[a[order]] = z[order], self.layer[b[order]]
        return height, layer


def lanes(edges):
    """Points under both wheels of a car in both lanes: position, height of the road there, number of the track (four per road)."""
    out = []
    for i, e in enumerate(edges):
        p = e["p"]
        far = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))])
        s = np.arange(STEP / 2, far[-1], STEP)
        if len(s) < 8:
            continue
        q = np.column_stack([np.interp(s, far, p[:, k]) for k in (0, 1)])
        ahead = np.column_stack([np.interp(s + 2, far, p[:, k]) - np.interp(s - 2, far, p[:, k]) for k in (0, 1)])
        ahead /= np.hypot(*ahead.T)[:, None] + 1e-9
        quarter = roads.KINDS[e["kind"]][1] / 4
        for k, off in enumerate((-quarter - .8, -quarter + .8, quarter - .8, quarter + .8)):
            out.append((q + off * np.column_stack([ahead[:, 1], -ahead[:, 0]]), np.interp(s, far, e["z"]), np.full(len(s), 4 * i + k)))
    return tuple(np.concatenate(v) for v in zip(*out))


def blocked(made):
    """Railings that stand across a lane, and holes in the lanes: (x, y, what, name)."""
    edges = [e for e in made["edges"] if e["kind"] != "rail"]
    q, z, lane = lanes(edges)
    ours = ~(in_pad(q[:, 0], q[:, 1], 2) | in_airport(q[:, 0], q[:, 1], 2))
    found = []

    def add(spots, what):
        for i in spots:
            if all(np.hypot(q[i, 0] - x, q[i, 1] - y) > 6 or w != what for x, y, w, _ in found):
                e = edges[lane[i] // 4]
                found.append((*q[i], what, e["name"] or e["kind"]))
    add(np.flatnonzero(np.isnan(Surface(made["tiles"]).top(q, z)[0]) & ours), "hole")
    rails = np.vstack([layers[7] for _, layers in made["tiles"].values() if len(layers[7])])
    n = np.flatnonzero((lane[1:] == lane[:-1]) & ours[1:])
    a, b = shapely.STRtree(shapely.linestrings(rails[:, :2, :2])).query(shapely.linestrings(np.stack([q[n], q[n + 1]], 1)), predicate="intersects")
    add(n[np.unique(a[np.abs(rails[b, :2, 2].mean(1) - z[n[a]]) < 1.2])], "railing")
    return found


def open_sides(made):
    """Places on bridges where a car could drive off the side: (x, y, name), and how many metres that is in all."""
    surface = Surface(made["tiles"])
    rails = np.vstack([layers[7] for _, layers in made["tiles"].values() if len(layers[7])])
    tree = shapely.STRtree(shapely.linestrings(rails[:, :2, :2]))
    inner, outer, height, name = [], [], [], []
    for e in made["edges"]:
        far = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(e["p"], axis=0).T))])
        s = np.arange(.5, far[-1], 1.0)
        if e["kind"] == "rail" or len(s) < 3 or not e["deck"].any():
            continue
        s = s[np.interp(s, far, e["deck"].astype(float)) > .99]
        q, ahead = (np.column_stack([np.interp(s + a, far, e["p"][:, k]) - b * np.interp(s - a, far, e["p"][:, k]) for k in (0, 1)]) for a, b in ((0, 0), (1, 1)))
        side = np.column_stack([-ahead[:, 1], ahead[:, 0]]) / (np.hypot(*ahead.T)[:, None] + 1e-9)
        for way in (-1, 1):
            inner.append(q + way * side * .5)
            outer.append(q + way * side * (roads.KINDS[e["kind"]][1] / 2 + 2.9))
            height.append(np.interp(s, far, e["z"]))
            name += [e["name"] or e["kind"]] * len(s)
    inner, outer, height = np.vstack(inner), np.vstack(outer), np.concatenate(height)
    safe = ~np.isnan(surface.top(outer, height)[0])
    a, b = tree.query(shapely.linestrings(np.stack([inner, outer], 1)), predicate="intersects")
    safe[a[np.abs(rails[b, :2, 2].mean(1) - height[a]) < 1.5]] = True
    # next to the ends of a bridge the ground is still as high as the road
    safe |= height - sample(np.load(f"{DATA}/ground2.npy"), outer[:, 0], outer[:, 1]) < 1.5
    spots = np.flatnonzero(~safe)
    found = []
    for i in spots:
        if all(np.hypot(*(outer[i] - f[:2])) > 12 for f in found):
            found.append((*outer[i], name[i]))
    return found, len(spots)


def find(made):
    """All ledges, highest first: (x, y, height, name, layer before, layer behind)."""
    edges = [e for e in made["edges"] if e["kind"] != "rail"]
    q, z, lane = lanes(edges)
    h, layer = Surface(made["tiles"]).top(q, z)
    n = np.arange(len(h))
    # how far the road rises over a wheel's length, less what the slope before and behind it would give
    rise = h[(n + HALF).clip(0, len(h) - 1)] - h[(n - HALF).clip(0)]
    before = (h[(n - HALF).clip(0)] - h[(n - HALF - RUN).clip(0)]) * 2 * HALF / RUN
    behind = (h[(n + HALF + RUN).clip(0, len(h) - 1)] - h[(n + HALF).clip(0, len(h) - 1)]) * 2 * HALF / RUN
    size = np.minimum(np.abs(rise - before), np.abs(rise - behind))
    size = np.where(np.sign(rise - before) == np.sign(rise - behind), size, 0)
    end = HALF + RUN
    inside = np.zeros(len(h), bool)
    inside[end:-end] = lane[2 * end:] == lane[:-2 * end]
    size = np.where(inside & np.isfinite(size), size, 0)
    size[in_pad(q[:, 0], q[:, 1], 2) | in_airport(q[:, 0], q[:, 1], 2)] = 0
    found = []
    for i in np.flatnonzero(size > LIMIT)[np.argsort(-size[size > LIMIT])]:
        if all(np.hypot(q[i, 0] - x, q[i, 1] - y) > 6 for x, y, *_ in found):
            e = edges[lane[i] // 4]
            found.append((*q[i], size[i], e["name"] or e["kind"], layer[i - HALF], layer[i + HALF]))
    return found


if __name__ == "__main__":
    with open(f"{DATA}/surfaces.pkl", "rb") as f_:
        made_ = pickle.load(f_)
    l, shut = find(made_), blocked(made_)
    print(f"railings across a lane: {sum(r[2] == 'railing' for r in shut)}, holes: {sum(r[2] == 'hole' for r in shut)}")
    for x, y, what_, name in shut[:60]:
        print(f"  {what_} at {x:.1f} {y:.1f} {name}")
    gaps, metres = open_sides(made_)
    print(f"bridge sides without a railing: {metres} m at {len(gaps)} places")
    for x, y, name in gaps[:20]:
        print(f"  open at {x:.0f} {y:.0f} {name}")
    for low in (.3, .15, .07, LIMIT):
        print(f"ledges over {low * 100:.0f} cm: {sum(r[2] > low for r in l)}")
    for x, y, size_, name, a_, b_ in l[:int(sys.argv[1]) if len(sys.argv) > 1 else 40]:
        print(f"  {size_ * 100:4.0f} cm at {x:.0f} {y:.0f} {name} ({a_}-{b_})")
    sys.exit(bool(shut or l and l[0][2] > .2))
