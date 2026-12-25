"""The speed camera beside the road. Origin = on the ground, +X = where the cars come from. Centimetres.

Two parts, because a car can knock the cabinet off its foot. FLASH and LENS have a job in the game (see SpeedCamera.cpp).
"""
import math

from lowpoly import Model, tube_ring

SHEET, SEAM, DARK, CONCRETE, STEEL = "#8b9094", "#5d6266", "#1c1d20", "#9b978f", "#6f7478"
FLASH, LENS = "#d9dde2", "#11161f"
STICKER, INK = "#e2b71c", "#2a2b31"


def window(m, y, z, r, depth, color, n=20):
    """A round window: a rim that stands out a little, and the glass inside it."""
    face = 23.0
    m.loft([tube_ring((face - .5, y, z), (1, 0, 0), r + 1.6, r + 1.6, n, ref=(0, 1, 0)), tube_ring((face + 1.6, y, z), (1, 0, 0), r + 1.2, r + 1.2, n, ref=(0, 1, 0))], STEEL, smooth=True)
    m.quad(tube_ring((face + 1.75, y, z), (1, 0, 0), r, r, n, ref=(0, 1, 0)), DARK, (1, 0, 0))
    m.loft([tube_ring((face + 1.6, y, z), (1, 0, 0), r - 1, r - 1, n, ref=(0, 1, 0)), tube_ring((face + 1.9 + depth, y, z), (1, 0, 0), r * .55, r * .55, n, ref=(0, 1, 0))], color, smooth=True)


def foot():
    m = Model("RadarFoot")
    m.rbox((0, 0, 4), (74, 66, 12), CONCRETE, 2.0)
    m.box((0, 0, 11), (40, 34, 4), STEEL)
    for x in (-15, 15):
        for y in (-13, 13):
            m.loft([tube_ring((x, y, 12), (0, 0, 1), 2, 2, 6), tube_ring((x, y, 15), (0, 0, 1), 2, 2, 6)], SEAM, smooth=False)
    return m


def cabinet():
    m = Model("RadarCabinet")
    m.rbox((0, 0, 74), (46, 50, 122), SHEET, 3.0)
    m.rbox((-.5, 0, 137), (53, 57, 5), SHEET, 2.0)                               # the little roof
    m.box((23.05, 0, 86), (.5, 42, .8), SEAM, faces="XzZ")
    for s in (-1, 1):                                                           # the door with its lock and hinges
        m.box((0, 25.05 * s, 74), (.8, .5, 112), SEAM, faces="yYxX")
    m.box((-6, -25.5, 78), (3, 1.4, 6), STEEL)
    for z in (36, 110):
        m.box((14, -25.5, z), (6, 1.2, 9), STEEL)
    for i in range(5):                                                          # so that it does not get too hot
        m.box((-23.1, 0, 112 + 3.4 * i), (.6, 30, 1.2), DARK)
    window(m, -10, 118, 8.0, 2.0, LENS)
    window(m, 11, 118, 6.0, 1.2, LENS)
    m.rbox((23.6, 0, 98), (3.0, 37, 15), STEEL, 1.0)
    m.box((25.15, 0, 98), (.5, 33, 11.5), FLASH, faces="X")
    for i in range(1, 6):
        m.box((25.4, -16.5 + 5.5 * i, 98), (.4, .4, 11.5), SEAM, faces="XyY")
    # Somebody was here with a sticker
    a = math.radians(7)
    y, z, w, h = 3, 66, 15, 7
    corners = [(23.2, y + math.cos(a) * i * w - math.sin(a) * j * h, z + math.sin(a) * i * w + math.cos(a) * j * h) for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    m.quad(corners, STICKER, (1, 0, 0))
    m.text("bitte", (23.4, y - .4, z + 2.8), 6.5, INK)
    m.text("lächeln :)", (23.4, y + .4, z - 2.8), 6.0, INK)
    return m


def build_all():
    return [cabinet(), foot()]
