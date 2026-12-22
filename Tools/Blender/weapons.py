"""Hasan's guns, all made up. Origin = the middle of the hand on the grip, +X = where it shoots, +Z = up. Centimetres.

Two colours have a job in the game (see AutoModels in AutoModel.h): SLIDE and PUMP move back with every shot, MAGAZINE comes out to reload.
"""
import math

from lowpoly import Model, tube_ring

METAL, DARK, PLASTIC, WOOD, STEEL = "#33363b", "#141517", "#222327", "#6d4427", "#7d8187"
SLIDE, PUMP, MAGAZINE = "#474b52", "#6e4528", "#2a2b30"
RED = "#b3261e"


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
        m.rbeam((a[0], 0, a[1]), (b[0], 0, b[1]), 2.3, 5.4, MAGAZINE, up=(1, 0, 0), n=10)
    m.rbeam((-7, 0, 6.4), (-26, 0, 5.2), 3.0, 3.6, PLASTIC, end=(3.2, 4.2), n=12)
    m.rbeam((-14, 0, 3.6), (-26, 0, .2), 2.6, 2.8, PLASTIC, end=(3.0, 4.2), n=12)
    m.rbox((-27, 0, 2.4), (2.2, 3.6, 11.4), DARK, .9)
    return m


def build():
    return [pistol(), smg(), shotgun(), rifle()]


if __name__ == "__main__":
    import sys

    import preview

    preview.reset()
    for i, model in enumerate(build()):
        preview.show(model, (0, -20.0 * i, 104 - 27 * i))
    preview.render(sys.argv[1] if len(sys.argv) > 1 else "weapons.png", (150, 150, 90), (12, -30, 22), (1200, 900), 60, 16)
