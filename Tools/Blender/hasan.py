"""Hasan off duty: big dark hoodie, jeans, half-rim glasses, swept-back hair, ginger chin beard."""
import math

from mathutils import Vector

from lowpoly import Model, ring, tube_ring

# Order matters: it must match EHasanBone in Source/Automechatroniker/HasanBodyComponent.h
BONES = ["Pelvis", "Chest", "Head", "UpperArmL", "ForearmL", "UpperArmR", "ForearmR",
         "ThighL", "ShinL", "FootL", "ThighR", "ShinR", "FootR"]

SKIN, SKIN_DARK, BLUSH = "#e2ae90", "#c98e72", "#dc9a80"
HAIR, HAIR_DARK, BEARD = "#7a5638", "#5f4129", "#a05f34"
HOODIE, HOODIE_DARK, GOLD = "#2b2e36", "#1d1f26", "#d3a53a"
JEANS, JEANS_DARK = "#3d4f70", "#2f3e5a"
SHOE, SOLE, LACE = "#d9d6cf", "#8e8b86", "#a8352c"
WHITE, IRIS, DARK, LIPS = "#efece6", "#5f7d8c", "#26201d", "#b56a5c"

HIP = (0, 10.5, 88)
KNEE_Z, ANKLE_Z = 49, 9
SHOULDER = (-0.5, 22.0, 136.5)
ARM_DIR = Vector((0.02, math.sin(math.radians(13)), -math.cos(math.radians(13))))
UPPER_ARM, FOREARM = 28.0, 25.0


def joints():
    """Where each bone turns (model space, left side = +Y)."""
    s = Vector(SHOULDER)
    elbow = s + ARM_DIR * UPPER_ARM
    left = {"UpperArm": s, "Forearm": elbow, "Thigh": Vector(HIP),
            "Shin": Vector((0, 10.5, KNEE_Z)), "Foot": Vector((-1, 10.5, ANKLE_Z))}
    out = {"Pelvis": Vector((0, 0, 94)), "Chest": Vector((0, 0, 104)), "Head": Vector((-1, 0, 150))}
    for k, v in left.items():
        out[k + "L"] = v
        out[k + "R"] = Vector((v.x, -v.y, v.z))
    return [out[b] for b in BONES]


def one(bone):
    return (bone, bone, 0.0)


def build():
    m = Model("Hasan", BONES)

    # ---- hoodie: belly in front, wide shoulders ----
    P, C = "Pelvis", "Chest"
    torso = [  # z, centre x, back, front, side, weight on chest
        (85, 0.0, 17.5, 18.5, 22.5, 0.0), (90, 0.5, 18.5, 20.5, 24.5, 0.0), (99, 0.5, 18.5, 24.5, 25.5, 0.35),
        (109, 0.5, 18.0, 25.5, 25.8, 0.8), (120, 0.0, 17.5, 22.5, 25.2, 1.0), (131, -0.5, 17.0, 18.0, 25.0, 1.0),
        (139, -1.0, 15.0, 14.5, 23.0, 1.0), (145, -1.5, 11.5, 11.0, 16.5, 1.0), (149, -1.5, 8.5, 9.0, 10.0, 1.0)]
    n = 16
    m.loft([ring(z, cx, rb, ry, n, front=rf, power=2.3) for z, cx, rb, rf, ry, _ in torso],
           lambda r, s: HOODIE_DARK if r == 0 else HOODIE, [(P, C, w) for *_, w in torso])
    chest = m.bvh()

    # hood lying on the shoulders, open at the front
    hood, spine = [], []
    for i in range(9):
        a = math.radians(-138 + 276 * i / 8)
        k = math.cos(a / 2 * 0.95)  # 1 at the back, small at the front
        spine.append((Vector((-1.5 - 10.0 * math.cos(a), 11.5 * math.sin(a), 146.5 + 2.5 * k)),
                      Vector((10.0 * math.sin(a), 11.5 * math.cos(a), 0)), 3.0 + 2.6 * k))
    for c, d, r in spine:
        hood.append(tube_ring(c, d, r * 1.05, r, 8, ref=(0, 0, 1)))
    m.loft(hood, HOODIE_DARK, [one(C)] * len(hood))

    def lerp(a, b, i):
        return a + (b - a) * i / 6

    # pocket, strings, and a gold spanner across the chest (Garage Buenzli merch, no real brand)
    m.decal(chest, [[(lerp(-w0, w0, i), z0), (lerp(-w0, w0, i + 1), z0), (lerp(-w1, w1, i + 1), z1), (lerp(-w1, w1, i), z1)]
                    for w0, z0, w1, z1 in ((13, 92, 13, 95.5), (13, 95.5, 12.5, 99), (12.5, 99, 8.5, 106)) for i in range(6)],
            HOODIE_DARK, (P, C, 0.4), 0.7)
    for side in (1, -1):
        m.decal(chest, [[(side * 3.2, 131), (side * 4.1, 131), (side * 4.0, 142), (side * 3.1, 142)]], "#c9c6bd", one(C), 0.9)

    def spanner(points):  # local (along, across) -> chest (y, z), tilted
        ca, sa = math.cos(math.radians(24)), math.sin(math.radians(24))
        return [(a * ca - b * sa, 122 + a * sa + b * ca) for a, b in points]
    bar = [spanner([(-10 + 5 * i, -1.1), (-5 + 5 * i, -1.1), (-5 + 5 * i, 1.1), (-10 + 5 * i, 1.1)]) for i in range(4)]
    jaws = []
    for e in (1, -1):
        jaws += [spanner([(e * 9.5, -2.0), (e * 11.8, -3.4), (e * 11.8, 3.4), (e * 9.5, 2.0)]),
                 spanner([(e * 11.8, 1.3), (e * 15.0, 1.6), (e * 14.4, 3.3), (e * 11.8, 3.4)]),
                 spanner([(e * 11.8, -1.3), (e * 15.0, -1.6), (e * 14.4, -3.3), (e * 11.8, -3.4)])]
    m.decal(chest, bar + jaws, GOLD, one(C), 0.8)

    # ---- arms, legs, shoes ----
    for side, L in ((1, "L"), (-1, "R")):
        flip = Vector((1, side, 1))
        ua, fa = "UpperArm" + L, "Forearm" + L
        d = ARM_DIR * flip
        s = Vector(SHOULDER) * flip
        rows = [  # distance along the arm, radius, weights
            (-8.2, 3.0, (C, ua, 0.3)), (-6.4, 6.4, (C, ua, 0.35)), (-3, 8.7, (C, ua, 0.45)), (2, 9.5, (C, ua, 0.7)), (9, 9.2, one(ua)), (20, 8.3, one(ua)),
            (25, 7.9, (ua, fa, 0.25)), (28, 7.8, (ua, fa, 0.5)), (31, 7.6, (ua, fa, 0.75)),
            (42, 7.4, one(fa)), (48, 6.9, one(fa)), (49, 5.3, one(fa)), (52.5, 5.1, one(fa))]
        m.loft([tube_ring(s + d * t, d, r * 1.05, r, 9) for t, r, _ in rows],
               lambda r, sg: HOODIE_DARK if r >= 10 else HOODIE, [w for *_, w in rows])
        # hand: flat palm, bent fingers, thumb to the front
        hand = [(51, 2.9, 2.3), (54.5, 4.3, 2.3), (59, 4.6, 2.2), (63.5, 4.2, 1.9), (68, 3.0, 1.4)]
        inward = Vector((0, -side, 0))
        m.loft([tube_ring(s + d * t + inward * max(0, t - 59) * 0.32, d, r1, r2, 8) for t, r1, r2 in hand],
               SKIN, [one(fa)] * len(hand))
        t0 = s + d * 55 + Vector((3.2, 0, 0))
        m.loft([tube_ring(t0, (0.6, 0, -1), 1.7, 1.5, 6), tube_ring(t0 + Vector((2.6, -side * .6, -3.6)), (0.4, 0, -1), 1.5, 1.4, 6),
                tube_ring(t0 + Vector((3.0, -side * 1.0, -7.0)), (0, 0, -1), 0.9, 0.8, 6)], SKIN, [one(fa)] * 3)

        th, sh, ft = "Thigh" + L, "Shin" + L, "Foot" + L
        legs = [  # z, centre x, rx, ry, centre y, weights
            (91, 0, 13.5, 10.8, 10.0, (P, th, 0.15)), (84, 0, 13.6, 11.2, 10.8, (P, th, 0.45)), (76, 0.3, 12.8, 10.6, 11.0, one(th)),
            (62, 0.5, 10.6, 9.5, 10.8, one(th)), (53, 0.4, 9.4, 8.9, 10.6, (th, sh, 0.25)), (49, 0.3, 9.1, 8.7, 10.5, (th, sh, 0.5)),
            (45, 0, 8.8, 8.5, 10.5, (th, sh, 0.75)), (30, -0.8, 8.6, 8.2, 10.5, one(sh)), (14, -0.8, 7.9, 7.6, 10.5, one(sh)),
            (6.5, 0.4, 9.8, 8.3, 10.6, one(sh))]
        m.loft([ring(z, cx, rx, ry, 10, cy=side * cy) for z, cx, rx, ry, cy, _ in legs],
               lambda r, sg: JEANS_DARK if r >= 8 else JEANS, [w for *_, w in legs])

        def sole_ring(z, grow, toe, heel):
            out = [(-9, 3.4), (-10.5, 0), (-9, -3.4), (0, -4.3), (9, -5.2), (14.5, -4.2), (17, 0), (14.5, 4.2), (9, 5.0), (0, 4.2)]
            return [(x * (toe if x > 0 else heel), side * 10.8 + y * grow, z) for x, y in out]
        m.loft([sole_ring(0, 1.0, 1.0, 1.0), sole_ring(2.6, 1.06, 1.03, 1.03), sole_ring(2.7, .98, .98, .98),
                sole_ring(6.5, .95, .9, .97), sole_ring(9.2, .85, .55, .85), sole_ring(10.5, .7, .3, .6)],
               lambda r, sg: SOLE if r == 0 else SHOE, [one(ft)] * 6)
        for i in range(3):
            x = 6.0 + i * 2.6
            m.box((x, side * 10.8, 9.9 - i * 0.8), (0.9, 5.4, 1.2), LACE, pitch=-20, skin=one(ft))

    # ---- head ----
    H = "Head"
    head = [  # z, centre x, back, front, side
        (146, -1.0, 6.5, 6.5, 6.8), (151, -0.8, 7.0, 7.4, 7.2), (153.2, -0.5, 7.4, 9.8, 7.6), (156.0, 0, 8.0, 10.8, 8.4),
        (159.5, 0, 8.8, 11.0, 9.2), (163.5, 0, 9.6, 10.9, 9.7), (167.5, 0, 10.0, 10.3, 9.6), (171, 0, 10.2, 10.6, 9.4),
        (175.5, 0, 10.0, 10.2, 9.1), (179.5, -0.4, 8.7, 8.6, 7.8), (182, -0.6, 5.4, 5.4, 4.8)]
    hn = 16
    start = len(m.faces)
    neck = [(C, H, 0.4), (C, H, 0.8)]
    m.loft([ring(z, cx, rb, ry, hn, front=rf, power=2.15) for z, cx, rb, rf, ry in head],
           lambda r, s: SKIN_DARK if r <= 1 else SKIN, neck + [one(H)] * (len(head) - 2))
    probe = Model("probe", BONES)
    probe.verts, probe.faces = m.verts, m.faces[start:]
    face = probe.bvh()

    def disc(cy, cz, ry, rz, k=8):
        return [(cy + ry * math.cos(2 * math.pi * i / k), cz + rz * math.sin(2 * math.pi * i / k)) for i in range(k)]

    def fan(cy, cz, ry, rz):  # a disc cut in slices, so it can bend
        rim = disc(cy, cz, ry, rz)
        return [[(cy, cz), rim[i], rim[(i + 1) % 8]] for i in range(8)]

    def strip(points, half):  # a bent band of quads through (y, z) points
        return [[(a[0], a[1] - half), (b[0], b[1] - half), (b[0], b[1] + half), (a[0], a[1] + half)]
                for a, b in zip(points, points[1:])]

    # nose
    nose = [(10.0, 0, 170.2), (10.0, 1.3, 168.5), (10.2, 2.0, 163.6), (12.6, 1.5, 163.6), (13.9, 0.0, 164.6),
            (12.6, -1.5, 163.6), (10.2, -2.0, 163.6), (10.0, -1.3, 168.5), (11.3, 0, 168.6), (10.3, 0, 162.8)]
    m.add(nose, [[1, 0, 8], [8, 3, 1], [4, 3, 8], [3, 2, 1], [7, 8, 0], [5, 8, 7], [5, 4, 8], [6, 5, 7],
                 [3, 9, 2], [4, 9, 3], [5, 9, 4], [6, 9, 5]], SKIN, one(H), smooth=True, closed=False)

    for s in (1, -1):
        y = 4.1 * s
        m.decal(face, fan(6.0 * s, 163.9, 1.9, 1.5), BLUSH, one(H), 0.32)
        m.decal(face, [disc(y, 167.9, 1.75, 0.95)], WHITE, one(H), 0.22)
        m.decal(face, [disc(y - 0.1 * s, 167.9, 0.78, 0.85, 6)], IRIS, one(H), 0.34)
        m.decal(face, [disc(y - 0.1 * s, 167.9, 0.36, 0.4, 6)], DARK, one(H), 0.44)
        m.decal(face, strip([(y - 1.9 * s, 168.5), (y, 169.0), (y + 1.9 * s, 168.4)], 0.22), HAIR_DARK, one(H), 0.42)
        m.decal(face, strip([(y - 2.3 * s, 170.9), (y + 0.4 * s, 171.7), (y + 2.6 * s, 170.8)], 0.42), HAIR, one(H), 0.4)
        # ears
        m.loft([tube_ring((-0.6, 9.2 * s, 166.5), (0, s, 0), 1.7, 2.9, 7), tube_ring((-1.1, 10.7 * s, 166.8), (0, s, 0), 1.9, 3.1, 7)],
               SKIN, [one(H)] * 2)
        # half-rim glasses: strong top bar, thin wire below
        gx = 12.2
        top = [(gx + .3, 1.2 * s, 169.5), (gx, 3.6 * s, 170.0), (gx - 1.1, 6.9 * s, 169.6)]
        low = [top[0], (gx + .2, 1.8 * s, 166.8), (gx - .2, 4.2 * s, 165.9), (gx - 1.0, 6.3 * s, 166.9), top[2]]
        for a, b in zip(top, top[1:]):
            m.beam(a, b, 0.45, 0.8, DARK, one(H))
        for a, b in zip(low, low[1:]):
            m.beam(a, b, 0.22, 0.22, "#8f9196", one(H))
        m.beam(top[2], (8.6, 10.2 * s, 169.3), 0.4, 0.6, DARK, one(H))
        m.beam((8.6, 10.2 * s, 169.3), (-1.5, 10.5 * s, 168.6), 0.4, 0.5, DARK, one(H))
    m.beam((12.5, 1.2, 169.3), (12.5, -1.2, 169.3), 0.3, 0.3, "#8f9196", one(H))

    # mouth with a lazy half smile, thin moustache, chin beard
    m.decal(face, strip([(-2.5, 159.9), (0, 159.7), (2.6, 160.4)], 0.42), LIPS, one(H), 0.2)
    m.decal(face, strip([(-2.5, 160.0), (0, 159.8), (2.7, 160.55)], 0.1), DARK, one(H), 0.3)
    m.decal(face, strip([(-3.0, 161.1), (-1.0, 161.9), (1.0, 161.9), (3.1, 161.2)], 0.3), BEARD, one(H), 0.22)
    beard = [(152.6, 5.0, 10.4), (154.2, 5.0, 11.9), (156.4, 4.4, 12.2), (158.4, 2.6, 11.7)]
    rows = [[(x if abs(t) < 1 else x - 1.6, w * t, z) for t in (-1, -.5, 0, .5, 1)] for z, w, x in beard]
    pts = [p for r in rows for p in r]
    m.add(pts, [[r * 5 + c, r * 5 + c + 1, r * 5 + c + 6, r * 5 + c + 5] for r in range(3) for c in range(4)],
          BEARD, one(H), smooth=True, closed=False)

    # ---- hair: a shell around the head, swept back, open at the face ----
    shell = [(155.5, -1.8, 9.2, 9.0, 9.0), (160, -1.2, 11.2, 10, 10.6), (165, -0.8, 12.0, 11.2, 11.2), (170, -0.5, 12.2, 11.4, 11.2),
             (174.3, -0.3, 12.0, 11.6, 10.9), (179, -0.5, 10.9, 11.0, 9.8), (182.6, -1.0, 8.0, 8.2, 7.0), (184.2, -1.4, 3.6, 3.6, 3.2)]
    hs = 20

    def open_face(r, s):
        a = abs(((s + 0.5) * 360 / hs + 180) % 360 - 180)
        return a < (100, 92, 78, 56, 0, 0, 0)[r]
    m.loft([ring(z, cx, rb, ry, hs, front=rf) for z, cx, rb, rf, ry in shell],
           lambda r, s: HAIR_DARK if s % 5 == 2 else HAIR,
           [one(H)] * len(shell), cap0=False, skip=open_face)
    # the lower part again, a bit smaller and seen from inside: the dark underside of the hair
    pts = [p for z, cx, rb, rf, ry in shell[:5] for p in ring(z, cx, rb - .35, ry - .35, hs, front=rf - .35)]
    m.add(pts, [[r * hs + s, (r + 1) * hs + s, (r + 1) * hs + (s + 1) % hs, r * hs + (s + 1) % hs]
                for r in range(4) for s in range(hs) if not open_face(r, s)], HAIR_DARK, one(H), closed=False)
    # two strands falling from the centre parting
    for s in (1, -1):
        path = [((10.4, 0.8 * s, 179.5), 1.6), ((11.6, 4.2 * s, 177.2), 1.9), ((9.8, 8.6 * s, 173.0), 1.7), ((6.6, 10.6 * s, 167.0), 1.3), ((5.0, 10.6 * s, 162.5), 0.5)]
        rings = []
        for i, (p, r) in enumerate(path):
            a, b = path[max(i - 1, 0)][0], path[min(i + 1, len(path) - 1)][0]
            rings.append(tube_ring(p, Vector(b) - Vector(a), r, r * 0.7, 5, ref=(0.3, 0.2 * s, 1)))
        m.loft(rings, HAIR, [one(H)] * len(rings))
    return m
