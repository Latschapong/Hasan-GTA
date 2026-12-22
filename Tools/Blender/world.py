"""The demo street: a small, made-up corner of Schlieren around Garage Bünzli.

Hasan starts at (0, 0) looking along +X. Remember: +Y is LEFT here, the exporter flips it for Unreal.
Returns the visible model plus a list of invisible collision boxes.
"""
import math
import random

from mathutils import Vector

from lowpoly import Model

GRASS, FIELD, ASPHALT, PAVING, KERB = "#6f8a4a", "#8c9a52", "#4b4c50", "#8d8a84", "#a5a29b"
LINE, ZEBRA = "#e6e3da", "#e3b11f"  # Swiss zebra crossings are yellow
CONCRETE, PLASTER, GLASS, FRAME = "#9b978f", "#cfc6b4", "#2c3b47", "#e4e0d6"
RED, BLUE, YELLOW, DARK, WHITE, WOOD = "#b3271e", "#1f4f9c", "#e2b71c", "#2a2b30", "#efece4", "#7b5a3a"
LEAF, LEAF2, TRUNK = "#4d7236", "#5f8340", "#5b4633"

# The road is a ring: middle lines at these x/y values (cm), 800 wide
RX0, RX1, RY0, RY1, HALF = 2100, 9900, -6000, 6000, 400
BOUNDS = (-3600, 13600, -9400, 9400)
GATE_X = 2060  # middle of the roads that leave to the north and south; the third leaves to the east at y = 0


class World:
    def __init__(self):
        self.m = Model("World")
        self.solid = []  # (center, size, yaw, pitch)
        self.closed = []  # the same, only while there is no island
        self.parked = []  # (x, y, yaw, colour)
        self.rng = random.Random(8952)  # postcode of Schlieren

    def box(self, center, size, color, yaw=0, pitch=0, solid=True, **kw):
        self.m.box(center, size, color, yaw=yaw, pitch=pitch, **kw)
        if solid:
            self.solid.append((center, size, yaw, pitch))

    def flat(self, x0, x1, y0, y1, z, color):
        self.m.quad([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], color, (0, 0, 1))

    # ---- street furniture ----
    def tree(self, x, y, k=1.0):
        self.box((x, y, 110 * k), (28 * k, 28 * k, 220 * k), TRUNK, faces='xXyY')
        a = self.rng.uniform(0, 90)
        for dz, w, h, c in ((280, 330, 200, LEAF), (430, 250, 170, LEAF2)):
            r = [[(x + w * k / 2 * f * math.cos(math.radians(a + i * 60)), y + w * k / 2 * f * math.sin(math.radians(a + i * 60)), (dz + h * g) * k)
                  for i in range(6)] for f, g in ((.55, -.5), (1, -.05), (.45, .5))]
            self.m.loft(r, c, smooth=False)

    def lamp(self, x, y, yaw):
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        self.box((x, y, 330), (14, 14, 660), "#7d8085", faces='xXyY')
        self.m.beam((x, y, 655), (x + 190 * c, y + 190 * s, 690), 9, 9, "#7d8085")
        self.m.box((x + 200 * c, y + 200 * s, 688), (80, 26, 12), WHITE, yaw=yaw)

    def sign(self, x, y, yaw, w, text, back, color, size, z=230):
        """A board on two posts, readable from the side that yaw points to."""
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        for k in (-1, 1):
            self.m.box((x - s * k * w * .38, y + c * k * w * .38, z / 2), (7, 7, z), "#7d8085")
        n = len(text)
        self.box((x, y, z), (8, w, n * size * 1.25 + 14), back, yaw=yaw)
        for i, line in enumerate(text):
            dz = (n - 1) / 2 * size * 1.25 - i * size * 1.25
            self.m.text(line, (x + c * 4.8, y + s * 4.8, z + dz), size, color, yaw=yaw)

    # ---- buildings ----
    def windows(self, cx, cy, w, d, floors, base=60, h=290, sides='xXyY', step=330, frame=FRAME):
        for side in sides:
            f = 1 if side.isupper() else -1
            along_y = side.lower() == 'x'
            length = d if along_y else w
            count = int((length - 160) // step)
            for fl in range(floors):
                z = base + h * fl + 150
                for i in range(count):
                    o = (i - (count - 1) / 2) * step
                    for ww, hh, out, col in ((178, 158, 3, frame), (154, 134, 5, GLASS)):
                        if along_y:
                            X = cx + f * (w / 2 + out)
                            p = [(X, cy + o - ww / 2, z - hh / 2), (X, cy + o + ww / 2, z - hh / 2), (X, cy + o + ww / 2, z + hh / 2), (X, cy + o - ww / 2, z + hh / 2)]
                            n = (f, 0, 0)
                        else:
                            Y = cy + f * (d / 2 + out)
                            p = [(cx + o - ww / 2, Y, z - hh / 2), (cx + o + ww / 2, Y, z - hh / 2), (cx + o + ww / 2, Y, z + hh / 2), (cx + o - ww / 2, Y, z + hh / 2)]
                            n = (0, f, 0)
                        self.m.quad(p, col, n)

    def block(self, cx, cy, w, d, floors, color, accent, number, balcony='y'):
        """A Limmattal apartment block: flat roof, balconies, satellite dishes, one Hausnummer."""
        h = floors * 290 + 90
        self.box((cx, cy, h / 2), (w, d, h), color, faces='xXyY')
        self.m.box((cx, cy, h + 12), (w + 50, d + 50, 34), CONCRETE)
        self.m.box((cx + w * .2, cy, h + 120), (300, 260, 190), CONCRETE)
        self.m.box((cx, cy, 25), (w + 8, d + 8, 50), CONCRETE, faces='xXyY')
        self.windows(cx, cy, w, d, floors)
        f = 1 if balcony == 'Y' else -1
        n = max(1, int(w // 950))
        for fl in range(1, floors):
            z = 60 + 290 * fl
            for i in range(n):
                x = cx + (i - (n - 1) / 2) * 950
                y = cy + f * (d / 2 + 65)
                self.m.box((x, y, z), (430, 130, 14), CONCRETE)
                self.m.box((x, cy + f * (d / 2 + 128), z + 55), (430, 6, 96), accent)
                if self.rng.random() < .3:
                    c = Vector((x + 150, cy + f * (d / 2 + 140), z + 125))
                    self.m.loft([[c + Vector((math.cos(a) * r, f * o, math.sin(a) * r)) for a in (i * math.pi / 4 for i in range(8))]
                                 for r, o in ((8, -6), (36, 8))], "#c4c4c0", smooth=False)
        door_y = cy + f * (d / 2)
        self.m.box((cx + 330, door_y + f * 3, 115), (130, 8, 230), DARK)
        self.m.box((cx + 330, door_y + f * 60, 245), (240, 130, 12), CONCRETE)
        self.m.text(str(number), (cx + 440, door_y + f * 2, 190), 50, DARK, yaw=90 * f)


def build():
    """The street itself (first result) and what stands around it as long as there is no island map (second)."""
    w = World()
    m = w.m
    far = Model("Backdrop")

    # ---- ground ----
    # Solid ground is at exactly 0 everywhere (see ADemoStreet), so nothing you can walk on may lie much
    # lower, or Hasan seems to float. A few millimetres are enough to keep the layers apart
    far.quad([(-60000, -60000, -1), (60000, -60000, -1), (60000, 60000, -1), (-60000, 60000, -1)], GRASS, (0, 0, 1))
    for i, (x, y) in enumerate(((-9000, -14000), (3000, 15000), (18000, -9000), (19000, 7000), (-11000, 9000))):
        far.quad([(x - 3500, y - 2500, -0.7), (x + 3500, y - 2500, -0.7), (x + 3500, y + 2500, -0.7), (x - 3500, y + 2500, -0.7)], FIELD if i % 2 else "#a39b55", (0, 0, 1))
    w.flat(-4000, 14000, -9800, 9800, -0.8, GRASS)
    x0, x1, y0, y1 = RX0 - HALF, RX1 + HALF, RY0 - HALF, RY1 + HALF
    pave = 220
    # pavement ring, then asphalt on top, as four strips each
    for g, z, col in ((pave, -0.5, PAVING), (0, 0, ASPHALT)):
        i = 2 * HALF + g
        for a in ((x0 - g, x0 + i, y0 - g, y1 + g), (x1 - i, x1 + g, y0 - g, y1 + g),
                  (x0 + i, x1 - i, y0 - g, y0 + i), (x0 + i, x1 - i, y1 - i, y1 + g)):
            w.flat(*a, z, col)
    # three ways out to the rest of the island (GATES in Tools/Map/regions.py)
    w.flat(GATE_X - HALF, GATE_X + HALF, y1, 9800, 0, ASPHALT)
    w.flat(GATE_X - HALF, GATE_X + HALF, -9800, y0, 0, ASPHALT)
    w.flat(x1, 14000, -HALF, HALF, 0, ASPHALT)
    for y in range(RY0 + 700, RY1 - 700, 600):
        if abs(y - 150) > 700:
            for x in (RX0, RX1):
                w.flat(x - 7, x + 7, y, y + 300, 1, LINE)
    for x in range(RX0 + 700, RX1 - 700, 600):
        for y in (RY0, RY1):
            w.flat(x, x + 300, y - 7, y + 7, 1, LINE)
    for k in range(7):  # yellow zebra in front of the garage
        w.flat(RX0 - 360 + k * 110, RX0 - 300 + k * 110, 700, 1100, 1.2, ZEBRA)

    # ---- Garage Bünzli AG (left of the start) ----
    w.flat(-1500, x0 - 0, -1500, 1000, -0.3, "#5b5a5a")
    gx, gy, gw, gd, gh = 350, 1750, 2100, 1300, 520
    front = gy - gd / 2
    # three walls and a roof, so the workshop is a real room
    w.box((gx, gy + gd / 2 - 15, gh / 2), (gw, 30, gh), PLASTER)
    for s in (-1, 1):
        w.box((gx + s * (gw / 2 - 15), gy, gh / 2), (30, gd - 60, gh), PLASTER)
    w.box((gx, gy, gh + 15), (gw + 80, gd + 80, 30), DARK)
    w.box((gx, front + 15, gh - 50), (gw, 30, 100), PLASTER)
    w.flat(gx - gw / 2, gx + gw / 2, front, gy + gd / 2, 0.5, "#77756f")
    # columns, one closed roller door, office front
    for x in (-1035, -370, 330, 1035):
        w.box((gx + x, front + 15, 210), (40, 34, 420), CONCRETE)
    w.box((gx - 702, front + 20, 210), (625, 12, 420), "#a9adaf")
    for k in range(7):
        m.box((gx - 702, front + 13, 40 + k * 56), (625, 4, 5), "#85898c")
    w.box((gx + 683, front + 15, 55), (665, 24, 110), CONCRETE)
    w.box((gx + 683, front + 15, 265), (665, 8, 310), GLASS)
    w.box((gx + 340, gy, 210), (20, gd - 40, 420), "#b9b2a3")
    # inside the open bay: a lift with a car on it, tool wall, tyres
    for s in (-1, 1):
        w.box((gx - 20 + s * 160, gy + 60, 150), (28, 34, 300), BLUE)
    w.parked.append((gx - 20, gy + 60, 90, "#c9a227", 120))
    w.box((gx - 20, gy + 590, 95), (560, 60, 12), WOOD)
    m.box((gx - 20, gy + 618, 210), (500, 6, 150), RED)
    for i in range(9):
        m.box((gx - 230 + i * 52, gy + 612, 215), (8, 6, 60 + (i * 37) % 60), "#c9ccd0")
    for x, n in ((gx - 1180, 4), (gx - 1250, 3), (gx + 290, 5)):
        for i in range(n):
            r = [[(x + 33 * f * math.cos(a), front - 60 + 33 * f * math.sin(a), 11 + i * 22 + g) for a in (k * math.pi / 5 for k in range(10))]
                 for f, g in ((.85, -11), (1, -5), (1, 5), (.85, 11))]
            m.loft(r, "#1c1c1f", smooth=False)
    # sign
    w.box((gx, front - 12, gh + 108), (1500, 26, 156), RED, solid=False)
    m.text("GARAGE BÜNZLI AG", (gx, front - 26, gh + 128), 112, WHITE, yaw=-90)
    m.text("Reparature nur mit Termin. Kei Usnahme.", (gx, front - 26, gh + 58), 40, WHITE, yaw=-90)
    w.sign(1080, 800, -90 - 35, 330, ["Hausordnung", "Motor laufen lassen verboten", "Lachen nur bis 18:00"], BLUE, WHITE, 19)

    # ---- apartment blocks ----
    for i, (cx, cy, ww, dd, fl, col, acc, bal) in enumerate((
            (3800, 3900, 1900, 1150, 6, "#c9bfa8", "#a4553b", 'y'), (7600, 3900, 2300, 1150, 8, "#b8b4ab", "#47678a", 'y'),
            (3800, -4100, 1900, 1150, 5, "#d1b98e", "#6b7a4a", 'Y'), (8000, -4100, 2300, 1150, 7, "#c4c0b8", "#a4553b", 'Y'),
            (400, -3300, 1900, 1100, 5, "#b9a58d", "#47678a", 'Y'), (400, -6500, 1900, 1100, 7, "#c7c3bb", "#8a7a3c", 'Y'),
            (300, 5200, 1900, 1100, 6, "#cbb7a0", "#5d6b78", 'y'), (3500, 7900, 2100, 1100, 6, "#bdb7aa", "#a4553b", 'y'),
            (8200, 7900, 2100, 1100, 9, "#c9c4bb", "#47678a", 'y'), (4200, -7900, 2300, 1100, 6, "#c6b9a2", "#6b7a4a", 'Y'),
            (9000, -7900, 2100, 1100, 5, "#b7b0a5", "#a4553b", 'Y'), (12000, 3500, 1500, 1700, 8, "#bcb8b0", "#8a7a3c", 'y'),
            (12000, -3000, 1500, 1700, 6, "#cdbf9f", "#47678a", 'y'))):
        w.block(cx, cy, ww, dd, fl, col, acc, 14 if i == 0 else 2 + 3 * i, bal)

    # ---- the middle: parking lot with a ramp, recycling point, kebab stand, park ----
    w.flat(2900, 9100, -1900, 1500, -0.35, "#55565a")
    w.flat(x0 + 2 * HALF, 2900, -500, 100, -0.35, "#55565a")
    for i in range(12):
        w.flat(4300 + i * 280, 4310 + i * 280, 950, 1480, 1, LINE)
    for i, col in ((0, "#2f5c86"), (2, "#d8d6cf"), (3, "#3d6b47"), (7, "#8c8f94"), (9, "#c77b28")):
        w.parked.append((4445 + i * 280, 1200, 90 if i % 2 else -90, col, 0))
    # wooden stunt ramp: definitely not approved by the Gemeinde
    w.box((6700, -900, 62), (900, 420, 16), WOOD, pitch=9.5)
    for s in (-1, 1):
        m.box((7080, -900 + s * 180, 62), (20, 20, 126), WOOD)
    w.box((7105, -900, 60), (30, 400, 118), WOOD)
    w.sign(5900, -560, 180, 330, ["Rampe betreten", "auf eigene Gefahr"], YELLOW, DARK, 28)
    # recycling point
    for i, col in enumerate((LEAF, "#8a5a30", WHITE, "#7d8085")):
        w.box((3300 + i * 190, 1330, 75), (150, 130, 150), col, taper=.85)
        m.box((3300 + i * 190, 1266, 118), (50, 6, 26), DARK)
    w.sign(3020, 1250, -90, 330, ["Entsorgung", "Mo bis Sa, 08:00 - 11:47", "Sonntag: Polizei"], BLUE, WHITE, 24)
    # kebab stand
    w.box((3300, -1500, 55), (300, 480, 110), RED)
    for y in (-1725, -1275):
        m.box((3300, y, 175), (280, 12, 130), WHITE)
    m.box((3430, -1500, 175), (12, 440, 130), WHITE)
    m.box((3270, -1500, 250), (400, 540, 18), YELLOW)
    m.text("LIMMAT KEBAB", (3069, -1500, 285), 52, RED, yaw=180)
    m.loft([[(3330 + r * math.cos(a), -1420 + r * math.sin(a), z) for a in (k * math.pi / 4 for k in range(8))] for z, r in ((125, 10), (140, 17), (195, 26), (212, 12))], "#8a5230")
    # yellow post box, bus stop
    w.box((1560, -760, 95), (45, 60, 90), YELLOW)
    m.box((1560, -760, 25), (12, 12, 50), DARK)
    w.box((1420, -1500, 125), (12, 460, 250), GLASS)
    m.box((1490, -1500, 255), (180, 500, 12), DARK)
    w.box((1470, -1500, 45), (45, 360, 8), WOOD)
    w.sign(1560, -1850, 0, 210, ["Schlieren", "Badenerstrasse"], WHITE, DARK, 25, z=280)

    # ---- trees and lamps ----
    for x, y in ((3000, 5200), (5700, 4700), (5700, 3300), (5800, -4600), (5900, -3500), (2900, -2400), (4600, -2500), (6200, -2600),
                 (7800, -2400), (9000, -2700), (3100, 2300), (4700, 2300), (6300, 2200), (7900, 2300), (9000, 1900), (-1100, -1900),
                 (-1700, 300), (-1800, 3300), (-1200, 7200), (1000, 7000), (-2500, -5000), (11200, 900), (12700, 700), (11700, -5300),
                 (12500, 6200), (6300, 8600), (6200, -8500), (1200, -8600), (-2500, 1500), (-2600, -1500)):
        w.tree(x, y, w.rng.uniform(.9, 1.45))
    for y in (-5000, -2600, 2400, 4800):
        w.lamp(x0 - 60, y, 0)
        w.lamp(x1 + 60, y, 180)
    for x in (3400, 5600, 7800):
        w.lamp(x, y0 - 60, 90)
        w.lamp(x, y1 + 60, -90)

    # ---- edge of the demo: noise barrier (very Swiss) ----
    bx0, bx1, by0, by1 = BOUNDS
    def barrier(xa, xb, ya, yb, model, solid):
        c, size = ((xa + xb) / 2, (ya + yb) / 2, 140), (max(xb - xa, 30), max(yb - ya, 30), 280)
        model.box(c, size, "#8b7d66")
        model.box((c[0], c[1], 288), (size[0] + 20, size[1] + 20, 16), "#5f5546")
        solid.append((c, size, 0, 0))
    open0, open1 = GATE_X - HALF - 50, GATE_X + HALF + 50
    for y in (by0, by1):
        barrier(bx0, open0, y, y, m, w.solid)
        barrier(open1, bx1, y, y, m, w.solid)
        barrier(open0, open1, y, y, far, w.closed)
    barrier(bx0, bx0, by0, by1, m, w.solid)
    barrier(bx1, bx1, by0, -HALF - 50, m, w.solid)
    barrier(bx1, bx1, HALF + 50, by1, m, w.solid)
    barrier(bx1, bx1, -HALF - 50, HALF + 50, far, w.closed)

    # ---- landmark: the old gas holder of the Schlieren gasworks, behind the noise barrier ----
    ox, oy, n = 17500, -900, 16
    circ = lambda r, z: [(ox + r * math.cos(2 * math.pi * i / n), oy + r * math.sin(2 * math.pi * i / n), z) for i in range(n)]
    far.loft([circ(1750, 0), circ(1750, 1500), circ(1250, 1720), circ(300, 1790)], "#8d6f5b", smooth=False, cap0=False)
    posts = circ(1950, 0)
    for i, (x, y, _) in enumerate(posts):
        nx, ny, _ = posts[(i + 1) % n]
        far.beam((x, y, 0), (x, y, 2900), 60, 60, "#4d5a57", up=(0, 1, 0))
        for z in (1000, 1950, 2880):
            far.beam((x, y, z), (nx, ny, z), 34, 34, "#4d5a57")

    # ---- the valley: green hills left and right, a hill with a tower, the Alps far away ----
    def ridge(points, z_floor, color, depth, cap=None):
        for (xa, ya, za), (xb, yb, zb) in zip(points, points[1:]):
            a, b = Vector((xa, ya, 0)), Vector((xb, yb, 0))
            inward = Vector((5000, 0, 0)) - (a + b) / 2
            ia, ib = (Vector((5000, 0, 0)) - a).normalized() * depth, (Vector((5000, 0, 0)) - b).normalized() * depth
            far.quad([a + ia + Vector((0, 0, z_floor)), b + ib + Vector((0, 0, z_floor)), b + Vector((0, 0, zb)), a + Vector((0, 0, za))], color, inward + Vector((0, 0, 1)))
            if cap:
                ka, kb = w.rng.uniform(.55, .75), w.rng.uniform(.55, .75)
                far.quad([a + ia * (1 - ka) * .9 + Vector((0, 0, za * ka + 400)), b + ib * (1 - kb) * .9 + Vector((0, 0, zb * kb + 400)),
                        b + Vector((0, 0, zb + 60)), a + Vector((0, 0, za + 60))], cap, inward + Vector((0, 0, 1)))

    def circle(r, lo, hi, n, a0=0, a1=360):
        pts = [(5000 + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)), r * math.sin(math.radians(a0 + (a1 - a0) * i / n)), w.rng.uniform(lo, hi)) for i in range(n + 1)]
        if a1 - a0 == 360:
            pts[-1] = pts[0]
        else:  # open chains run out behind the hills
            pts[0], pts[-1] = (*pts[0][:2], 300), (*pts[-1][:2], 300)
        return pts
    ridge(circle(36000, 2600, 4600, 26), -100, "#57733f", 9000)
    ridge(circle(48000, 4800, 7600, 22), -100, "#5f7a58", 9000)
    ridge(circle(58000, 9000, 16500, 30, -70, 80), -100, "#7d8ea3", 9000, cap="#e8edf2")
    tx, ty = 5000 + 36000 * math.cos(math.radians(24)), 36000 * math.sin(math.radians(24))
    far.beam((tx, ty, 3000), (tx, ty, 8200), 160, 160, "#c9c4bb", up=(0, 1, 0))
    far.box((tx, ty, 6400), (420, 420, 260), RED)
    return w, far
