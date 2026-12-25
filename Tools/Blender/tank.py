"""The tank of the army, for six stars. Centimetres, +X forward, +Y left, origin on the ground below its middle.

Parts: hull, turret (origin = the ring it turns on), gun (origin = where it tilts), one road wheel. The tracks are made in ArmyTank.cpp, because they run.
The numbers at the top are the same as in ArmyTank.cpp, but there +Y is right.
"""
import math

from mathutils import Vector, noise

from lowpoly import Model, tube_ring

TRACK_Y, TRACK_W = 143, 60
WHEELS = [-226 + 73 * i for i in range(7)]                         # along X
WHEEL_R, WHEEL_Z = 34, 41
REAR, FRONT = (-306, 74, 30), (292, 78, 30)                        # sprocket and idler: x, z, r
TURRET = (-20, 0, 158)
GUN = (118, 0, 36)                                                 # from the ring

OLIVE, BLACK, DARK, STEEL, STEEL2, RUBBER = "#4c5236", "#23251f", "#1a1b1a", "#6d6f6a", "#474a46", "#1c1c1d"
GLASS, LAMP, RED, WHITE, RUST, CANVAS = "#1b2a33", "#f2ecd6", "#9c241c", "#d9d6c9", "#6a4a35", "#6b6a50"


def spot(p):
    """Green with black spots, in squares like on a cheap printer"""
    q = Vector((p[0] * .0085, p[1] * .0085, p[2] * .014))
    return BLACK if noise.noise(q + Vector((3.1, 7.7, 1.3))) > .10 else OLIVE


def plate(m, a, b, c, d, facing, cell=17.0, color=spot):
    """A plate from a to b to c to d, in spots. Neighbours of one colour are one long strip"""
    a, b, c, d = map(Vector, (a, b, c, d))
    nu = max(1, round(max((b - a).length, (c - d).length) / cell))
    nv = max(1, round(max((d - a).length, (c - b).length) / cell))
    at = lambda u, v: (a.lerp(b, u)).lerp(d.lerp(c, u), v)
    for j in range(nv):
        row = [color(at((i + .5) / nu, (j + .5) / nv)) for i in range(nu)]
        i = 0
        while i < nu:
            k = i
            while k < nu and row[k] == row[i]:
                k += 1
            m.quad([at(i / nu, j / nv), at(k / nu, j / nv), at(k / nu, (j + 1) / nv), at(i / nu, (j + 1) / nv)], row[i], facing)
            i = k


def prism(m, low, high, top=True, bottom=False):
    """Walls between two rings of corners with as many points each, and a lid"""
    n = len(low)
    mid = sum((Vector(p) for p in low + high), Vector()) / (2 * n)
    for i in range(n):
        j = (i + 1) % n
        a, b, c, d = low[i], low[j], high[j], high[i]
        middle = (Vector(a) + Vector(b) + Vector(c) + Vector(d)) / 4
        way = (Vector(b) - Vector(a)).cross(Vector(d) - Vector(a))
        if way.dot(middle - mid) < 0:
            way = -way
        plate(m, a, b, c, d, way)
    # Lids are symmetrical: from the left half to the right half
    for ring, up in ((high, top), (low, bottom)):
        if up:
            h = n // 2
            for i in range(h - 1):
                plate(m, ring[i], ring[i + 1], ring[n - 2 - i], ring[n - 1 - i], (0, 0, 1 if ring is high else -1))


def shovel(m, x, y, z):
    m.beam((x - 55, y, z), (x + 40, y, z), 3.4, 3.4, "#8a6a42")
    m.box((x + 54, y, z), (30, 18, 2.5), STEEL2)


def hull():
    m = Model("TankHull")
    # the tub between the tracks
    m.box((-6, 0, 62), (560, 218, 40), DARK)
    m.quad([(-300, -108, 44), (-300, 108, 44), (-336, 108, 92), (-336, -108, 92)], OLIVE, (-1, 0, -.6))
    m.quad([(272, -108, 44), (272, 108, 44), (344, 108, 96), (344, -108, 96)], OLIVE, (1, 0, -1))
    # upper hull: long flat nose, sides, deck, tail
    W = 172
    plate(m, (344, -108, 96), (344, 108, 96), (318, 108, 116), (318, -108, 116), (1, 0, 1))
    plate(m, (322, -W, 112), (322, W, 112), (118, W, 146), (118, -W, 146), (.2, 0, 1))
    plate(m, (118, -W, 146), (118, W, 146), (-150, W, 146), (-150, -W, 146), (0, 0, 1))
    plate(m, (-150, -W, 150), (-150, W, 150), (-338, W, 150), (-338, -W, 150), (0, 0, 1))
    m.quad([(-150, -W, 146), (-150, W, 146), (-150, W, 150), (-150, -W, 150)], OLIVE, (1, 0, 0))
    plate(m, (-338, -W, 150), (-338, W, 150), (-338, W, 92), (-338, -W, 92), (-1, 0, 0))
    for s in (-1, 1):
        y = s * W
        plate(m, (322, y, 112), (118, y, 146), (118, y, 104), (322, y, 104), (0, s, 0))
        plate(m, (118, y, 146), (-338, y, 148), (-338, y, 104), (118, y, 104), (0, s, 0))
        m.quad([(322, y, 104), (-338, y, 104), (-338, s * 110, 104), (322, s * 110, 104)], DARK, (0, 0, -1))
        # skirts: heavy ones in front, rubber behind
        for i in range(9):
            x1, x0 = 326 - i * 74, 326 - (i + 1) * 74 + 3
            low = 66 if i < 3 else 78 + 5 * math.sin(i * 2.1)
            t = 8 if i < 3 else 3
            yo = s * (W + 3 + t)
            if i < 3:
                m.box(((x0 + x1) / 2, s * (W + 3 + t / 2), (low + 116) / 2), (x1 - x0, t - .4, 116 - low), OLIVE)
            else:
                m.box(((x0 + x1) / 2, s * (W + 3 + t / 2), (low + 116) / 2), (x1 - x0, t - .4, 116 - low), RUBBER)
            plate(m, (x0, yo, low), (x1, yo, low), (x1, yo, 118), (x0, yo, 118), (0, s, 0), 17)
        # mudguards, lamps, mirrors
        m.box((330, s * 142, 108), (22, 62, 4), DARK)
        m.quad([(341, s * 112, 108), (341, s * 172, 108), (350, s * 172, 84), (350, s * 112, 84)], RUBBER, (1, 0, 0))
        m.quad([(-339, s * 112, 104), (-339, s * 172, 104), (-344, s * 172, 58), (-344, s * 112, 58)], RUBBER, (-1, 0, 0))
        m.rbox((316, s * 138, 124), (16, 26, 16), OLIVE, 3)
        m.loft([tube_ring((x, s * 138, 124), (1, 0, 0), r, r, 14, ref=(0, 1, 0)) for x, r in ((323, 7), (326, 6.5))], LAMP, smooth=False)
        m.box((-340, s * 150, 128), (4, 26, 11), RED)
        m.box((-341, s * 150, 116), (3, 14, 8), LAMP)
        # hooks
        for x, z in ((348, 88), (-342, 76)):
            m.loft([[Vector((x + math.copysign(9 * math.cos(b), x) + math.copysign(3 * math.cos(b), x) * math.cos(a), s * 74 + 3 * math.sin(a), z + 9 * math.sin(b) + 3 * math.sin(b) * math.cos(a))) for a in (2 * math.pi * i / 8 for i in range(8))]
                    for b in (math.radians(-90 + 22.5 * k) for k in range(9))], STEEL)
    # driver's hatch with three windows
    m.loft([tube_ring((168, 62, z), (0, 0, 1), 34, 30, 20) for z in (136, 148)], OLIVE, smooth=False)
    for y in (40, 62, 84):
        m.box((206, y, 135), (12, 18, 12), DARK)
        m.box((212.4, y, 136), (1, 14, 7), GLASS)
    # grilles above the engine, two big round fans
    for s in (-1, 1):
        cx, cy = -238, s * 78
        m.loft([tube_ring((cx, cy, z), (0, 0, 1), 50, 50, 28) for z in (149, 155)], STEEL2, smooth=False)
        for i in range(-4, 5):
            half = math.sqrt(max(0, 46 ** 2 - (i * 10) ** 2))
            m.box((cx + i * 10, cy, 156), (3.4, 2 * half, 2.4), DARK)
        m.box((-337, s * 58, 126), (6, 74, 30), DARK)                            # exhaust
        for k in range(5):
            m.box((-341, s * 58, 114 + k * 6), (4, 76, 2.2), STEEL2, pitch=0)
    # luggage
    shovel(m, -30, 160, 151)
    m.rbeam((30, -158, 152), (-120, -158, 152), 9, 9, RUST)
    m.beam((-60, 148, 150), (-160, 148, 150), 4, 4, STEEL)
    for i in range(3):
        m.box((-60 - i * 40, -160, 156), (6, 14, 14), DARK)
    # number plates: the army's own
    for x, yaw, z, y in ((346.5, 0, 101, 44), (-339.5, 180, 98, 0)):
        s = 1 if yaw == 0 else -1
        m.box((x - s * .5, y, z), (2, 74, 15), BLACK)
        m.box((x + s * .8, y + s * -29, z), (.6, 11, 11), RED)
        m.text("+", (x + s * 1.4, y + s * -29, z + .4), 14, WHITE, yaw=yaw)
        m.text("M 08/15", (x + s * 1.2, y + s * 7, z), 12.5, WHITE, yaw=yaw)
    return m


def turret():
    m = Model("TankTurret")
    m.loft([tube_ring((0, 0, z), (0, 0, 1), 104, 104, 36) for z in (-13, 4)], DARK, smooth=False)
    # Outline from the left tip over the back to the right tip, mirrored: n - 1 - i is the other side of i
    left = [(196, 34), (128, 126), (-60, 138), (-172, 112), (-226, 104)]
    low = [(x, y, 3 + (6 if x > 100 else 0)) for x, y in left] + [(x, -y, 3 + (6 if x > 100 else 0)) for x, y in left[::-1]]
    up = [(152, 30), (104, 102), (-60, 120), (-172, 100), (-224, 96)]
    high = [(x, y, 72 if x < 100 else 66 + (4 if y > 50 else 0)) for x, y in up] + [(x, -y, 72 if x < 100 else 66 + (4 if y > 50 else 0)) for x, y in up[::-1]]
    prism(m, low, high, bottom=True)
    m.box((150, 0, 34), (24, 62, 54), DARK)                                      # behind the gun
    # hatches
    for x, y, r in ((-46, -50, 32), (-52, 48, 28)):
        m.loft([tube_ring((x, y, z), (0, 0, 1), q, q, 24) for z, q in ((70, r + 7), (82, r + 5))], OLIVE, smooth=False)
        m.loft([tube_ring((x, y, z), (0, 0, 1), q, q, 24) for z, q in ((82, r), (87, r - 3))], BLACK, smooth=False)
        for i in range(8):
            a = 2 * math.pi * i / 8
            m.box((x + (r + 5) * math.cos(a), y + (r + 5) * math.sin(a), 79), (5, 12, 7), GLASS, yaw=math.degrees(a))
    # what the commander looks through, the box of the gunner
    m.rbox((34, -52, 90), (30, 28, 38), OLIVE, 3)
    m.box((49.6, -52, 95), (1, 20, 18), GLASS)
    m.rbox((74, 44, 80), (52, 40, 24), OLIVE, 3)
    m.box((100.6, 44, 81), (1, 30, 14), GLASS)
    # a machine gun on the loader's hatch
    m.beam((-22, 48, 84), (-22, 48, 100), 7, 7, STEEL2)
    m.box((-14, 48, 104), (46, 8, 12), DARK)
    m.loft([tube_ring((x, 48, 106), (1, 0, 0), 2, 2, 10, ref=(0, 1, 0)) for x in (8, 66)], DARK)
    m.box((-16, 60, 100), (22, 14, 16), OLIVE)
    # smoke, a row on each side
    for s in (-1, 1):
        for i in range(4):
            a = Vector((40 - i * 21, s * (126 + i * 2.4), 36))
            m.loft([tube_ring(a + Vector((.55, s * .35, .6)) * k, (.55, s * .35, .6), r, r, 12) for k, r in ((0, 6.5), (26, 6.5), (26, 5), (12, 5))], STEEL2, smooth=False)
        for i in range(5):                                                       # links of a track as extra armour
            m.box((-86 - i * 18, s * 131 - s * i * 3.2, 40), (15, 8, 44), STEEL2, yaw=s * 11)
    # the basket behind: crates, a rolled tarpaulin, and what soldiers really need
    for z in (10, 34, 58):
        for a, b in (((-226, 100), (-284, 92)), ((-284, 92), (-284, -92)), ((-284, -92), (-226, -100))):
            m.beam((a[0], a[1], z), (b[0], b[1], z), 3, 3, STEEL2)
    for y in (-92, -46, 0, 46, 92):
        m.beam((-284, y, 8), (-284, y, 60), 3, 3, STEEL2)
    m.box((-255, 0, 9), (56, 186, 3), STEEL2)
    m.loft([tube_ring((-256, y, 32), (0, 1, 0), r, r, 16) for y, r in ((-84, 8), (-82, 20), (-10, 21), (-8, 8))], CANVAS)
    m.rbox((-256, 26, 28), (44, 50, 34), OLIVE, 3)
    m.text("Zvieri", (-278.4, 26, 30), 12, WHITE, yaw=180)
    m.rbox((-256, 70, 24), (40, 30, 26), "#b9862f", 2)                            # cheese
    # antennas
    for y in (-88, 88):
        m.loft([tube_ring((-196, y, z), (0, 0, 1), r, r, 8) for z, r in ((70, 6), (84, 5), (88, 1.6), (240, .7))], DARK)
    m.quad([(-196, 88, 226), (-230, 88, 222), (-228, 88, 202), (-196, 88, 204)], RED, (0, 1, 0))
    m.quad([(-196, 87.8, 226), (-230, 87.8, 222), (-228, 87.8, 202), (-196, 87.8, 204)], RED, (0, -1, 0))
    for s in (-1, 1):
        m.box((-212, 88 + s * .3, 214), (13, .3, 4), WHITE)
        m.box((-212, 88 + s * .3, 214), (4, .3, 13), WHITE)
    # a cow bell. It is Switzerland
    m.loft([tube_ring((118, -96, z), (0, 0, 1), r, r * .8, 14) for z, r in ((30, 12), (36, 10.5), (48, 8), (53, 3))], "#b8923a")
    m.box((118, -96, 55), (4, 3, 8), "#7a4a2a")
    return m


def gun():
    m = Model("TankGun")
    plate(m, (26, -34, -26), (26, 34, -26), (44, 30, 6), (44, -30, 6), (1, 0, -.4), 14)
    plate(m, (44, -30, 6), (44, 30, 6), (18, 32, 30), (18, -32, 30), (1, 0, .8), 14)
    for s in (-1, 1):
        m.quad([(26, s * 34, -26), (44, s * 30, 6), (18, s * 32, 30), (-10, s * 32, 30), (-10, s * 34, -26)], OLIVE, (0, s, 0))
    m.quad([(-10, -32, 30), (-10, 32, 30), (18, 32, 30), (18, -32, 30)], OLIVE, (0, 0, 1))
    m.box((40, -20, 2), (10, 9, 9), DARK)
    shape = [(36, 15), (60, 14), (60, 11), (196, 10.4), (196, 13.6), (246, 13.6), (246, 10), (420, 9), (420, 10.4), (438, 10.4), (438, 7), (430, 6.6)]
    m.loft([tube_ring((x, 0, 0), (1, 0, 0), r, r, 20, ref=(0, 1, 0)) for x, r in shape], lambda r, s: BLACK if r in (1, 6) else DARK if r > 8 else OLIVE, smooth=False)
    for x in (90, 130, 170, 290, 340):
        m.loft([tube_ring((x + d, 0, 0), (1, 0, 0), 11.6, 11.6, 20, ref=(0, 1, 0)) for d in (-2, 2)], BLACK, smooth=False)
    for s in (-1, 1):                                                            # every tank has a name
        m.text("HEIDI", (316, s * 10.3, 0), 14, WHITE, yaw=90 * s)
    return m


def wheel():
    """Road wheel, two discs with a gap. The axle is Y, +Y looks out"""
    m = Model("TankWheel")
    for y0, y1 in ((-24, -6), (6, 24)):
        m.loft([tube_ring((0, y, 0), (0, 1, 0), r, r, 22) for y, r in ((y0, 27), (y0, 33), (y0 + 1.5, 34), (y1 - 1.5, 34), (y1, 33), (y1, 27))], RUBBER, smooth=False, cap0=False, cap1=False)
        m.loft([tube_ring((0, y, 0), (0, 1, 0), r, r, 22) for y, r in ((y0 + 1, 27.5), (y1 - 3, 27.5), (y1 - 6, 20), (y1 - 6, 10))], OLIVE, smooth=False)
    m.loft([tube_ring((0, y, 0), (0, 1, 0), r, r, 16) for y, r in ((10, 11), (25, 10), (28, 7))], BLACK, smooth=False)
    for i in range(6):
        a = 2 * math.pi * i / 6
        m.box((15 * math.cos(a), 19, 15 * math.sin(a)), (4, 4, 4), STEEL)
    return m


def build_all():
    return [hull(), turret(), gun(), wheel()]
