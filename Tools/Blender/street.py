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


def build_all():
    return [build_bin(), build_lid(), build_bag(), build_taxi_sign()]
