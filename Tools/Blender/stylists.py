"""Where Hasan gets clothes ("Modehaus Zwirn") and where they come off his head ("Coiffeur Chopf ab").
Origin = the middle on the ground, +X = out through the door, to the road. Centimetres. Walls, door and window are where the ones of laedeli.py are,
so the game uses the same invisible walls and the same glass door. There is no back room.
"""
import math
import random

from hall import board
from laedeli import BACK, DOOR_HIGH, DOOR_LOW, DOOR_UP, FRONT, HALF_Y, HIGH, PANE, THICK
from lowpoly import Model, tube_ring

WHITE, DARK, STEEL, BLACK, CONCRETE, LAMP = "#efece4", "#2a2b30", "#85898c", "#17181b", "#9b978f", "#f6f1e2"
WOOD, WOOD2, PINK, GOLD, MIRROR = "#a47c52", "#7c5a39", "#d8428e", "#c79b3d", "#a9bcc6"
RED, YELLOW, BLUE, GREEN, PAPER, SKIN = "#b3271e", "#e2b71c", "#2f5f9c", "#3f7a4a", "#e6dfcc", "#d8c5ae"
CLOTH = ["#34373f", "#27405f", "#6b2f2f", "#b5af9f", "#157f86", "#8fb2da", "#ee6a1a", "#c8954c", "#3f5a3c", "#d6a53a", "#7c4a8c", "#e6e2d8"]


def shell(m, outside, inside, floor, skirting, roof, ceiling):
    """Four walls with a door and a window, the floor and the roof"""
    b, f, h, up, t = BACK, FRONT, HALF_Y, HIGH, THICK
    m.quad([(b, -h, 2), (f + t, -h, 2), (f + t, h, 2), (b, h, 2)], floor, (0, 0, 1))
    m.quad([(b, -h, up), (f, -h, up), (f, h, up), (b, h, up)], ceiling, (0, 0, -1))
    m.box((f + 70, (DOOR_LOW + DOOR_HIGH) / 2, -3), (112, 216, 12), CONCRETE)          # the doorstep reaches below the ground
    m.box((f - 48, (DOOR_LOW + DOOR_HIGH) / 2, 2.6), (72, 128, 1.4), DARK)
    for a, c, n in (((b, -h), (f, -h), (0, 1)), ((b, h), (f, h), (0, -1)), ((b, -h), (b, h), (1, 0))):
        m.quad([(*a, 0), (*c, 0), (*c, up), (*a, up)], inside, (*n, 0))
        u, v = n[0] * .6, n[1] * .6
        m.quad([(a[0] + u, a[1] + v, 0), (c[0] + u, c[1] + v, 0), (c[0] + u, c[1] + v, 12), (a[0] + u, a[1] + v, 12)], skirting, (*n, 0))
    ox, oy, bx, top = f + t, h + t, b - t, up + 34
    for s in (-1, 1):
        m.quad([(bx, s * oy, -30), (ox, s * oy, -30), (ox, s * oy, top), (bx, s * oy, top)], outside, (0, s, 0))
    m.quad([(bx, -oy, -30), (bx, oy, -30), (bx, oy, top), (bx, -oy, top)], outside, (-1, 0, 0))
    m.box(((bx + ox) / 2 + 10, 0, top + 9), (ox - bx + 90, 2 * oy + 50, 18), roof)
    mid = f + t / 2

    def pier(y0, y1, z0=0, z1=top):
        low = -30 if z0 == 0 else z0
        m.box((mid, (y0 + y1) / 2, (low + z1) / 2), (t, y1 - y0, z1 - low), outside)
        m.box((f - .3, (y0 + y1) / 2, (z0 + min(z1, up)) / 2), (1, y1 - y0, min(z1, up) - z0), inside)
    pier(-oy, DOOR_LOW)
    pier(DOOR_HIGH, DOOR_HIGH + 24)
    pier(DOOR_LOW, DOOR_HIGH, DOOR_UP, top)
    pier(DOOR_HIGH + 24, 170, 0, 40)
    pier(DOOR_HIGH + 24, 170, DOOR_UP + 14, top)
    pier(170, oy)
    for y in (DOOR_HIGH + 27, 167):
        m.box((mid, y, (40 + DOOR_UP + 14) / 2), (9, 6, DOOR_UP - 26), DARK)
    for z in (43, DOOR_UP + 11):
        m.box((mid, 22, z), (9, 292, 6), DARK)
    for n in (-1, 1):
        m.quad([(mid + n * .4, DOOR_HIGH + 27, 43), (mid + n * .4, 167, 43), (mid + n * .4, 167, DOOR_UP + 11), (mid + n * .4, DOOR_HIGH + 27, DOOR_UP + 11)], PANE, (n, 0, 0))
    for y in (DOOR_LOW + 2, DOOR_HIGH - 2):
        m.box((mid, y, DOOR_UP / 2), (t + 2, 4, DOOR_UP), STEEL)
    m.box((f - 9, (DOOR_LOW + DOOR_HIGH) / 2 + 68, DOOR_UP + 8), (14, 290, 18), STEEL)
    return ox, oy, up


def lamps(m, places, color=BLACK):
    for x, y in places:
        m.beam((x, y, HIGH), (x, y, HIGH - 34), 1.4, 1.4, color)
        m.loft([tube_ring((x, y, HIGH - z), (0, 0, 1), r, r, 14) for z, r in ((32, 5), (36, 9), (50, 17))], color, smooth=False, cap1=False)
        m.quad(tube_ring((x, y, HIGH - 49), (0, 0, -1), 15, 15, 14), LAMP, (0, 0, -1))


def hanging(m, x, y, z, color, rng, turn=0.0, long=68):
    """Something on a hanger. turn 0: one sees it from +-Y, as it hangs on a rail along Y"""
    c, s = math.cos(turn), math.sin(turn)

    def at(across, up, thick):
        return (x + across * c - thick * s, y + across * s + thick * c, z + up)
    w = rng.uniform(19, 23)
    shape = [(-4, -6), (-w, -13), (-w - 7, -44), (-w - 1, -46), (-w + 4, -28), (-w + 4, -long), (w - 4, -long), (w - 4, -28), (w + 1, -46), (w + 7, -44), (w, -13), (4, -6)]
    front, back = [at(a, u, 1.8) for a, u in shape], [at(a, u, -1.8) for a, u in shape]
    m.loft([back, front], color, smooth=False)
    m.beam(at(0, -7, 0), at(0, 1, 0), .5, .5, STEEL)


def rail(m, x0, x1, y, high, rng, posts=True):
    """A rail along X full of clothes"""
    m.beam((x0, y, high), (x1, y, high), 2.4, 2.4, STEEL)
    if posts:
        for x in (x0 + 2, x1 - 2):
            m.box((x, y, high / 2), (3, 3, high), STEEL)
            m.box((x, y, 4), (5, 46, 4), STEEL)
    x = x0 + 9
    while x < x1 - 8:
        color = rng.choice(CLOTH)
        for _ in range(rng.randint(2, 5)):
            if x > x1 - 8:
                break
            hanging(m, x, y, high, color, rng, math.pi / 2 + rng.uniform(-.12, .12), rng.choice((64, 68, 72)))
            x += rng.uniform(5.2, 7.5)
        x += rng.uniform(1, 5)


def shoe_pair(m, x, y, z, color, sole):
    """On a shelf at the back wall, toes to the room"""
    for s in (-5.2, 5.2):
        m.rbox((x + 1, y + s, z + 1.2), (27, 8.4, 2.4), sole, 1)
        m.rbox((x + 3, y + s, z + 4.6), (21, 7.4, 5), color, 2.2)
        m.rbox((x - 5, y + s, z + 7.4), (12, 7, 9), color, 2.2)


def dummy(m, x, y, z, top, trousers, turn):
    """A dummy without a head. The owner says it's art"""
    c, s = math.cos(turn), math.sin(turn)

    def ring(cx, cy, h, rx, ry, n=12):
        return [(x + (cx + rx * math.cos(a)) * c - (cy + ry * math.sin(a)) * s, y + (cx + rx * math.cos(a)) * s + (cy + ry * math.sin(a)) * c, z + h) for a in (2 * math.pi * i / n for i in range(n))]
    m.loft([ring(0, 0, h, a, b) for h, a, b in ((0, 17, 17), (2.5, 17, 17), (3, 3, 3))], STEEL, smooth=False)
    m.beam((x, y, z), (x, y, z + 60), 2.4, 2.4, STEEL)
    for k in (-1, 1):
        m.loft([ring(0, k * 8.5, h, a, a * .92) for h, a in ((8, 7.5), (30, 7.2), (48, 8.0), (84, 9.6))], trousers)
    m.loft([ring(0, 0, h, a, b) for h, a, b in ((78, 13, 18.5), (96, 11.5, 17), (120, 14, 20.5), (134, 11.5, 20), (142, 7, 11), (146, 5.4, 6))], top)
    for k in (-1, 1):
        m.loft([ring(a, k * w, h, r, r) for a, w, h, r in ((0, 18, 138, 6.5), (0, 24, 128, 6.2), (1, 27, 108, 5.2), (6, 27, 88, 4.4))], top)
    m.loft([ring(0, 0, h, r, r) for h, r in ((145, 5.2), (153, 4.8), (154, 3))], SKIN)


def framed_mirror(m, y, wide, low, high, frame, x=BACK):
    """On the back wall. It does not reflect: while Hasan looks into it, the picture on the screen is what he sees"""
    m.box((x + 3, y, (low + high) / 2), (6, wide + 14, high - low + 14), frame)
    m.quad([(x + 6.2, y - wide / 2, low), (x + 6.2, y + wide / 2, low), (x + 6.2, y + wide / 2, high), (x + 6.2, y - wide / 2, high)], MIRROR, (1, 0, 0))
    for k in range(3):              # a shine across the glass
        a = y - wide * .3 + k * wide * .13
        m.quad([(x + 6.4, a, low + 8), (x + 6.4, a + wide * .05, low + 8), (x + 6.4, a + wide * .30, high - 8), (x + 6.4, a + wide * .25, high - 8)], "#bccdd6", (1, 0, 0))


def clothes():
    m = Model("ClothesShop")
    rng = random.Random(1991)
    h = HALF_Y
    ox, oy, up = shell(m, "#3b3f47", "#e2dcd0", "#8d6d4b", "#5b4531", "#26282c", "#d8d4ca")
    for i in range(12):             # boards
        x = BACK + i * 57.5
        m.quad([(x, -h, 2.2), (x + 1.2, -h, 2.2), (x + 1.2, h, 2.2), (x, h, 2.2)], "#6d5236", (0, 0, 1))
    # ---- outside: gold on dark, like an expensive shop ----
    m.box((ox + 5, 0, up - 8), (12, 2 * h - 30, 58), "#1d1f23")
    m.text("MODEHAUS ZWIRN", (ox + 12, 0, up - 3), 40, GOLD)
    m.text("Herren, Damen, Lehrlinge", (ox + 12, 0, up - 28), 13, WHITE)
    for y in (-380, 380):
        m.box((ox + 12, y, 172), (16, 10, 26), BLACK)
        m.box((ox + 12, y, 172), (12, 12, 18), LAMP)
    board(m, (ox + 1, 310, 128), 0, ["TOTAL-", "AUSVERKAUF", "seit 1987"], 15, RED, WHITE)
    # ---- the window: two people without a head ----
    m.box((FRONT - 38, 22, 20), (72, 288, 40), "#5b4531")
    dummy(m, FRONT - 36, -48, 40, "#157f86", "#1c1d24", 0.25)
    dummy(m, FRONT - 36, 82, 40, "#8fb2da", "#6a4526", -0.2)
    m.rbox((FRONT - 26, 20, 47), (30, 24, 13), GOLD, 2)
    # ---- rails along both sides, one in the middle ----
    rail(m, -190, 110, h - 32, 172, rng)
    rail(m, -350, 170, -h + 32, 172, rng)
    m.box((-90, -h + 14, 200), (540, 28, 3), WOOD2)
    for i in range(9):              # boxes above it
        w = rng.uniform(30, 48)
        m.box((-330 + i * 58, -h + 15, 201.5 + 11), (w, 24, 22), rng.choice((PAPER, "#c9bfa8", "#3b3f47", "#8c3a34")))
    rail(m, -120, 90, -120, 142, rng)
    m.box((-20, 70, 36), (170, 84, 68), WOOD2)
    m.box((-20, 70, 72), (184, 98, 5), WOOD)
    for i in range(5):              # folded, by somebody with too much time
        for k in range(2):
            for j in range(rng.randint(2, 5)):
                m.rbox((-90 + i * 35, 48 + k * 44, 77 + j * 5.4), (28, 34, 5), rng.choice(CLOTH), 1.6)
    # ---- shoes and hats at the back ----
    soles = [("#d9d5ca", "#bdb8ab"), ("#1d1e22", "#e3e1da"), ("#7a4f2a", "#2a2320"), ("#24478f", "#ece9df"), ("#e8e6e0", "#4a1f63"), ("#232019", "#14120f"), ("#4c8f3a", "#a8703a"), ("#d8a92c", "#f4efe0")]
    for r, z in enumerate((40, 78, 116, 154)):
        m.box((BACK + 17, -150, z - 1.5), (34, 330, 3), WOOD)
        for i in range(8):
            shoe_pair(m, BACK + 18, -290 + i * 40, z, *soles[(i * 3 + r) % 8])
    m.text("SCHUEH", (BACK + 1, -150, 196), 20, "#5b4531")
    for i, (color, wide) in enumerate((("#20386b", 11), ("#b3262c", 10), ("#666b3e", 14), ("#7d5733", 18), ("#17171a", 10))):
        x, y = 200, -250 + i * 0
        a = i * 1.25
        px, py, z = 60 + 24 * math.cos(a), -235 + 24 * math.sin(a), 118 + i * 14
        m.beam((60, -235, z), (px, py, z), 1.6, 1.6, STEEL)
        m.loft([tube_ring((px, py, z + q), (0, 0, 1), r, r, 14) for q, r in ((0, wide), (1.4, wide), (2, 10), (9, 9), (13, 5))], color)
    m.box((60, -235, 95), (4, 4, 190), STEEL)
    m.loft([tube_ring((60, -235, z), (0, 0, 1), r, r, 16) for z, r in ((2, 24), (5, 24), (6, 4))], STEEL, smooth=False)
    # ---- the mirror and two cabins with a curtain ----
    framed_mirror(m, 200, 120, 14, 226, GOLD)
    m.box((-168, 200, 4), (150, 150, 5), "#8c2f3c")
    for i, y in enumerate((330,)):
        m.box((BACK + 50, y - 38, 105), (100, 4, 210), WOOD2)
        m.beam((BACK + 100, y - 38, 208), (BACK + 100, h, 208), 2.4, 2.4, STEEL)
        fold = [(BACK + 100 + 3 * math.sin(k * 1.9), y - 34 + k * 5.2) for k in range(18)]
        m.loft([[(a, b, z) for a, b in fold] + [(a - 1.2, b, z) for a, b in reversed(fold)] for z in (14, 206)], "#8c2f3c", smooth=False)
    board(m, (BACK + 104, 360, 226), 0, ["KABINE. Bitte nicht wohnen."], 7, WHITE)
    # ---- the counter, beside the door ----
    m.box((165, 352, 47), (64, 150, 90), "#5b4531")
    m.box((165, 352, 95), (74, 160, 6), WOOD)
    m.box((165, 312, 104), (34, 38, 12), DARK)
    m.box((150, 312, 118), (3, 30, 20), DARK)
    m.rbox((172, 392, 102), (30, 40, 8), WHITE, 2)
    for i, color in enumerate((BLACK, PINK, "#d98a1e")):          # glasses on a stand
        z = 106 + i * 9
        for s in (-4, 4):
            m.box((136, 366 + s, z), (1, 6.4, 4.4), color)
        m.box((138, 366, z + 1.4), (1, 16, 1), color)
    m.box((139, 366, 114), (2, 3, 34), STEEL)
    board(m, (127, 400, 60), 180, ["Umtausch", "nur mit Quittung", "und Demut."], 7, WHITE)
    lamps(m, ((-300, 200), (-300, -150), (-40, 60), (-40, -230), (170, -40), (150, 330)))
    board(m, (120, h - 1.2, 226), -90, ["Schwarz macht schlank.", "Wir haben viel Schwarz."], 11, "#1d1f23", GOLD, wide=250)
    return m


def chair(m, x, y):
    """Looks to -X, to the mirror. The seat is 45 high"""
    m.loft([tube_ring((x, y, z), (0, 0, 1), r, r, 20) for z, r in ((2, 30), (6, 30), (8, 9), (30, 9))], STEEL, smooth=False)
    m.rbox((x, y, 37), (52, 50, 14), "#7c1f22", 5)
    m.rbox((x + 29, y, 72), (12, 48, 62), "#7c1f22", 5)
    m.rbox((x + 33, y, 112), (9, 26, 16), "#7c1f22", 4)
    for s in (-1, 1):
        m.rbox((x + 2, y + s * 29, 58), (42, 7, 6), BLACK, 2)
        m.box((x + 14, y + s * 29, 46), (4, 4, 22), STEEL)
    m.beam((x - 26, y, 30), (x - 46, y, 12), 4, 26, STEEL)
    m.box((x - 48, y, 11), (14, 34, 3), STEEL)


def barber():
    m = Model("BarberShop")
    rng = random.Random(77)
    h = HALF_Y
    ox, oy, up = shell(m, "#7f9a94", "#e4e1d6", "#e6e2d8", BLACK, "#3a3d40", "#d9d6cd")
    for i in range(9):              # black and white
        for k in range(11):
            if (i + k) % 2:
                x, y = BACK + i * 78, -h + k * 80
                m.quad([(x, y, 2.3), (min(x + 78, FRONT), y, 2.3), (min(x + 78, FRONT), y + 80, 2.3), (x, y + 80, 2.3)], "#26272b", (0, 0, 1))
    for y0, y1, n, along in ((-h, h, (1, 0, 0), "y"),):
        m.box((BACK + .8, 0, 66), (1.4, 2 * h, 108), "#2d5a57")
        m.box((BACK + 1.6, 0, 122), (3, 2 * h, 4), GOLD)
    # ---- outside: the pole, and a sign one has to read twice ----
    m.box((ox + 5, 0, up - 8), (12, 2 * h - 30, 58), "#f0ede4")
    m.text("COIFFEUR CHOPF AB", (ox + 12, 0, up - 3), 37, "#7c1f22")
    m.text("Schnitt ab 25.-   Trost gratis", (ox + 12, 0, up - 28), 13, DARK)
    px, py = ox + 22, 215
    m.box((ox + 8, py, 196), (20, 5, 5), STEEL)
    m.box((ox + 8, py, 124), (20, 5, 5), STEEL)
    for z0, z1, r in ((118, 126, 12), (194, 202, 12)):
        m.loft([tube_ring((px, py, z), (0, 0, 1), q, q, 16) for z, q in ((z0, r * .7), ((z0 + z1) / 2, r), (z1, r * .7))], STEEL)
    n = 24
    m.loft([[(px + 9 * math.cos(2 * math.pi * i / n + k * .52), py + 9 * math.sin(2 * math.pi * i / n + k * .52), 126 + k * 5.7) for i in range(n)] for k in range(13)],
           lambda r, s: (RED, WHITE, BLUE, WHITE)[s // 3 % 4], smooth=False)
    board(m, (ox + 1, 330, 150), 0, ["Lehrlinge üben", "am Dienstag.", "Heute: Dienstag"], 11, WHITE)
    # ---- two places in front of two mirrors ----
    for y in (200, -40):
        framed_mirror(m, y, 104, 104, 214, WOOD2)
        m.box((BACK + 21, y, 92), (42, 128, 5), WOOD)
        m.box((BACK + 20, y, 84), (38, 120, 12), "#dfe3e4")
        for i in range(12):
            c, r, z = rng.choice((RED, YELLOW, BLUE, GREEN, WHITE, PINK, "#157f86")), rng.uniform(2.6, 4.4), rng.uniform(11, 22)
            side = -1 if i % 2 else 1
            bx, by = BACK + rng.uniform(12, 36), y + side * rng.uniform(24, 58)
            m.loft([tube_ring((bx, by, 94.5 + q), (0, 0, 1), a, a, 10) for q, a in ((0, r), (z * .75, r), (z * .85, r * .4), (z, r * .4))], c, smooth=False)
        chair(m, BACK + 150, y)
        for s in (-1, 1):
            m.box((BACK + 5, y + s * 62, 160), (8, 6, 60), LAMP)
    for i in range(46):             # what is left of the customers before
        a, r = rng.uniform(0, 6.3), rng.uniform(34, 84)
        x, y = BACK + 160 + r * math.cos(a) * .8, rng.choice((200, -40)) + r * math.sin(a)
        d, w = rng.uniform(0, 3.1), rng.uniform(3, 8)
        m.quad([(x - w * math.cos(d), y - w * math.sin(d), 2.7), (x + 1.4 * math.sin(d), y - 1.4 * math.cos(d), 2.8), (x + w * math.cos(d), y + w * math.sin(d), 2.7), (x - 1.4 * math.sin(d), y + 1.4 * math.cos(d), 2.8)], rng.choice(("#4a3424", "#1d1a18", "#a57a42", "#8a8580")), (0, 0, 1))
    m.beam((-330, 330, 3), (-300, 398, 128), 3, 3, WOOD)            # a broom against it
    m.box((-331, 326, 7), (12, 38, 9), "#b58d5c", yaw=20)
    # ---- waiting: a bench, magazines from another century ----
    m.rbox((-20, -h + 36, 42), (290, 56, 14), "#7c1f22", 5)
    m.rbox((-20, -h + 9, 74), (290, 12, 50), "#7c1f22", 5)
    for x in (-150, -20, 110):
        m.box((x, -h + 36, 18), (6, 46, 36), STEEL)
    m.box((10, -300, 38), (110, 54, 4), WOOD)
    for x in (-36, 56):
        for y in (-320, -280):
            m.box((x, y, 19), (4, 4, 36), DARK)
    for i in range(7):
        m.box((-30 + i * 14, -300 + (i % 3) * 7 - 7, 40.6 + i * .5), (21, 28, .8), rng.choice((RED, YELLOW, BLUE, WHITE, PINK)), yaw=rng.uniform(-30, 30))
    # ---- the counter ----
    m.box((165, 352, 47), (64, 150, 90), "#2d5a57")
    m.box((165, 352, 95), (74, 160, 6), WOOD)
    m.box((165, 312, 104), (34, 38, 12), DARK)
    m.box((150, 312, 118), (3, 30, 20), DARK)
    for i in range(6):
        m.loft([tube_ring((172, 352 + i * 12, 98 + q), (0, 0, 1), r, r, 10) for q, r in ((0, 4), (14, 4), (16, 2), (20, 2))], (PINK, "#157f86", GREEN, YELLOW, BLACK, RED)[i], smooth=False)
    # ---- on the walls: haircuts that nobody has ever had ----
    for i, (color, name) in enumerate((("#a57a42", "Modell Dieter"), ("#1d1a18", "Modell Mallorca"), ("#8a2f1c", "Modell Migros-Kasse".replace("Migros-Kasse", "Kasse 4")), ("#8a8580", "Modell Papa"))):
        x = -150 + i * 88
        m.box((x, -h + 2, 178), (66, 3, 88), WHITE)
        m.rbox((x, -h + 5, 172), (24, 3, 34), SKIN, 3)
        m.rbox((x, -h + 6, 190), (30 + i * 3, 4, 14 + 4 * (i % 2)), color, 4)
        for s in (-1, 1):
            m.box((x + s * 5, -h + 7.4, 176), (3, 1, 2), BLACK)
            if i % 2 == 0:
                m.box((x + s * (14 + i), -h + 6, 168), (5, 3, 34), color)
        m.box((x, -h + 7.4, 162), (9, 1, 1.6), RED if i != 1 else BLACK)
        m.text(name, (x, -h + 4, 141), 6.2, DARK, yaw=90)
    board(m, (-40, h - 1.2, 190), -90, ["1  Schnitt", "2  Farb", "3  Bart", "4  Zuelose  +10.-"], 13, "#1d1f23", WHITE, wide=230)
    m.loft([tube_ring((-250, h - z, 200), (0, -1, 0), 24, 24, 24) for z in (.5, 5)], WHITE, smooth=False)
    m.box((-250, h - 5.6, 206), (2, .8, 14), DARK)
    m.box((-243, h - 5.6, 200), (16, .8, 2), DARK)
    lamps(m, ((-250, 200), (-250, -40), (-20, -250), (40, 60), (165, 330)), "#2d5a57")
    return m


def build_all():
    return [clothes(), barber()]
