"""The kebab stand "Dürüm Drive", with a window for people on foot and one for people in cars, and what comes out of them.
Origin = the middle of the hut on the ground, +X = the front, to the pavement. Centimetres. Cars pass behind it towards -Y, so the driver sits on the side of the hut.
"""
import math
import random

from hall import board
from lowpoly import Model, tube_ring

HX, HY, HIGH, T = 150, 260, 275, 10
FRONT = (-150, 110, 104, 216)      # the hatch: from, to, sill, lintel
BACK = (-62, 62, 98, 206)
WHITE, DARK, STEEL, BLACK, CONCRETE, LAMP = "#efece4", "#2a2b30", "#85898c", "#17181b", "#9b978f", "#f6f1e2"
RED, YELLOW, GREEN, WOOD, TILE, ORANGE = "#b3271e", "#e2b71c", "#3f7a4a", "#a47c52", "#d9e2e0", "#d9772b"
MEAT, MEAT2, BREAD, BREAD2, SALAD, TOMATO, CABBAGE, PAPER, FOIL = "#8a4a26", "#6b3519", "#d9a860", "#c08a45", "#6d9a3a", "#c23a22", "#8a4a7c", "#efe9da", "#b9bdc0"


def shell(m):
    outside = "#a4231c"

    def wall(axis, at, low, high, hole, out):
        parts = [(low, high, -20, HIGH)] if not hole else [(low, hole[0], -20, HIGH), (hole[1], high, -20, HIGH), (hole[0], hole[1], -20, hole[2]), (hole[0], hole[1], hole[3], HIGH)]
        for a, b, z0, z1 in parts:
            for k, c in ((0, WHITE), (T / 2, outside)):
                p, q = sorted((at + out * k, at + out * (k + T / 2)))
                if axis == "x":
                    m.box(((p + q) / 2, (a + b) / 2, (z0 + z1) / 2), (q - p, b - a, z1 - z0), c)
                else:
                    m.box(((a + b) / 2, (p + q) / 2, (z0 + z1) / 2), (b - a - (0 if k else 2 * T), q - p, z1 - z0), c)
    wall("x", HX - T, -HY + T, HY - T, FRONT, 1)
    wall("x", -HX + T, -HY + T, HY - T, BACK, -1)
    wall("y", -HY + T, -HX, HX, None, -1)
    wall("y", HY - T, -HX, HX, None, 1)
    m.quad([(-HX, -HY, 8), (HX, -HY, 8), (HX, HY, 8), (-HX, HY, 8)], "#6d6f73", (0, 0, 1))
    m.quad([(-HX, -HY, HIGH - 2), (HX, -HY, HIGH - 2), (HX, HY, HIGH - 2), (-HX, HY, HIGH - 2)], WHITE, (0, 0, -1))
    m.box((0, 0, HIGH + 12), (2 * HX + 60, 2 * HY + 40, 26), DARK)
    m.box((0, 0, HIGH + 26), (2 * HX + 44, 2 * HY + 24, 3), "#8e8b83")
    for s, x in ((1, HX + 30.6), (-1, -HX - 30.6)):
        m.box((x, 0, HIGH + 12), (1.4, 2 * HY + 30, 22), YELLOW)
        m.text("DÜRÜM DRIVE", (x + s, 0, HIGH + 12), 21, RED, yaw=0 if s > 0 else 180)
    # white tiles as high as the counter, because the inspector likes them
    for z in (30, 60, 90):
        m.box((HX + .3, 0, z), (.8, 2 * HY, 1.2), "#7f1a14")
    # frames and counters
    for x, (a, b, z0, z1), s in ((HX - T / 2, FRONT, 1), (-HX + T / 2, BACK, -1)):
        for y in (a, b):
            m.box((x, y, (z0 + z1) / 2), (T + 3, 5, z1 - z0), STEEL)
        m.box((x, (a + b) / 2, z1), (T + 3, b - a + 5, 5), STEEL)
        m.box((x + s * 12, (a + b) / 2, z0), (48, b - a + 16, 5), "#b9bdc0")
    # the awning, red and white
    n = 10
    for i in range(n):
        y0, y1 = FRONT[0] - 20 + i * 30, FRONT[0] + 10 + i * 30
        c = RED if i % 2 else WHITE
        a, b = [(HX, y0, 246), (HX, y1, 246)], [(HX + 95, y1, 212), (HX + 95, y0, 212)]
        m.quad(a + b, c, (.3, 0, 1))
        m.quad([(x, y, z - 1) for x, y, z in a + b], c, (-.3, 0, -1))
        for f in (1, -1):
            x = HX + 94.5 + f * .5
            m.quad([(x, y0, 212), (x, y1, 212), (x, y1, 200), (x, (y0 + y1) / 2, 196), (x, y0, 200)], c, (f, 0, 0))
    for y in (FRONT[0] - 20, FRONT[0] + 280):
        m.beam((HX, y, 206), (HX + 95, y, 212), 2, 2, STEEL)


def inside(m):
    rng = random.Random(8952)
    # grill for the spit, beside the hatch where everybody can see it. The meat itself turns, so it is a model of its own
    x, y = 92, 165
    m.box((x, y, 55), (70, 80, 94), STEEL)
    m.box((x, y, 104), (74, 84, 4), "#b9bdc0")
    m.box((x + 10, y + 34, 160), (50, 6, 110), STEEL)
    for i in range(3):
        m.box((x + 10, y + 30.5, 126 + i * 32), (44, 1.4, 25), "#e8541a")
    m.box((x, y, 218), (60, 74, 5), STEEL)
    # counter with salads
    m.box((100, -40, 50), (56, 260, 84), WHITE)
    m.box((100, -40, 94), (62, 266, 4), "#b9bdc0")
    for i, c in enumerate((SALAD, TOMATO, CABBAGE, "#e9e4cf", "#d8b440", "#7a3f1c")):
        yy = -150 + i * 34
        m.box((94, yy, 98), (30, 30, 6), STEEL)
        for _ in range(14):
            m.box((94 + rng.uniform(-11, 11), yy + rng.uniform(-11, 11), 102 + rng.uniform(0, 3)), (rng.uniform(4, 9), rng.uniform(1.5, 4), 1.6), c, yaw=rng.uniform(0, 180))
    for i, c in enumerate(("#efe6cc", "#d06a4a", RED)):     # sauces: garlic, cocktail, and the one that hurts
        m.loft([tube_ring((112, 62 + i * 13, z), (0, 0, 1), r, r, 10) for z, r in ((96, 4), (112, 4), (117, 1.2), (122, .8))], c, smooth=False)
    m.box((-20, -228, 60), (150, 44, 104), "#c9ccc6")
    m.box((-20, -205, 60), (146, 1, 98), "#dfe3e4")
    m.box((-20, -204, 90), (30, 2, 3), STEEL)
    m.box((-100, 190, 52), (60, 90, 88), STEEL)              # the fryer
    m.quad([(-124, 155, 96.4), (-76, 155, 96.4), (-76, 225, 96.4), (-124, 225, 96.4)], "#7a4a10", (0, 0, 1))
    for k in range(2):
        m.box((-100, 172 + k * 34, 97), (40, 26, 5), DARK)
        m.beam((-80, 172 + k * 34, 99), (-52, 172 + k * 34, 106), 2.4, 2.4, BLACK)
    board(m, (0, -HY + T + 1.4, 190), 90, ["Zweitbeste Döner", "im Limmattal", "(2016)"], 11, YELLOW, DARK)
    board(m, (-100, HY - T - 1.4, 180), -90, ["Bitte nicht", "nach Rabatt", "fragen."], 9, WHITE, RED)
    m.box((0, 0, HIGH - 8), (20, 220, 7), LAMP)


def around(m):
    # menu boards: one beside the hatch, one on the lane
    lines = ["Döner Kebap    12.-", "Dürüm                 13.-", "Falafel                 11.-", "Pommes                7.-", "Chef-Box           16.-", "Ayran                     4.-"]
    board(m, (HX + 2, 190, 160), 0, lines, 11, DARK, YELLOW, wide=128)
    m.beam((-178, 230, 0), (-178, 230, 130), 6, 6, STEEL)
    m.beam((-178, 330, 0), (-178, 330, 130), 6, 6, STEEL)
    board(m, (-181, 280, 175), 180, ["Bitte Fenster öffnen."] + lines, 11, DARK, YELLOW, wide=136)
    # the lane
    m.quad([(-590, -560, 1), (-192, -560, 1), (-192, 560, 1), (-590, 560, 1)], "#55565a", (0, 0, 1))
    m.box((-176, 0, 3), (32, 1120, 18), CONCRETE)
    m.quad([(-160, -400, 1.4), (420, -400, 1.4), (420, 400, 1.4), (-160, 400, 1.4)], "#a19c90", (0, 0, 1))
    for y in (420, 40, -340):
        m.quad([(-400, y + 90, 1.8), (-380, y + 90, 1.8), (-380, y + 20, 1.8), (-400, y + 20, 1.8)], WHITE, (0, 0, 1))
        m.quad([(-425, y + 20, 1.8), (-355, y + 20, 1.8), (-390, y - 40, 1.8)], WHITE, (0, 0, 1))
    m.quad([(-590, -30, 1.8), (-560, -30, 1.8), (-560, 30, 1.8), (-590, 30, 1.8)], YELLOW, (0, 0, 1))
    m.box((-176, 90, 35), (10, 10, 50), YELLOW)
    m.box((-176, -90, 35), (10, 10, 50), YELLOW)
    for i in range(3):
        for y in (-90, 90):
            m.box((-176, y, 22 + i * 16), (10.6, 10.6, 7), DARK)
    # tables to stand at
    for y in (-215, 215):
        m.loft([tube_ring((330, y, z), (0, 0, 1), r, r, 16) for z, r in ((2, 26), (5, 26), (7, 3.4), (104, 3.4), (105, 36), (109, 36))], STEEL, smooth=False)
        m.loft([tube_ring((330, y, z), (0, 0, 1), r, r, 10) for z, r in ((109, 3), (120, 3.4))], RED, smooth=False)
        for i in range(3):
            a = i * 2.1 + y
            m.box((330 + 20 * math.cos(a), y + 20 * math.sin(a), 109.6), (14, 12, .5), WHITE, yaw=a * 50)
    m.box((212, 300, 48), (46, 46, 92), GREEN)
    m.box((212, 300, 96), (52, 52, 6), DARK)
    m.box((235.6, 300, 74), (1, 30, 14), BLACK)
    m.text("Danke", (235.8, 300, 50), 11, WHITE)
    # this way, whoever has four wheels
    for y in (395, 485):
        m.beam((250, y, 0), (250, y, 190), 5, 5, STEEL)
    board(m, (254, 440, 165), 0, ["Drive-in", "hinten rum"], 17, YELLOW, RED, wide=120)
    m.quad([(256.4, 415, 118), (256.4, 455, 118), (256.4, 455, 126), (256.4, 415, 126)], RED, (1, 0, 0))
    m.quad([(256.4, 455, 110), (256.4, 475, 122), (256.4, 455, 134)], RED, (1, 0, 0))
    m.box((254, 440, 122), (3, 120, 36), YELLOW)
    board(m, (HX + 2, -205, 150), 0, ["Mit alles?", "Mit scharf?", "Ja oder ja."], 13, YELLOW, RED)


def stand():
    m = Model("KebabStand")
    shell(m)
    inside(m)
    around(m)
    return m


def meat(m, z0, high, wide, n=22, layers=13):
    """Slices of meat on a spit: thicker at the top"""
    rng = random.Random(12)
    rings = []
    for i in range(layers + 1):
        p = i / layers
        r = wide * (.62 + .38 * p ** .8) * (1 if 0 < i < layers else .82)
        for q in (0, 1):
            rings.append(([k * r * (1 - .07 * q) for k in [rng.uniform(.94, 1.05) for _ in range(n)]], z0 + high * p + q * high / layers * .3))
    m.loft([[(r[i] * math.cos(2 * math.pi * i / n), r[i] * math.sin(2 * math.pi * i / n), z) for i in range(n)] for r, z in rings],
           lambda r, s: (MEAT, "#9c5a30", MEAT2, "#a8683a")[(r * 5 + s * 3 + s * r) % 4], smooth=False)


def spit():
    """Origin = the middle of its foot. Turns around +Z"""
    m = Model("KebabSpit")
    m.loft([tube_ring((0, 0, z), (0, 0, 1), 1.2, 1.2, 8) for z in (0, 108)], STEEL)
    m.loft([tube_ring((0, 0, z), (0, 0, 1), r, r, 16) for z, r in ((2, 20), (5, 20), (6, 17))], STEEL, smooth=False)
    meat(m, 7, 84, 23)
    m.loft([tube_ring((0, 0, z), (0, 0, 1), r, r, 12) for z, r in ((90, 9), (97, 8), (100, 3))], TOMATO, smooth=False)
    return m


def sign():
    """The one on the roof: 2 m of polyester. Origin = the middle of its foot"""
    m = Model("KebabSign")
    m.loft([tube_ring((0, 0, z), (0, 0, 1), 7, 7, 10) for z in (0, 262)], STEEL)
    m.loft([tube_ring((0, 0, z), (0, 0, 1), r, r, 20) for z, r in ((14, 52), (22, 52), (26, 44))], YELLOW, smooth=False)
    meat(m, 28, 196, 62, 26, 15)
    m.loft([tube_ring((0, 0, z), (0, 0, 1), r, r, 16) for z, r in ((222, 26), (240, 24), (248, 9))], TOMATO, smooth=False)
    # a face, because everything needs a face
    for s in (-1, 1):
        for q, r, c in ((0, 11, WHITE), (3, 5, BLACK)):
            m.loft([tube_ring((57 + q + k, s * 16, 168), (1, 0, 0), r, r, 14, ref=(0, 1, 0)) for k in (0, 3.5)], c, smooth=False)
    m.quad([(57.5, 24 * math.cos(a), 138 + 20 * math.sin(a)) for a in [math.pi + math.pi * i / 12 for i in range(13)]], RED, (1, 0, 0))
    m.box((58, 0, 134), (2, 30, 6), WHITE)
    return m


# ---------------------------------------------------------------------------------------------
# What he holds. Origin = in the fist, +Z = to his mouth
# ---------------------------------------------------------------------------------------------

def kebab():
    m = Model("FoodKebab")
    n = 14
    arc = [(8.5 * math.cos(a), 8.5 * math.sin(a)) for a in [math.pi * i / n for i in range(n + 1)]]
    for s in (-1, 1):                    # two halves of the bread, open at the top, wrapped below
        m.loft([[(s * x0, y, 9 - z) for y, z in arc] for x0 in ((0.6, 3.4) if s > 0 else (3.4, .6)[::-1])][::s], BREAD if s > 0 else BREAD2, smooth=False)
    rng = random.Random(4)
    for _ in range(26):
        m.box((rng.uniform(-2.4, 2.4), rng.uniform(-6.5, 6.5), 9.4 + rng.uniform(-.6, 1.5)), (rng.uniform(1.4, 3), rng.uniform(1.5, 4), rng.uniform(.6, 1.6)), rng.choice((MEAT, MEAT, MEAT2, SALAD, SALAD, TOMATO, CABBAGE, PAPER)), yaw=rng.uniform(0, 180))
    m.loft([[(x * k, y * k, z) for x, y in ((-4, -7.4), (4, -7.4), (4, 7.4), (-4, 7.4))] for z, k in ((-3, .3), (1, .85), (5, 1.05))], PAPER, smooth=False, cap1=False)
    return m


def durum():
    m = Model("FoodDurum")
    m.loft([tube_ring((0, 0, z), (0, 0, 1), r, r, 14) for z, r in ((-7, 1.6), (-6, 2.8), (3, 3.1), (3.4, 3.3))], FOIL, smooth=False)
    m.loft([tube_ring((0, 0, z), (0, 0, 1), r, r, 14) for z, r in ((2, 2.9), (11, 3.0), (11.6, 2.7))], BREAD, smooth=False)
    rng = random.Random(7)
    for _ in range(12):
        m.box((rng.uniform(-1.6, 1.6), rng.uniform(-1.6, 1.6), 12), (1.6, 1.3, rng.uniform(.6, 1.6)), rng.choice((MEAT, SALAD, TOMATO, CABBAGE)), yaw=rng.uniform(0, 180))
    return m


def fries():
    m = Model("FoodFries")
    m.loft([[(x * k, y * k, z) for x, y in ((-3.4, -5), (3.4, -5), (3.4, 5), (-3.4, 5))] for z, k in ((-5, .75), (6, 1.05))], RED, smooth=False)
    rng = random.Random(3)
    for _ in range(22):
        x, y = rng.uniform(-2.8, 2.8), rng.uniform(-4.4, 4.4)
        m.beam((x, y, 4), (x + rng.uniform(-1.6, 1.6), y + rng.uniform(-1.6, 1.6), rng.uniform(9, 13)), .9, .9, rng.choice(("#e8bf55", "#dba93c")))
    m.box((0, 3, 12), (3, 3, 1.2), "#d06a4a")
    return m


def cup():
    m = Model("FoodCup")
    m.loft([tube_ring((0, 0, z), (0, 0, 1), r, r, 16) for z, r in ((-6, 2.9), (7, 3.9))], WHITE, smooth=False)
    m.loft([tube_ring((0, 0, z), (0, 0, 1), r, r, 16) for z, r in ((-2, 3.25), (3, 3.65))], "#2f5f9c", cap0=False, cap1=False, smooth=False)
    m.loft([tube_ring((0, 0, z), (0, 0, 1), r, r, 16) for z, r in ((7, 4.2), (8, 4.1))], FOIL, smooth=False)
    m.beam((0, 0, 7), (1.5, 0, 14), .7, .7, RED)
    return m


def build_all():
    return [stand(), spit(), sign(), kebab(), durum(), fries(), cup()]
