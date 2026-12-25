"""The parachute: the canopy with its lines, and the bag that it comes out of. X = forwards.

The origin of the canopy is where the lines meet, at his shoulders. The numbers up here are also in Source/Automechatroniker/HasanChute.cpp.
"""
import math

from lowpoly import Model, tube_ring

CELLS = 9
SPAN = 760.0        # along the bow
CHORD = 270.0
LINES = 430.0       # from the shoulders to the cloth
RED, WHITE, DARK, LINE = "#c4161c", "#f3f1ec", "#7d0d12", "#d9d6cc"
CLOTH, STRAP, STEEL = "#2f3f2a", "#1c1e1b", "#8d9296"


def rib(angle):
    """Out of the middle of the bow: where a rib is, and which way is up there"""
    y, z = math.sin(angle) * LINES, math.cos(angle) * LINES
    return y, z, math.sin(angle), math.cos(angle)


def profile(k):
    """Along the chord, 0 = nose: height of the lower and the upper cloth (parts of the chord)"""
    top = .165 * (2.6 * math.sqrt(max(k, 0)) - 1.9 * k - .7 * k * k)
    low = -.012 * math.sin(math.pi * k)
    return low, max(top, .004)


def on_cloth(x, along, upper):
    """A place just off the cloth. x: forwards, along: along the bow from its middle (cm)"""
    total = SPAN / LINES
    k, a = .38 - x / CHORD, along / LINES
    cell = (a + total / 2) / total * CELLS % 1
    bulge = 9.0 * math.sin(math.pi * cell) * (1 - .6 * k)
    lo, up = profile(k)
    y, z, ny, nz = rib(a)
    out = up * CHORD + bulge + 1.6 if upper else lo * CHORD - .5 * bulge - 1.6
    return x, y + ny * out, z + nz * out


def build_canopy():
    m = Model("ChuteCanopy")
    total = SPAN / LINES
    steps = [0, .04, .12, .25, .42, .6, .8, 1]
    for c in range(CELLS):
        a0, a1 = -total / 2 + total * c / CELLS, -total / 2 + total * (c + 1) / CELLS
        color = RED if c % 2 == 0 else DARK
        rows_top, rows_low = [], []
        for k in steps:
            top, low = [], []
            for j in range(5):
                a = a0 + (a1 - a0) * j / 4
                y, z, ny, nz = rib(a)
                bulge = 9.0 * math.sin(math.pi * j / 4) * (1 - .6 * k)      # the air pushes every cell out
                lo, up = profile(k)
                x = CHORD * (.38 - k)
                top.append((x, y + ny * (up * CHORD + bulge), z + nz * (up * CHORD + bulge)))
                low.append((x, y + ny * (lo * CHORD - .5 * bulge), z + nz * (lo * CHORD - .5 * bulge)))
            rows_top.append(top)
            rows_low.append(low)
        m.patch(rows_top, color, (0, math.sin((a0 + a1) / 2), math.cos((a0 + a1) / 2)))
        m.patch(rows_low, color, (0, -math.sin((a0 + a1) / 2), -math.cos((a0 + a1) / 2)))
        m.patch([rows_top[0], rows_low[0]], "#1d0608", (1, 0, -.2))            # into the dark cells
        for j in (0, 4):
            side = [(r[j], q[j]) for r, q in zip(rows_top, rows_low)]
            for (t0, l0), (t1, l1) in zip(side, side[1:]):
                a = a0 if j == 0 else a1
                face = (0, (-1 if j == 0 else 1) * math.cos(a), (1 if j == 0 else -1) * math.sin(a))
                m.quad([t0, t1, l1, l0], color, face)
    for upper in (True, False):                                             # a white cross on top, and one below for the people on the ground
        for half_x, half_y in ((59, 17), (17, 59)):
            rows = [[on_cloth(-22 + half_x * (1 - i / 4), half_y * (j / 4 - 1), upper) for j in range(9)] for i in range(9)]
            m.patch(rows, WHITE, (0, 0, 1 if upper else -1))
    # Four lines from every second rib, brakes from the tail
    for c in range(0, CELLS + 1):
        a = -total / 2 + total * c / CELLS
        y, z, _, _ = rib(a)
        side = 1 if y >= 0 else -1
        for k in (.08, .4, .72):
            m.beam((3 - 8 * k, 19 * side, 6), (CHORD * (.38 - k), y, z), .9, .9, LINE)
        if c in (0, 1, CELLS - 1, CELLS):
            m.beam((9, 25 * side, 14), (CHORD * (.38 - 1), y, z), .9, .9, "#e2b714")
    for side in (1, -1):                                                    # straps down to his shoulders
        m.rbeam((-1, 17 * side, -12), (0, 19 * side, 8), 3.4, 1.0, STRAP, n=6)
    return m


def build_pack():
    """Worn on the back: the origin is where it touches him, -X is away from him"""
    m = Model("ChutePack")
    m.rbox((-8, 0, 0), (15, 31, 45), CLOTH, 5, steps=3)
    m.rbox((-15, 0, -5), (3, 25, 28), "#38492f", 1.4)
    m.rbox((-15.6, 0, 12), (3.4, 24, 9), CLOTH, 1.5)
    for y in (-9, 0, 9):
        m.rbox((-17, y, 6.4), (1.2, 3, 6), STEEL, .5)
    m.rbox((-14.6, 0, 20), (4, 9, 5), RED, 1.2)
    for s in (1, -1):
        m.rbox((-6, 15.8 * s, -4), (9, 1.2, 34), STRAP, .4)
    m.rbeam((-13, 15, -16), (-10, 18, -20), 2.6, 2.6, "#e2b714", n=8)       # the handle
    m.text("GÄGGELIHOSE", (-16.9, 0, -8), 3.0, WHITE, yaw=180)
    return m


def build_heap():
    """What lies in the grass afterwards"""
    m = Model("ChuteHeap")
    for i in range(9):
        a = 2 * math.pi * i / 9
        r = 60 + 26 * math.sin(i * 2.7)
        rings = []
        for h, q in ((0, 1.0), (7, .92), (15 + 6 * math.sin(i * 1.9), .55), (17 + 5 * math.sin(i * 1.3), .12)):
            rings.append([(r * math.cos(a) + q * 78 * math.cos(t) * (1 + .16 * math.sin(3 * t + i)), .8 * r * math.sin(a) + q * 52 * math.sin(t) * (1 + .2 * math.cos(4 * t + 2 * i)), h) for t in [2 * math.pi * k / 16 for k in range(16)]])
        m.loft(rings, (RED, DARK, RED, WHITE, RED, DARK)[i % 6])
    for i in range(7):
        a = 2 * math.pi * i / 7
        m.beam((40 * math.cos(a), 30 * math.sin(a), 9), (190 * math.cos(a + .5), 130 * math.sin(a + .5), 1.2), .9, .9, LINE)
    return m


def build_all():
    return [build_canopy(), build_pack(), build_heap()]
