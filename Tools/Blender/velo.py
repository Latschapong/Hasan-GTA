"""Bicycles and electric scooters. X = forwards, the origin is on the road below the pedals (scooter: below the middle of the board).

Everything that turns is a model of its own: the fork with the handlebar, the wheel, the crank and the pedal.
The numbers up here are also in Source/Automechatroniker/Velo.cpp.
"""
import math

from lowpoly import Model, tube_ring

# ---- Bicycles ----
WHEEL = 34.0
BACK = (-46.0, 0.0, WHEEL)
FRONT = (60.0, 0.0, WHEEL)
HEAD = (40.0, 0.0, 92.0)
HEAD_TILT = 16.5
CRANK = (0.0, 0.0, 29.0)
CRANK_LONG = 17.0
PEDAL_SIDE = 12.0
SADDLE = (-21.0, 0.0, 88.0)
# ---- Scooters ----
SMALL_WHEEL = 12.5
SMALL_BACK = (-46.0, 0.0, SMALL_WHEEL)
SMALL_FRONT = (47.0, 0.0, SMALL_WHEEL)
STEM = (42.0, 0.0, 27.0)
STEM_TILT = 8.0
BOARD_TOP = 17.0

BLACK, STEEL, CHROME, RUBBER = "#17181a", "#6f757b", "#b9bfc5", "#1d1d1f"
LEATHER, STRAP, BRASS = "#7a4524", "#4a2a17", "#b38a3c"
LAMP, RED = "#f4eed0", "#b51f1c"


def pipe(m, a, b, r1, color, r2=None, n=10):
    r2 = r1 if r2 is None else r2
    d = tuple(q - p for p, q in zip(a, b))
    m.loft([tube_ring(a, d, r1, r1, n), tube_ring(b, d, r2, r2, n)], color)


def bow(m, points, r, color, n=8):
    """A bent pipe"""
    rings = []
    for i, p in enumerate(points):
        a, b = points[max(0, i - 1)], points[min(len(points) - 1, i + 1)]
        rings.append(tube_ring(p, tuple(q - s for s, q in zip(a, b)), r, r, n))
    m.loft(rings, color)


def hoop(m, r, wide, thick, color, y=0.0, n=40, inner=None):
    """A ring around the Y axis"""
    prof = [(r, -wide), (r + thick, -wide * .8), (r + thick * 1.35, 0), (r + thick, wide * .8), (r, wide), (r, -wide)]
    m.loft([tube_ring((0, y + s, 0), (0, 1, 0), q, q, n) for q, s in prof], color, cap0=False, cap1=False)


def fork_space(origin, tilt):
    """From the bicycle's space into the fork's: Z is what it turns around"""
    c, s = math.cos(math.radians(tilt)), math.sin(math.radians(tilt))

    def go(p):
        x, z = p[0] - origin[0], p[2] - origin[2]
        return (x * c + z * s, p[1], z * c - x * s)
    return go


def build_wheel(name, tyre, wide, color=RUBBER, spokes=28):
    m = Model(name)
    hoop(m, WHEEL - tyre * 1.35, wide, tyre, color)
    rim = WHEEL - tyre * 1.35
    m.loft([tube_ring((0, s, 0), (0, 1, 0), q, q, 40) for q, s in ((rim + .3, -wide * .8), (rim - 1.8, -wide * .7), (rim - 2.4, 0), (rim - 1.8, wide * .7), (rim + .3, wide * .8), (rim + .3, -wide * .8))], CHROME, cap0=False, cap1=False)
    pipe(m, (0, -4.6, 0), (0, 4.6, 0), 1.7, STEEL)
    for e in (1, -1):
        pipe(m, (0, 3.2 * e, 0), (0, 3.9 * e, 0), 3.0, CHROME, n=14)
    for i in range(spokes):
        a = 2 * math.pi * i / spokes
        b = a + (.42 if i % 4 < 2 else -.42)
        e = 1 if i % 2 else -1
        m.beam((2.6 * math.cos(b), 3.4 * e, 2.6 * math.sin(b)), ((rim - 2) * math.cos(a), .4 * e, (rim - 2) * math.sin(a)), .34, .34, CHROME, up=(0, 1, 0))
    m.rbox((0, 0, -(rim - 5)), (1.6, 1.2, 4.6), "#d9572b", .4)             # reflector
    return m


def build_crank():
    m = Model("VeloCrank")
    pipe(m, (0, -PEDAL_SIDE + 5.4, 0), (0, PEDAL_SIDE - 5.4, 0), 1.5, STEEL)
    # The chain runs on the right side, Blender's -Y
    m.loft([tube_ring((0, s, 0), (0, 1, 0), q, q, 32) for q, s in ((9.6, -5.0), (9.6, -4.4), (8.2, -4.4), (8.2, -5.0), (9.6, -5.0))], CHROME, cap0=False, cap1=False)
    for i in range(5):
        a = 2 * math.pi * i / 5
        m.beam((1.2 * math.cos(a), -4.7, 1.2 * math.sin(a)), (8.6 * math.cos(a), -4.7, 8.6 * math.sin(a)), 1.8, .6, CHROME, up=(0, 1, 0))
    for e in (1, -1):                                                      # left up, right down
        m.rbeam((0, (PEDAL_SIDE - 5.6) * e, 0), (0, (PEDAL_SIDE - 5) * e, CRANK_LONG * e), 1.5, 2.6, CHROME, up=(0, 1, 0), n=8)
    return m


def build_pedal():
    m = Model("VeloPedal")
    for e in (1, -1):
        m.rbox((3.4 * e, 0, 0), (2.6, 9.0, 2.2), RUBBER, .6)
        m.rbox((4.9 * e, 0, 0), (.4, 4.4, 1.2), "#d9572b", .15)
    m.rbox((0, 0, 0), (7.6, 1.2, 1.0), STEEL, .3)
    m.rbox((0, 4.1, 0), (7.6, .8, 1.4), STEEL, .3)
    m.rbox((0, -4.1, 0), (7.6, .8, 1.4), STEEL, .3)
    return m


def chain(m, back_wheel):
    y = -4.7
    for a, b in (((0, y, CRANK[2] + 9.2), (BACK[0], y, back_wheel + 3.6)), ((0, y, CRANK[2] - 9.2), (BACK[0], y, back_wheel - 3.6))):
        m.beam(a, b, .7, 1.0, "#3a3835")


def saddle(m, color, long=26.0, springs=False):
    x, _, z = SADDLE
    rings = []
    for along, half, drop, high in ((-13, 6, 1.4, 2.6), (-11, 9.2, .6, 4.4), (-6, 9.6, .2, 5.0), (0, 6.6, .4, 4.6), (5, 3.8, .5, 4.2), (10, 2.7, .4, 3.8), (long - 13, 1.8, 1.0, 2.4)):
        cx = x + along
        ring = []
        for i in range(14):
            a = 2 * math.pi * i / 14
            s, c = math.sin(a), math.cos(a)
            ring.append((cx, half * math.copysign(abs(c) ** .75, c), z - drop - high / 2 + high / 2 * (s if s > 0 else 1.2 * s)))
        rings.append(ring)
    m.loft(rings, color)
    if springs:
        for e in (1, -1):
            for k in range(5):
                m.loft([tube_ring((x - 9, 5.2 * e, z - 11.6 + k * 1.3 + h), (0, 0, 1), r, r, 10) for h, r in ((0, 1.7), (.5, 2.1), (1.0, 1.7))], CHROME)


def frame(m, color, thick=1.6):
    neck = (45.5, 0, 74)
    seat = (-17.5, 0, 70)
    bottom = CRANK
    pipe(m, (37.8, 0, 98), (46.0, 0, 70), 2.3, color, n=12)                 # head tube
    pipe(m, seat, (39.5, 0, 91), thick, color)                              # top tube
    pipe(m, bottom, neck, thick * 1.15, color)                              # down tube
    pipe(m, bottom, (-19.6, 0, 76), thick, color)                           # seat tube
    pipe(m, (-19.2, 0, 74), (-21.4, 0, 84), 1.25, CHROME)                   # seat post
    pipe(m, (0, -4.2, CRANK[2]), (0, 4.2, CRANK[2]), 2.4, color, n=12)
    for e in (1, -1):
        pipe(m, (-3, 2.4 * e, CRANK[2]), (BACK[0], 5.6 * e, BACK[2]), 1.0, color, .8)
        pipe(m, (-18.4, 1.8 * e, 72), (BACK[0], 5.6 * e, BACK[2]), .9, color, .7)
        m.rbox((BACK[0], 5.7 * e, BACK[2]), (4.4, .9, 4.4), STEEL, .4)
        pipe(m, (BACK[0], 5.6 * e, BACK[2]), (BACK[0], 7.4 * e, BACK[2]), .9, CHROME)


def mudguard(m, center, color, a0, a1, r=WHEEL + 3.0, go=lambda p: p):
    rows = 16
    grid = []
    for i in range(rows + 1):
        a = math.radians(a0 + (a1 - a0) * i / rows)
        grid.append([go((center[0] + (r + d) * math.cos(a), y, center[2] + (r + d) * math.sin(a))) for y, d in ((-3.4, -1.3), (-2, 0), (0, .5), (2, 0), (3.4, -1.3), (2, -.5), (0, 0), (-2, -.5))])
    m.loft(grid, color)
    for e in (1, -1):
        a = math.radians(a0 + (a1 - a0) * (.85 if a1 > a0 else .15))
        m.beam(go((center[0], 6 * e, center[2])), go((center[0] + (r - 1.2) * math.cos(a), 2.6 * e, center[2] + (r - 1.2) * math.sin(a))), .4, .4, CHROME)


def build_army_frame():
    """The bicycle of the Swiss army of 1905: 22 kilos, one gear, made for people who are not in a hurry to get to the front"""
    m = Model("ArmyVelo")
    frame(m, BLACK, 1.7)
    saddle(m, LEATHER, springs=True)
    chain(m, WHEEL)
    mudguard(m, BACK, BLACK, 30, 205)
    # Bag in the frame, for the bread, the tools and everything else that must not get wet
    corners = [(-12.5, 69), (31, 83.5), (36, 74), (3, 40), (-3, 41)]
    m.loft([[(x + (4 - x) * k, y, z + (64 - z) * k) for x, z in corners] for y, k in ((-4.6, .1), (-3.6, 0), (3.6, 0), (4.6, .1))], LEATHER, smooth=False)
    for x in (-4, 12, 25):
        for e in (1, -1):
            m.rbox((x, 4.9 * e, 62 + x * .32), (2.0, .5, 14 - x * .15), STRAP, .2)
            m.rbox((x, 5.2 * e, 58 + x * .32), (2.8, .4, 2.6), BRASS, .15)
    # Rack behind, with a blanket roll
    for e in (1, -1):
        pipe(m, (-21, 5 * e, 74), (-68, 6 * e, 74), .7, BLACK, n=6)
        pipe(m, (BACK[0], 6.4 * e, BACK[2]), (-62, 6 * e, 74), .6, BLACK, n=6)
    for x in (-34, -45, -56, -67):
        pipe(m, (x, -6, 74), (x, 6, 74), .55, BLACK, n=6)
    m.loft([tube_ring((-52, y, 81), (0, 1, 0), r, r, 18) for y, r in ((-19, 2), (-19, 6.2), (-17, 6.8), (17, 6.8), (19, 6.2), (19, 2))], "#6d6a55")
    for y in (-11, 11):
        m.loft([tube_ring((-52, y + s, 81), (0, 1, 0), r, r, 18) for s, r in ((-1, 6.8), (-1, 7.3), (1, 7.3), (1, 6.8))], STRAP)
    m.rbox((-79.5, 0, 57), (2.2, 4.2, 5), RED, .9)
    m.rbox((-80.6, 0, 48), (.7, 7.6, 9), "#c9bf9f", .3)                      # an old number plate
    m.text("ZH 1905", (-81.1, 0, 48), 2.0, BLACK, yaw=180)
    return m


def build_army_fork():
    m = Model("ArmyVeloFork")
    go = fork_space(HEAD, HEAD_TILT)
    for e in (1, -1):
        bow(m, [go((45.6, 3.2 * e, 70)), go((50, 5.2 * e, 58)), go((55, 5.6 * e, 45)), go((FRONT[0], 5.6 * e, FRONT[2]))], 1.1, BLACK)
        pipe(m, go((60, 5.6 * e, 34)), go((60, 7.4 * e, 34)), .9, CHROME)
    m.rbox(go((45.4, 0, 71.6)), (4.4, 9.4, 2.4), BLACK, .8, pitch=HEAD_TILT)
    pipe(m, go((38, 0, 97)), go((36.4, 0, 103)), 1.4, CHROME)
    for e in (1, -1):                                                       # swept back, like on every old one
        bow(m, [go((37, 0, 103)), go((42, 8 * e, 104)), go((43, 17 * e, 104.6)), go((37, 25 * e, 104)), go((29, 28.5 * e, 102.6))], 1.15, CHROME)
        bow(m, [go((37, 25 * e, 104)), go((30, 28 * e, 102.8)), go((21.6, 30 * e, 101.4))], 1.6, LEATHER)
        bow(m, [go((42, 14 * e, 102.6)), go((40, 24 * e, 100.6)), go((29, 28.8 * e, 99))], .5, CHROME, n=6)
    # Lamp, dynamo and bell
    x, _, z = 49.5, 0, 92.0
    m.loft([tube_ring(go((x + d, 0, z)), go((HEAD[0] + 1, 0, HEAD[2])), r, r, 18) for d, r in ((-5, 1.2), (-3, 4.2), (1, 5.6), (3, 5.8), (3.4, 5.2))], BLACK)
    m.loft([tube_ring(go((x + d, 0, z)), go((HEAD[0] + 1, 0, HEAD[2])), r, r, 18) for d, r in ((3.0, 5.2), (4.0, 4.4), (4.6, 1.5))], LAMP)
    m.loft([tube_ring(go((41.5, 11, 105.4 + h)), (0, 0, 1), r, r, 14) for h, r in ((0, 2.6), (1.4, 2.5), (2.4, 1.6), (2.8, .3))], BRASS)
    mudguard(m, FRONT, BLACK, 20, 170, go=go)
    return m


def build_trail_frame():
    """A mountain bike that has never seen a mountain"""
    m = Model("TrailVelo")
    lime = "#8fc31f"
    frame(m, lime, 2.2)
    saddle(m, BLACK)
    chain(m, WHEEL)
    pipe(m, (8, 0, 40), (18, 0, 51), 3.6, "#d8dde0", n=14)                   # bottle
    pipe(m, (18, 0, 51), (20.4, 0, 53.6), 2.2, BLACK, n=12)
    m.loft([tube_ring((BACK[0], y, BACK[2]), (0, 1, 0), r, r, 20) for y, r in ((3.2, 7.6), (3.5, 7.6), (3.5, 2), (3.2, 2), (3.2, 7.6))], STEEL)
    m.rbox((-46, -6.6, 24), (2.6, 1.6, 9), BLACK, .6)                        # gears
    m.rbox((-24, 0, 77), (3, 3, 4), RED, .8)
    return m


def build_trail_fork():
    m = Model("TrailVeloFork")
    go = fork_space(HEAD, HEAD_TILT)
    for e in (1, -1):
        pipe(m, go((45.4, 6.4 * e, 78)), go((52.5, 6.4 * e, 55)), 1.5, CHROME)
        pipe(m, go((51.5, 6.4 * e, 59)), go((60, 6.4 * e, 33)), 2.1, BLACK)
    m.rbox(go((44.4, 0, 78)), (4.6, 17, 3), BLACK, 1.1, pitch=HEAD_TILT)
    m.rbeam(go((38, 0, 99)), go((44, 0, 102)), 3.4, 3.4, BLACK, n=8)
    for e in (1, -1):
        bow(m, [go((44, 0, 102)), go((43, 12 * e, 103.4)), go((36, 33 * e, 104))], 1.2, BLACK)
        bow(m, [go((39.4, 23 * e, 103.7)), go((35.6, 34.4 * e, 104))], 1.75, "#3c3f43")
        bow(m, [go((45, 17 * e, 102)), go((43, 24 * e, 100.6)), go((39.6, 32 * e, 100.4))], .55, CHROME, n=6)
    m.rbox(go((46, 0, 105.5)), (2.0, 8, 5), BLACK, .6, pitch=20)
    return m


def build_scooter():
    """The sort that lies across the pavement in every town"""
    m = Model("RentScooter")
    pink, white = "#e0267d", "#eceff1"
    m.loft([[(x, w * c, z + h * s) for c, s in ((-1, .4), (-.94, 1), (.94, 1), (1, .4), (.9, -1), (-.9, -1))] for x, w, z, h in ((-39, 5, 13.2, 2.4), (-35, 8.2, 13, 4), (22, 8.2, 13, 4), (30, 5.4, 15.6, 3.4))], white, smooth=False)
    m.rbox((-6, 0, 17.0), (54, 14.6, .9), RUBBER, .3)
    for k in range(9):
        m.rbox((-30 + 6 * k, 0, 17.5), (1.2, 13.4, .5), "#2b2c2f", .15)
    m.rbeam((26, 0, 15.5), (42.6, 0, 26), 7, 5.4, pink, n=10)
    pipe(m, (44, 0, 19.5), (41.2, 0, 38), 3.0, pink, n=14)
    for e in (1, -1):
        m.rbeam((-36, 5.2 * e, 13), (-47, 5.2 * e, 12.5), 1.6, 3.4, BLACK, n=8)
        m.text("FLITZI", (-6, 8.75 * e, 13.2), 5.0, pink, yaw=90 * e)
    rows = []
    for i in range(9):
        a = math.radians(40 + 110 * i / 8)
        rows.append([(SMALL_BACK[0] + q * math.cos(a), y, SMALL_BACK[2] + q * math.sin(a)) for y, q in ((-3, 13.6), (-2.6, 14.6), (2.6, 14.6), (3, 13.6), (2, 13.9), (-2, 13.9))])
    m.loft(rows, pink)
    m.rbox((-60.4, 0, 18), (1.2, 3.4, 2.4), RED, .5)
    m.rbeam((-10, 8, 11), (-24, 13, 1.2), 1.4, 1.4, STEEL, n=6)               # stand
    m.rbox((-41, 0, 19.4), (5, 5, 5), BLACK, 1)
    return m


def build_scooter_stem():
    m = Model("RentScooterStem")
    pink, white = "#e0267d", "#eceff1"
    go = fork_space(STEM, STEM_TILT)
    for e in (1, -1):
        m.rbeam(go((43.6, 3.8 * e, 25)), go((SMALL_FRONT[0], 3.8 * e, SMALL_FRONT[2] - 1)), 1.6, 3.6, BLACK, n=8)
        pipe(m, go((47, 3 * e, 12.5)), go((47, 5.4 * e, 12.5)), 1.5, CHROME)
    m.rbox(go((43.4, 0, 26.4)), (6, 9.4, 3.4), BLACK, 1, pitch=STEM_TILT)
    pipe(m, (0, 0, 8), (0, 0, 84), 2.5, white, n=16)
    pipe(m, (0, 0, 24), (0, 0, 50), 3.3, pink, n=16)
    m.text("FLITZI", (-3.6, 0, 37), 2.4, white, yaw=180)
    m.rbox((-.4, 0, 86), (6, 7, 5), BLACK, 1.4)
    pipe(m, (0, -21, 87), (0, 21, 87), 1.35, BLACK)
    for e in (1, -1):
        pipe(m, (0, 13 * e, 87), (0, 24.5 * e, 87), 1.8, RUBBER, n=12)
        bow(m, [(3.2, 9 * e, 85.6), (5.4, 13 * e, 84.8), (4.6, 20 * e, 84.4)], .5, CHROME, n=6)
    m.rbox((-1.8, 0, 90), (4.6, 7.4, 1.6), "#20343c", .6, pitch=-28)
    m.loft([tube_ring((d, 0, 79), (1, 0, 0), r, r, 14) for d, r in ((1.5, 2.2), (3.6, 2.6), (4.4, 2.2), (4.7, .6))], LAMP)
    m.rbox((3.6, 0, 62), (.8, 5.2, 6.4), "#111417", .3)                      # the code for the phone
    for i in range(5):
        for k in range(5):
            if (i * 7 + k * 5 + i * k) % 3 != 1:
                m.rbox((4.15, (i - 2) * .84, 62 + (k - 2) * .84), (.2, .74, .74), white, .05, steps=1)
    return m


def build_small_wheel():
    m = Model("ScooterWheel")
    hoop(m, SMALL_WHEEL - 4.4, 2.1, 3.26, RUBBER, n=28)
    m.loft([tube_ring((0, s, 0), (0, 1, 0), q, q, 24) for q, s in ((1.4, -2.6), (3, -2.4), (8.2, -1.6), (8.2, 1.6), (3, 2.4), (1.4, 2.6))], STEEL)
    for i in range(6):
        a = math.pi * i / 3
        for e in (1, -1):
            m.rbox((5.6 * math.cos(a), 2.0 * e, 5.6 * math.sin(a)), (1.8, .8, 1.8), BLACK, .3)
    return m


def build_all():
    return [build_army_frame(), build_army_fork(), build_trail_frame(), build_trail_fork(), build_wheel("VeloWheel", 3.0, 1.9), build_wheel("TrailWheel", 4.0, 2.7),
            build_crank(), build_pedal(), build_scooter(), build_scooter_stem(), build_small_wheel()]
