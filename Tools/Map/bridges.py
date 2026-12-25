"""Step 3a: what holds the bridges up: pillars with a cross beam, and walls where a bridge starts.

Pillars stand about every 25 m, but never in a road or on a track below: they step aside, move along the bridge,
or a frame reaches over the road. The result is a list of boxes and round columns for the game.
"""
import pickle
from collections import defaultdict

import numpy as np
from scipy.spatial import cKDTree

import roads
from regions import DATA, sample

SLAB = .4           # thickness of the deck; the same numbers as in Source/Automechatroniker/Map/IslandMesher.cpp
GIRDER = {"motorway": 1.9, "rail": 1.5}
BEAMS = 1.4         # all other roads: underside of the beams below the road
WALK = 2.0
SPAN = {"motorway": 32.0, "primary": 27.0, "secondary": 26.0, "rail": 22.0}
BOX, ROUND, METAL = 0, 1, 2


def build():
    with open(f"{DATA}/surfaces.pkl", "rb") as f:
        made = pickle.load(f)
    edges, urban = made["edges"], made["urban"]
    ground = np.load(f"{DATA}/ground2.npy")
    # every road as a row of points, to stay clear of them
    at = np.vstack([e["p"] for e in edges])
    mid = np.vstack([(e["p"][:-1] + e["p"][1:]) / 2 for e in edges])
    top = np.concatenate([e["z"] for e in edges] + [(e["z"][:-1] + e["z"][1:]) / 2 for e in edges])
    wide = np.concatenate([np.full(len(e["p"]), roads.KINDS[e["kind"]][1] / 2 + (WALK if u else .4)) for e, u in zip(edges, urban)]
                          + [np.full(len(e["p"]) - 1, roads.KINDS[e["kind"]][1] / 2 + (WALK if u else .4)) for e, u in zip(edges, urban)])
    at = np.vstack([at, mid])
    tree = cKDTree(at)
    ends = defaultdict(list)
    for e in edges:
        ends[e["a"]].append((e, 0))
        ends[e["b"]].append((e, -1))
    out = []

    def low(q):
        return float(sample(ground, q[0], q[1])[0])

    def free(q, z, r):
        """Is there room for a column at q that ends at the height z?"""
        near = tree.query_ball_point(q, 14.0)
        near = [i for i in near if top[i] < z - .5]
        return all(np.hypot(*(at[i] - q)) > wide[i] + r + .5 for i in near)

    def add(q, z0, z1, u, across, along, shape):
        """across, along: half sizes. u: direction of the road."""
        if z1 > z0:
            out.append((*q, z0, z1, np.arctan2(u[1], u[0]) - np.pi / 2, across, along, shape))

    missing, longest, count, walls = 0, 0.0, 0, 0
    done = set()
    for e, u_ in zip(edges, urban):
        kind = e["kind"]
        half = roads.KINDS[kind][1] / 2
        deck = half + (WALK if u_ else 0) + .24
        under = SLAB + GIRDER.get(kind, BEAMS)
        p, z = e["p"], e["z"]
        far = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(p, axis=0).T))])

        def spot(s):
            q = np.array([np.interp(s, far, p[:, k]) for k in (0, 1)])
            a, b = (np.array([np.interp(v, far, p[:, k]) for k in (0, 1)]) for v in (max(s - 3, 0), min(s + 3, far[-1])))
            return q, (b - a) / (np.hypot(*(b - a)) + 1e-9), float(np.interp(s, far, z))

        def pillar(s, r):
            nonlocal count
            q, u, h = spot(s)
            left = np.array([-u[1], u[0]])
            beam = h - under
            if beam - low(q) < 1.0:
                return True  # nothing to hold up here
            r = min(r, .35 + .06 * (beam - low(q)) + .2)
            layouts = [("two", [-.55 * half, .55 * half]), ("one", [0.0])] if half > 4 else [("one", [0.0]), ("two", [-.6 * half, .6 * half])]
            layouts += [("frame", [-(deck + 1.0), deck + 1.0]), ("frame", [-(deck + 3.5), deck + 3.5]), ("frame", [-(deck + 3.5), deck + 1.0]), ("frame", [-(deck + 1.0), deck + 3.5]),
                        ("frame", [-(deck + 1.0), 0.0]), ("frame", [0.0, deck + 1.0]), ("frame", [-(deck + 7), deck + 7])]
            for name, sides in layouts:
                feet = [q + left * v for v in sides]
                if not all(free(f, beam - .9, r) for f in feet):
                    continue
                if name == "frame" and any(top[i] > beam - 2.2 and top[i] < h + 5.5 and abs((at[i] - q) @ left) > deck - 1 for f in feet for i in tree.query_ball_point(f, 5)):
                    continue  # the beam would stick into a road next to it
                a, b = (min(sides[0], -.8 * half) - (r if name == "frame" else 0), max(sides[-1], .8 * half) + (r if name == "frame" else 0))
                add(q + left * (a + b) / 2, beam - .9, beam + .05, u, (b - a) / 2, r + .15, BOX)
                for f in feet:
                    base = low(f)
                    add(f, base - 1.5, beam - .85, u, r, r, ROUND)
                    add(f, base - 1.2, base + .25, u, r + .35, r + .35, BOX)
                    count += 1
                return True
            return False

        for s, t in roads.runs(e["deck"][:-1] & e["deck"][1:]):
            length = far[t] - far[s]
            span = SPAN.get(kind, 21.0)
            n = max(1, int(round(length / span)))
            places = [far[s] + length * i / n for i in range(1, n)]
            for k, node in ((s, e["a"]), (t, e["b"])):  # one at a junction in the air
                if k in (0, len(p) - 1) and node not in done and any(o is not e and o["deck"][q] and o["deck"][1 if q == 0 else -2] for o, q in ends[node]):
                    done.add(node)
                    places.append(far[k])
            r = {"motorway": .85, "rail": .7}.get(kind, .6)
            last = [far[s]]
            for want in sorted(places):
                for shift in sorted(np.arange(-.42 * span, .43 * span, 1.5), key=abs):
                    if far[s] - .1 <= want + shift <= far[t] + .1 and pillar(want + shift, r):
                        last.append(want + shift)
                        break
                else:
                    missing += 1
            last.append(far[t])
            longest = max(longest, np.diff(sorted(last)).max())
            # the walls where the bridge lies on the ground
            for k, way, node in ((s, 1, e["a"]), (t, -1, e["b"])):
                inside = 0 < k < len(p) - 1
                others = [o for o, q in ends[node] if o is not e and (o["kind"] == "rail") == (kind == "rail")]
                if not inside and any(o["deck"][0 if o["a"] == node else -1] and o["deck"][1 if o["a"] == node else -2] for o in others):
                    continue
                q, u, h = spot(far[k])
                left = np.array([-u[1], u[0]])
                q = q + u * way * .7
                feet = [low(q + left * v + u * way * 2) for v in (-deck, 0, deck)]
                if h - min(feet) < .9:
                    continue
                # it must not stand on a road that passes right there
                near = [i for i in tree.query_ball_point(q + u * way, deck + 1) if top[i] < h - 2.5 and abs((at[i] - q) @ u) < wide[i] + .7 and abs((at[i] - q) @ left) < deck]
                if near:
                    missing += 1
                    continue
                add(q, min(feet) - 1.5, h - SLAB + .03, u, deck, .55, BOX)
                walls += 1
                for side in (-1, 1):  # wings that hold the dam
                    w = q + left * side * (deck - .1) - u * way * 2.4
                    if free(w, h - 2.5, .5):
                        add(w, min(low(w), min(feet)) - 1.2, h - .12, u, .2, 2.6, BOX)
    blocks = np.array(out)
    np.save(f"{DATA}/blocks.npy", blocks)
    print("bridges:", count, "columns,", walls, "end walls,", missing, "places without room; longest gap between supports", round(longest), "m")


if __name__ == "__main__":
    build()
