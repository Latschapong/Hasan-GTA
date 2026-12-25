"""Hasan off duty: big dark hoodie, washed jeans, half-rim glasses, swept-back hair, ginger chin beard.

Sculpted with distance fields (sdf.py), painted into one texture (paint.py).
"""
import numpy as np

from sdf import V, carve, chain, cone, ellipsoid, gradient, join, mirror, noise, ramp

# Order matters: it must match EHasanBone in Source/Automechatroniker/HasanBodyComponent.h
BONES = ["Pelvis", "Chest", "Head", "UpperArmL", "ForearmL", "UpperArmR", "ForearmR",
         "ThighL", "ShinL", "FootL", "ThighR", "ShinR", "FootR"]
B = {b: i for i, b in enumerate(BONES)}

SHOULDER, ELBOW, WRIST = V(-0.5, 21, 137), V(-1.5, 28.2, 110.5), V(1.5, 32.6, 87.5)
HIP, KNEE, ANKLE = V(0, 9.8, 88), V(0.8, 10.8, 49), V(-1, 11.4, 9)
EAR = V(-1.3, 8.35, 165.6)
EYE, EYE_R = V(7.55, 3.35, 168.3), 1.42
HEAD_SCALE, HEAD_PIVOT = 0.90, V(-1, 0, 150)        # the head is modelled larger than life; see scaled()


def joints():
    left = {"UpperArm": SHOULDER, "Forearm": ELBOW, "Thigh": HIP, "Shin": KNEE, "Foot": ANKLE}
    out = {"Pelvis": V(0, 0, 94), "Chest": V(0, 0, 104), "Head": V(-1, 0, 150)}
    for k, v in left.items():
        out[k + "L"], out[k + "R"] = v, v * V(1, -1, 1)
    return [out[b] for b in BONES]


# ---------------------------------------------------------------- shapes
def scaled(fn):
    """The head parts are modelled at 1 / HEAD_SCALE; this brings them to a natural 7.5 heads per body."""
    return lambda p: fn(HEAD_PIVOT + (p - HEAD_PIVOT) / HEAD_SCALE) * HEAD_SCALE


def skull(m):
    d = ellipsoid(m, (-1.2, 0, 171.2), (10.0, 7.9, 9.6))
    return join(d, ellipsoid(m, (2.3, 0, 164.2), (7.0, 6.5, 9.0)), 4)


def head(p):
    m = mirror(p)
    d = skull(m)
    d = join(d, chain(m, [(-1.2, 6.6, 163.5), (0.2, 6.5, 158.6), (4.2, 4.3, 155.6), (7.3, 1.4, 154.9)], [1.7, 2.0, 2.0, 1.8], 1), 3.2)   # jaw
    d = join(d, ellipsoid(m, (4.1, 4.9, 161.0), (4.1, 3.6, 4.5)), 2.8)        # full cheeks
    d = join(d, ellipsoid(m, (5.0, 4.9, 165.0), (3.0, 2.3, 1.5)), 2.2)        # cheekbone
    d = join(d, ellipsoid(m, (8.5, 0, 155.8), (1.9, 2.5, 2.0)), 2.2)          # chin
    d = join(d, ellipsoid(m, (5.3, 0, 160.4), (4.05, 3.9, 3.9)), 2.0)         # teeth push the lips forward
    d = join(d, ellipsoid(m, (2.4, 0, 153.4), (6.0, 6.2, 3.1)), 3)            # and a bit of a second one
    d = join(d, cone(m, (-3.0, 0, 134), (-1.6, 0, 158), 7.5, 6.9), 3)         # neck
    d = join(d, chain(m, [(8.6, 0.6, 170.9), (8.4, 2.8, 171.3), (6.5, 5.6, 170.6)], [0.8, 0.95, 0.8], .5), 1.8)   # brow
    d = carve(d, ellipsoid(m, (10.2, 3.2, 168.4), (2.2, 2.2, 1.35)), 1.8)     # eye sockets
    # nose: narrow bridge, soft tip, wings
    d = join(d, chain(m, [(8.7, 0, 170.0), (9.8, 0, 167.0), (11.0, 0, 164.7)], [0.62, 0.66, 0.92], 0.4), 1.3)
    d = join(d, ellipsoid(m, (9.6, 1.25, 164.0), (1.15, 0.72, 0.78)), 0.6)
    d = carve(d, ellipsoid(m, (10.3, 0.68, 163.3), (0.62, 0.34, 0.42)), 0.3)
    # the fold from the nose to the corner of the mouth
    d = carve(d, chain(m, [(10.0, 2.0, 164.0), (9.4, 3.2, 161.8), (8.4, 3.9, 159.8)], [0.25, 0.32, 0.15]), 1.1)
    # eyeball with lids around it
    q = m - EYE
    e = np.linalg.norm(q, axis=-1)
    d = join(d, np.maximum(e - EYE_R - 0.20, -lids(q)), 0.5)
    d = np.where(lids(q) < 0.10, np.maximum(d, -np.maximum(np.maximum(lids(q), 1.0 - q[..., 0] * 1.2), e - 2.2)), d)
    d = join(d, e - EYE_R)
    # mouth: closed, a relaxed half smile
    d = join(d, chain(m, [(9.30, 0, 160.50), (9.15, 0.8, 160.60), (8.0, 2.8, 160.12)], [0.34, 0.36, 0.10]), 0.6)
    d = join(d, chain(m, [(9.05, 0, 159.30), (8.8, 1.1, 159.38), (7.9, 2.6, 159.85)], [0.50, 0.44, 0.10]), 0.6)
    d = carve(d, np.maximum(np.abs(m[..., 2] - mouth_line(m)) - 0.05, np.maximum(7.6 - m[..., 0], m[..., 1] - 3.1)), 0.25)
    d = carve(d, ellipsoid(m, (9.6, 0, 157.9), (0.7, 1.9, 0.5)), 0.9)        # dip under the lip
    # ears
    # tilted back a little, the rear edge stands off the head
    q = m - EAR
    q = np.stack([q[..., 0] + 0.22 * q[..., 2], q[..., 1] + 0.38 * q[..., 0], q[..., 2]], -1)
    shell = join(ellipsoid(q, (-0.2, 0, 0.9), (2.0, 0.62, 2.3)), ellipsoid(q, (0.3, 0, -1.9), (1.15, 0.6, 1.4)), 0.8)
    bowl = join(ellipsoid(q, (0.1, 0.75, 1.0), (1.35, 0.75, 1.65)), ellipsoid(q, (0.7, 0.6, -0.7), (0.8, 0.8, 1.0)), 0.4)
    ear = carve(shell, bowl, 0.3)
    ear = join(ear, ellipsoid(q, (1.35, 0.1, -0.2), (0.45, 0.45, 0.7)), 0.4)
    return join(d, ear, 0.5)


def lids(q):
    """Opening between the lids, seen from the eyeball: negative = open."""
    y, z = q[..., 1], q[..., 2]
    upper = 0.44 - 0.24 * (y + 0.15) ** 2
    lower = -0.46 + 0.17 * (y - 0.1) ** 2
    return np.maximum(z - upper, lower - z)


def mouth_line(m):
    return 159.98 - 0.10 * np.exp(-(m[..., 1] / 0.5) ** 2) + 0.055 * m[..., 1] ** 2


def hair_line(m):
    """How far the hair starts behind the face: high forehead with a peak in the middle, long at the back."""
    y, z = m[..., 1], m[..., 2]
    top = 7.8 - 0.050 * y ** 2                                   # on the forehead
    side = 1.9 - 5.6 * ramp(z, 170.2, 168.2) - 0.4 * ramp(z, 163, 157)      # short in front of the ear, then behind it
    start = 174.6 - 0.060 * y ** 2 + 1.1 * np.exp(-((y - 4.6) / 1.8) ** 2) - 0.8 * np.exp(-(y / 1.2) ** 2)
    return side + (top - side) * ramp(z, start - 1.6, start + 1.6)


def hair(p):
    m = mirror(p)
    x, y, z = m[..., 0], m[..., 1], m[..., 2]
    behind = hair_line(m) - x + 0.35 * noise(p * V(0.2, 1, 1), 0.8, 71, 2)
    # grows out of the skin at the hairline and gains volume on its way back
    volume = 0.02 + 1.05 * ramp(behind, -0.2, 4.2) + 1.25 * ramp(behind, 1.5, 7.5) * ramp(z, 158, 173)
    # rolls away from the centre parting, fullest above the forehead
    volume = volume + 0.45 * np.exp(-((y - 4.4) / 2.9) ** 2) * ramp(behind, 0.0, 3.2) * ramp(x, -6, 3) * ramp(z, 172, 177)
    volume = volume + 0.5 * np.exp(-((z - 174.0) / 3.4) ** 2) * ramp(y, 3.5, 7) * ramp(behind, 0.3, 4)      # broad above the ears, not pointed
    volume = volume + 0.42 * np.sin(z * 0.62 + x * 0.35 + 0.8) * ramp(y, 5, 8) * ramp(behind, 0.5, 3)        # soft waves at the sides
    d = skull(m) - volume
    d = join(d, ellipsoid(m, (-4.9, 0, 164.2), (7.6, 8.6, 9.0)), 2.5)                       # down to the collar
    d = join(d, chain(m, [(-3.4, 7.8, 169.2), (-4.9, 7.9, 163.5), (-5.3, 7.6, 157.6), (-4.6, 8.4, 154.6)], [1.2, 1.35, 1.1, 0.6], .5), 1.8)     # tucked behind the ears
    d = np.maximum(d, -behind * 0.8)
    d = carve(d, ellipsoid(m, tuple(EAR + V(0.4, 0.6, 0.0)), (2.7, 2.4, 3.7)), 0.5)          # the ear stays free
    ends = 154.8 + 1.5 * noise(p * V(1, 1, 0), 1.5, 72, 2)                                   # locks of different length
    d = -join(-d, -(ends - z) * 0.9, 0.8)
    d = d + 0.45 * np.exp(-(p[..., 1] / 0.6) ** 2) * ramp(z, 175, 178) * ramp(x, -8, -1)    # parting
    # thick locks with grooves between them, so it does not look like one smooth cap
    d = d - (0.62 * strands(p, 2.6, 9) + 0.50 * strands(p, 1.4) + 0.16 * strands(p, 0.6)) * ramp(behind, 0.2, 2.6)
    # a few locks stand off at the neck. Not the same on both sides
    left = p[..., 1] > 0
    for (yy, xx, low, out) in ((6.6, -6.2, 152.6, 1.3), (3.2, -9.2, 153.4, 0.9), (0.9, -9.8, 152.4, 1.4)):
        xx = xx - np.where(left, 0.0, 0.5)
        lock = np.stack([m[..., 0] - xx, m[..., 1] - yy, z], -1)
        d = join(d, chain(lock, [(0.4, 0, 160.0), (0, 0.1, 156.0), (-out * 0.6, out * 0.3, low)], [0.9, 0.75, 0.12], .3), 0.7)
    return d


def strands(p, width, seed=0, n=None):
    """Long streaks that follow the combing: from the parting back over the ears, straight down behind."""
    m = mirror(np.asarray(p))
    x, y, z = m[..., 0], m[..., 1], m[..., 2]
    arc = np.arctan2(y, np.maximum(z - 166, 0.01)) * 9.5 + np.maximum(166 - z, 0)
    across = x + 0.42 * arc - 0.010 * arc ** 2
    a = noise(np.stack([across, arc * 0.07, 0 * x], -1), width, 81 + seed, 2)
    turn = np.arctan2(y, -(x + 2)) * 8.5
    b = noise(np.stack([turn, (z - 170) * 0.07, 0 * x], -1), width, 85 + seed, 2)
    back = ramp(x, -4.5, -8.0)
    out = a * (1 - back) + b * back
    if n is not None:                                            # the front roll is combed straight up
        c = noise(np.stack([y * 1.1 - 0.35 * (z - 172), z * 0.07, 0 * x], -1), width, 89 + seed, 2)
        front = ramp(n[..., 0], 0.12, 0.50) * ramp(z, 169, 172)
        out = out * (1 - front) + c * front
    return out


def glasses():
    """Thin metal half-rim glasses as bent wires. Returns verts, faces."""
    wires = []
    for s in (1, -1):
        rim = []
        for i in range(13):
            t = i / 12
            a = np.pi * (1.10 - 1.20 * t)
            y = 3.35 - 2.25 * np.cos(a) * 1.0
            z = 168.0 + 1.55 * np.sign(np.sin(a)) * abs(np.sin(a)) ** 0.6
            rim.append((10.25 - 0.055 * y ** 2, s * y, z))
        wires.append((rim, 0.15))
        low = []
        for i in range(11):
            a = np.pi * (1.10 + 0.80 * i / 10)
            y = 3.35 - 2.25 * np.cos(a)
            low.append((10.25 - 0.055 * y ** 2, s * y, 168.0 - 1.75 * abs(np.sin(a)) ** 0.7))
        wires.append((low, 0.05))                                                 # edge of the lens
        wires.append(([(8.6, s * 5.55, 168.7), (7.6, s * 6.7, 168.9), (4.0, s * 7.75, 168.9), (-1.5, s * 8.3, 169.0), (-3.0, s * 8.2, 167.0)], 0.15))
    wires.append(([(10.15, -1.15, 168.4), (10.75, -0.5, 168.9), (10.75, 0.5, 168.9), (10.15, 1.15, 168.4)], 0.14))
    V_, F_ = [], []
    for pts, r in wires:
        pts = np.array(pts, float)
        n = len(pts)
        base = len(V_)
        for i in range(n):
            t = pts[min(i + 1, n - 1)] - pts[max(i - 1, 0)]
            t /= np.linalg.norm(t)
            u = np.cross(t, V(0.3, 0.1, 1.0) if abs(t[2]) < 0.9 else V(1, 0, 0))
            u /= np.linalg.norm(u)
            w = np.cross(t, u)
            for k in range(4):
                a = k * np.pi / 2 + np.pi / 4
                V_.append(pts[i] + (u * np.cos(a) + w * np.sin(a)) * r)
        for i in range(n - 1):
            for k in range(4):
                a, b = base + i * 4 + k, base + i * 4 + (k + 1) % 4
                F_ += [(a, b, b + 4), (a, b + 4, a + 4)]
    return HEAD_PIVOT + (np.array(V_) - HEAD_PIVOT) * HEAD_SCALE, np.array(F_)


def ridges(p, scale, seed):
    """Soft cloth creases: thin ridges in random places, 0..1."""
    return np.clip(1 - np.abs(noise(p, scale, seed, 2)) * 2.6, 0, 1) ** 1.3


def folds(p):
    """Cloth folds of the hoodie. Positive = ridge."""
    m = mirror(p)
    x, y, z = m[..., 0], m[..., 1], m[..., 2]
    arm = ELBOW - SHOULDER
    t = ((m - SHOULDER) @ arm) / (arm @ arm)
    in_arm = ramp(y, 20.5, 24)
    side = np.sign(p[..., 1])
    # sleeves: creases run across, slanted, most of them at the elbow and above the cuff
    q = np.stack([x * 0.30, y * 0.30 + side * 3, z + 0.45 * x], -1)
    out = in_arm * ridges(q, 5.2, 5) * (0.25 + 0.9 * np.exp(-((t - 1.0) / 0.30) ** 2) + 0.8 * ramp(t, 1.35, 1.75)) * 0.8
    # body: hangs from the chest, pulled diagonally from the armpits, bunched up over the hem
    q = np.stack([x * 0.25, (y * 0.75 - z * 0.55) * 0.35 + side * 5, z * 0.8 + y * 0.6], -1)
    out = out + (1 - in_arm) * ramp(y, 1, 10) * ridges(q, 8.5, 8) * (0.35 * ramp(z, 142, 128) + 0.55 * np.exp(-((z - 94) / 7) ** 2)) * 1.1
    return out - 0.25 + noise(p, 9, 8, 2) * 0.35


def pocket(p):
    """Kangaroo pocket: >0 inside."""
    y, z = np.abs(p[..., 1]), p[..., 2]
    slant = 13.2 - 5.2 * ramp(z, 99, 108)
    return np.minimum(np.minimum(slant - y, z - 92.5), 107.5 - z)


def sleeve(m):
    return chain(m, [SHOULDER, ELBOW, WRIST], [8.3, 7.0, 6.0], 1.5)


def below_armpit(z):
    """1 = the sleeve hangs free beside the body, 0 = it has grown into the shoulder."""
    return ramp(z, 131, 124)


def hoodie(p):
    m = mirror(p)
    z = m[..., 2]
    d = ellipsoid(m, (-1.0, 0, 127), (15.0, 20.0, 19))
    d = join(d, ellipsoid(m, (3.2, 0, 107), (19.6, 21.0, 17.5)), 7)               # belly
    d = join(d, ellipsoid(m, (2.4, 8.5, 126.5), (11.5, 9.5, 7.5)), 5)
    d = join(d, ellipsoid(m, (0.5, 0, 93), (17.8, 20.6, 13)), 7)
    d = join(d, cone(m, (-2, 4, 145), (-1, 18.5, 138.5), 6.2, 7.9), 6)            # shoulders
    # a gap between sleeve and belly, or the two would stick together when he swings his arms
    arm, free = sleeve(m), below_armpit(z)
    d = np.where(free > 0, np.maximum(d, 3.4 * free - arm - 6 * (1 - free)), d)
    d = np.where(free >= 1, np.minimum(d, arm), join(d, arm, 4.5)) - folds(p)
    # tight hem and cuffs
    hem = (np.hypot((m[..., 0] - 1.0) / 18.6, m[..., 1] / 21.2) - 1) * 19
    d = np.where(z < 90, join(np.maximum(d, 88.5 - z), np.maximum(hem, np.abs(z - 87) - 2.4), 0.8), d)
    tip = (m - WRIST) @ ((WRIST - ELBOW) / np.linalg.norm(WRIST - ELBOW))
    cuff = np.maximum(cone(m, ELBOW, WRIST + (WRIST - ELBOW), 4.9), np.abs(tip - 0.2) - 2.6)
    far = (m[..., 1] > 22) & (z < 108)
    d = np.where(far, join(np.maximum(d, tip + 2.2), cuff, 0.8), d)
    d = d - 0.45 * ramp(pocket(p), -0.1, 0.35) * (m[..., 0] > 4)
    # hood: thick roll around the neck, hanging down the back
    hood = chain(m, [(8.6, 3.2, 143.6), (5.5, 8.6, 147.4), (-3.0, 10.8, 150.2), (-10.0, 6.4, 150.8), (-12.0, 0, 150.0)], [1.7, 2.7, 3.3, 3.9, 4.0], 1.5)
    hood = join(hood, ellipsoid(m, (-14.0, 0, 140.5), (4.4, 9.8, 8.4)), 4)
    d = join(d, hood - 0.5 * noise(p, 6, 4, 2), 1.6)
    return carve(d, cone(m, (0.6, 0, 144.5), (0.6, 0, 170), 7.2, 9.0), 1.0)


def jean_folds(p):
    m = mirror(p)
    x, y, z = m[..., 0], m[..., 1], m[..., 2]
    side = np.sign(p[..., 1])
    q = np.stack([x * 0.28 + side * 4, y * 0.28, z + 0.35 * x], -1)
    out = ridges(q, 5.5, 21) * (0.10 + 0.55 * np.exp(-((z - 48) / 8) ** 2) + 1.0 * ramp(z, 26, 10)) * 0.95
    q = np.stack([x * 0.25, (y + 0.9 * z) * 0.3 + side * 7, z - 1.1 * y], -1)                 # from the crotch outwards
    out = out + ridges(q, 6.5, 22) * np.exp(-((z - 78) / 8) ** 2) * 0.6
    return out - 0.2 + noise(p, 10, 23, 2) * 0.35


def jeans(p):
    m = mirror(p)
    z = m[..., 2]
    d = ellipsoid(m, (0, 0, 92), (14.4, 17.0, 13))
    d = join(d, ellipsoid(m, (-6.5, 7.2, 86), (9.4, 9.4, 9.5)), 4)
    d = join(d, chain(m, [HIP + V(0, .6, 0), KNEE, ANKLE + V(.4, 0, 0)], [10.4, 8.3, 8.0], 3), 4)
    d = d - jean_folds(p)
    # stays inside the hoodie at the top
    belt = (np.hypot((m[..., 0] - 1.0) / 17.0, m[..., 1] / 19.6) - 1) * 17
    d = np.maximum(d, np.where(z > 78, belt - 2.2 * ramp(z, 86, 78), -9))
    cut = np.maximum(3.2 + 0.18 * (m[..., 0] + 6) - z, z - 92)
    return np.maximum(d, cut)


def shoe(p):
    m = mirror(p) - V(0, 11.4, 0)
    z = m[..., 2]
    d = ellipsoid(m, (10.2, 0.2, 3.8), (8.8, 5.3, 4.9))
    d = join(d, ellipsoid(m, (0, 0, 4.0), (10.8, 4.6, 6.0)), 4)
    d = join(d, cone(m, (-2.6, 0, 6), (-2.0, 0, 13), 5.0, 5.0), 3.5)
    d = join(d, ellipsoid(m, (5.6, 0, 8.4), (4.6, 2.7, 2.6)), 2)                 # tongue and laces
    sole = np.maximum(join(ellipsoid(m, (10.0, .2, 1.4), (9.7, 6.0, 9)), ellipsoid(m, (-1, 0, 1.4), (11.3, 5.2, 9)), 6), np.abs(z - 1.4) - 1.4)
    d = join(np.maximum(d, 1.0 - z), sole, 0.35)
    return np.maximum(d, z - 13.5)


def hand(p):
    m = mirror(p)
    # local frame: along the forearm, forward (thumb side), palm towards the leg
    a = (WRIST - ELBOW) / np.linalg.norm(WRIST - ELBOW)
    f = V(1, 0, 0) - a * a[0]
    f /= np.linalg.norm(f)
    s = np.cross(f, a)                                 # sideways
    s = s if s[1] < 0 else -s                         # towards the body
    q = m - WRIST
    q = np.stack([q @ a, q @ f, q @ s], -1)
    d = cone(q, (-5, 0, 0), (2.5, 0, 0), 3.1, 2.9)
    d = join(d, ellipsoid(q, (6.6, 0, 0.1), (4.8, 4.2, 2.0)), 2)
    for i, (y, length) in enumerate(((3.0, 6.6), (1.05, 7.4), (-0.9, 6.9), (-2.7, 5.4))):
        k = 0.9 + 0.12 * i                              # little finger curls most
        a1 = V(10.2, y, 0.1)
        a2 = a1 + V(length * .5, 0, length * .16 * k)
        a3 = a2 + V(length * .36, -.1, length * .40 * k)
        d = join(d, chain(q, [V(7.5, y * .85, 0), a1, a2, a3], [1.1, 1.08, .98, .78], .3), 0.45)
    d = join(d, chain(q, [(3.0, 2.2, .5), (6.6, 4.9, 1.3), (9.3, 5.3, 1.9), (11.6, 5.0, 2.4)], [1.5, 1.35, 1.1, .8], .4), 1.0)
    return d


# ---------------------------------------------------------------- which bone moves which point
def pair(a, b, w):
    return np.stack([np.full(len(w), B[a]), np.full(len(w), B[b]), w], -1)


def sided(p, fn):
    """fn(side letter) for the left points (+Y) and the right ones."""
    left, right = fn("L"), fn("R")
    return np.where((p[:, 1] > 0)[:, None], left, right)


def skin_head(p):
    # the neck bends softly inside the hood
    return pair("Chest", "Head", ramp(p[:, 2], 143, 154))


def skin_hoodie(p):
    m = mirror(p)
    body = pair("Pelvis", "Chest", ramp(p[:, 2], 90, 114))
    up, low = (ELBOW - SHOULDER), (WRIST - ELBOW)
    s = (m - SHOULDER) @ (up / np.linalg.norm(up))
    e = (m - ELBOW) @ (low / np.linalg.norm(low))
    blend = ramp(s + (m[:, 1] - 21) * 1.0, -9, 9)
    # the armpit side of the torso stays with the torso, and a hanging sleeve belongs to the arm alone
    on_arm = sleeve(m)
    free = below_armpit(m[:, 2])
    blend = blend * (1 - free) * ramp(on_arm, 4.5, 1.5) + free * (on_arm < 1.75)
    arm = sided(p, lambda c: pair("Chest", "UpperArm" + c, blend))
    fore = sided(p, lambda c: pair("UpperArm" + c, "Forearm" + c, ramp(e, -8.5, 8.5)))
    out = np.where((blend > 0.001)[:, None], arm, body)
    return np.where(((e > -8.5) & (blend > 0.98))[:, None], fore, out)


def skin_jeans(p):
    z = p[:, 2]
    w = ramp(z, 96, 78) * ramp(np.abs(p[:, 1]), -1.0, 6.0)
    hip = sided(p, lambda c: pair("Pelvis", "Thigh" + c, w))
    knee = sided(p, lambda c: pair("Thigh" + c, "Shin" + c, ramp(z, 57, 41)))
    return np.where((z < 62)[:, None], knee, hip)


def skin_to(name):
    return lambda p: sided(p, lambda c: pair(name + c, name + c, np.zeros(len(p))))


# name, shape, box, grid step, triangles, skin, texture density
PARTS = [
    ("head", scaled(head), (-12, -10, 138), (12, 10, 180), 0.27, 4200, skin_head, 2.6),
    ("hair", scaled(hair), (-14, -12, 150.5), (10.5, 12, 182), 0.36, 3400, skin_head, 1.9),
    ("hoodie", hoodie, (-22, -41, 82), (28, 41, 156), 0.8, 3600, skin_hoodie, 1.0),
    ("jeans", jeans, (-20, -24, 2), (20, 24, 100), 0.8, 2200, skin_jeans, 0.9),
    ("shoe", shoe, (-14, -20, -0.5), (21, 20, 14.5), 0.45, 1700, skin_to("Foot"), 1.0),
    ("hand", hand, (-8, -44, 66), (13, 44, 91), 0.42, 1500, skin_to("Forearm"), 1.3),
]
# finished meshes: name, (verts, faces), skin, texture density
MESHES = [("glasses", glasses, lambda p: pair("Head", "Head", np.zeros(len(p))), 1.0)]


# ---------------------------------------------------------------- paint: colour of every point (screen colours 0..1)
def rgb(h):
    return np.array([int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)])


def lay(col, new, amount):
    a = np.clip(amount, 0, 1)[..., None]
    return col * (1 - a) + new * a


def spot(p, c, r):
    """1 in the middle of a soft ellipsoid, 0 outside."""
    return np.exp(-np.sum(((p - V(*c)) / V(*r)) ** 2, -1) * 1.6)


def head_space(p):
    return HEAD_PIVOT + (p - HEAD_PIVOT) / HEAD_SCALE


def trimmed(style, m, edge, beard, tache, stubble, skin):
    """What the barber leaves of it. own = as he always wears it: chin, a thin moustache, stubble"""
    x, y, z = m[..., 0], m[..., 1], m[..., 2]
    if style == "own":
        return beard, tache, stubble
    if style == "shaved":
        return 0 * beard, 0 * tache, 0.10 * stubble
    if style == "schnauz":          # thick, down to the corners of the mouth
        bar = ramp(np.abs(z - (162.0 - 0.10 * y ** 2) + 0.35 * edge), 1.45, 0.6) * ramp(y, 5.2, 4.2) * ramp(x, 5.5, 7)
        return 0 * beard, np.maximum(1.25 * tache, 1.2 * bar * skin), 0.18 * stubble
    # the edge of a full beard: over the cheek from the ear to the corner of the mouth
    top = 160.8 + 0.42 * np.maximum(y - 3.6, 0) + 0.10 * np.maximum(y - 5.5, 0) ** 2
    cheek = ramp(z + 0.7 * edge, top + 0.8, top - 0.6) * ramp(x, -1.6, 0.4) * ramp(z, 149.5, 152.5) * skin
    if style == "strap":            # a line along the jaw, drawn with a ruler
        low = 155.4 + 0.10 * y ** 2
        line = ramp(np.abs(z - low - 0.6), 1.2, 0.8) * ramp(x, -1.4, 0) * skin
        return 1.2 * line, 0 * tache, 0.12 * stubble
    full = np.maximum(beard, cheek)
    if style == "wild":             # higher up, and nobody has combed it
        high = ramp(z + 1.4 * edge, top + 2.4, top + 0.4) * ramp(x, -2.0, 0.2) * ramp(z, 149.0, 151.5) * skin
        full = np.maximum(full, high)
    return full, np.maximum(1.3 * tache, 1.1 * ramp(np.abs(z - (161.95 - 0.115 * y ** 2)), 1.25, 0.5) * ramp(y, 4.6, 3.4) * ramp(x, 6, 7.5) * skin), stubble


def paint_head(p, n, beard_style="own"):
    p = head_space(p)
    m = mirror(p)
    x, y, z = m[..., 0], m[..., 1], m[..., 2]
    col = np.broadcast_to(rgb("#cf9f83"), p.shape).copy()
    col = col * (1 + 0.05 * noise(p, 2.6, 1)[..., None] + 0.045 * noise(p, 0.35, 2, 2)[..., None])
    red = rgb("#b5644e")
    col = lay(col, red, 0.50 * spot(m, (7.6, 5.0, 163.4), (3.0, 2.6, 2.2)) * (0.85 + 0.3 * noise(p, 0.8, 3)))
    col = lay(col, red, 0.32 * spot(m, (11.5, 0, 164.4), (2.2, 1.7, 1.5)) + 0.35 * ramp(y, 7.6, 8.9) * ramp(z, 162, 165))
    shade = rgb("#93604b")
    col = lay(col, shade, 0.42 * spot(m, (9.2, 1.9, 168.9), (1.6, 1.1, 1.3)) + 0.40 * spot(m, (9, 3.3, 166.6), (2.5, 1.9, .55))
              + 0.35 * spot(m, (9, 3.4, 169.6), (3, 2.2, .55)))
    crease = np.linalg.norm(np.stack([y - (2.1 + 0.42 * (164 - z)), 0 * y], -1), axis=-1)
    col = lay(col, shade, 0.40 * ramp(crease, 0.55, 0.05) * ramp(z, 164.4, 163.4) * ramp(z, 159.6, 161) * (x > 6))
    for h in (174.4, 176.2):                                                                  # forehead
        col = lay(col, shade, 0.10 * ramp(np.abs(z - h - 0.25 * noise(p * V(0, 1, 0), 2, 7)), 0.28, 0.05) * ramp(y, 4.6, 2.5) * (x > 5))
    col = lay(col, shade, 0.45 * ramp(z, 154.5, 150.5))
    # lips
    line = mouth_line(m)
    up, low = 0.92 - 0.070 * y ** 2 - 0.12 * np.exp(-(y / 0.35) ** 2), 0.92 - 0.095 * y ** 2
    dz = z - line
    lip = np.where(dz > 0, ramp(dz, up, up - 0.35), ramp(-dz, low, low - 0.45)) * ramp(x, 6.9, 7.5) * ramp(y, 2.9, 2.4)
    col = lay(col, rgb("#a4645a"), 0.70 * lip * (0.9 + 0.2 * noise(p * V(1, 3, .5), 0.6, 4)))
    col = lay(col, rgb("#4a261f"), 0.9 * ramp(np.abs(dz), 0.20, 0.03) * ramp(y, 3.4, 2.8) * ramp(x, 6.9, 7.5))
    # eyes
    q = m - EYE
    e = np.linalg.norm(q, axis=-1)
    unit = q / np.maximum(e, 1e-6)[..., None]
    open_ = lids(q)
    ball = ramp(e, EYE_R + 0.13, EYE_R + 0.05) * (q[..., 0] > 0.3) * ramp(open_, 0.05, -0.03)
    look = np.degrees(np.arccos(np.clip(unit @ V(0.998, -0.03, 0.0), -1, 1)))
    eye = np.broadcast_to(rgb("#c9c1b8"), p.shape)
    eye = lay(eye, rgb("#b07f74"), 0.55 * ramp(np.abs(q[..., 1]), 0.75, 1.25))
    eye = lay(eye, rgb("#2b3437"), ramp(look, 25.5, 23.0))
    eye = lay(eye, rgb("#66787a"), ramp(look, 22.5, 16) * (0.8 + 0.2 * np.sin(np.arctan2(unit[..., 2], unit[..., 1]) * 14)))
    eye = lay(eye, rgb("#0b0b0c"), ramp(look, 11, 9))
    eye = eye * (1 - 0.55 * ramp(open_ + 0.35 * (q[..., 2] < 0), -0.40, 0.02))[..., None]
    g = V(0.95, 0.10, 0.17)
    col = lay(col, rgb("#2a1a13"), 0.85 * (q[..., 2] > 0) * ramp(np.abs(open_ - 0.05), 0.16, 0.03) * (q[..., 0] > 0) * ramp(e, 2.3, 1.8))
    col = lay(col, rgb("#7c4a3c"), 0.55 * (q[..., 2] < 0) * ramp(np.abs(open_ - 0.06), 0.16, 0.02) * (q[..., 0] > 0) * ramp(e, 2.3, 1.8))
    col = lay(col, shade * 0.8, 0.6 * (q[..., 2] > 0) * ramp(np.abs(open_ - 0.48), 0.16, 0.02) * (q[..., 0] > 0) * ramp(e, 2.6, 1.9))
    col = lay(col, eye, ball)
    col = lay(col, V(1, 1, 1), 0.85 * ball * ramp(np.degrees(np.arccos(np.clip(unit @ (g / np.linalg.norm(g)), -1, 1))), 4.5, 2.5))
    # hairy things: brows, moustache, chin beard, stubble. Hairs are noise stretched along their direction
    hairs = noise(np.stack([x * .5, y * 1.0 - z * 0.7, (z + y * .5) * 1.0], -1) * V(1, .5, 1.6), 0.22, 5, 2)
    arch = 170.75 + 0.36 * (y - 1.2) - 0.080 * (y - 1.2) ** 2
    brow = ramp(np.abs(z - arch), 0.62 - 0.05 * y, 0.05) * ramp(y, 0.9, 1.9) * ramp(y, 6.3, 4.6) * (x > 4)
    col = lay(col, rgb("#5a3d2a"), np.clip(brow * (0.80 + 0.55 * hairs), 0, 0.92))
    fine = noise(np.stack([x, y + 0.25 * z * np.sign(y), z * 0.22], -1), 0.20, 9, 2)
    clump = noise(np.stack([x, y, z * 0.35], -1), 0.9, 10, 2)
    ginger = lay(np.broadcast_to(rgb("#4f2e1d"), p.shape), rgb("#a0633b"), 0.46 + 0.34 * fine + 0.25 * clump)
    edge = 0.5 * noise(p, 0.8, 11, 2)
    beard = ramp(z + edge, 158.5, 157.0) * ramp(y + edge, 4.6, 2.9) * ramp(x, 3.5, 5.5) * ramp(z, 151.5, 153.2)
    beard = np.maximum(beard, 0.8 * ramp(y, 0.9, 0.4) * ramp(z, 159.0, 158.4) * ramp(x, 7, 8))
    tache = ramp(np.abs(z - (161.85 - 0.115 * y ** 2) + 0.4 * edge), 0.95, 0.15) * ramp(y, 3.7, 2.7) * ramp(x, 7, 8) * (0.55 + 0.45 * ramp(y, 0.1, 0.8))
    stubble = ramp(z + edge, 163.0 - 0.25 * np.maximum(4 - y, 0), 158.5) * ramp(y, 8.6, 6.5) * ramp(x, -1.5, 1.5) * ramp(z, 149, 153) * (1 - lip)
    beard, tache, stubble = trimmed(beard_style, m, edge, beard, tache, stubble, 1 - lip)
    col = lay(col, rgb("#7c5240"), np.clip(stubble * (0.30 + 0.45 * fine), 0, .7))
    col = lay(col, ginger, np.clip(beard * (0.95 + 0.6 * fine), 0, 0.96))
    col = lay(col, ginger, np.clip(tache * (0.70 + 0.7 * fine), 0, 0.9))
    behind = hair_line(m) - x + 0.35 * noise(p * V(0.2, 1, 1), 0.8, 71, 2)
    roots = ramp(behind + 0.5 * noise(p * V(.4, 1.6, .4), 0.35, 14, 2), -0.75, 0.25) * ramp(z, 160, 164) * ramp(ellipsoid(m, tuple(EAR), (2.6, 1.6, 3.3)), 0.0, 0.5)
    col = lay(col, rgb("#3d2b1f"), 0.85 * roots)
    return lay(col, rgb("#341a15"), ramp(np.linalg.norm((m - V(10.3, 0.72, 163.4)) / V(1.0, .42, .42), axis=-1), 1.25, 0.7))


# dark strands, light strands, tips
DYES = [("#2f2017", "#7d5d42", "#b8926a"), ("#0b0b0d", "#2a2a30", "#5a5b66"), ("#8a6a34", "#d9bf7c", "#f6ebc4"), ("#5a1c0a", "#b8501c", "#e88a42"),
        ("#0a3f47", "#1fa3a0", "#8ce8d8"), ("#5c1240", "#d8428e", "#f7a6cf"), ("#3c3d40", "#8f9196", "#d5d7da"), ("#173a12", "#4f9a2c", "#b5e070")]


def paint_hair(p, n, dye=DYES[0]):
    p = head_space(p)
    wide, thin, hairline = strands(p, 1.5, 0, n), strands(p, 0.45, 3, n), strands(p, 0.16, 6, n)
    t = 0.46 + 0.30 * strands(p, 2.6, 9, n) + 0.36 * wide + 0.34 * thin + 0.24 * hairline + 0.08 * noise(p, 5, 13)
    col = lay(np.broadcast_to(rgb(dye[0]), p.shape), rgb(dye[1]), t)
    col = lay(col, rgb(dye[2]), 0.62 * ramp(t, 0.68, 1.05) * ramp(p[..., 2], 160, 175))
    # thin at the hairline: the skin shows between the strands
    m = mirror(p)
    behind = hair_line(m) - p[..., 0]
    col = lay(col, rgb("#b98a70"), 0.75 * ramp(behind, 1.5, 0.0) * ramp(thin + hairline, 0.25, -0.35) * ramp(p[..., 2], 168, 171))
    # the shine band of combed hair
    col = col * (1 + 0.35 * np.exp(-((n[..., 2] - 0.72) / 0.16) ** 2) * (0.7 + 0.6 * thin))[..., None]
    return lay(col, rgb("#6a4a3a"), 0.45 * np.exp(-(p[..., 1] / 0.22) ** 2) * ramp(p[..., 0], -7, -1) * ramp(p[..., 2], 176, 179))


def paint_glasses(p, n):
    return np.broadcast_to(rgb("#6f7276"), p.shape) * (0.75 + 0.5 * ramp(n[..., 2], -0.2, 0.8))[..., None]


def segment(y, z, a, b):
    """Distance to a line on the chest."""
    a, b = np.array(a), np.array(b)
    q = np.stack([y, z], -1) - a
    d = b - a
    t = np.clip(q @ d / (d @ d), 0, 1)
    return np.linalg.norm(q - t[..., None] * d, axis=-1)


# The tops. The first four are the hoodies from home, the others hang in the shop
TOPS = [
    dict(cloth="#34373f", ridge="#5a5c62", fold="#16171b", rib="#24262c", print="#d6a53a"),
    dict(cloth="#27405f", ridge="#4d6787", fold="#101c2c", rib="#1c2f47", print="#dfe3e4"),
    dict(cloth="#6b2f2f", ridge="#935652", fold="#331314", rib="#4b2021", print="#e6d9b8"),
    dict(cloth="#b5af9f", ridge="#d3cebf", fold="#787263", rib="#98917f", print="#b0201c"),
    dict(cloth="#157f86", ridge="#4db3b4", fold="#0a4247", rib="#4a1f63", pattern="track"),
    dict(cloth="#8fb2da", ridge="#bdd3ec", fold="#55769d", rib="#a2262b", pattern="edelweiss"),
    dict(cloth="#ee6a1a", ridge="#ff9a4e", fold="#97380a", rib="#c24d0c", pattern="roadworks"),
    dict(cloth="#c8954c", ridge="#e3bd7e", fold="#7d5422", rib="#1b1613", pattern="leopard"),
]
TROUSERS = [
    dict(jeans="#3d5069", worn="#8495a8", crease="#1b2536", stitch="#b98645"),
    dict(jeans="#34363b", worn="#6b6e75", crease="#141519", stitch="#8d9096"),
    dict(jeans="#23252a", worn="#54575e", crease="#0f1013", stitch="#5a5d63"),
    dict(jeans="#4f6684", worn="#9fb1c4", crease="#26344a", stitch="#b98645"),
    dict(jeans="#1c1d24", worn="#383a45", crease="#0c0c10", stitch="#1c1d24", pattern="track"),
    dict(jeans="#5d6338", worn="#7f8558", crease="#24270f", stitch="#5d6338", pattern="army"),
    dict(jeans="#6a4526", worn="#99693d", crease="#33200f", stitch="#7fae4a"),
    dict(jeans="#dcd9cf", worn="#f3f1ea", crease="#8f8c82", stitch="#c2beb2", pattern="painter"),
]
# upper, stripe at the side, laces, sole
SHOES = [("#d9d5ca", "#8f2f28", "#f0ede4", "#bdb8ab"), ("#1d1e22", "#3a3c44", "#1a1a1d", "#e3e1da"), ("#7a4f2a", "#5e3a1c", "#c9a24a", "#2a2320"), ("#24478f", "#f2c521", "#f0ede4", "#ece9df"),
         ("#e8e6e0", "#1aa0a0", "#d8428e", "#4a1f63"), ("#232019", "#232019", "#2c2922", "#14120f"), ("#4c8f3a", "#f0ede4", "#f0ede4", "#a8703a"), ("#d8a92c", "#f8e08a", "#8a6412", "#f4efe0")]
BEARDS = ["own", "shaved", "schnauz", "full", "wild", "strap", "own", "own"]


def zigzag(t, length, height):
    return height * (np.abs((t / length) % 1 - 0.5) * 4 - 1)


def spanner(p, col, color):
    """Garage Buenzli merch"""
    x, y, z = p[..., 0], p[..., 1], p[..., 2]
    a, b = np.array([-9.0, 118.4]), np.array([9.0, 125.6])
    d = segment(y, z, a, b) - 1.15
    u = (b - a) / np.linalg.norm(b - a)
    for end, s in ((a, -1), (b, 1)):
        c = end + u * s * 1.6
        q = np.stack([y, z], -1) - c
        along, across = q @ u * s, q @ np.array([-u[1], u[0]])
        jaw = np.maximum(np.hypot(along, across) - 3.3, -np.maximum(np.abs(across) - 1.25, -along - 0.3))
        d = np.minimum(d, jaw)
    worn = 0.92 - 0.35 * ramp(noise(p, 1.3, 41), 0.35, 0.8)
    return lay(col, rgb(color) * (1 + 0.10 * noise(p, 3, 42))[..., None], (x > 5) * ramp(d, 0.12, -0.12) * worn)


def cells(p, scale, seed):
    """Distance to the nearest point of a jittered grid, and the way to it. Works on the surface as it is"""
    q = p / scale
    base = np.floor(q)
    best, way = np.full(p.shape[:-1], 9.0), np.zeros(p.shape)
    for c in np.ndindex(3, 3, 3):
        cell = base + np.array(c) - 1
        h = np.sin(cell @ np.array([[127.1, 269.5, 113.5], [311.7, 183.3, 271.9], [74.7, 246.1, 124.6]]) + seed) * 43758.5453
        d = cell + 0.25 + 0.5 * (h - np.floor(h)) - q
        far = np.linalg.norm(d, axis=-1)
        near = far < best
        best, way = np.where(near, far, best), np.where(near[..., None], d, way)
    return best * scale, way * scale


def decorate(p, n, col, pattern):
    """The tops from the shop. Before the seams are painted"""
    m = mirror(p)
    x, y, z = p[..., 0], p[..., 1], p[..., 2]
    arm, low = m[..., 1] > 21.5, WRIST - ELBOW
    along = np.where(z > ELBOW[2], (m - SHOULDER) @ (ELBOW - SHOULDER) / np.linalg.norm(ELBOW - SHOULDER), 27.5 + (m - ELBOW) @ low / np.linalg.norm(low))
    if pattern == "track":          # 1991 called. It wants its jacket back
        t = m[..., 1] * 1.0
        body = z - 121 - zigzag(t, 13, 2.6)
        for lo, hi, c in ((-3.2, 2.6, "#efeade"), (3.6, 6.2, "#d8428e"), (-7.2, -4.2, "#4a1f63")):
            col = lay(col, rgb(c), (~arm) * ramp(body, lo - 0.15, lo + 0.15) * ramp(body, hi + 0.15, hi - 0.15))
        out = np.abs(x + 0.6)
        col = lay(col, rgb("#efeade"), arm * ramp(out, 3.0, 2.8))
        col = lay(col, rgb("#d8428e"), arm * ramp(np.abs(out - 1.2), 0.42, 0.28))
        zip_ = np.abs(y) * (x > 3)
        return lay(col, rgb("#c9ccd0") * (0.75 + 0.25 * np.sign(np.sin(z * 9)))[..., None], (x > 3) * ramp(zip_, 0.5, 0.38) * (z < 142))
    if pattern == "edelweiss":      # the shirt of every wrestler and every politician before an election
        lines = np.maximum(ramp(np.abs(np.sin(y * 0.9)), 0.985, 0.998), ramp(np.abs(np.sin(z * 0.9)), 0.985, 0.998))
        col = lay(col, rgb("#6d93c2"), 0.5 * lines)
        far, way = cells(p, 8.5, 3)
        side = np.cross(n, V(0, 0, 1))
        side = side / np.maximum(np.linalg.norm(side, axis=-1, keepdims=True), 1e-6)
        a = np.arctan2(way[..., 2], np.einsum("...i,...i->...", way, side))
        flat = np.linalg.norm(way - n * np.einsum("...i,...i->...", way, n)[..., None], axis=-1)
        leaf = 1.55 + 0.75 * np.cos(a * 7)
        near = np.abs(np.einsum("...i,...i->...", way, n)) < 3.4
        col = lay(col, rgb("#4f7d3d"), near * ramp(np.abs(way[..., 2] - 2.6), 1.1, 0.8) * ramp(flat, 3.6, 3.2) * (np.abs(np.sin(a)) > 0.9))
        col = lay(col, rgb("#f5f4ee"), near * ramp(flat, leaf + 0.18, leaf - 0.1))
        col = lay(col, rgb("#d9b63a"), near * ramp(flat, 0.72, 0.55))
        return lay(col, rgb("#a2262b"), (x > 3) * 0.9 * ramp(np.abs(np.abs(y) - 2.2), 0.55, 0.4) * (z < 143))
    if pattern == "roadworks":      # found on the motorway. The motorway is still looking for it
        for band in (np.where(arm, np.abs(along - 16), np.abs(z - 101)), np.where(arm, np.abs(along - 36), np.abs(z - 113)), np.where(arm, 9.0, np.where(z > 113, np.abs(m[..., 1] - 11.5), 9.0))):
            col = lay(col, rgb("#f1e53b"), ramp(band, 3.6, 3.4))
            shine = 0.82 + 0.18 * np.sin((x + y) * 3.1) * np.sin(z * 3.1)
            col = lay(col, rgb("#cfd3d6") * shine[..., None], ramp(band, 2.3, 2.1))
        return col
    if pattern == "leopard":        # Heidi was not involved
        far, way = cells(p, 4.6, 11)
        far = far + 0.8 * noise(p, 1.6, 45, 2)
        broken = noise(p, 1.9, 46, 1) > -0.45
        col = lay(col, rgb("#8d5a24"), 0.8 * ramp(far, 1.25, 1.0))
        return lay(col, rgb("#1c130d"), broken * ramp(np.abs(far - 1.65), 0.62, 0.42))
    return col


def decorate_trousers(p, m, col, pattern):
    y, z = m[..., 1], m[..., 2]
    if pattern == "track":
        out = np.where(y > 12, np.abs(m[..., 0] - 0.2), 99.0)
        for at in (0.0, 2.3):
            col = lay(col, rgb("#efeade"), ramp(np.abs(out - at), 0.62, 0.5))
        return col
    if pattern == "army":           # every household has a pair in the cellar
        a, b = noise(p * V(1, 1, 0.75), 7.5, 55, 2), noise(p * V(1, 1, 0.75), 6.5, 56, 2)
        col = lay(col, rgb("#a39768"), ramp(noise(p, 8.5, 57, 2), 0.28, 0.33))
        col = lay(col, rgb("#6b3f26"), ramp(a, 0.16, 0.21))
        return lay(col, rgb("#1c1c18"), ramp(b, 0.30, 0.35))
    if pattern == "painter":
        far, way = cells(p, 6.0, 21)
        pick = np.floor((np.sin(np.floor(p / 6.0) @ np.array([12.9, 78.2, 37.7])) * 0.5 + 0.5) * 4).astype(int) % 4
        colors = np.stack([rgb(c) for c in ("#c23a2e", "#2f62a8", "#e0b32c", "#3f8a52")])[pick]
        size = 0.5 + 1.5 * np.maximum(noise(p, 5, 58, 1), 0)
        return lay(col, colors, 0.9 * ramp(far + 0.5 * noise(p, 1.0, 59, 2), size, size - 0.25) * (noise(p, 11, 60, 1) > -0.1))
    return col


def paint_hoodie(p, n, wear=TOPS[0]):
    m = mirror(p)
    x, y, z = p[..., 0], p[..., 1], p[..., 2]
    col = np.broadcast_to(rgb(wear["cloth"]), p.shape) * (1 + 0.09 * noise(p, 7, 31) + 0.07 * noise(p, 0.6, 32, 2))[..., None]
    col = lay(col, rgb(wear["ridge"]), 0.30 * ramp(folds(p), 0.35, 1.0))          # washed-out ridges
    col = lay(col, rgb(wear["fold"]), 0.55 * ramp(folds(p), -0.25, -1.0))
    pattern = wear.get("pattern")
    if pattern:                                                                  # and the folds again, on top of it
        col = decorate(p, n, col, pattern)
        col = lay(col, rgb(wear["fold"]), 0.45 * ramp(folds(p), -0.25, -1.0))
    # ribbed hem and cuffs
    low = z < 89.6
    tip = (m - WRIST) @ ((WRIST - ELBOW) / np.linalg.norm(WRIST - ELBOW))
    cuff = (tip > -2.5) & (m[..., 1] > 24)
    ang = np.where(cuff, np.arctan2(x - WRIST[0], m[..., 1] - WRIST[1]) * 5.5, np.arctan2(p[..., 1], x) * 20)
    rib = 0.5 + 0.5 * np.sin(ang * 5)
    ribbed = (low & (m[..., 1] < 24)) | cuff
    col = np.where(ribbed[..., None], rgb(wear["rib"]) * (0.72 + 0.5 * rib)[..., None], col)
    seam = np.where(cuff | (m[..., 1] > 24), np.abs(tip + 2.5), np.abs(z - 89.7))
    col = lay(col, rgb("#101114"), 0.8 * ramp(seam, 0.55, 0.15))
    front = (n[..., 0] > 0.15) & (m[..., 1] < 20)
    # pocket edge with a double stitch
    pk = pocket(p)
    col = lay(col, rgb("#121317"), front * 0.8 * ramp(np.abs(pk), 0.5, 0.1))
    col = lay(col, rgb("#6a6c74"), front * 0.6 * ramp(np.abs(pk - 0.9), 0.22, 0.08) * (np.sin((y + z) * 6) > -0.2))
    # shoulder seam
    arm = np.abs(m[..., 1] - (18.7 + 0.06 * (z - 125)))
    col = lay(col, rgb("#15161a"), 0.6 * ramp(arm, 0.45, 0.1) * ramp(z, 119, 123))
    if pattern:                                                                  # no print and no strings
        return col
    col = spanner(p, col, wear["print"])
    # drawstrings
    for s in (1, -1):
        w = segment(y + 0.3 * np.sin(z * 0.6), z, (s * 3.4, 143.5), (s * 4.0, 128.5 + s))
        col = lay(col, rgb("#cfcabd") * (0.92 + 0.08 * np.sin(z * 9))[..., None], (x > 4) * ramp(w, 0.62, 0.42))
        col = lay(col, rgb("#0e0f12"), (x > 4) * 0.5 * ramp(np.abs(w - 0.8), 0.25, 0.05))
    return col


def paint_jeans(p, n, wear=TROUSERS[0]):
    m = mirror(p)
    x, y, z = m[..., 0], m[..., 1], m[..., 2]
    f = jean_folds(p)
    weave = np.sin((z * 1.0 + np.arctan2(x, y - 10.5) * 9) * 7) * 0.5 + noise(p * V(1, 1, .3), 0.5, 51, 2) * 0.8
    col = np.broadcast_to(rgb(wear["jeans"]), p.shape) * (1 + 0.06 * weave + 0.10 * noise(p, 9, 52))[..., None]
    if "pattern" in wear:
        col = decorate_trousers(p, m, col, wear["pattern"])
    fade = ("pattern" not in wear) * ramp(n[..., 0], 0.25, 0.95) * (0.75 * np.exp(-((z - 70) / 13) ** 2) + 0.6 * np.exp(-((z - 47) / 8) ** 2))
    col = lay(col, rgb(wear["worn"]), 0.55 * fade)
    col = lay(col, rgb(wear["worn"]), 0.35 * ramp(f, 0.3, 1.0))
    col = lay(col, rgb(wear["crease"]), 0.65 * ramp(f, -0.2, -1.0))
    seam = np.abs(np.arctan2(x - 0.2, y - 10.6)) * 9
    outer = (y > 11) & (wear.get("pattern") != "track")
    col = lay(col, rgb(wear["crease"]), 0.7 * ramp(seam, 0.5, 0.15) * outer)
    col = lay(col, rgb(wear["stitch"]), 0.6 * ramp(np.abs(seam - 0.8), 0.22, 0.08) * outer * (np.sin(z * 6) > -0.3))
    # fly and front pockets
    fly = (n[..., 0] > 0.3) & (z > 72)
    col = lay(col, rgb(wear["crease"]), fly * 0.8 * ramp(np.abs(p[..., 1] - 0.4), 0.45, 0.12))
    pk = np.abs(np.hypot(y - 17.5, z - 94) - 9.5)
    col = lay(col, rgb(wear["crease"]), (x > 2) * 0.75 * ramp(pk, 0.5, 0.15))
    col = lay(col, rgb(wear["stitch"]), (x > 2) * 0.55 * ramp(np.abs(np.hypot(y - 17.5, z - 94) - 10.3), 0.22, 0.08))
    hem = 3.2 + 0.18 * (x + 6)
    col = lay(col, rgb(wear["crease"]), 0.6 * ramp(z - hem, 2.2, 1.7))
    return lay(col, rgb("#6d6553"), 0.55 * ramp(z, 12, 4) * (0.5 + 0.5 * noise(p, 2.5, 54)))


def paint_shoe(p, n, wear=SHOES[0]):
    upper, stripe, laces, rubber = wear
    m = mirror(p) - V(0, 11.4, 0)
    x, y, z = m[..., 0], m[..., 1], m[..., 2]
    col = np.broadcast_to(rgb(upper), p.shape) * (1 + 0.05 * noise(p, 2, 61) + 0.03 * noise(p, .4, 62))[..., None]
    side = np.abs(y) > 2.2
    col = lay(col, rgb(stripe), side * ramp(np.abs(z - 5.0 - 0.32 * (x - 2)), 1.05, 0.8) * ramp(np.abs(x - 1.5), 6.5, 5.8))
    toe = np.abs(np.hypot((x - 5.5) * 0.8, y) - 7.4)
    col = lay(col, rgb(upper) * 0.55, 0.7 * ramp(toe, 0.35, 0.1) * (z > 3))
    lace = (np.abs(y) < 2.7) & (x > 1.5) & (x < 9.8) & (z > 6)
    col = np.where(lace[..., None], rgb("#4b4a4c") * 1.0, col)
    bar = np.abs(((x + 0.35 * np.abs(y)) % 1.9) - 0.95)
    col = lay(col, rgb(laces), lace * ramp(bar, 0.62, 0.42))
    col = lay(col, rgb("#26262a"), (z > 11.2) * 0.9)
    sole = z < 2.85
    col = np.where(sole[..., None], rgb(rubber) * (0.95 + 0.05 * noise(p, 1.0, 64))[..., None], col)
    col = lay(col, rgb(rubber) * 0.4, 0.8 * ramp(np.abs(z - 2.9), 0.35, 0.1))
    return lay(col, rgb("#6d6553"), 0.6 * ramp(z, 5, 0) * (0.55 + 0.6 * noise(p, 2, 63)))


def paint_hand(p, n):
    m = mirror(p)
    col = np.broadcast_to(rgb("#d6a182"), p.shape) * (1 + 0.05 * noise(p, 2, 71) + 0.03 * noise(p, .5, 72))[..., None]
    a = (WRIST - ELBOW) / np.linalg.norm(WRIST - ELBOW)
    t = (m - WRIST) @ a
    col = lay(col, rgb("#b9705a"), 0.35 * np.exp(-((t - 10.4) / 1.0) ** 2) + 0.35 * ramp(t, 15, 18))
    # a mechanic never gets them quite clean
    return lay(col, rgb("#4d3f36"), 0.30 * ramp(noise(p, 1.4, 73), 0.1, 0.8) + 0.25 * ramp(t, 14, 18))


PAINTERS = {"head": paint_head, "glasses": paint_glasses, "hair": paint_hair, "hoodie": paint_hoodie, "jeans": paint_jeans, "shoe": paint_shoe, "hand": paint_hand}


class Look:
    """The same Hasan with number so and so of everything: the game takes every part from the picture it wants"""
    def __init__(self, i):
        self.PAINTERS = {**PAINTERS, "head": lambda p, n: paint_head(p, n, BEARDS[i]), "hair": lambda p, n: paint_hair(p, n, DYES[i]),
                         "hoodie": lambda p, n: paint_hoodie(p, n, TOPS[i]), "jeans": lambda p, n: paint_jeans(p, n, TROUSERS[i]),
                         "shoe": lambda p, n: paint_shoe(p, n, SHOES[i])}


LOOKS = [Look(i) for i in range(1, len(TOPS))]


def scalp(v):
    """Where every point of the hair would be if he had none: on the skin, or a little below it. The barber and the hats use it"""
    skin = scaled(lambda p: join(skull(mirror(p)), cone(mirror(p), (-3.0, 0, 134), (-1.6, 0, 158), 7.5, 6.9), 3) + 0.12)
    p = np.array(v, float)
    for _ in range(12):
        p -= gradient(skin, p, 0.1) * skin(p)[:, None]
    return p
