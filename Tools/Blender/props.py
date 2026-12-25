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


def grinder():
    """The angle grinder with Kevin's own silencer, made out of a Thermos. Origin = the right hand."""
    m = Model("Grinder")
    m.loft([tube_ring((x, 0, 0), (1, 0, 0), r, r, 10, ref=(0, 1, 0)) for x, r in ((-13, 2.4), (-11, 3.0), (6, 2.9), (13, 3.5), (19, 3.3))], "#1f4d3a")
    m.box((1, 0, -3.2), (12, 1.6, 1.4), DARK)                                   # the switch
    m.beam((14, 0, 0), (14, 12, 0), 2.6, 2.6, DARK)                             # second handle
    m.loft([tube_ring((x, 0, 0), (1, 0, 0), r, r, 14, ref=(0, 1, 0)) for x, r in ((8, 5.4), (25, 5.4), (27, 4.6))], "#a5452a", cap0=False)
    for x in (10, 23):
        m.loft([tube_ring((x + d, 0, 0), (1, 0, 0), 5.7, 5.7, 14, ref=(0, 1, 0)) for d in (0, 2.4)], "#c9ccc6")      # tape
    m.loft([tube_ring((29, 0, z), (0, 0, 1), 7.5, 7.5, 18) for z in (-5.2, -4.8)], "#6d6256")
    m.box((27, 0, -2.6), (5, 5, 5), STEEL)
    return m


def cash_machine():
    """In a small house of its own. Origin = on the ground below the middle of its front, +X = to the customer."""
    m = Model("CashMachine")
    body, dark, screen, light = "#2e6b50", "#1c1e22", "#9fd0e6", "#f6f1e2"
    m.box((-42, 0, 4), (96, 122, 8), "#9b978f")
    for s in (-1, 1):
        m.box((-42, s * 55, 118), (84, 8, 220), body)
    m.box((-78, 0, 118), (10, 104, 220), body)
    m.box((-36, 0, 234), (108, 132, 14), dark)
    m.box((-38, 0, 224), (84, 104, 6), light)
    m.box((-44, 0, 62), (62, 102, 108), "#c9ccc6")                               # the safe below
    m.quad([(-12.8, -44, 14), (-12.8, 44, 14), (-12.8, 44, 104), (-12.8, -44, 104)], "#b7bab4", (1, 0, 0))
    m.box((-46, 0, 162), (58, 102, 92), body)
    m.box((-17, 0, 116), (22, 102, 3), STEEL)                                    # the shelf with the keys
    for r in range(4):
        for c in range(3):
            m.box((-21 + r * 4.4 - 1, 10 - c * 5, 118.2), (3.4, 4, 1.6), RED if (r, c) == (3, 0) else "#e2b71c" if (r, c) == (3, 1) else "#3f7a4a" if (r, c) == (3, 2) else WHITE)
    m.box((-16.6, 0, 150), (2, 50, 38), dark)
    m.quad([(-15.4, -22, 134), (-15.4, 22, 134), (-15.4, 22, 166), (-15.4, -22, 166)], screen, (1, 0, 0))
    m.text("Grüezi!", (-15.2, 0, 158), 7, "#17303c")
    m.text("Karte einschieben", (-15.2, 0, 150), 4.2, "#17303c")
    m.text("oder weinen", (-15.2, 0, 143), 4.2, "#17303c")
    m.box((-16, -38, 152), (3, 13, 3), dark)
    m.box((-16.5, -38, 157), (2, 15, 1.4), "#7fd35a")
    m.box((-15.6, 0, 126), (3, 26, 3), dark)
    m.box((17, 0, 222), (4, 122, 24), dark)
    m.text("BANKOMAT", (19.4, 0, 223), 17, light)
    m.text("Tsürcher Bank. Ihr Geld, unsere Gebühr.", (-15.2, 0, 190), 4.4, light)
    m.quad([(-84.2, -50, 60), (-84.2, 50, 60), (-84.2, 50, 180), (-84.2, -50, 180)], WHITE, (-1, 0, 0))
    m.text("SPAREN", (-84.6, 0, 140), 20, body, yaw=180)
    m.text("macht andere reich", (-84.6, 0, 112), 9, body, yaw=180)
    return m


def notes():
    """Money on the ground, and the wallet it was in. Origin = the middle on the ground."""
    m = Model("Notes")
    colours = ("#c0532f", "#3f7fb0", "#4c8f5a", "#b98a3a", "#7a5a94")
    for i, (x, y, a, z) in enumerate(((-9, 4, 20, .4), (6, -8, -35, .5), (10, 7, 70, .7), (-4, -11, 110, .8), (1, 13, -10, .5), (-16, -5, 55, .6))):
        m.box((x, y, z), (13, 6.4, .3), colours[i % 5], yaw=a)
        m.box((x, y, z + .2), (4, 5, .2), WHITE, yaw=a)
    m.rbox((0, 0, 2), (12, 9.5, 2.6), "#4a2f1d", .8)
    m.box((3, 1, 3.6), (6, 8, .4), colours[0], yaw=8)
    return m


def build_all():
    return [burner(), bottle(), roof_sign(), grinder(), cash_machine(), notes()]
