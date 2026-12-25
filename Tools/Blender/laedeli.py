"""The village shop, open day and night: one room with a counter, and a small one behind it with the safe.
Origin = its middle on the ground, +X = out through the door, to the road. Centimetres. Needs a flat place of 11 x 12 m.

Parts: the shop, the glass door that slides aside, the door of the safe and its dial, and the bag for what is in it.
The numbers here are the same as in Laedeli.cpp, but there +Y is right.
"""
import math
import random

from hall import board
from lowpoly import Model, tube_ring

BACK, FRONT, HALF_Y, HIGH, THICK = -400, 290, 440, 290, 16        # inside
DIVIDE = -170                                                     # the wall to the back room, seen from the shop
OFFICE_LOW, OFFICE_HIGH = 310, 400                                # the way through it, behind the counter
DOOR_LOW, DOOR_HIGH, DOOR_UP = -290, -150, 222
COUNTER_Y, COUNTER_LOW, COUNTER_LAST = 230, -60, FRONT            # its middle, and from where to where along X
SAFE = (-362, 360, 0)                                             # middle of the safe, its door looks to +X

FLOOR, FLOOR2, WALL, OUTSIDE, CEILING, WOOD, WOOD2 = "#b9b3a4", "#a7a192", "#ddd8c8", "#d8c9a8", "#d3d0c6", "#8a6844", "#6d5033"
# PANE is the colour that AutoModels::Build makes see-through
WHITE, DARK, STEEL, PANE, RED, YELLOW, GREEN, BLUE = "#efece4", "#2a2b30", "#85898c", "#1c2a33", "#b3271e", "#e2b71c", "#3f7a4a", "#2f6fa8"
LAMP, FRIDGE, BLACK, ROOF, CONCRETE, PAPER = "#f2efe0", "#dfe3e4", "#191a1d", "#5c3f35", "#9b978f", "#e6dfcc"
GOODS = ["#b3271e", "#e2b71c", "#2f6fa8", "#3f7a4a", "#efece4", "#d77a2b", "#7c4a8c", "#6d5033", "#c9566f", "#4aa0a8"]


def goods(m, rng, x0, x1, y0, y1, z, along="x", face=1, deep=16):
    """Things in a row on a shelf. face: to which side they look"""
    a, end = (x0, x1) if along == "x" else (y0, y1)
    while a < end - 6:
        wide, high = rng.choice((7, 9, 12, 15)), rng.uniform(11, 25)
        count, color = rng.randint(2, 4), rng.choice(GOODS)
        for _ in range(count):
            if a + wide > end or rng.random() < .07:
                break
            mid = a + wide / 2
            if rng.random() < .3 and wide < 10:
                p = (mid, (y0 + y1) / 2) if along == "x" else ((x0 + x1) / 2, mid)
                m.loft([tube_ring((*p, z + h), (0, 0, 1), r, r, 8) for h, r in ((0, wide * .42), (high * .66, wide * .42), (high * .8, wide * .18), (high, wide * .18))], color, smooth=False)
            else:
                c = (mid, (y0 + y1) / 2, z + high / 2) if along == "x" else ((x0 + x1) / 2, mid, z + high / 2)
                m.box(c, (wide - .8, deep, high) if along == "x" else (deep, wide - .8, high), color)
                f = deep / 2 + .2                                                # a label
                q = (mid, c[1] + face * f, z + high * .58) if along == "x" else (c[0] + face * f, mid, z + high * .58)
                m.box(q, (wide * .6, .4, high * .3) if along == "x" else (.4, wide * .6, high * .3), WHITE if color != WHITE else RED)
            a += wide
        a += rng.uniform(1, 4)


# What the shop of the petrol station has instead: name, the sign and what is below it, colours of the sign, the letters and the counter, signs outside
STYLES = {
    "Laedeli": dict(sign=("LÄDELI 24", 60, 54), below=("Immer offen. Leider.", -290, 17), back=GREEN, ink=YELLOW, outside="#d8c9a8", roof="#5c3f35", counter=(WOOD, WOOD2, "#7b5c3b"), floor=(FLOOR, FLOOR2), seed=8953,
                    boards=(["Gipfeli 2.-", "von gestern", "2.-"], ["HÜT:", "Lotto-Jackpot", "CHF 38 Mio.", "(du nöd)"], ["Nur 2 Lehrlinge", "gleichzeitig!"])),
    "StationShop": dict(sign=("SPRITZLI SHOP", 30, 46), below=("Tanke. Trinke. Bereue.", -300, 15), back="#e0641e", ink=WHITE, outside="#e4e2dc", roof="#3a3c42", counter=("#c9ccce", "#e0641e", "#a9aeb2"), floor=("#c4c6c8", "#a3a7ab"), seed=4711,
                        boards=(["Hot Dog 7.-", "(warm: 7.50)"], ["AKTION", "Schiibewasser", "+ Energy", "12.-"], ["Rauche verbote!", "Au für dich."]))}


def shop(kind="Laedeli"):
    m = Model(kind)
    style = STYLES[kind]
    rng = random.Random(style["seed"])
    OUTSIDE, ROOF, (FLOOR, FLOOR2), (COUNTER, COUNTER2, COUNTER3) = style["outside"], style["roof"], style["floor"], style["counter"]
    b, f, h, up, t = BACK, FRONT, HALF_Y, HIGH, THICK

    # ---- floor: tiles ----
    m.quad([(b, -h, 2), (f + t, -h, 2), (f + t, h, 2), (b, h, 2)], FLOOR, (0, 0, 1))
    for i in range(6):
        for k in range(11):
            if (i + k) % 2:
                x, y = DIVIDE + i * 77, -h + k * 80
                m.quad([(x, y, 2.3), (x + 76, y, 2.3), (x + 76, y + 79, 2.3), (x, y + 79, 2.3)], FLOOR2, (0, 0, 1))
    m.box((f + 70, (DOOR_LOW + DOOR_HIGH) / 2, 1), (110, 210, 3), CONCRETE)
    m.box((f - 48, (DOOR_LOW + DOOR_HIGH) / 2, 2.6), (72, 128, 1.4), DARK)       # a mat
    m.quad([(b, -h, up), (f, -h, up), (f, h, up), (b, h, up)], CEILING, (0, 0, -1))

    # ---- walls: inside and outside ----
    def wall(a, c, n, low=0, high=up, color=WALL, strip=True):
        m.quad([(*a, low), (*c, low), (*c, high), (*a, high)], color, (*n, 0))
        if strip and low == 0:
            u, v = n[0] * .6, n[1] * .6
            m.quad([(a[0] + u, a[1] + v, 0), (c[0] + u, c[1] + v, 0), (c[0] + u, c[1] + v, 11), (a[0] + u, a[1] + v, 11)], WOOD2, (*n, 0))
    wall((b, -h), (f, -h), (0, 1))
    wall((b, h), (f, h), (0, -1))
    wall((b, -h), (b, h), (1, 0))
    m.box((DIVIDE - 7, (-h + OFFICE_LOW) / 2, up / 2), (14, OFFICE_LOW + h, up), WALL, faces="xXY")
    m.box((DIVIDE - 7, (OFFICE_HIGH + h) / 2, up / 2), (14, h - OFFICE_HIGH, up), WALL, faces="xXy")
    m.box((DIVIDE - 7, (OFFICE_LOW + OFFICE_HIGH) / 2, (212 + up) / 2), (14, OFFICE_HIGH - OFFICE_LOW, up - 212), WALL, faces="xXz")
    for y in (OFFICE_LOW + 3, OFFICE_HIGH - 3):
        m.box((DIVIDE - 7, y, 106), (18, 6, 212), WOOD2)
    m.box((DIVIDE - 7, (OFFICE_LOW + OFFICE_HIGH) / 2, 212), (18, OFFICE_HIGH - OFFICE_LOW, 6), WOOD2)
    for i in range(9):                                                           # strips of plastic instead of a door
        m.box((DIVIDE - 7, OFFICE_LOW + 10 + i * 8.8, 186), (1, 7, 46), [RED, YELLOW, GREEN][i % 3])
    board(m, (DIVIDE + 1, OFFICE_LOW - 52, 172), 0, ["PRIVAT", "Hier ist nichts.", "Auch kein Tresor."], 7.5, WHITE)

    ox, oy, bx, top = f + t, h + t, b - t, up + 34
    m.quad([(bx, -oy, 0), (ox, -oy, 0), (ox, -oy, top), (bx, -oy, top)], OUTSIDE, (0, -1, 0))
    m.quad([(bx, oy, 0), (ox, oy, 0), (ox, oy, top), (bx, oy, top)], OUTSIDE, (0, 1, 0))
    m.quad([(bx, -oy, 0), (bx, oy, 0), (bx, oy, top), (bx, -oy, top)], OUTSIDE, (-1, 0, 0))
    m.box(((bx + ox) / 2 + 10, 0, top + 9), (ox - bx + 90, 2 * oy + 50, 18), ROOF)
    for s in (-1, 1):
        m.box(((bx + ox) / 2, s * (oy + 1), 18), (ox - bx + 4, 4, 36), CONCRETE)
    m.box((bx - 1, 0, 18), (4, 2 * oy, 36), CONCRETE)

    # ---- the front: door, and a window from the counter to the door ----
    mid = f + t / 2
    def pier(y0, y1, z0=0, z1=top):
        m.box((mid, (y0 + y1) / 2, (z0 + z1) / 2), (t, y1 - y0, z1 - z0), OUTSIDE)
        m.box((f - .3, (y0 + y1) / 2, (z0 + min(z1, up)) / 2), (1, y1 - y0, min(z1, up) - z0), WALL)
    pier(-oy, DOOR_LOW)
    pier(DOOR_HIGH, DOOR_HIGH + 24)
    pier(DOOR_LOW, DOOR_HIGH, DOOR_UP, top)
    pier(DOOR_HIGH + 24, 170, 0, 78)
    pier(DOOR_HIGH + 24, 170, DOOR_UP, top)
    pier(170, oy)
    for y in (DOOR_HIGH + 27, 20, 167):                                          # the frame of the window
        m.box((mid, y, (78 + DOOR_UP) / 2), (9, 6, DOOR_UP - 78), WHITE)
    for z in (81, DOOR_UP - 3):
        m.box((mid, 22, z), (9, 292, 6), WHITE)
    for n in (-1, 1):
        m.quad([(mid + n * .4, DOOR_HIGH + 27, 81), (mid + n * .4, 167, 81), (mid + n * .4, 167, DOOR_UP - 3), (mid + n * .4, DOOR_HIGH + 27, DOOR_UP - 3)], PANE, (n, 0, 0))
    m.box((mid + 2, 22, 76), (26, 300, 5), CONCRETE)
    for y in (DOOR_LOW + 2, DOOR_HIGH - 2):
        m.box((mid, y, DOOR_UP / 2), (t + 2, 4, DOOR_UP), STEEL)
    m.box((f - 9, (DOOR_LOW + DOOR_HIGH) / 2 + 68, DOOR_UP + 8), (14, 290, 18), STEEL)   # where the door hangs

    # the big sign, the small ones, lamps above
    m.box((ox + 5, 0, up - 14), (12, 2 * h - 30, 62), style["back"])
    for (words, y, size), z, ink in ((style["sign"], -10, WHITE), (style["below"], -12, style["ink"])):
        m.text(words, (ox + 12, y, up + z), size, ink)
    for y in (-300, -100, 100, 300):
        m.box((ox + 26, y, up + 24), (34, 7, 5), DARK)
        m.box((ox + 42, y, up + 19), (12, 22, 8), DARK)
        m.box((ox + 42, y, up + 14.6), (9, 18, 1), LAMP)
    board(m, (ox + 1, 236, 170), 0, style["boards"][0], 12, YELLOW)
    board(m, (ox + 1, 350, 176), 0, style["boards"][1], 11, RED, WHITE)
    board(m, (ox + 1, -372, 158), 0, style["boards"][2], 9.5, WHITE)
    # an ice cream as high as a child, a bench, newspapers
    m.loft([tube_ring((ox + 44, 210, z), (0, 0, 1), r, r, 12) for z, r in ((0, 20), (6, 20), (8, 7), (22, 7), (24, 7), (88, 25))], "#c99a5b", smooth=False)
    m.loft([tube_ring((ox + 44, 210, z), (0, 0, 1), r, r, 12) for z, r in ((86, 27), (98, 30), (112, 26), (122, 15), (127, 3))], "#e7b9c4")
    m.loft([tube_ring((ox + 44, 210, z), (0, 0, 1), r, r, 12) for z, r in ((118, 17), (128, 17), (137, 10), (140, 2))], WHITE)
    m.box((ox + 34, 340, 44), (42, 130, 5), WOOD)
    m.box((ox + 16, 340, 66), (4, 130, 22), WOOD)
    for y in (292, 388):
        m.box((ox + 34, y, 21), (36, 6, 42), DARK)
    m.box((ox + 24, -120 + 34, 38), (34, 44, 76), BLUE)
    board(m, (ox + 42, -86, 54), 0, ["BLIGG", "Skandal:", "Bus 2 min", "zu spät!"], 7.4, WHITE)

    # ---- the counter ----
    cl, cy = COUNTER_LAST - COUNTER_LOW, COUNTER_Y
    cm = (COUNTER_LAST + COUNTER_LOW) / 2
    m.box((cm, cy, 47), (cl, 56, 90), COUNTER)
    m.box((cm, cy, 95), (cl + 4, 66, 6), COUNTER2)
    for i in range(6):
        m.box((COUNTER_LOW + (i + .5) * cl / 6, cy - 28.6, 48), (cl / 6 - 7, 1.4, 68), COUNTER2 if i % 2 else COUNTER3)
    m.box((40, cy + 6, 103), (38, 36, 10), DARK)                                 # the till
    m.box((40, cy + 14, 114), (34, 18, 14), DARK, pitch=0)
    m.box((40, cy + 23.4, 116), (28, 1, 9), "#6fb58a")
    m.box((40, cy + 3, 122), (17, 3, 8), DARK)
    m.box((40, cy + 1.2, 122), (14, .6, 5), "#6fb58a")
    for i in range(4):
        for k in range(3):
            m.box((29 + i * 7, cy + 25 + k * 0, 108.4 + 0), (0.1, .1, .1), DARK)
    m.box((78, cy - 16, 99), (20, 20, 2), "#355f8a")                              # for the coins
    m.loft([tube_ring((108, cy - 8, z), (0, 0, 1), r, r, 10) for z, r in ((98, 9), (118, 10))], "#2c3b47")     # lollipops
    for i in range(7):
        a = i * .9
        m.beam((108, cy - 8, 116), (108 + 9 * math.cos(a), cy - 8 + 9 * math.sin(a), 130), .8, .8, WHITE)
        m.rbox((108 + 9 * math.cos(a), cy - 8 + 9 * math.sin(a), 131), (5, 5, 5), GOODS[i], 2)
    m.box((165, cy, 110), (70, 40, 1.4), STEEL)                                  # gipfeli below glass
    for s in (-1, 1):
        m.box((165 + s * 34, cy, 104), (2, 40, 14), STEEL)
    for i in range(8):
        x, y = 140 + (i % 4) * 16, cy - 9 + (i // 4) * 17
        m.loft([tube_ring((x + 6 * math.cos(q) - 3, y + 6 * math.sin(q), 113.5), (-math.sin(q), math.cos(q), 0), r, r, 6) for q, r in ((-1.6, .8), (-.8, 2.6), (0, 3.4), (.8, 2.6), (1.6, .8))], "#c98a3f")
    board(m, (246, cy - 33.6, 60), -90, ["Kei Kredit.", "Au nöd für de Bürgermeister."], 5.2, PAPER)
    m.rbox((-34, cy + 4, 104), (26, 34, 12), RED, 2)                              # lottery
    m.text("RUBBEL", (-34, cy - 13.4, 104), 6.5, YELLOW, yaw=-90)
    # behind the counter: cigarettes, spirits
    for k, z in enumerate((112, 146, 180, 214)):
        m.box((100, h - 14, z - 2), (330, 28, 3), WOOD2)
        goods(m, rng, -60, 262, h - 26, h - 6, z, "x", -1, 18)
    m.box((100, h - 14, 55), (330, 28, 110), WOOD)
    m.rbox((205, 330, 47), (34, 34, 5), DARK, 2)                                 # a stool
    m.box((205, 330, 23), (6, 6, 46), STEEL)
    m.box((205, 330, 3), (34, 34, 3), DARK)
    board(m, (100, h - 1.2, 252), -90, ["RAUCHEN SCHADET.", "KAUFEN HILFT."], 11, YELLOW, wide=250)

    # ---- shelves in the middle, along the wall, fridges at the back ----
    for z in (14, 58, 102):
        m.box((0, -60, z), (220, 66, 3), WHITE)
        for s in (-1, 1):
            goods(m, rng, -108, 108, -60 + s * 17 - 10, -60 + s * 17 + 10, z + 1.5, "x", s)
    m.box((0, -60, 72), (220, 3, 140), PAPER)
    for s in (-1, 1):
        m.box((s * 110, -60, 71), (3, 66, 142), WHITE)
    board(m, (112.6, -60, 118), 0, ["AKTION", "2 für 3"], 11, RED, WHITE)
    for z in (14, 58, 102, 146):
        m.box((30, -h + 17, z), (330, 34, 3), WHITE)
        goods(m, rng, -132, 192, -h + 10, -h + 28, z + 1.5, "x", 1)
    m.box((30, -h + 1, 95), (330, 2, 190), PAPER)
    for x in (-135, 195):
        m.box((x, -h + 17, 95), (3, 34, 190), WHITE)
    for i, name in enumerate(("BIER", "ENERGIE", "MILCH")):
        y = -330 + i * 128
        x = DIVIDE + 33
        m.box((DIVIDE + 3, y, 105), (6, 124, 210), FRIDGE)
        for s in (-1, 1):
            m.box((x, y + s * 60, 105), (66, 4, 210), FRIDGE)
        m.box((x, y, 200), (66, 124, 20), [RED, BLUE, GREEN][i])
        m.text(name, (x + 33.4, y, 200), 13, WHITE)
        m.box((x, y, 8), (66, 124, 16), DARK)
        for z in (18, 62, 106, 150):
            m.box((x, y, z), (62, 116, 2), STEEL)
            goods(m, rng, x + 6, x + 24, y - 54, y + 54, z + 1, "y", 1, 16)
        m.box((x + 31, y + 57, 105), (3, 5, 172), STEEL)
        m.box((x + 31, y - 57, 105), (3, 5, 172), STEEL)
    # lamps, a camera, a clock that is right
    for x, y in ((60, -220), (60, 60), (60, 320), (-285, 200)):
        m.box((x, y, up - 6), (30, 130, 8), WHITE)
        m.box((x, y, up - 10.6), (22, 120, 1.4), LAMP)
    m.box((DIVIDE + 12, 292, 262), (18, 9, 9), DARK, yaw=-35, pitch=20)
    m.box((DIVIDE + 3, 292, 268), (6, 5, 5), STEEL)
    m.loft([tube_ring((DIVIDE + z, 120, 250), (1, 0, 0), 17, 17, 20) for z in (.5, 4)], WHITE, smooth=False)
    m.box((DIVIDE + 4.6, 120, 255), (.6, 1.6, 10), DARK)
    m.box((DIVIDE + 4.6, 115, 250), (.6, 11, 1.4), RED)

    # ---- the back room: a desk, boxes, and the safe that does not exist ----
    m.box((-300, -h + 38, 73), (150, 70, 4), WOOD)
    for x in (-368, -232):
        m.box((x, -h + 38, 36), (5, 66, 72), WOOD2)
    m.box((-300, -h + 30, 90), (44, 5, 30), DARK)
    m.box((-300, -h + 33, 90), (40, .6, 26), "#4f86a8")
    m.box((-262, -h + 46, 77), (24, 17, 4), PAPER, yaw=12)
    m.rbox((-300, -h + 112, 46), (42, 42, 6), DARK, 2)
    m.box((-300, -h + 112, 23), (6, 6, 44), STEEL)
    m.rbox((-300, -h + 132, 76), (40, 5, 46), DARK, 2)
    board(m, (-300, -h + 1.4, 190), 90, ["MITARBEITER DES MONATS", "", "Herr Zingg", "(seit 1994)"], 8, WHITE)
    for x, y, z, w in ((-365, -180, 24, 48), (-362, -128, 20, 40), (-364, -176, 66, 36), (-200, -150, 22, 44), (-366, 40, 26, 52), (-364, 98, 21, 42), (-362, 44, 70, 36)):
        m.box((x, y, z), (w * .9, w, w * .95 if z > 60 else 2 * z), "#b58d5c", yaw=(x * 7) % 9 - 4)
        m.box((x, y, z + (w * .475 if z > 60 else z) + .2), (w * .92, 5, .6), "#d9c79a", yaw=(x * 7) % 9 - 4)
    # the safe: a box that is open to the front
    x, y, _ = SAFE
    for c, s in (((x, y - 33, 52), (70, 6, 92)), ((x, y + 33, 52), (70, 6, 92)), ((x, y, 9), (70, 72, 6)), ((x, y, 95), (70, 72, 6)), ((x - 32, y, 52), (6, 72, 92))):
        m.box(c, s, "#4b5a50")
    m.box((x, y, 3), (74, 76, 6), DARK)
    m.box((x - 3, y, 53), (56, 60, 2), "#3a463e")
    return m


def door():
    """Origin = the middle of the opening, on the floor. The sheet of glass is one of the colours that AutoModels makes see-through"""
    m = Model("LaedeliDoor")
    w, h = DOOR_HIGH - DOOR_LOW + 10, DOOR_UP
    for s in (-1, 1):
        m.box((0, s * (w / 2 - 3), h / 2), (4, 6, h - 4), STEEL)
    for z in (6, h - 6):
        m.box((0, 0, z), (4, w - 12, 8), STEEL)
    m.box((0, 0, 104), (4.4, w - 12, 5), STEEL)
    for n in (-1, 1):
        m.quad([(n * .4, 6 - w / 2, 10), (n * .4, w / 2 - 6, 10), (n * .4, w / 2 - 6, h - 10), (n * .4, 6 - w / 2, h - 10)], PANE, (n, 0, 0))
    board(m, (3, 0, 150), 0, ["OFFEN", "24 / 7 / 365"], 10, WHITE, GREEN)
    board(m, (-3, 0, 150), 180, ["Tschüss.", "Hesch zahlt?"], 9, WHITE, RED)
    return m


def safe_door():
    """Origin = its hinge, at half its height. It looks to +X and reaches to -Y."""
    m = Model("SafeDoor")
    m.rbox((0, -30, 0), (8, 59, 79), "#56675c", 1.5)
    m.box((4.4, -30, 0), (1, 50, 70), "#4b5a50")
    for z in (-26, 26):
        m.box((4, 1, z), (5, 5, 14), STEEL)
    m.box((5.2, -47, -14), (2, 5, 5), STEEL)
    m.rbeam((8, -47, -14), (8, -47, -28), 3, 3, STEEL)
    m.text("ZINGG & SÖHNE", (5.1, -30, 28), 5, YELLOW)
    m.text("1951", (5.1, -30, 21), 4, YELLOW)
    m.loft([tube_ring((x, -30, 2), (1, 0, 0), r, r, 32) for x, r in ((4.8, 13), (6, 13))], WHITE, smooth=False)
    m.box((6.4, -30, 16.6), (1.4, 2, 4), RED)
    for i in range(20):
        a = 2 * math.pi * i / 20
        m.box((6.2, -30 + 12 * math.sin(a), 2 + 12 * math.cos(a)), (.5, .5 if i % 5 else .9, .5 if i % 5 else .9), DARK)
    return m


def safe_dial():
    """Origin = its middle. It turns around X."""
    m = Model("SafeDial")
    m.loft([tube_ring((x, 0, 0), (1, 0, 0), r, r, 28) for x, r in ((0, 10), (2.4, 9.6), (2.6, 6), (6.6, 5.2))], DARK, smooth=False)
    for i in range(24):
        a = 2 * math.pi * i / 24
        m.box((2.5, 8.6 * math.sin(a), 8.6 * math.cos(a)), (.4, .4 if i % 6 else .8, .4 if i % 6 else .8), WHITE)
    m.quad([(2.8, 0, 9.4), (2.8, -1.4, 6.4), (2.8, 1.4, 6.4)], RED, (1, 0, 0))
    m.box((6.8, 0, 3), (.5, 1, 3.4), WHITE)
    return m


def bag():
    """A sports bag. Origin = its middle, the zip is on top (+Z), and it is long along Y. The game makes it thicker when it is full."""
    m = Model("LootBag")
    blue, light = "#28344a", "#c9c3b2"
    rings = []
    for i in range(13):
        y = -29 + i * 58 / 12
        e = abs(i - 6) / 6
        r = 1.0 if e < .8 else (.93 if e < .95 else .8)
        wob = 1 + .03 * math.sin(i * 2.1)
        ring = []
        for k in range(20):
            a = 2 * math.pi * k / 20
            c, s = math.cos(a), math.sin(a)
            p = 2.7
            q = (abs(c) ** p + abs(s) ** p) ** (-1 / p)
            ring.append((11.5 * r * wob * q * c, y, 13.5 * r * q * s * (1.0 if s < 0 else .94 + .05 * math.sin(i * 1.3))))
        rings.append(ring)
    m.loft(rings, lambda r, s: light if r in (3, 8) else blue)
    m.box((0, 0, 12.9), (1.2, 46, .8), STEEL)
    m.box((0, 21, 13.6), (1.6, 4, 1), YELLOW)
    for s in (-1, 1):
        m.rbeam((s * 6, -12, 11), (s * 4, -8, 21), 2, 1, light)
        m.rbeam((s * 4, -8, 21), (s * 4, 8, 21), 2, 1, light)
        m.rbeam((s * 4, 8, 21), (s * 6, 12, 11), 2, 1, light)
    m.text("FC LIMMATTAL", (11.3, 0, 0), 5.4, WHITE)
    return m


def build_all():
    return [shop(), shop("StationShop"), door(), safe_door(), safe_dial(), bag()]
