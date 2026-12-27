"""Small things for the street: a bin on wheels with its lid, a full bag, and the sign on the roof of a taxi.
Centimetres, +X forward, +Y left. The origin of the bin, the lid and the bag is on the ground below the bin's middle."""
import math

from lowpoly import Model, tube_ring

GREEN, GREEN2, BLACK, RUBBER, GREY = "#2f5a34", "#264a2b", "#1c1d1e", "#1a1a1b", "#8d9092"
BAG, BAG2, KNOT = "#cfcfc7", "#b9b9b0", "#2c5f9e"
YELLOW, WHITE = "#e6b41e", "#ece9dc"


def build_bin():
    """The container: narrow at the foot, wide at the top, two wheels at the back"""
    m = Model("StreetBin")
    rings = []
    for z, x, y in ((6, 21, 20), (10, 22, 21), (92, 28, 27), (94, 30.5, 29), (100, 30.5, 29), (100, 27.5, 26), (30, 20, 19)):
        rings.append([(x * math.copysign(abs(math.cos(a)) ** .35, math.cos(a)), y * math.copysign(abs(math.sin(a)) ** .35, math.sin(a)), z)
                      for a in (math.tau * (i + .5) / 16 for i in range(16))])
    m.loft(rings, GREEN, smooth=False)
    for y in (-13, 0, 13):                                           # ribs in front
        m.rbeam((22.4, y, 16), (27.4, y, 82) if y else (25.2, y, 54), 1.6, 3.4, GREEN2, n=6)
    for s in (1, -1):
        m.loft([tube_ring((-19, s * y, 10), (0, 1, 0), r, r, 14, ref=(1, 0, 0)) for y, r in ((20, 6), (20, 10), (26, 10), (26, 6))], RUBBER)
        m.rbox((-31, 15 * s, 93), (7, 4, 5), GREEN2, 1.2)
    m.rbeam((-34, -19, 94), (-34, 19, 94), 3.2, 3.2, BLACK, n=8)
    m.rbeam((-19, -21, 10), (-19, 21, 10), 2.4, 2.4, GREY, n=8)
    m.rbox((26.4, 0, 64), (1.6, 20, 13), WHITE, .5, pitch=-4)
    m.text("NO KEBAB", (27.6, 0, 65.5), 3, BLACK)
    m.text("INSIDE", (27.4, 0, 61), 3, BLACK)
    return m


def build_lid():
    m = Model("StreetBinLid")
    rings = [[(x + ox * math.copysign(abs(math.cos(a)) ** .35, math.cos(a)), y * math.copysign(abs(math.sin(a)) ** .35, math.sin(a)), z + .06 * (ox * math.cos(a)))
              for a in (math.tau * (i + .5) / 16 for i in range(16))]
             for z, x, ox, y in ((100.5, 0, 32, 30.5), (103.5, 0, 32, 30.5), (106.5, 0, 28, 27), (108, 0, 14, 13))]
    m.loft(rings, GREEN2, smooth=False)
    return m


def build_bag():
    """Full, with a knot"""
    m = Model("TrashBag")
    def ring(z, r, k):
        return [(r * math.cos(a) * (1 + .09 * math.sin(3 * a + k)), r * math.sin(a) * (1 + .09 * math.cos(4 * a + 2 * k)), z + 1.4 * math.sin(5 * a + k))
                for a in (math.tau * i / 14 for i in range(14))]
    m.loft([ring(z, r, i * 1.3) for i, (z, r) in enumerate(((2, 12), (6, 19), (17, 22.5), (29, 20.5), (38, 13), (43, 5.5), (45, 3.4)))], lambda ring, side: BAG2 if ring < 1 else BAG, smooth=True)
    m.loft([ring(z, r, 2 + i) for i, (z, r) in enumerate(((44.6, 3.9), (46.2, 4.1), (47.5, 3.4)))], KNOT)
    for s in (1, -1):
        m.rbox((0, 5 * s, 50), (2.4, 8, 6), BAG2, 1, pitch=8 * s)
    return m


def build_taxi_sign():
    """Stands on the roof. Origin in the middle of its foot"""
    m = Model("TaxiSign")
    m.rbox((0, 0, 1.4), (15, 46, 2.8), BLACK, 1)
    m.rbox((0, 0, 9), (10, 42, 13), YELLOW, 2.4)
    for s in (1, -1):
        m.rbox((5.05 * s, 0, 9), (.9, 34, 9), WHITE, .3)
        m.text("TAXI", (5.7 * s, 0, 9), 6.4, BLACK, yaw=0 if s > 0 else 180)
    return m


PLANK, PLANK2, PLANK3, PALLET, TYRE = "#a67c4e", "#93693f", "#b58d5e", "#b99a6a", "#1a1a1b"
CRATE, CRATE2, ARROW, BOARD = "#b3261f", "#2a4d8f", "#e6b41e", "#22252b"
RAMP_LONG, RAMP_WIDE = 900.0, 420.0


def ramp_height(x):
    """Top of the planks. x: 0 at the foot, RAMP_LONG at the edge. 3 degrees at first, 15 at the end.
    AStuntRamp in C++ builds its boxes from the same numbers"""
    return 4 + math.tan(math.radians(3)) * x + (math.tan(math.radians(15)) - math.tan(math.radians(3))) * x * x / (2 * RAMP_LONG)


def build_ramp():
    """What Kevin builds on a Sunday: planks on pallets and beer crates. The origin is on the ground, in the middle; one jumps along +X"""
    m = Model("StuntRamp")
    n = 34
    step = RAMP_LONG / n
    for i in range(n):                                               # planks across
        a, b = i * step + 0.7, (i + 1) * step - 0.7
        za, zb = ramp_height(a), ramp_height(b)
        pitch = math.degrees(math.atan2(zb - za, b - a))
        off = 9 * math.sin(i * 2.4)
        m.rbox(((a + b) / 2 - RAMP_LONG / 2, off, (za + zb) / 2 - 2.2), (b - a, RAMP_WIDE + 12 * math.sin(i * 5.1), 4.4),
               (PLANK, PLANK2, PLANK3)[(i * 7) % 3], .8, steps=1, pitch=pitch, yaw=.5 * math.sin(i * 3.3))
        for s in (1, -1):                                            # a screw at both ends
            m.rbox(((a + b) / 2 - RAMP_LONG / 2, off + 190 * s, (za + zb) / 2 + .1), (2.2, 2.2, .8), GREY, .2, pitch=pitch)
    for s in (185, 0, -185):                                         # long beams below
        pts = [(x - RAMP_LONG / 2, s, ramp_height(x) - 9.5) for x in range(150, 901, 150)]
        for a, b in zip(pts, pts[1:]):
            m.beam(a, b, 9, 11, PLANK2)
    for x, layers in ((250, 1), (480, 3), (690, 5), (850, 8)):       # pallets, as many as fit
        room = ramp_height(x - 45) - 16
        high = min(14.4, room / layers)
        for k in range(layers):
            z = high * k
            for y in (-140, 0, 140):
                turn = 2.4 * math.sin(k * 3 + y)
                m.box((x - RAMP_LONG / 2, y, z + high - 1.6), (80, 118, 2.4), PALLET, yaw=turn)
                for e in (-34, 0, 34):
                    m.box((x - RAMP_LONG / 2 + e, y, z + high * .42), (10, 116, high * .72), PLANK3, yaw=turn)
    for i, (x, y, z, col) in enumerate(((590, 196, 0, CRATE), (590, 196, 27, CRATE2), (590, -198, 0, CRATE), (562, -196, 27, CRATE), (765, 205, 0, CRATE2), (765, 203, 27, CRATE), (765, 204, 54, CRATE),
                                        (770, -204, 0, CRATE), (770, -206, 27, CRATE2), (768, -203, 54, CRATE2))):
        m.rbox((x - RAMP_LONG / 2, y, z + 13), (40, 30, 26), col, 1.4, yaw=6 * math.sin(i * 4.0))
        for e in (1, -1):
            m.rbox((x - RAMP_LONG / 2, y + 15.4 * e, z + 19), (13, 1, 4), BLACK, .4, yaw=6 * math.sin(i * 4.0))
    for s in (1, -1):                                                # tyres as a crash barrier, and an arrow on each side
        for k in range(4):
            m.loft([tube_ring((RAMP_LONG / 2 + 2 * math.sin(k * 3) - 20, 246 * s, 1 + 21 * k + h), (0, 0, 1), r, r, 18)
                    for h, r in ((3, 19), (0, 27), (4, 33), (16, 33), (20, 27), (17, 19), (3, 19))], TYRE)
        m.rbeam((-RAMP_LONG / 2 + 40, 238 * s, 0), (-RAMP_LONG / 2 + 40, 238 * s, 176), 5, 5, PLANK2, n=6)
        m.rbox((-RAMP_LONG / 2 + 36, 238 * s, 142), (3, 86, 62), BOARD, 1)
        for k in (-20, 14):
            for e in (1, -1):
                m.beam((-RAMP_LONG / 2 + 33.6, 238 * s + e * 1.2, 142 + k + 16), (-RAMP_LONG / 2 + 33.6, 238 * s + e * 30, 142 + k - 6), 1.4, 8, ARROW)
    m.text("KEVIN AIR", (RAMP_LONG / 2 + 5, 0, ramp_height(RAMP_LONG) - 26), 24, ARROW)
    m.rbox((RAMP_LONG / 2 + 2.6, 0, ramp_height(RAMP_LONG) - 26), (2.4, 250, 38), BOARD, .8)
    return m


def build_all():
    return [build_bin(), build_lid(), build_bag(), build_taxi_sign(), build_ramp()]
