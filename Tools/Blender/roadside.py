"""What the small stories on the street need: a handbag, the cardboard signs of the hitchhikers, and a bar table with its board."""
import math

from lowpoly import Model

LEATHER, GOLD, BOARD, INK = "#7a2030", "#c9a24a", "#b48a5a", "#1b1815"
WOOD, STEEL, BEER, FOAM = "#6b4a2c", "#8d9296", "#d98f1a", "#f4efe2"

SIGNS = (("SignBern", ("BERN", "ODER EGAL")), ("SignSea", ("S MEER", "BITTE")), ("SignHospital", ("SPITAL!", "SCHNELL!")), ("SignAway", ("WEG VO", "DO")))


def build_bag():
    """Hangs from the hand: the origin is the handle"""
    m = Model("HandBag")
    m.rbox((0, 0, -27), (11, 28, 19), LEATHER, 3, steps=3)
    m.rbox((5.4, 0, -22.5), (1.6, 27, 10.5), "#5d1624", .7)
    m.rbox((6.4, 0, -27.5), (1.2, 4.4, 3), GOLD, .5)
    points = [(0, -9 * math.cos(a), -18 + 18 * math.sin(a)) for a in (i * math.pi / 8 for i in range(9))]
    for a, b in zip(points, points[1:]):
        m.rbeam(a, b, 1.7, 1.7, "#4a101a", n=6)
    return m


def build_sign(name, lines):
    """Cardboard. The origin is its middle, X is where the letters look"""
    m = Model(name)
    m.box((0, 0, 0), (.6, 46, 31), BOARD)
    m.box((.1, 0, -14.2), (.62, 45, 1.6), "#9c7547")
    m.text(lines[0], (.4, 0, 5.6), 11.0, INK, yaw=0)
    m.text(lines[1], (.4, 0, -8), 7.0, INK, yaw=0)
    return m


def disc(m, x, y, low, high, wide, color, n=12):
    m.rbeam((x, y, low), (x, y, high), wide, wide, color, up=(1, 0, 0), power=2.0, n=n)


def glass(m, x, y, z, full):
    disc(m, x, y, z, z + 15, 7.2, "#c9d6d8")
    disc(m, x, y, z + .6, z + 1 + 11 * full, 7.5, BEER)
    disc(m, x, y, z + 1 + 11 * full, z + 3 + 11 * full, 7.7, FOAM)
    m.rbox((x, y + 5.4, z + 7.5), (1.6, 4, 8), "#c9d6d8", .7)


def build_table():
    m = Model("BarTable")
    disc(m, 0, 0, 2, 106, 6, STEEL)
    disc(m, 0, 0, 0, 3, 46, "#33363a", 18)
    disc(m, 0, 0, 106, 110, 64, WOOD, 22)
    disc(m, 0, 0, 109.4, 110.6, 60, "#7d5836", 22)
    glass(m, 14, 9, 110.6, .9)
    glass(m, -12, -13, 110.6, .35)
    disc(m, -6, 14, 110.6, 113, 11, "#2c2f33")
    m.beam((-7, 14, 112.6), (-1, 17, 114), .9, .9, "#efe9da")
    return m


def build_board():
    """A folding board on the pavement. X = the side one reads"""
    m = Model("BarBoard")
    for s in (1, -1):
        m.rbox((14 * s, 0, 46), (2.4, 58, 92), WOOD, .6, pitch=13 * s)
    m.rbox((15.6, 0, 47), (1, 50, 80), "#1d2320", .3, pitch=13)
    for text, z, size in (("BEIZ", 74, 13), ("ZUM STUTZ", 60, 7), ("HÜT: BIER", 41, 7), ("MORN: AU", 30, 7)):
        m.text(text, (15.6 - (z - 47) * math.tan(math.radians(13)) + 1.6, 0, z), size, "#f1efe6", yaw=0)
    return m


def build_all():
    return [(build_bag(), 100), (build_table(), 50), (build_board(), 50)] + [(build_sign(name, lines), 100) for name, lines in SIGNS]
