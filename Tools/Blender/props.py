"""Single things that the missions need. Centimetres, +X = forward."""
import math

from lowpoly import Model, tube_ring

DARK, STEEL, RED, WHITE, YELLOW, BRASS = "#2a2b30", "#85898c", "#b3271e", "#efece4", "#e2b71c", "#b98c3c"


def burner():
    """Kevin's weed burner. For weeds. Origin = the right hand at the grip, the flame comes out in front."""
    m = Model("WeedBurner")
    m.loft([tube_ring((x, 0, 0), (1, 0, 0), r, r, 8, ref=(0, 1, 0)) for x, r in ((-9, 1.9), (7, 1.9))], DARK)
    m.loft([tube_ring((x, 0, z), (1, 0, 0), 1.0, 1.0, 8, ref=(0, 1, 0)) for x, z in ((7, 0), (40, -4), (78, -14))], BRASS)
    m.loft([tube_ring((x, 0, z), (1, 0, -.25), r, r, 14, ref=(0, 1, 0)) for x, z, r in ((74, -13, 2.2), (78, -14, 4.6), (92, -17.5, 5.2))], STEEL, cap1=False)
    m.loft([tube_ring((x, 0, z), (1, 0, -.25), r, r, 14, ref=(0, 1, 0)) for x, z, r in ((91.8, -17.4, 4.7), (80, -14.4, 4.0))], "#1b1b1d", cap0=False)
    m.box((-1, 0, 3.6), (9, 1.6, 3), RED)                                       # the valve
    m.loft([tube_ring((-9 - 5 * i, 0, -2.2 * i * i * .5), (1, 0, .3), .9, .9, 6, ref=(0, 1, 0)) for i in range(5)], DARK)
    return m


def bottle():
    """The gas for it, on his back. Origin = between his shoulders."""
    m = Model("GasBottle")
    m.loft([tube_ring((-15, 0, z), (0, 0, 1), r, r, 16) for z, r in ((-46, 9), (-43, 12), (-10, 12), (-3, 8.5), (0, 3.5), (5, 3.5))], "#c9ccc6")
    m.loft([tube_ring((-15, 0, z), (0, 0, 1), r, r, 16) for z, r in ((-32, 12.3), (-20, 12.3))], RED, cap0=False, cap1=False)
    m.loft([tube_ring((-15, 0, z), (0, 0, 1), r, r, 12) for z, r in ((5, 2.6), (8, 2.6))], BRASS)
    for s in (-1, 1):
        m.beam((-5, s * 9, -36), (-3, s * 9, -2), 4, 1, DARK, up=(0, 1, 0))
    return m


def roof_sign():
    """What Herr Bünzli puts on every courtesy car. Origin = the middle of the roof."""
    m = Model("RoofSign")
    m.box((0, 0, 2), (24, 96, 4), DARK)
    m.box((0, 0, 17), (13, 118, 27), RED, taper=.9)
    for side in (0, 180):
        f = 1 if side == 0 else -1
        m.quad([(f * 6.9, -56, 5), (f * 6.9, 56, 5), (f * 6.3, 52, 29), (f * 6.3, -52, 29)], WHITE, (f, 0, 0))
        m.text("GARAGE BÜNZLI AG", (f * 7.4, 0, 20), 10.5, RED, yaw=side)
        m.text("Ersatzwage. Kei Spass.", (f * 7.4, 0, 9.5), 6.4, DARK, yaw=side)
    return m


def build_all():
    return [burner(), bottle(), roof_sign()]
