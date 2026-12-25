"""Where every real place sits on the game map.

Game coordinates are metres: x to the east, y to the north, (0, 0) is the south-west corner of the
playable map (6144 x 6144 m). Real coordinates are Swiss LV95 (EPSG:2056), also metres.
The grid reaches a bit further than the playable map, so the world does not end at the border.
"""
import os
from dataclasses import dataclass

import numpy as np
from pyproj import Transformer
from scipy import ndimage

SIZE = 6144        # playable map, metres
BORDER = 768       # sea around it; the coast wanders in and out along the edge
SEA = 2.0          # height of the sea
CELL = 3.0         # one height value every 3 m
N = int((SIZE + 2 * BORDER) / CELL) + 1  # 2561
DATA = os.environ.get("MAP_DATA", os.path.join(os.path.dirname(os.path.abspath(__file__)), "data"))

TO_REAL = Transformer.from_crs(4326, 2056, always_xy=True)
TO_WGS = Transformer.from_crs(2056, 4326, always_xy=True)


@dataclass
class Region:
    key: str
    real: tuple     # LV95 point that lands on ...
    game: tuple     # ... this point of the game map
    scale: float    # real metres per game metre
    rise: float     # game metres per real metre of height
    level: tuple    # real height, game height: normally the lake
    window: tuple   # LV95 km: what to download (west, south, east, north)
    area: tuple = None  # game rectangle it covers (x0, y0, x1, y1); None = everything that is left
    soft: float = 420   # how wide the blend at its edges is
    data: str = None    # reads the files of another region with the same window

    @property
    def files(self):
        return self.data or self.key

    def to_game(self, e, n):
        return (np.asarray(e) - self.real[0]) / self.scale + self.game[0], (np.asarray(n) - self.real[1]) / self.scale + self.game[1]

    def to_real(self, x, y):
        return (np.asarray(x) - self.game[0]) * self.scale + self.real[0], (np.asarray(y) - self.game[1]) * self.scale + self.real[1]

    def height(self, h):
        return (h - self.level[0]) * self.rise + self.level[1]


# Limmattal, Zürich, the lake, the Goldküste and the countryside behind them are one real, unbroken piece.
# The other three are laid over it and blend in at their edges.
REGIONS = [
    Region("zh", (2671600, 1252600), (0, 6100), 3.2, 0.5, (406, 20), (2668, 1226, 2696, 1257)),
    Region("lu", (2666200, 1211000), (1150, 1450), 3.0, 0.42, (434, 36), (2658, 1203, 2674, 1219), (-2000, -2000, 2150, 2350)),
    # Winterthur, where Hasan is from
    Region("wi", (2696700, 1261900), (5560, 4950), 2.3, 0.5, (439, 34), (2692, 1255, 2706, 1270), (4850, 3950, 9000, 9000)),
    # Mettmenstetten, Knonau and Maschwanden, where Tob and Liam grew up; takes the place of Bonstetten
    Region("ka", (2676600, 1232200), (1450, 3010), 2.6, 0.5, (388, 27), (2668, 1226, 2696, 1257), (-2000, 2330, 2750, 3640), 420, "zh"),
    Region("gh", (2688000, 1168900), (4200, 1750), 5.0, 0.24, (1100, 90), (2674, 1150, 2702, 1174), (2650, -2000, 9000, 1950), 850),
]
BY_KEY = {r.key: r for r in REGIONS}

# The names that show up when you drive into an area: name, x, y, radius (metres)
def place(name, key, e, n, radius):
    x, y = BY_KEY[key].to_game(e, n)
    return name, float(x), float(y), radius

PLACES = [
    place("Dietikon", "zh", 2672700, 1250700, 420), place("Schlieren", "zh", 2675900, 1250300, 420),
    place("Altstetten", "zh", 2678900, 1249300, 380), place("Uetliberg", "zh", 2679376, 1245340, 330),
    place("Hardbrücke", "zh", 2681500, 1248700, 230), place("Langstrasse", "zh", 2682100, 1248100, 200),
    place("Zürich HB", "zh", 2683100, 1248100, 170), place("Paradeplatz", "zh", 2683050, 1247150, 170),
    place("Niederdorf", "zh", 2683500, 1247400, 150), place("Seefeld", "zh", 2684300, 1245900, 260),
    place("Oerlikon", "zh", 2683600, 1251500, 350), place("Höngg", "zh", 2680000, 1250900, 330),
    place("Zürichberg", "zh", 2685400, 1248500, 330),
    place("Goldküste: Zollikon", "zh", 2686000, 1244100, 330), place("Goldküste: Küsnacht", "zh", 2686500, 1241600, 330),
    place("Goldküste: Erlenbach", "zh", 2688200, 1239700, 330), place("Thalwil", "zh", 2685200, 1238700, 330),
    place("Birmensdorf", "zh", 2675300, 1245300, 330), place("Adliswil", "zh", 2681800, 1240800, 350),
    place("Mettmenstetten", "ka", 2677598, 1233138, 300), place("Knonau", "ka", 2677523, 1230802, 260), place("Maschwanden", "ka", 2674927, 1231847, 260),
    place("Luzern", "lu", 2666000, 1211700, 330), place("Kriens", "lu", 2664000, 1209500, 330),
    place("Horw", "lu", 2666300, 1207800, 330), place("Emmenbrücke", "lu", 2663800, 1213700, 330),
    place("Winterthur HB", "wi", 2696840, 1261850, 150), place("Winterthur Altstadt", "wi", 2697250, 1261700, 170),
    place("Winterthur Sulzerareal", "wi", 2696350, 1261500, 170), place("Winterthur Töss", "wi", 2695700, 1260600, 300),
    place("Winterthur Veltheim", "wi", 2696600, 1263100, 330), place("Winterthur Mattenbach", "wi", 2697700, 1260400, 330),
    ("Flughafen Züri", 4470.0, 6470.0, 520), place("TBZ Berufsschule", "zh", 2682797, 1248638, 45),
    place("Göschenen", "gh", 2688000, 1168900, 260), place("Schöllenen", "gh", 2688400, 1167200, 200),
    place("Andermatt", "gh", 2688500, 1165600, 300), place("Hospental", "gh", 2686500, 1163600, 260),
]


# The demo street with Garage Bünzli: Hasan's start point and the flat rectangle around it (metres from there)
PAD = (1494.0, 5516.0, 12.3)
PAD_RECT = (-40.0, -98.0, 140.0, 98.0)
# Where its ring road leaves: point and direction, from Hasan's start point
GATES = [((20.6, 98.0), (0, 1)), ((20.6, -98.0), (0, -1)), ((140.0, 0.0), (1, 0))]


def in_pad(x, y, margin=0.0):
    x0, y0, x1, y1 = PAD_RECT
    return (x > PAD[0] + x0 - margin) & (x < PAD[0] + x1 + margin) & (y > PAD[1] + y0 - margin) & (y < PAD[1] + y1 + margin)


# Flat places on which nothing stands, because the game puts something there (the same places are in IslandMap.cpp).
# Middle, height (as the pavement in front), half sizes along the road and away from it, and the way to the road
PLOTS = (
    (1459.15, 5621.6, 12.64, 11.0, 11.0, 0.08, 0.997),    # the yard of the police where Hasan's car stands after an arrest: Bernstrasse, Schlieren
    (587.7, 5666.65, 9.78, 10.8, 12.0, 0.86, 0.51),       # Cousin Edi's car wash: Fahrweidstrasse, Dietikon
    (1111.64, 5549.8, 10.10, 5.8, 6.4, 0.813, -0.582),    # a village shop: Chlosterstrasse, Schlieren
    (457.46, 5433.95, 12.36, 5.8, 6.4, -0.633, -0.774),   # Schöneggstrasse, Dietikon
    (1792.8, 3130.88, 61.88, 5.8, 6.4, -0.792, 0.611),    # Zürichstrasse, Mettmenstetten
    (1559.34, 2421.44, 44.10, 5.8, 6.4, -0.219, -0.976),  # Luzernerstrasse, Knonau
    (4041.69, 939.82, 170.68, 5.8, 6.4, 0.722, -0.692),   # Verbindigsstrass, Andermatt
    (3464.21, 4670.68, 23.17, 5.8, 6.4, -0.666, -0.746),  # the clothes shop: Löwenstrasse, Zürich
    (372.63, 5593.11, 12.52, 5.8, 6.4, -0.736, 0.677),    # the barber: Weiningerstrasse, Dietikon
    (4409.71, 3625.43, 47.78, 7.3, 7.5, 0.340, -0.940),   # a house to break into: Rütistrasse, Zollikon
    (4660.81, 2518.24, 27.30, 7.3, 7.5, 0.929, 0.370),    # Untere Heslibachstrasse, Küsnacht
    (4540.37, 4934.46, 112.85, 7.3, 7.5, -0.169, 0.986),  # Zürichbergstrasse, Zürich
    (749.68, 2678.22, 27.05, 7.3, 7.5, 0.261, 0.965),     # Langmattstrasse, Maschwanden
    (1724.68, 3081.15, 62.75, 7.3, 7.5, 0.912, -0.411),   # Zürichstrasse, Mettmenstetten
    (1845.23, 2659.63, 52.95, 7.3, 7.5, -0.559, 0.829),   # Zürichstrasse, Knonau
    (1455.47, 5448.5, 12.54, 10.0, 5.7, -0.98, -0.2),     # a kebab stand, cars drive around behind it: Engstringerstrasse, Schlieren
    (2445.48, 4800.16, 21.66, 10.0, 5.7, -0.41, -0.91),   # Rautistrasse, Altstetten
    (5868.47, 4744.37, 36.40, 10.0, 5.7, 0.82, 0.58),     # Zeughausstrasse, Winterthur
    (1131.81, 5585.59, 10.38, 11.5, 9.6, 0.85, -0.52),    # a petrol station: Chlosterstrasse, Schlieren
    (1475.52, 3479.38, 64.72, 11.5, 9.6, -0.43, -0.9),    # Birmensdorferstrasse, on the way to Mettmenstetten
    (1296.49, 2204.13, 44.76, 11.5, 9.6, -0.14, 0.99),    # Luzernerstrasse, between Knonau and Luzern
    (2624.52, 5205.76, 16.90, 11.5, 9.6, 0.85, -0.52),    # Pfingstweidstrasse, Zürich
    (3593.08, 4410.63, 25.78, 6.8, 6.1, -0.66, 0.75),     # a bank: Bahnhofstrasse, Zürich
    (5940.77, 4782.0, 37.45, 6.8, 6.1, 0.61, 0.79),       # Tösstalstrasse, Winterthur
)


def in_plot(plot, x, y, margin=0.0):
    dx, dy = x - plot[0], y - plot[1]
    return (np.abs(dx * plot[6] - dy * plot[5]) < plot[3] + margin) & (np.abs(dx * plot[5] + dy * plot[6]) < plot[4] + margin)


def in_plots(x, y, margin=0.0):
    return np.any([in_plot(plot, x, y, margin) for plot in PLOTS], axis=0)


# The airport: a flat rectangle on the north coast, see airport.py
AIRPORT = (3880.0, 6335.0, 5060.0, 6640.0)
AIRPORT_Z = 16.0


def airport_way(x, y):
    """Distance to the rectangle of the airport, 0 inside."""
    x0, y0, x1, y1 = AIRPORT
    return np.hypot(np.maximum(np.maximum(x0 - x, x - x1), 0), np.maximum(np.maximum(y0 - y, y - y1), 0))


def in_airport(x, y, margin=0.0):
    return airport_way(x, y) <= margin


# Big landmarks that need room before the streets take it: name -> region, LV95 point, turn (degrees), width, depth
RESERVED = {
    "Zürich HB": ("zh", (2683080, 1248050), -20, 104, 42),
    "TBZ": ("zh", (2682797, 1248638), 25, 66, 34),
    "Winterthur HB": ("wi", (2696840, 1261850), 62, 76, 30),
    "Stadtkirche Winterthur": ("wi", (2697195, 1261695), 0, 48, 24),
    "KKL": ("lu", (2666480, 1211270), 10, 72, 48),
}


def reserved(x, y, margin=0.0):
    out = np.zeros(np.shape(x), bool)
    for key, real, turn, w, d in RESERVED.values():
        x0, y0 = BY_KEY[key].to_game(*real)
        c, s = np.cos(np.radians(turn)), np.sin(np.radians(turn))
        u, v = (x - x0) * c + (y - y0) * s, -(x - x0) * s + (y - y0) * c
        out |= (np.abs(u) < w / 2 + margin) & (np.abs(v) < d / 2 + margin)
    return out | in_airport(x, y, margin)


def coast():
    """Distance to the sea in metres at every grid point; negative = out in the sea. A rough island."""
    x, y = grid()
    rng = np.random.default_rng(1291)
    half, corner = SIZE / 2 + 130, 1250
    dx, dy = (np.maximum(np.abs(v - SIZE / 2) - (half - corner), 0) for v in (x, y))
    inside = corner - np.hypot(dx, dy)
    inside += sum(ndimage.zoom(rng.normal(size=(k, k)), N / k, order=3)[:N, :N] * a for k, a in ((8, 170), (17, 105), (38, 42), (90, 13)))
    inside = np.maximum(inside, 48 - airport_way(x, y))
    land = inside > 0
    return np.where(land, ndimage.distance_transform_edt(land), -ndimage.distance_transform_edt(~land)).astype(np.float32) * CELL


def grid():
    """x and y of every grid point; row 0 is the south edge."""
    a = np.arange(N) * CELL - BORDER
    return np.meshgrid(a, a)


def to_cell(x, y):
    return (np.asarray(x) + BORDER) / CELL, (np.asarray(y) + BORDER) / CELL


def sample(field, x, y, order=1):
    c, r = to_cell(x, y)
    return ndimage.map_coordinates(field, [np.atleast_1d(r), np.atleast_1d(c)], order=order, mode="nearest")


def weights():
    """How much each region counts at every grid point, 0..1, together 1."""
    x, y = grid()
    rng = np.random.default_rng(8952)
    wobble = sum(ndimage.zoom(rng.normal(size=(k, k)), N / k, order=3)[:N, :N] * a for k, a in ((14, 110), (40, 45)))  # no straight seams
    left = np.ones((N, N), np.float32)
    out = {}
    for r in reversed(REGIONS):
        if r.area is None:
            out[r.key] = left
            break
        x0, y0, x1, y1 = r.area
        inside = np.minimum(np.minimum(x - x0, x1 - x), np.minimum(y - y0, y1 - y)) + wobble
        w = np.clip(inside / r.soft + 0.5, 0, 1)
        w = (w * w * (3 - 2 * w)).astype(np.float32) * left
        out[r.key] = w
        left = left - w
    return out



# Roads that do not exist, because in reality the regions lie further apart: name, kind, from, to.
# True = start at the nearest real road, False = exactly at this point.
EXTRA_ROADS = [
    ("Gotthardstrasse", "primary", ((3750, 2270), True), ((4270, 1720), True)),
    ("Seestrasse", "secondary", ((4060, 2250), True), ((4270, 1800), True)),
    ("Sihlseestrasse", "secondary", ((4840, 2130), True), ((4280, 1780), True)),
    ("Axenstrasse", "secondary", ((2000, 1500), True), ((3310, 1650), False)),
    ("Göscheneralpstrasse", "secondary", ((3310, 1650), True), ((4240, 1700), True)),
    ("Luzernerstrasse", "primary", ((1890, 2510), True), ((1150, 1980), True)),
    ("Zugerstrasse", "primary", ((1890, 2520), True), ((2480, 2560), True)),
    ("Albisstrasse", "secondary", ((2480, 2560), True), ((3230, 2420), True)),
    ("Birmensdorferstrasse", "primary", ((890, 4090), True), ((1520, 3420), True)),
    ("Winterthurerstrasse", "primary", ((4790, 5740), True), ((5030, 5410), True)),
    ("Tösstalstrasse", "secondary", ((4640, 4350), True), ((4920, 4460), True)),
    ("Forchstrasse", "secondary", ((5150, 4080), True), ((5150, 3520), True)),
    ("Uetlibergstrasse", "street", ((2300, 4100), True), ((2430, 3830), False)),
]
