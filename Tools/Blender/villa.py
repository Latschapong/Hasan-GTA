"""A house in which somebody sleeps, and what one can carry out of it.
Origin = the middle on the ground, +X = the front, to the road. +Y = left. Centimetres.
Living room and terrace door at the back on the left, kitchen in front of it, corridor behind the front door, bedroom and study on the right.
"""
import math
import random

from hall import board
from laedeli import PANE
from lowpoly import Model, tube_ring

FX, HY, HIGH, OUT, IN = 500, 650, 255, 14, 10
WHITE, WALL, DARK, STEEL, BLACK = "#efece4", "#e3ddd0", "#2a2b30", "#85898c", "#17181b"
WOOD, WOOD2, OAK, CONCRETE, LAMP = "#a47c52", "#6d4a30", "#b08a5e", "#a5a199", "#f6f1e2"
RED, YELLOW, BLUE, GREEN, PINK, GOLD = "#b3271e", "#e2b71c", "#2f5f9c", "#3f7a4a", "#d8428e", "#c79b3d"
LEAF, POT, GREY, NAVY = "#4d7a3a", "#b5643c", "#5d6068", "#2c3a55"


class House(Model):
    """Remembers which boxes nobody can walk through: (x0, x1, y0, y1, z0, z1, furniture?)"""

    def __init__(self, name):
        super().__init__(name)
        self.solid = []

    def block(self, x0, x1, y0, y1, z0, z1, furniture=True):
        self.solid.append((x0, x1, y0, y1, z0, z1, furniture))

    def wall(self, x0, x1, y0, y1, color, z0=0, z1=HIGH, solid=True):
        self.box(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (x1 - x0, y1 - y0, z1 - z0), color)
        if solid:
            self.block(x0, x1, y0, y1, z0, z1, False)

    def piece(self, center, size, color, r=0, solid=False, yaw=0):
        if r:
            self.rbox(center, size, color, r)
        else:
            self.box(center, size, color, yaw=yaw)
        if solid:
            self.block(center[0] - size[0] / 2, center[0] + size[0] / 2, center[1] - size[1] / 2, center[1] + size[1] / 2, 0, center[2] + size[2] / 2)


def split(low, high, holes):
    """The pieces of a wall between its openings (from, to, sill, lintel)"""
    at = low
    for a, b, sill, top in sorted(holes):
        yield at, a, None
        yield a, b, (sill, top)
        at = b
    yield at, high, None


def outer(m, axis, place, low, high, holes, outward):
    """A wall of the house: outside in one colour, inside in another. Windows get a pane, doors stay open"""
    facade, t = "#d9d3c4", OUT

    def put(a, b, z0, z1, solid=True):
        if b - a < .5 or z1 - z0 < .5:
            return
        half = t / 2
        for lo, hi, color in ((0, half, WALL), (half, t, facade)):
            p, q = place + outward * lo, place + outward * hi
            p, q = min(p, q), max(p, q)
            box = (p, q, a, b) if axis == "x" else (a, b, p, q)
            m.box(((box[0] + box[1]) / 2, (box[2] + box[3]) / 2, (z0 + z1) / 2), (box[1] - box[0], box[3] - box[2], z1 - z0), color)
        p, q = min(place, place + outward * t), max(place, place + outward * t)
        if solid and z1 > 0:
            m.block(*((p, q, a, b) if axis == "x" else (a, b, p, q)), max(0, z0), z1, False)
    for a, b, hole in split(low, high, holes):
        if not hole:
            put(a, b, -30, HIGH + 30)
            continue
        sill, top = hole
        put(a, b, -30, sill)
        put(a, b, top, HIGH + 30)
        c = place + outward * t / 2
        for s in (a + 2, b - 2, *((((a + b) / 2),) if b - a > 200 else ())):
            size = (8, 5, top - sill) if axis == "x" else (5, 8, top - sill)
            m.box((c, s, (sill + top) / 2) if axis == "x" else (s, c, (sill + top) / 2), size, DARK)
        for z in (sill + 2, top - 2) if sill > 1 else (top - 2,):
            m.box((c, (a + b) / 2, z) if axis == "x" else ((a + b) / 2, c, z), (8, b - a, 5) if axis == "x" else (b - a, 8, 5), DARK)
        if sill > 1 or b - a > 120:
            for n in (-1, 1):
                corners = [(a + 4, sill + 4), (b - 4, sill + 4), (b - 4, top - 4), (a + 4, top - 4)]
                m.quad([(c + n * .4, y, z) if axis == "x" else (y, c + n * .4, z) for y, z in corners], PANE, (n, 0, 0) if axis == "x" else (0, n, 0))
            m.block(*((c - 4, c + 4, a, b) if axis == "x" else (a, b, c - 4, c + 4)), sill, top, False)


def floor(m, x0, x1, y0, y1, color, line=None, step=40):
    m.quad([(x0, y0, 2), (x1, y0, 2), (x1, y1, 2), (x0, y1, 2)], color, (0, 0, 1))
    if line:
        y = y0 + step
        while y < y1 - 5:
            m.quad([(x0, y, 2.2), (x1, y, 2.2), (x1, y + 1, 2.2), (x0, y + 1, 2.2)], line, (0, 0, 1))
            y += step


def pendant(m, x, y, color, low=70, r=20):
    m.beam((x, y, HIGH), (x, y, HIGH - low), 1.2, 1.2, BLACK)
    m.loft([tube_ring((x, y, HIGH - low + z), (0, 0, 1), q, q, 16) for z, q in ((4, 4), (0, 10), (-14, r))], color, smooth=False, cap1=False)
    m.quad(tube_ring((x, y, HIGH - low - 12), (0, 0, -1), r - 3, r - 3, 16), LAMP, (0, 0, -1))


def plant(m, x, y, rng, high=90):
    m.loft([tube_ring((x, y, z), (0, 0, 1), r, r, 14) for z, r in ((2, 13), (30, 18), (31, 15))], POT, smooth=False)
    for i in range(16):
        a, l, lean = i * 2.4, rng.uniform(.6, 1) * high, rng.uniform(.25, .7)
        c, s = math.cos(a), math.sin(a)
        tip = (x + c * l * lean, y + s * l * lean, 30 + l * math.sqrt(1 - lean * lean))
        mid = (x + c * l * lean * .4, y + s * l * lean * .4, 30 + l * .62)
        w = rng.uniform(4, 7)
        for n in (1, -1):
            m.loft([[(x + s * 1, y - c * 1, 30), (x - s * 1, y + c * 1, 30)], [(mid[0] + s * w, mid[1] - c * w, mid[2]), (mid[0] - s * w, mid[1] + c * w, mid[2])], [(tip[0] + s * .5, tip[1] - c * .5, tip[2]), (tip[0] - s * .5, tip[1] + c * .5, tip[2])]][::n], LEAF, cap0=False, cap1=False)
    m.block(x - 18, x + 18, y - 18, y + 18, 0, 60)


def books(m, x0, x1, y, z, depth, rng, face):
    """On a shelf along X, their backs look to face (+-Y)"""
    x = x0
    while x < x1 - 4:
        w, h = rng.uniform(2, 5), rng.uniform(17, 26)
        if rng.random() < .1:
            x += rng.uniform(6, 18)
            continue
        m.box((x + w / 2, y + face * (depth * .5 - 9), z + h / 2), (w - .3, 16, h), rng.choice((RED, NAVY, GREEN, "#7a5a3c", "#d8cfb8", GREY, YELLOW, "#7c4a8c")))
        x += w


def house():
    m = House("Villa")
    rng = random.Random(8953)
    # ---- the shell ----
    m.quad([(-FX, -HY, HIGH), (FX, -HY, HIGH), (FX, HY, HIGH), (-FX, HY, HIGH)], "#ddd8cc", (0, 0, -1))
    outer(m, "x", FX, -HY, HY, [(-45, 45, 0, 208), (300, 480, 95, 205), (-460, -280, 95, 205)], 1)
    outer(m, "x", -FX, -HY, HY, [(60, 150, 0, 212), (230, 600, 30, 212), (-560, -300, 90, 205)], -1)
    outer(m, "y", HY, -FX - OUT, FX + OUT, [(-60, 20, 120, 200)], 1)
    outer(m, "y", -HY, -FX - OUT, FX + OUT, [], -1)
    m.box((0, 0, HIGH + 34), (2 * FX + 110, 2 * HY + 90, 22), "#4a4d52")
    m.box((0, 0, HIGH + 47), (2 * FX + 80, 2 * HY + 60, 6), "#8e8b83")
    m.block(-FX - 50, FX + 50, -HY - 40, HY + 40, HIGH + 2, HIGH + 48, False)
    for x in (-160, -20, 120):          # solar panels, because the canton pays half
        m.box((x, -200, HIGH + 60), (120, 340, 4), NAVY)
        for k in range(1, 4):
            m.box((x, -200 - 170 + k * 85, HIGH + 62.3), (120, 1.5, .8), STEEL)
    m.box((250, 320, HIGH + 90), (60, 60, 84), "#9c5f48")
    for a, b in ((FX + 14, FX + 160), (-FX - 260, -FX - 14)):
        m.quad([(a, -60 if a > 0 else -30, 3), (b, -60 if a > 0 else -30, 3), (b, 60 if a > 0 else 640, 3), (a, 60 if a > 0 else 640, 3)], CONCRETE, (0, 0, 1))
        m.box(((a + b) / 2, 0 if a > 0 else 305, -6), (b - a, 120 if a > 0 else 670, 16), CONCRETE)
    # ---- inner walls ----
    for x0, x1 in ((-FX, -260), (-170, 230), (320, FX)):
        m.wall(x0, x1, -130 - IN, -130, WALL)
    for x0, x1 in ((-260, -170), (230, 320)):
        m.wall(x0, x1, -130 - IN, -130, WALL, 206)
        for x in (x0 + 2, x1 - 2):
            m.box((x, -135, 103), (5, 14, 206), WHITE)
        m.box(((x0 + x1) / 2, -135, 205), (x1 - x0, 14, 5), WHITE)
    m.wall(60, 60 + IN, -HY, -140, WALL)
    for x0, x1 in ((60, 250), (340, FX)):
        m.wall(x0, x1, 130, 130 + IN, WALL)
    m.wall(250, 340, 130, 130 + IN, WALL, 206)
    m.wall(60, 60 + IN, 140, 320, WALL)
    m.wall(60, 60 + IN, 460, HY, WALL)
    m.wall(60, 60 + IN, 320, 460, WALL, 212)
    # doors that stand open
    m.box((-257, -92, 102), (4, 82, 200), WHITE)
    m.box((323, -180, 102), (4, 82, 200), WHITE)
    for x, y in ((-253, -60), (319, -212)):
        m.box((x, y, 100), (6, 11, 2), STEEL)
    floor(m, -FX, 60, -130, HY, OAK, "#8f6c46", 22)
    floor(m, 60, FX, -130, 130, "#8d8a84", "#7b7872", 60)
    floor(m, 60, FX, 140, HY, "#cfccc4", "#b0ada5", 40)
    floor(m, -FX, 60, -HY, -140, "#7e7a86")
    floor(m, 70, FX, -HY, -140, "#7c5a3c", "#5f432b", 22)
    # ---- living room: the television stands on the lowboard at the left wall ----
    m.piece((-200, 626, 24), (230, 42, 40), WOOD2, solid=True)
    for i in range(3):
        m.box((-277 + i * 77, 604.4, 24), (73, 1, 34), "#7d573a")
    m.piece((-120, 628, 50), (22, 16, 12), BLACK)
    m.quad([(-340, 360, 2.6), (-60, 360, 2.6), (-60, 575, 2.6), (-340, 575, 2.6)], "#8b2f3a", (0, 0, 1))
    m.quad([(-325, 375, 2.8), (-75, 375, 2.8), (-75, 560, 2.8), (-325, 560, 2.8)], "#b98d6a", (0, 0, 1))
    m.piece((-200, 315, 22), (230, 92, 34), GREY, 5, solid=True)
    m.piece((-200, 282, 56), (230, 26, 56), GREY, 7)
    for s in (-1, 1):
        m.piece((-200 + s * 106, 318, 40), (22, 90, 40), GREY, 6)
        m.piece((-200 + s * 44, 326, 43), (84, 66, 12), "#6b6f78", 4)
    m.piece((-150, 306, 62), (36, 14, 34), YELLOW, 5)
    m.piece((-200, 455, 36), (110, 56, 5), OAK, solid=True)
    for x in (-245, -155):
        for y in (433, 477):
            m.box((x, y, 18), (4, 4, 34), DARK)
    m.piece((-215, 452, 40), (24, 32, 1.5), "#d9d4c8", yaw=20)
    m.piece((-178, 462, 40), (17, 5, 2), BLACK, yaw=-30)            # the remote control
    m.piece((-420, 350, 24), (76, 80, 36), "#a5452a", 6, solid=True)
    m.piece((-448, 350, 60), (20, 80, 60), "#a5452a", 7)
    plant(m, -455, 600, rng, 110)
    m.piece((-420, -108, 90), (150, 40, 176), WOOD2, solid=True)
    for r in range(5):
        m.box((-420, -86, 12 + r * 35), (146, 3, 2.4), WOOD)
        books(m, -490, -350, -97, 13.5 + r * 35, 40, rng, 1)
    m.piece((-60, 230, 36), (120, 80, 4), OAK)                        # the table for four, used by two
    m.block(-120, 0, 190, 270, 0, 76)
    m.piece((-60, 230, 73), (130, 84, 4), OAK)
    for x in (-115, -5):
        for y in (195, 265):
            m.box((x, y, 36), (5, 5, 70), OAK)
    m.loft([tube_ring((-60, 230, z), (0, 0, 1), r, r, 14) for z, r in ((75, 7), (84, 13), (85, 12))], "#d9d4c8", smooth=False)
    for i in range(5):
        m.loft([tube_ring((-60 + 5 * math.cos(i * 1.3), 230 + 5 * math.sin(i * 1.3), 83 + z), (0, 0, 1), r, r, 8) for z, r in ((-4, 2), (0, 4), (4, 2))], (RED, YELLOW, GREEN)[i % 3])
    for x, y in ((-95, 172), (-25, 172)):
        m.piece((x, y, 45), (42, 42, 4), DARK)
        m.box((x, y - 20, 70), (40, 3, 48), DARK)
        for a in (-18, 18):
            for b in (-18, 18):
                m.box((x + a, y + b, 22), (3, 3, 44), STEEL)
        m.block(x - 21, x + 21, y - 22, y + 21, 0, 48)
    m.box((52, 220, 158), (6, 70, 50), GOLD)                         # a photo of a boat they do not have
    m.box((48.6, 220, 158), (1, 62, 42), "#7fb1cf")
    m.box((48, 224, 150), (1, 30, 6), WHITE)
    m.quad([(48, 220, 154), (48, 236, 154), (48, 222, 174)], WHITE, (-1, 0, 0))
    # ---- corridor: jackets, shoes, and what the children of the neighbours have left ----
    m.piece((160, 118, 170), (150, 6, 12), WOOD)
    for i, c in enumerate(("#27405f", RED, GREY, "#c8954c")):
        x = 105 + i * 37
        m.loft([tube_ring((x, 108, z), (0, 0, 1), a, 8, 12) for z, a in ((168, 5), (158, 15), (120, 17), (88, 19))], c)
    for i in range(4):
        for s in (-1, 1):
            m.rbox((100 + i * 34 + s * 6, 112, 7), (9, 27, 9), (BLACK, "#7a4f2a", WHITE, BLUE)[i], 3)
    m.piece((430, -108, 40), (90, 34, 76), WOOD2, solid=True)
    m.piece((430, -108, 79), (96, 40, 3), OAK)
    m.piece((410, -108, 86), (20, 14, 12), GREEN)
    m.quad([(438, -128, 100), (412, -128, 100), (412, -128, 180), (438, -128, 180)], "#a9bcc6", (0, 1, 0))
    m.quad([(430, -40, 2.7), (494, -40, 2.7), (494, 40, 2.7), (430, 40, 2.7)], "#4b4238", (0, 0, 1))
    # ---- kitchen ----
    for y0, y1 in ((142, 300), (300, 480), (480, 580)):
        m.piece((468, (y0 + y1) / 2, 44), (62, y1 - y0, 84), "#dfe3e4")
        m.box((436.4, (y0 + y1) / 2, 46), (1, y1 - y0 - 3, 78), "#eef0f0")
        m.box((435, (y0 + y1) / 2, 78), (2, (y1 - y0) * .5, 2), STEEL)
    m.block(436, 500, 142, 580, 0, 90)
    m.box((467, 361, 88), (66, 438, 4), "#3b3d42")
    m.piece((468, 614, 95), (62, 66, 186), "#c9ccc6", solid=True)
    m.box((436, 614, 120), (1.4, 60, 1.4), DARK)
    m.box((434, 588, 90), (3, 3, 60), STEEL)
    m.quad([(446, 190, 90.4), (490, 190, 90.4), (490, 240, 90.4), (446, 240, 90.4)], STEEL, (0, 0, 1))
    m.quad([(450, 500, 90.5), (488, 500, 90.5), (488, 560, 90.5), (450, 560, 90.5)], BLACK, (0, 0, 1))
    m.beam((492, 215, 90), (492, 215, 116), 2.4, 2.4, STEEL)
    m.beam((493, 215, 116), (468, 215, 113), 2.4, 2.4, STEEL)
    m.piece((250, 560, 45), (150, 84, 86), "#dfe3e4", solid=True)
    m.box((250, 560, 90), (166, 100, 4), "#3b3d42")
    for x in (200, 300):
        m.loft([tube_ring((x, 478, z), (0, 0, 1), r, r, 14) for z, r in ((2, 18), (4, 18), (5, 3), (62, 3), (63, 17), (68, 17))], RED, smooth=False)
        m.block(x - 17, x + 17, 461, 495, 0, 66)
    # ---- bedroom ----
    m.piece((-230, -545, 22), (190, 206, 30), WOOD2, solid=True)
    m.piece((-230, -540, 44), (182, 196, 18), WHITE, 5)
    m.piece((-230, -643, 62), (200, 10, 100), WOOD2)
    for s in (-1, 1):
        m.piece((-230 + s * 44, -612, 57), (70, 42, 13), "#f4f2ec", 5)
        m.piece((-230 + s * 122, -622, 22), (42, 42, 40), WOOD, solid=True)
        m.loft([tube_ring((-230 + s * 122, -622, z), (0, 0, 1), r, r, 12) for z, r in ((42, 7), (44, 7), (45, 1.5), (62, 1.5))], STEEL, smooth=False)
        m.loft([tube_ring((-230 + s * 122, -622, z), (0, 0, 1), r, r, 14) for z, r in ((60, 14), (80, 9))], "#e8dcc0", smooth=False)
    m.rbox((-230, -500, 60), (188, 130, 16), "#8a9bb5", 6)             # the blanket
    m.piece((-476, -230, 42), (42, 130, 80), WOOD, solid=True)
    m.piece((-476, -230, 84), (46, 136, 3), OAK)
    for r in range(3):
        for s in (-1, 1):
            m.box((-454.4, -230 + s * 32, 18 + r * 25), (1, 60, 22), "#b58d5c")
            m.box((-453, -230 + s * 32, 18 + r * 25), (2, 10, 2), STEEL)
    m.quad([(-494, -280, 100), (-494, -180, 100), (-494, -180, 190), (-494, -280, 190)], "#a9bcc6", (1, 0, 0))
    m.piece((24, -480, 105), (62, 240, 206), "#e8e4da", solid=True)
    for i in range(4):
        m.box((-7.6, -570 + i * 60, 105), (1, 57, 200), "#f4f1ea")
        m.box((-9, -570 + i * 60 + (22 if i % 2 == 0 else -22), 105), (2, 2, 24), STEEL)
    for i in range(26):                 # curtains
        y = -580 + i * 12
        m.box((-486 + 3 * (i % 2), y, 130), (3, 12.5, 220), "#4b5a7a")
    m.quad([(-340, -430, 2.6), (-120, -430, 2.6), (-120, -330, 2.6), (-340, -330, 2.6)], "#cbbfa9", (0, 0, 1))
    # ---- study ----
    m.piece((462, -370, 74), (74, 180, 4), OAK, solid=True)
    for y in (-455, -285):
        m.box((462, y, 37), (66, 4, 72), DARK)
    m.piece((390, -370, 46), (48, 48, 8), BLACK, 3)
    m.piece((366, -370, 78), (8, 46, 50), BLACK, 3)
    m.loft([tube_ring((390, -370, z), (0, 0, 1), r, r, 10) for z, r in ((4, 26), (8, 4), (42, 3))], STEEL, smooth=False)
    m.block(362, 414, -394, -346, 0, 60)
    m.piece((260, -630, 95), (300, 36, 188), WOOD2, solid=True)
    for r in range(5):
        m.box((260, -611, 14 + r * 38), (294, 3, 2.4), WOOD)
        books(m, 115, 402, -621, 15.5 + r * 38, 36, rng, 1)
    m.box((73, -400, 150), (3, 100, 74), "#cfc6b4")                       # where the painting was, the wall is brighter
    # ---- lamps ----
    pendant(m, -200, 430, "#b98d3c", 60, 24)
    pendant(m, -60, 230, DARK, 90, 20)
    pendant(m, 260, 0, WHITE, 26, 16)
    pendant(m, 250, 540, RED, 80, 18)
    pendant(m, 250, -400, GREEN, 40, 18)
    m.box((FX + 26, 90, 178), (14, 12, 24), DARK)
    m.box((FX + 26, 90, 178), (10, 14, 16), LAMP)
    # ---- outside: signs, a letter box, gnomes ----
    board(m, (FX + 15.2, -120, 150), 0, ["ACHTUNG", "ALARMANLAGE", "(glaub's einfach)"], 9, YELLOW, BLACK)
    m.box((FX + 120, 110, 60), (6, 6, 120), STEEL)
    m.box((FX + 120, 110, 126), (30, 40, 30), "#c9ccc6")
    m.text("Fam. Zürcher", (FX + 135.6, 110, 128), 6, DARK)
    m.text("Kei Werbig", (FX + 135.6, 110, 118), 5, RED)
    for i, (x, y) in enumerate(((FX + 70, 170), (FX + 60, 230), (-FX - 300, -60))):
        m.loft([tube_ring((x, y, z), (0, 0, 1), r, r, 12) for z, r in ((0, 9), (14, 10), (24, 7))], (BLUE, GREEN, RED)[i])
        m.loft([tube_ring((x, y, 30 + z), (0, 0, 1), r, r, 12) for z, r in ((-7, 4), (0, 7.5), (6, 6))], "#d8b090")
        m.loft([tube_ring((x, y, 34 + z), (0, 0, 1), r, r, 12) for z, r in ((0, 8), (10, 4.5), (22, .6))], RED)
        m.rbox((x + 6, y, 25), (5, 9, 13), WHITE, 2)
    for y in (-600, -500, -400, -300, -200):
        m.loft([tube_ring((-FX - 70, y, z), (0, 0, 1), r, r * 1.05, 10) for z, r in ((0, 34), (40, 44), (82, 36), (96, 12))], LEAF)
    return m


def door():
    """The front door and the one to the terrace. Origin = its hinges on the ground, it closes towards +Y, +X = outside"""
    m = Model("VillaDoor")
    m.box((0, 44, 104), (5, 86, 203), "#49594f")
    for z in (52, 152):
        for s in (-1, 1):
            m.box((s * 2.8, 44, z), (.8, 62, 78), "#54665b")
    for s in (-1, 1):
        m.box((s * 3.2, 78, 104), (1.2, 7, 26), GOLD)
        m.beam((s * 6, 78, 110), (s * 6, 66, 110), 2, 2, GOLD)
        m.beam((s * 2, 78, 110), (s * 6, 78, 110), 2, 2, GOLD)
        m.loft([tube_ring((s * (3 + q), 78, 98), (s, 0, 0), r, r, 24, ref=(0, 1, 0)) for q, r in ((0, 3.6), (1.3, 3.6), (1.6, 3.3), (1.6, 2.4), (1.2, 2.3))], STEEL, smooth=False)
        for z in (93.4, 114.6):
            m.loft([tube_ring((s * (3.7 + q), 78, z), (s, 0, 0), .8, .8, 12, ref=(0, 1, 0)) for q in (0, .4)], STEEL, smooth=False)
            m.box((s * 4.12, 78, z), (.1, 1.2, .25), DARK, yaw=0)
    return m


def blanket():
    """Over those who sleep. Origin = the middle of the bed on the ground"""
    m = Model("VillaBlanket")
    shape = ((-44, 24), (-38, 31), (-10, 34), (14, 41), (38, 58), (58, 64), (78, 64), (96, 46), (106, 30), (108, 3))   # one knee is always up
    for s in (-1, 1):
        rings = []
        for y, high in shape:
            ring = [(s * 45 + 43 * math.cos(a), y, 52 + high * math.sin(a) ** .7) for a in [math.pi * i / 14 for i in range(15)]]
            rings.append(ring)
        m.loft(rings[::-1], "#8a9bb5")
    return m


def lock_core():
    """The round part of the lock that turns. Origin = its middle, +X = to whoever picks it"""
    m = Model("LockCore")
    ring = lambda x, r: tube_ring((x, 0, 0), (1, 0, 0), r, r, 28, ref=(0, 1, 0))
    m.loft([ring(-.6, 2.25), ring(-.1, 2.25), ring(.05, 2.1)], "#c9a552", smooth=False)
    m.loft([ring(.05, 1.75), ring(.1, 1.7), ring(.1, 1.6)], "#a88438", smooth=False, cap0=False, cap1=False)
    m.box((.06, 0, .55), (.1, .5, 1.7), BLACK)                          # the keyhole, with a bend
    m.box((.06, .2, -.5), (.1, .5, .8), BLACK)
    m.box((.06, -.05, -1.05), (.1, .45, .6), BLACK)
    m.rbeam((0, -.02, -1.0), (2.2, -.02, -1.25), .2, .32, STEEL, up=(0, 0, 1), n=8)      # the second tool, which wants to turn it
    m.rbeam((2.1, -.1, -1.22), (2.7, 6.8, -2.0), .2, .32, STEEL, up=(0, 0, 1), n=8)
    return m


def lock_pick():
    """Origin = the middle of the lock. It points up and is turned around +X"""
    m = Model("LockPick")
    m.rbeam((-.2, 0, .55), (2.6, 0, .9), .16, .16, "#d9dcdd", up=(0, 0, 1), n=8)
    m.rbeam((2.5, 0, .85), (3.6, 0, 6.2), .18, .24, "#d9dcdd", up=(1, 0, 0), n=8)
    m.rbeam((3.55, 0, 5.8), (5.0, 0, 13), .55, .75, RED, up=(1, 0, 0), n=12)
    m.rbeam((3.5, 0, 5.6), (3.65, 0, 6.4), .62, .82, DARK, up=(1, 0, 0), n=12)
    return m


# ---------------------------------------------------------------------------------------------
# What is worth something. Origin = where the hands hold it: the middle. +X = its front
# ---------------------------------------------------------------------------------------------

def television():
    m = Model("LootTv")
    m.rbox((0, 0, 0), (5, 118, 68), BLACK, 1.2)
    m.quad([(2.7, -56, -31), (2.7, 56, -31), (2.7, 56, 31), (2.7, -56, 31)], "#10141c", (1, 0, 0))
    m.quad([(2.8, -50, 4), (2.8, -20, 4), (2.8, 6, 29), (2.8, -24, 29)], "#1b2230", (1, 0, 0))
    m.box((-4, 0, -4), (5, 50, 34), DARK)
    m.box((0, 0, -37), (5, 10, 8), DARK)
    m.box((0, 0, -41.5), (24, 56, 2), DARK)
    m.quad([(2.75, 48, -33.2), (2.75, 50, -33.2), (2.75, 50, -32), (2.75, 48, -32)], RED, (1, 0, 0))
    return m


def coffee():
    m = Model("LootCoffee")
    m.rbox((-4, 0, 0), (34, 30, 40), "#b9bcbd", 2)
    m.box((14, 0, 15), (10, 28, 10), DARK)
    m.box((14, 0, -17), (16, 28, 6), DARK)
    m.box((16, 0, 6), (4, 9, 9), BLACK)
    m.quad([(19.2, -9, 12), (19.2, 9, 12), (19.2, 9, 18), (19.2, -9, 18)], "#7fc7e0", (1, 0, 0))
    m.loft([tube_ring((-8, 0, z), (0, 0, 1), r, r, 14) for z, r in ((20, 9), (30, 10), (31, 8))], "#3b2a1e", smooth=False)
    m.loft([tube_ring((16, 0, -14 + z), (0, 0, 1), r, r, 10) for z, r in ((0, 3), (6, 3.8))], WHITE, smooth=False, cap1=False)
    return m


def painting():
    """"Muni bei Sonnenuntergang", oil on canvas, the artist was colour-blind and drunk"""
    m = Model("LootPainting")
    m.box((0, 0, 0), (4, 104, 76), GOLD)
    m.box((1.2, 0, 0), (3, 92, 64), "#8c6a24")
    m.quad([(3, -44, -30), (3, 44, -30), (3, 44, 30), (3, -44, 30)], "#e88a3a", (1, 0, 0))
    for i, c in enumerate(("#f2b54a", "#e06a3a", "#a8416a")):
        m.quad([(3.1 + i * .05, -44, 10 + i * 7), (3.1 + i * .05, 44, 10 + i * 7), (3.1 + i * .05, 44, 16 + i * 7), (3.1 + i * .05, -44, 16 + i * 7)], c, (1, 0, 0))
    m.quad([(3.4, 12 + 9 * math.cos(a), 6 + 9 * math.sin(a)) for a in [2 * math.pi * i / 16 for i in range(16)]], "#fbe9a0", (1, 0, 0))
    m.quad([(3.5, -44, -30), (3.5, 44, -30), (3.5, 44, -4), (3.5, 20, 2), (3.5, -10, -6), (3.5, -44, 4)], "#3f6b3a", (1, 0, 0))
    m.rbox((3.7, -4, -10), (.8, 34, 15), "#4a2f1d", .3)
    m.rbox((3.8, 17, -4), (.8, 12, 12), "#4a2f1d", .3)
    for y in (-17, -9, 3, 10):
        m.box((3.7, y, -21), (.6, 3, 9), "#4a2f1d")
    for s in (-1, 1):
        m.beam((4, 17 + s * 4, 2), (4, 17 + s * 9, 7), .8, 1.6, WHITE)
    m.box((4.3, 19, -5), (.4, 1.6, 1.6), WHITE)
    return m


def jewels():
    m = Model("LootJewels")
    m.box((0, 0, -3), (18, 26, 10), "#6b1f33")
    m.box((-9, 0, 8), (2, 26, 16), "#6b1f33")
    m.box((0, 0, 2.2), (15, 23, .8), "#d8b8c0")
    for i in range(9):
        a = i * .7
        m.rbox((4 * math.cos(a), 7 * math.sin(a), 3.6), (2.4, 2.4, 2.4), (GOLD, WHITE, GOLD, "#7fc7e0")[i % 4], .8)
    m.loft([tube_ring((2 + 4 * math.cos(t), 6 + 4 * math.sin(t), 3.2), (-math.sin(t), math.cos(t), 0), .5, .5, 6, ref=(0, 0, 1)) for t in [i * math.pi / 8 for i in range(17)]], GOLD)
    return m


def laptop():
    m = Model("LootLaptop")
    m.box((0, 0, 0), (24, 34, 1.6), "#b9bcbd")
    m.box((1, 0, .9), (18, 30, .4), DARK)
    m.box((14, 0, 11), (1.4, 34, 22), "#b9bcbd")
    m.quad([(13.2, -15.5, 2), (13.2, 15.5, 2), (13.2, 15.5, 21), (13.2, -15.5, 21)], "#1d2c40", (-1, 0, 0))
    m.quad([(13.1, -9, 8), (13.1, 9, 8), (13.1, 9, 15), (13.1, -9, 15)], "#4f7fae", (-1, 0, 0))
    return m


def tin():
    """What is left of the housekeeping money"""
    m = Model("LootTin")
    m.loft([tube_ring((0, 0, z), (0, 0, 1), r, r, 16) for z, r in ((-9, 8), (7, 8), (7.2, 8.6), (9.5, 8.6))], BLUE, smooth=False)
    m.loft([tube_ring((0, 0, z), (0, 0, 1), 8.15, 8.15, 16) for z in (-4, 3)], YELLOW, cap0=False, cap1=False, smooth=False)
    m.loft([tube_ring((0, 0, z), (0, 0, 1), r, r, 10) for z, r in ((9.5, 2), (12, 2))], GOLD)
    m.box((2, 1, 11), (12, 6, .4), "#4c8f5a", yaw=30)
    return m


def duck():
    """Somebody always steps on it"""
    m = Model("SqueakyDuck")
    m.rbox((0, 0, 4.4), (15, 9.5, 8), YELLOW, 3.4)
    m.rbox((5, 0, 11), (7.5, 7, 7.5), YELLOW, 3.2)
    m.rbox((10, 0, 10), (4.5, 4.4, 1.8), "#e07a1e", .7)
    m.beam((-6, 0, 6), (-10, 0, 10), 5, 2, YELLOW)
    for s in (-1, 1):
        m.box((7.4, s * 2.6, 12.4), (1.6, .8, 1.6), BLACK)
    return m


def build_all():
    return [house(), door(), blanket(), lock_core(), lock_pick(), television(), coffee(), painting(), jewels(), laptop(), tin(), duck()]
