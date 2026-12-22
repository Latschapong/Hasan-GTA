"""Flughafen Züri: a flat peninsula on the north coast, where Kloten would be. Everything in game metres.

regions.py holds its rectangle, terrain.py makes the ground flat, surfaces.py paves it, buildings.py puts the houses.
"""
import numpy as np
import shapely
from shapely import affinity

from regions import AIRPORT, AIRPORT_Z

X0, Y0, X1, Y1 = AIRPORT
RUNWAY = (X0 + 20, 6562.0, X1 - 20, 6604.0)  # 1140 x 42 m: long enough for a jumbo jet in a game
TAXIWAY = (X0 + 24, 6500.0, X1 - 24, 6518.0)
HELIPAD = (4900.0, 6440.0)
APRON = (4270.0, 6388.0, 4770.0, 6484.0)
CARGO = (4040.0, 6388.0, 4270.0, 6484.0)
DIGITS = {"0": ["111", "101", "101", "101", "111"], "2": ["111", "001", "111", "100", "111"], "8": ["111", "101", "111", "101", "111"],
          "1": ["010", "110", "010", "010", "111"]}


def asphalt():
    """Runway, taxiways, aprons and the helipad as one shape."""
    box = shapely.box
    parts = [box(*RUNWAY), box(*TAXIWAY), box(*APRON), box(*CARGO)]
    parts += [box(x - 10, TAXIWAY[1], x + 10, RUNWAY[3]) for x in (X0 + 34, X1 - 34)]
    for x, lean in ((4210, 26), (4460, -26), (4740, 26)):  # fast exits lean a little
        parts.append(shapely.Polygon([(x - 9, TAXIWAY[3] - 4), (x + 9, TAXIWAY[3] - 4), (x + 9 + lean, RUNWAY[1] + 4), (x - 9 + lean, RUNWAY[1] + 4)]))
    parts += [box(x - 10, APRON[3] - 4, x + 10, TAXIWAY[1] + 4) for x in (4150, 4340, 4700)]
    hx, hy = HELIPAD
    parts += [shapely.buffer(shapely.Point(hx, hy), 17, quad_segs=10), box(hx - 5, hy + 12, hx + 5, TAXIWAY[1] + 4)]
    whole = shapely.union_all(parts)
    return shapely.buffer(shapely.buffer(whole, 9, quad_segs=5), -9, quad_segs=5)


def paint():
    """White and yellow lines. Returns two lists of shapes."""
    box, white, yellow = shapely.box, [], []
    x0, y0, x1, y1 = RUNWAY
    middle = (y0 + y1) / 2
    white += [box(x0 + 6, y, x1 - 6, y + .9) for y in (y0 + 1.2, y1 - 2.1)]
    white += [box(x, middle - .45, x + 24, middle + .45) for x in np.arange(x0 + 110, x1 - 130, 44)]
    for side in (0, 1):  # both ends: piano keys, number, touchdown zone
        def end(shape):
            return affinity.rotate(shape, 180, origin=((x0 + x1) / 2, middle)) if side else shape
        white += [end(box(x0 + 12, y, x0 + 40, y + 1.8)) for y in np.concatenate([middle + 2.2 + np.arange(5) * 3.4, middle - 4 - np.arange(5) * 3.4])]
        for k, digit in enumerate("10" if side == 0 else "28"):
            for r, row in enumerate(DIGITS[digit]):
                for c, on in enumerate(row):
                    if on == "1":  # read by the pilot who comes from outside
                        across = middle + 7.5 - k * 8.6 - c * 2.3
                        white.append(end(box(x0 + 78 - r * 6, across - 2.35, x0 + 84.05 - r * 6, across)))
        white += [end(box(x0 + 150, middle + s * 9 - 2.5, x0 + 190, middle + s * 9 + 2.5)) for s in (-1, 1)]
    ty = (TAXIWAY[1] + TAXIWAY[3]) / 2
    yellow.append(box(TAXIWAY[0] + 10, ty - .2, TAXIWAY[2] - 10, ty + .2))
    yellow += [box(x - .2, ty, x + .2, RUNWAY[1] - 14) for x in (X0 + 34, X1 - 34)]
    yellow += [box(x - .2, APRON[1] + 40, x + .2, ty) for x in (4150, 4340, 4700)]
    for x in (X0 + 34, X1 - 34):  # stop lines before the runway
        yellow += [box(x - 9, RUNWAY[1] - 14 + d, x + 9, RUNWAY[1] - 13.5 + d) for d in (0, 1.2)]
    for x in PARKING:  # where the planes park, nose to the terminal
        yellow += [box(x - .2, APRON[1] + 14, x + .2, APRON[3] - 20), box(x - 3, APRON[1] + 14, x + 3, APRON[1] + 14.5)]
    hx, hy = HELIPAD
    ring = shapely.difference(shapely.buffer(shapely.Point(hx, hy), 13, quad_segs=10), shapely.buffer(shapely.Point(hx, hy), 12, quad_segs=10))
    white += [ring, shapely.union_all([box(hx - 4.4, hy - 6, hx - 2.8, hy + 6), box(hx + 2.8, hy - 6, hx + 4.4, hy + 6), box(hx - 3, hy - .8, hx + 3, hy + .8)])]
    return white, yellow


# The road in front of the terminal: leaves the main road that ends the motorway, comes back to the streets behind it
ROAD = [(4456, 6244), (4458, 6262), (4448, 6282), (4432, 6300), (4434, 6314), (4448, 6319), (4500, 6320), (4590, 6320), (4612, 6314), (4620, 6298),
        (4612, 6274), (4592, 6250), (4574, 6228), (4556, 6212), (4532, 6176)]
ROAD_ZONE = (4425.0, 6215.0, 4700.0, 6335.0)

PARKING = (4330.0, 4390.0, 4450.0, 4570.0, 4630.0, 4690.0)

# Buildings as in buildings.py: x, y, then (along, across, width, depth, height, style, roof, roof height, wall colour, roof colour, base)
GLASS, LIGHT, DARK, METAL, RED = 0x6E8791, 0xDADAD4, 0x3F4348, 0xA9B0B4, 0xB3271E
HOUSES = [
    ("Flughafen Terminal", 4510, 6362, [(0, 0, 250, 30, 15, 5, 0, 0, GLASS, LIGHT, 0), (0, -3, 262, 42, 1.4, 7, 0, 0, LIGHT, LIGHT, 15.5), (0, 0, 70, 34, 21, 5, 0, 0, GLASS, LIGHT, 0)]),
    ("Fingerdock", 4510, 6402, [(0, 0, 14, 52, 9, 5, 0, 0, GLASS, LIGHT, 0)]),
    ("Tower", 4715, 6360, [(0, 0, 9, 9, 40, 7, 0, 0, LIGHT, DARK, 0), (0, 0, 15, 15, 5, 5, 0, 0, GLASS, DARK, 40), (0, 0, 17, 17, .8, 7, 0, 0, DARK, DARK, 45)]),
    ("Hangar 1", 4080, 6362, [(0, 0, 64, 46, 15, 4, 1, 5, METAL, DARK, 0)]),
    ("Hangar 2", 4156, 6362, [(0, 0, 64, 46, 15, 4, 1, 5, METAL, DARK, 0)]),
    ("Cargo", 4232, 6362, [(0, 0, 60, 40, 12, 4, 0, 0, LIGHT, DARK, 0)]),
    ("Feuerwehr", 4800, 6362, [(0, 0, 36, 22, 9, 4, 0, 0, RED, DARK, 0)]),
    ("Helikopter", 4900, 6372, [(0, 0, 34, 24, 9, 4, 1, 3, METAL, RED, 0)]),
]
