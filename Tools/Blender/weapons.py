"""Hasan's guns, all made up. Origin = the middle of the hand on the grip, +X = where it shoots, +Z = up. Centimetres.

Two colours have a job in the game (see AutoModels in AutoModel.h): SLIDE and PUMP move back with every shot, MAGAZINE comes out to reload.
"""
import math

from lowpoly import Model, tube_ring

METAL, DARK, PLASTIC, WOOD, STEEL = "#33363b", "#141517", "#222327", "#6d4427", "#7d8187"
SLIDE, PUMP, MAGAZINE = "#474b52", "#6e4528", "#2a2b30"
RED = "#b3261e"
OLIVE, ROCKET, YELLOW = "#4b5232", "#56603a", "#c9a227"


def barrel(m, x0, x1, z, r, color=METAL, hole=True, y=0.0, n=14):
    def ring(x, k):
        return tube_ring((x, y, z), (1, 0, 0), k, k, n, ref=(0, 1, 0))
    m.loft([ring(x0, r), ring(x1 - .15, r), ring(x1, r * .9)], color, smooth=True)
    if hole:
        m.quad(ring(x1 + .03, r * .55), DARK, (1, 0, 0))


def grip(m, color=PLASTIC, long=9.6, lean=2.6):
    m.rbeam((.3, 0, 3.2), (.3 - lean, 0, 3.2 - long), 2.9, 4.9, color, up=(1, 0, 0), end=(3.1, 5.2), n=14)


def guard(m, x=5.2, color=METAL):
    pts = [(2.4, 2.2), (2.6, .2), (3.6, -.7), (6.2, -.7), (x + 2.2, .5), (x + 2.6, 2.6)]
    for a, b in zip(pts, pts[1:]):
        m.rbeam((a[0], 0, a[1]), (b[0], 0, b[1]), .9, .5, color, up=(0, 1, 0), n=6)
    m.rbeam((4.4, 0, 2.6), (3.9, 0, .4), .7, .8, STEEL, up=(1, 0, 0), n=6)


def pistol():
    m = Model("Pistol")
    grip(m)
    m.rbox((5.0, 0, 3.5), (17.5, 2.5, 1.9), PLASTIC, .6)
    guard(m, 5.2, PLASTIC)
    m.rbox((5.2, 0, 5.9), (19.4, 2.7, 3.2), SLIDE, .7)
    for i in range(6):                                                      # grooves to pull it back
        for s in (1, -1):
            m.box((-3.2 + i * .75, 1.37 * s, 5.9), (.3, .12, 2.4), DARK)
    m.box((3.9, -1.38, 6.6), (3.4, .1, 1.1), DARK)                          # where the cases come out
    barrel(m, 13.5, 15.35, 6.1, .75, STEEL)
    m.box((14.2, 0, 7.75), (.6, .5, .7), SLIDE)
    for s in (1, -1):
        m.box((-3.6, .75 * s, 7.75), (.7, .7, .7), SLIDE)
    m.rbeam((-2.15, 0, -5.7), (-2.4, 0, -6.9), 2.7, 5.0, MAGAZINE, up=(1, 0, 0), n=12)
    return m


def smg():
    m = Model("Smg")
    grip(m)
    guard(m)
    m.rbox((7, 0, 6.2), (31, 3.6, 5.2), METAL, 1.0)
    m.rbox((14.5, 0, 3.4), (12, 3.2, 3.0), PLASTIC, 1.0)
    m.rbeam((19.0, 0, 3.0), (18.0, 0, -5.4), 2.7, 3.2, PLASTIC, up=(1, 0, 0), end=(3.0, 3.4), n=12)
    m.box((9, 0, 9.0), (24, 1.6, .7), DARK)
    for x in (-1.5, 20):
        m.rbox((x, 0, 10.0), (1.4, 1.5, 2.2), DARK, .3)
    m.rbox((4.0, -1.9, 7.2), (6.0, .5, 1.6), SLIDE, .2)
    m.rbeam((9, 1.7, 7.6), (9, 3.4, 7.6), .9, .9, SLIDE, n=8)
    barrel(m, 22, 30.5, 6.4, 1.05)
    barrel(m, 26.5, 31.5, 6.4, 1.45, DARK)
    m.rbeam((10.0, 0, 3.0), (11.5, 0, -14.5), 2.1, 3.6, MAGAZINE, up=(1, 0, 0), n=10)
    for s in (1, -1):                                                       # wire stock, folded
        m.rbeam((-7.6, 2.4, 6.4 + 1.2 * s), (9, 2.4, 6.2 + 1.2 * s), .6, .6, STEEL, n=6)
    m.rbox((9.6, 2.6, 5.6), (1.3, 1.4, 6.4), PLASTIC, .4)
    m.rbox((-8.2, .6, 6.4), (1.2, 3.6, 4.0), DARK, .4)
    return m


def shotgun():
    m = Model("Shotgun")
    # wooden stock with the grip in one piece
    m.rbeam((1.5, 0, 3.4), (-8, 0, -1.4), 3.4, 4.6, WOOD, end=(3.6, 4.8), n=14)
    m.rbeam((-7, 0, -.9), (-31, 0, -2.4), 3.5, 5.2, WOOD, end=(4.0, 11.5), n=14)
    m.rbox((-31.6, 0, -2.4), (1.4, 4.0, 11.6), DARK, .8)
    m.rbox((8.5, 0, 5.2), (20, 3.9, 6.2), METAL, 1.4)
    m.rbox((8, -2.0, 6.2), (7.5, .3, 1.8), STEEL, .1)
    guard(m, 5.4)
    barrel(m, 18, 62, 6.9, 1.25)
    barrel(m, 18, 47, 4.0, 1.3, METAL, hole=False)
    m.rbox((47.6, 0, 5.4), (1.6, 2.4, 5.6), METAL, .5)
    m.rbox((61, 0, 8.4), (.7, .7, .9), RED, .2)
    m.rbeam((20.5, 0, 4.2), (35, 0, 4.2), 4.4, 4.2, PUMP, n=14)               # the pump
    for i in range(7):
        m.loft([tube_ring((22 + i * 1.8 + d, 0, 4.2), (1, 0, 0), 2.32, 2.22, 14, ref=(0, 1, 0)) for d in (0, .6)], PUMP, smooth=True)
    for i in range(4):                                                      # spare shells on the side
        m.loft([tube_ring((3.4 + i * 2.5, 2.7, z), (0, 0, 1), .95, .95, 10) for z in (3.4, 8.0)], RED, smooth=True)
        m.loft([tube_ring((3.4 + i * 2.5, 2.7, z), (0, 0, 1), 1.0, 1.0, 10) for z in (2.4, 3.6)], "#b98b2e", smooth=True)
    return m


def rifle():
    m = Model("Rifle")
    grip(m)
    guard(m)
    m.rbox((5.5, 0, 6.3), (27, 3.7, 6.0), METAL, 1.0)
    m.rbox((26, 0, 6.4), (18, 4.3, 5.2), PLASTIC, 1.6)
    for i in range(5):
        for s in (1, -1):
            m.rbox((19.8 + i * 3.1, 2.16 * s, 6.6), (1.9, .2, 1.4), DARK, .1)
    m.box((14, 0, 9.55), (40, 1.7, .8), DARK)
    m.rbeam((-2.0, 0, 10.8), (6, 0, 10.8), 2.4, 2.6, DARK, n=12)              # simple red dot sight
    m.quad(tube_ring((-2.05, 0, 10.8), (-1, 0, 0), .9, .9, 12, ref=(0, 1, 0)), RED, (-1, 0, 0))
    m.rbox((33.6, 0, 10.6), (1.0, .8, 2.4), DARK, .2)
    m.rbox((3.6, -1.95, 7.2), (6.4, .4, 1.8), SLIDE, .2)
    barrel(m, 34, 49, 6.6, .95)
    barrel(m, 47, 53, 6.6, 1.35, DARK)
    # curved magazine
    pts = [(9.4, 3.4), (10.2, -3.2), (11.8, -9.4), (14.0, -14.6)]
    for a, b in zip(pts, pts[1:]):
        d = ((b[0] - a[0]) * .09, (b[1] - a[1]) * .09)
        m.rbeam((a[0] - d[0], 0, a[1] - d[1]), (b[0] + d[0], 0, b[1] + d[1]), 2.3, 5.4, MAGAZINE, up=(1, 0, 0), n=10)
    m.rbeam((-7, 0, 6.4), (-26, 0, 5.2), 3.0, 3.6, PLASTIC, end=(3.2, 4.2), n=12)
    m.rbeam((-14, 0, 3.6), (-26, 0, .2), 2.6, 2.8, PLASTIC, end=(3.0, 4.2), n=12)
    m.rbox((-27, 0, 2.4), (2.2, 3.6, 11.4), DARK, .9)
    return m


def turned(m, axis, middle, profile, color, n=16):
    """A turned part: profile = (along, radius) along x or z."""
    d = (1, 0, 0) if axis == "x" else (0, 0, 1)
    x, y, z = middle
    m.loft([tube_ring((x + a * d[0], y, z + a * d[2]), d, r, r, n, ref=(0, 1, 0)) for a, r in profile], color, smooth=True)


def lever(m, top):
    m.rbeam((1.2, 0, top), (3.1, 0, top - .6), 1.0, .4, STEEL, up=(0, 0, 1), n=6)
    m.rbeam((3.1, 0, top - .6), (3.7, 0, top - 6.4), 1.0, .4, STEEL, up=(1, 0, 0), n=6)
    m.loft([tube_ring((-1.6, 0, top - .6 + d), (0, 1, 0), 1.0, 1.0, 10) for d in (0, .01)], STEEL)


def grenade():
    m = Model("Grenade")
    turned(m, "z", (0, 0, 0), [(-4.0, 1.2), (-3.4, 2.4), (-1.9, 3.1), (0, 3.3), (1.9, 3.1), (3.2, 2.3), (3.9, 1.4)], OLIVE)
    turned(m, "z", (0, 0, 0), [(1.55, 3.27), (2.05, 3.1)], YELLOW)
    turned(m, "z", (0, 0, 0), [(3.7, 1.35), (5.6, 1.2), (5.9, .8)], METAL, 12)
    lever(m, 6.0)
    return m


def flashbang():
    m = Model("Flashbang")
    turned(m, "z", (0, 0, 0), [(-6.2, 1.9), (-5.9, 2.3), (5.0, 2.3), (5.3, 1.9)], "#8b9094")
    for z in (-4.6, 3.6):
        turned(m, "z", (0, 0, 0), [(z, 2.5), (z + .9, 2.5)], METAL)
    turned(m, "z", (0, 0, 0), [(-1.2, 2.36), (.6, 2.36)], "#3f7fae")
    turned(m, "z", (0, 0, 0), [(5.2, 1.3), (7.0, 1.1), (7.3, .7)], METAL, 12)
    lever(m, 7.4)
    return m


def sticky():
    """Lies flat: +Z is the side away from the wall it sticks to."""
    m = Model("StickyBomb")
    for y in (-3.0, 0, 3.0):
        m.rbox((0, y, 0), (15, 2.8, 4.2), "#a8503a", .6)
    for x in (-4.6, 4.6):
        m.rbox((x, 0, 0), (1.5, 9.4, 4.6), DARK, .2)
    m.rbox((0, 0, 2.9), (5.6, 5.0, 1.8), PLASTIC, .4)
    m.rbox((-.8, 0, 3.9), (2.6, 3.2, .3), "#1f3b2c", .1)
    m.rbox((1.8, 1.2, 4.0), (.9, .9, .7), "#ff2a1a", .2)
    m.rbeam((1.8, -1.4, 3.6), (6.4, -3.4, 2.2), .35, .35, YELLOW, n=6)
    m.rbeam((-2.4, 1.8, 3.4), (-6.2, 3.2, 2.2), .35, .35, RED, n=6)
    return m


def rocket_head(m, color, x=0.0, z=0.0):
    turned(m, "x", (x, 0, z), [(0, 1.7), (3, 2.0), (6, 4.4), (12, 4.5), (22, 2.2), (26, .9), (27.5, .5)], color)


def rocket():
    m = Model("Rocket")
    rocket_head(m, ROCKET)
    turned(m, "x", (0, 0, 0), [(-34, 1.6), (.2, 1.6)], METAL)
    for i in range(4):
        a = i * math.pi / 2 + .4
        m.beam((-33, 0, 0), (-33, 7 * math.cos(a), 7 * math.sin(a)), 4.5, .4, STEEL, up=(1, 0, 0))
    return m


def launcher():
    m = Model("Launcher")
    z = 10.0
    turned(m, "x", (0, 0, z), [(-58, 5.6), (-50, 3.9), (-47, 3.4), (38, 3.4), (39, 3.8), (41, 3.8), (42, 3.0)], OLIVE)
    m.quad(tube_ring((-58.02, 0, z), (-1, 0, 0), 5.1, 5.1, 16, ref=(0, 1, 0)), DARK, (-1, 0, 0))
    turned(m, "x", (0, 0, z), [(-30, 4.5), (-29, 4.8), (-9, 4.8), (-8, 4.5)], WOOD)
    turned(m, "x", (0, 0, z), [(9, 4.3), (10, 4.6), (28, 4.6), (29, 4.3)], WOOD)
    grip(m, WOOD, 8.6)
    m.rbox((1.5, 0, 4.9), (9, 2.6, 3.6), METAL, .6)
    guard(m, 5.0)
    m.rbeam((20, 0, 6.4), (19, 0, -2.6), 2.8, 3.4, WOOD, up=(1, 0, 0), end=(3.0, 3.6), n=12)
    m.rbeam((4, -1.0, z + 3), (4, -1.0, z + 8.5), .8, .8, METAL, n=6)
    m.rbeam((26, -1.0, z + 3), (26, -1.0, z + 8.5), .8, .8, METAL, n=6)
    rocket_head(m, ROCKET, 41.5, z)
    return m


# ---- Tools and things from the street: held in the fist, so they stand up along +Z ----
def wrench():
    """A big old pipe wrench."""
    m = Model("Wrench")
    m.rbeam((0, 0, -9), (0, 0, 21), 1.7, 3.4, RED, up=(1, 0, 0), end=(1.5, 3.0), n=12)
    m.rbox((0, 0, -9.4), (3.8, 2.0, 2.2), RED, .8)
    m.rbox((0, 0, 4), (1.2, 1.9, 16), "#8d1d17", .4)
    # the fixed jaw at the end of the handle, the hook around it, the nut
    m.rbox((1.2, 0, 23.5), (6.4, 2.4, 5.0), STEEL, .7)
    m.rbeam((-2.3, 0, 19.5), (-2.3, 0, 33.0), 2.0, 2.2, STEEL, up=(1, 0, 0), n=10)
    m.rbox((1.0, 0, 32.4), (8.2, 2.2, 3.4), STEEL, .8)
    for i in range(6):
        m.box((-.6 + i * .8, 0, 30.5), (.35, 2.1, .7), DARK)
        m.box((-.6 + i * .8, 0, 26.2), (.35, 2.1, .7), DARK)
    turned(m, "z", (-2.3, 0, 0), [(20.6, 2.0), (20.9, 2.3), (22.6, 2.3), (22.9, 2.0)], METAL, 12)
    return m


def brace():
    """A wheel brace, bent at the end, with the socket for the nuts."""
    m = Model("WheelBrace")
    pts = [(0, 0, -11), (0, 0, 27), (1.6, 0, 30.6), (5.2, 0, 32.4), (11.0, 0, 33.2)]
    for a, b in zip(pts, pts[1:]):
        m.rbeam(a, b, 1.9, 1.9, METAL, up=(0, 1, 0), n=10)
    m.rbeam((10.4, 0, 33.1), (15.4, 0, 33.9), 3.4, 3.4, STEEL, up=(0, 1, 0), n=12)
    m.quad(tube_ring((15.5, 0, 33.92), (1, 0, .16), 1.15, 1.15, 6), DARK, (1, 0, 0))
    m.rbeam((0, 0, -5), (0, 0, 7), 2.6, 2.6, "#1f4f9c", up=(0, 1, 0), n=12)
    m.rbeam((0, 0, -11), (0, 0, -14), 1.9, .7, METAL, up=(0, 1, 0), end=(2.6, .4), n=8)
    return m


def bottle():
    m = Model("Bottle")
    glass = "#3b2413"
    turned(m, "z", (0, 0, 0), [(-6, 2.9), (-5.6, 3.2), (6.5, 3.2), (9.5, 2.3), (11.5, 1.45), (17.0, 1.3)], glass, 18)
    turned(m, "z", (0, 0, 0), [(-3.6, 3.28), (4.2, 3.28)], "#e7dfc6", 18)
    turned(m, "z", (0, 0, 0), [(-.6, 3.33), (1.4, 3.33)], RED, 18)
    turned(m, "z", (0, 0, 0), [(16.4, 1.6), (17.4, 1.6), (17.7, 1.2)], YELLOW, 14)
    return m


def brick():
    m = Model("Brick")
    m.rbox((0, 0, 0), (12, 6.5, 25), "#9a4a32", .5)
    for z in (-7, 0, 7):
        m.box((0, 0, z), (7, 6.7, 3.6), "#5f2b1c")
    return m


def cone():
    """Origin: near the top, where a hand holds it."""
    m = Model("TrafficCone")
    orange, white = "#d9531c", "#e9e6dc"
    m.rbox((0, 0, -39), (30, 30, 3), "#33291f", 1.0)
    def at(z):
        return 2.4 + (5 - z) * .205
    for z0, z1, color in ((-37.5, -26, orange), (-26, -17, white), (-17, -9, orange), (-9, -2, white), (-2, 7, orange)):
        turned(m, "z", (0, 0, 0), [(z0, at(z0)), (z1, at(z1))], color, 18)
    return m


def spray_can():
    """Upright in the fist. The label shows the colour, see AutoModels::SprayLabelColor."""
    m = Model("SprayCan")
    turned(m, "z", (0, 0, 0), [(-9.4, 2.5), (-9.0, 2.9), (-8.4, 2.9), (-8.2, 2.75)], STEEL, 20)
    m.quad(tube_ring((0, 0, -9.3), (0, 0, -1), 2.4, 2.4, 20), METAL, (0, 0, -1))
    turned(m, "z", (0, 0, 0), [(-8.2, 2.75), (7.6, 2.75)], "#b8231d", 20)
    turned(m, "z", (0, 0, 0), [(4.4, 2.8), (5.4, 2.8)], "#efece4", 20)
    turned(m, "z", (0, 0, 0), [(7.6, 2.75), (7.8, 2.9), (8.3, 2.9), (9.2, 2.2), (10.0, 1.4), (10.4, 1.3)], STEEL, 20)
    turned(m, "z", (0, 0, 0), [(10.4, .7), (11.2, .7)], "#efece4", 12)
    turned(m, "z", (0, 0, 0), [(11.2, 1.0), (13.2, .95), (13.5, .8)], "#efece4", 14)
    m.rbox((1.0, 0, 12.6), (.5, .5, .5), DARK, .1)
    return m


def tools():
    return [wrench(), brace(), spray_can()]


def things():
    return [bottle(), brick(), cone()]


def build():
    return [pistol(), smg(), shotgun(), rifle(), grenade(), flashbang(), sticky(), launcher(), *tools(), rocket(), *things()]


if __name__ == "__main__":
    import sys

    import preview

    preview.reset()
    places = [(0, 40, 62), (0, 30, 40), (0, 30, 12), (0, -45, 45), (60, -20, 6), (60, -34, 8), (60, -52, 5), (45, 25, 10), (0, -60, 14), (70, 10, 14), (70, 35, 14), (0, -70, 74),
              (95, -10, 8), (95, 8, 14), (95, 50, 42)]
    for model, place in zip(build(), places):
        preview.show(model, place)
    preview.render(sys.argv[1] if len(sys.argv) > 1 else "weapons.png", (190, -170, 90), (8, -15, 32), (1400, 900), 50, 16)
