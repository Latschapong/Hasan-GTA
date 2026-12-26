"""The rooms of the flats that Hasan can buy, from cheap to expensive, and what one sees of them outside.
Everything that he uses stands where it stands in his corner in the garage (hall.py, home), so the same scenes play here too.
Origin and axes as there: the room is X -895 to -250, Y -795 (window) to -250 (door), 2.5 m high. Centimetres.
"""
import math
import random

from hall import board, disc
from lowpoly import Model, tube_ring

X0, X1, BACK, FRONT, HIGH = -895, -250, -795, -250, 250
DOOR = -375
DARK, STEEL, WHITE, RED, YELLOW, BLUE, BLACK = "#2a2b30", "#85898c", "#efece4", "#b3271e", "#e2b71c", "#1f4f9c", "#17181b"
WOOD, OAK, GOLD, GREEN, GLASS = "#7b5a3a", "#b08a5c", "#c9a23c", "#3f6b35", "#9fb7c2"

# wall, floor, floor's second colour, skirting, sofa, pillow, window (from, to, sill, lintel)
LOOKS = [
    ("#cfc39a", "#7f7a66", "#746f5d", "#6d5a43", "#6a5238", "#b3271e", (-712, -606, 118, 206)),
    ("#e9e6de", "#a98256", "#9a744a", "#efece4", "#5d6874", "#d9a13a", (-770, -530, 105, 215)),
    ("#dedbd4", "#d9d6cf", "#cfccc4", "#3a3d44", "#ece7dc", "#8a7a5c", (-790, -300, 60, 232)),
]


def room(level):
    m = Model(f"Flat{level}")
    wall, floor, floor2, skirt, sofa, pillow, (wx0, wx1, wz0, wz1) = LOOKS[level]
    rng = random.Random(level + 5)

    # ---- floor, ceiling, walls ----
    m.quad([(X0, BACK, 0), (X1, BACK, 0), (X1, FRONT, 0), (X0, FRONT, 0)], floor, (0, 0, 1))
    if level == 1:
        for i in range(18):
            y = BACK + 30 * i + 1
            off = rng.uniform(0, 200)
            for k in range(4):
                a, b = X0 + off + k * 210 - 200, X0 + off + k * 210 - 95
                a, b = max(a, X0), min(b, X1)
                if b > a:
                    m.quad([(a, y, .4), (b, y, .4), (b, y + 28, .4), (a, y + 28, .4)], floor2, (0, 0, 1))
    else:
        step = 60 if level == 0 else 109
        for i in range(int((X1 - X0) / step) + 1):
            for k in range(int((FRONT - BACK) / step) + 1):
                if (i + k) % 2:
                    a, c = X0 + i * step, BACK + k * step
                    b, d = min(a + step, X1), min(c + step, FRONT)
                    if b > a and d > c:
                        m.quad([(a, c, .4), (b, c, .4), (b, d, .4), (a, d, .4)], floor2, (0, 0, 1))
    m.quad([(X0, BACK, HIGH), (X1, BACK, HIGH), (X1, FRONT, HIGH), (X0, FRONT, HIGH)], "#dcd9d0" if level else "#b9b195", (0, 0, -1))
    m.box((X0 - 5, (BACK + FRONT) / 2, HIGH / 2), (10, FRONT - BACK + 20, HIGH), wall)
    m.box((X1 + 5, (BACK + FRONT) / 2, HIGH / 2), (10, FRONT - BACK + 20, HIGH), wall)
    m.box(((X0 + X1) / 2, FRONT + 5, HIGH / 2), (X1 - X0, 10, HIGH), wall)
    for a, b, z0, z1 in ((X0, wx0, 0, HIGH), (wx1, X1, 0, HIGH), (wx0, wx1, 0, wz0), (wx0, wx1, wz1, HIGH)):
        m.box(((a + b) / 2, BACK - 6, (z0 + z1) / 2), (b - a, 12, z1 - z0), wall)
    for x, y, w, d in ((X0 + 1, (BACK + FRONT) / 2, 2, FRONT - BACK), (X1 - 1, (BACK + FRONT) / 2, 2, FRONT - BACK), ((X0 + X1) / 2, BACK + 1, X1 - X0, 2), ((X0 + DOOR - 50) / 2, FRONT - 1, DOOR - 50 - X0, 2)):
        m.box((x, y, 5), (w, d, 10), skirt)

    # ---- window, and what is behind it. The sky is a panel of its own (see Flat.cpp) ----
    frame = "#8d8878" if level == 0 else WHITE if level == 1 else DARK
    n = 1 if level == 0 else 2 if level == 1 else 4
    for i in range(n + 1):
        x = wx0 + (wx1 - wx0) * i / n
        m.box((x, BACK - 6, (wz0 + wz1) / 2), (5, 14, wz1 - wz0), frame)
    for z in (wz0, wz1):
        m.box(((wx0 + wx1) / 2, BACK - 6, z), (wx1 - wx0 + 5, 14, 5), frame)
    if level < 2:
        m.box(((wx0 + wx1) / 2, BACK + 4, wz0 - 1), (wx1 - wx0 + 24, 22, 3), frame)
    far = BACK - 46
    if level == 0:              # the best view of the neighbour's wall
        for i in range(9):
            m.box((wx0 - 20 + i * 18, far, 168), (16.5, 2, 150), "#8a6a58" if i % 2 else "#7f6050")
        m.box((-650, far + 2, 150), (34, 2, 46), "#d8c070")
        m.box((-650, far + 3.4, 150), (3, 1, 46), DARK)
        for i in range(6):      # a blind that has given up
            m.box(((wx0 + wx1) / 2, BACK - 1, wz1 - 6 - i * 6), (wx1 - wx0 - 8, 3, 4.5), "#c9c2ac", yaw=0 if i < 5 else 1.5)
    elif level == 1:            # blocks, the railway, the Uetliberg
        m.quad([(wx0 - 60, far - 6, 118), (-690, far - 6, 146), (-620, far - 6, 158), (-560, far - 6, 141), (wx1 + 60, far - 6, 130), (wx1 + 60, far - 6, 90), (wx0 - 60, far - 6, 90)], "#4b5f55", (0, 1, 0))
        m.box((-621, far - 5, 164), (1.6, 1, 16), "#a33a30")
        for x, w, z in ((-770, 44, 152), (-716, 36, 138), (-664, 50, 129), (-596, 40, 142), (-540, 46, 134)):
            m.box((x, far, (z + 88) / 2), (w, 3, z - 88), rng.choice(("#8f939a", "#a39c90", "#7f8790")))
            for i in range(4):
                for k in range(int((z - 100) / 9)):
                    m.box((x - w / 2 + 6 + i * (w - 12) / 3, far + 2, 104 + k * 9), (4, 1, 5), "#e6cf83" if rng.random() < .35 else "#454c55")
    else:                       # the lake, and money on the other side of it
        m.quad([(wx0 - 80, far, 122), (wx1 + 80, far, 122), (wx1 + 80, far, 50), (wx0 - 80, far, 50)], "#3f6f8c", (0, 1, 0))
        for k in range(16):
            x, z = rng.uniform(wx0, wx1), rng.uniform(62, 116)
            m.quad([(x - 14, far + 1, z), (x + 14, far + 1, z), (x + 10, far + 1, z + 1), (x - 10, far + 1, z + 1)], "#7ba4ba", (0, 1, 0))
        ridge = [(wx0 - 80 + i * 55, 128 + 13 * math.sin(i * 1.3) + 7 * math.sin(i * 2.9)) for i in range(13)]
        m.quad([(x, far + 1.5, z) for x, z in ridge] + [(ridge[-1][0], far + 1.5, 120), (ridge[0][0], far + 1.5, 120)], "#54705c", (0, 1, 0))
        for k in range(26):
            x = rng.uniform(wx0, wx1)
            m.box((x, far + 3, 124 + rng.uniform(0, 7)), (rng.uniform(3, 7), 1, rng.uniform(2.5, 5)), rng.choice((WHITE, "#d9cdb4", "#c8776a")))
        m.quad([(-500, far + 3, 92), (-468, far + 3, 92), (-474, far + 3, 87), (-495, far + 3, 87)], WHITE, (0, 1, 0))      # a sailing boat, named after a divorce
        m.quad([(-484, far + 3, 93), (-484, far + 3, 119), (-471, far + 3, 93)], WHITE, (0, 1, 0))

    # ---- the sofa, on which he sleeps too ----
    for i in range(3):
        m.rbox((-714 + i * 64, -731, 32), (62, 66, 26), sofa, 8)
        m.rbox((-714 + i * 64, -772, 64), (62, 22, 58), sofa, 8)
    m.box((-650, -738, 13), (196, 84, 12), WOOD if level == 0 else DARK)
    for x in (-756, -544):
        if level:
            m.rbox((x, -737, 38), (18, 84, 46), sofa, 6)
    m.rbox((-731, -728, 47), (30, 46, 9), pillow, 4)
    if level == 0:
        m.box((-590, -697.4, 34), (26, 1, 16), "#9b8a66", yaw=0)       # a patch
        for x in (-740, -560):
            m.box((x, -704, 5), (22, 16, 10), "#b05c3c")                # two bricks instead of legs
    # the table in front of it
    if level == 0:
        for x in (-676, -634):
            m.box((x, -585, 17), (38, 28, 30), RED if x < -650 else BLUE)  # crates of beer
            for i in range(3):
                m.box((x - 12 + i * 12, -570.4, 18), (7, 1, 15), "#7a1a14" if x < -650 else "#153a78")
        m.box((-655, -585, 34), (92, 42, 3), OAK)
    elif level == 1:
        m.rbox((-655, -585, 40), (96, 54, 4), OAK, 1.5)
        for a in (-40, 40):
            for b in (-20, 20):
                m.box((-655 + a, -585 + b, 19), (4, 4, 38), OAK)
        m.box((-640, -590, 43), (24, 30, 2), "#c2452f", yaw=14)
    else:
        m.rbox((-655, -585, 34), (110, 66, 5), "#e6e4df", 2)
        m.box((-655, -585, 16), (60, 36, 32), GOLD)
        m.loft([tube_ring((-670, -590, h), (0, 0, 1), r, r, 12) for h, r in ((37, 12), (42, 15), (43, 15))], GOLD, smooth=False)
        for i in range(4):
            m.loft([tube_ring((-676 + i * 5, -590 + (i % 2) * 6, 42 + k * 3), (0, 0, 1), r, r, 8) for k, r in ((0, 2), (1, 3.4), (2, 2))], "#d98a2c")
    rug = [("#7d5a45", "#94705a"), ("#5e6f80", "#8596a5"), ("#f0ece2", "#d8d2c2")][level]
    m.quad([(-790, -668, .8), (-520, -668, .8), (-520, -480, .8), (-790, -480, .8)], rug[0], (0, 0, 1))
    m.quad([(-776, -654, 1.2), (-534, -654, 1.2), (-534, -494, 1.2), (-776, -494, 1.2)], rug[1], (0, 0, 1))

    # ---- fridge and kitchen, along the wall ----
    fridge = "#d9cfae" if level == 0 else "#e4e2dc" if level == 1 else "#a9adb1"
    m.rbox((-866, -762, 62 if level == 0 else 92), (56, 58, 124 if level == 0 else 184), fridge, 4)
    m.box((-837, -762, 88), (2, 56, 2), STEEL)
    m.box((-835, -782, 106), (4, 4, 28), STEEL)
    m.box((-837, -756, 70), (1.5, 14, 10), YELLOW)
    m.box((-837, -768, 56), (1.5, 11, 14), WHITE)
    front = [OAK, WHITE, "#3a3d44"][level]
    top = ["#8c8674", "#8a8d90", "#efeeea"][level]
    m.box((-868, -671, 43), (50, 118, 86), front)
    m.box((-866, -671, 89), (56, 122, 5), top)
    for y in (-700, -642):
        m.box((-842.4, y, 74), (1.6, 34, 2.4), STEEL if level < 2 else GOLD)
        m.box((-842.8, -671, 43), (.8, 1.2, 84), DARK)
    for y in (-712, -690):
        m.loft([tube_ring((-868, y, z), (0, 0, 1), 9, 9, 14) for z in (91.6, 92.8)], BLACK, smooth=False)
    if level == 0:
        m.loft([tube_ring((-868, -690, z), (0, 0, 1), r, r, 14) for z, r in ((93, 9), (106, 9))], "#9a5a2c", smooth=False)  # what is left of the fondue
        m.box((-876, -640, 101), (22, 30, 18), "#cbc5b4")
    else:
        m.box((-878, -671, 175), (34, 118, 62), front)                      # cupboards above it
        m.box((-860.4, -671, 175), (.8, 1.2, 60), DARK)
        m.box((-872, -640, 105), (26, 24, 26), RED if level == 1 else STEEL)   # coffee
        m.box((-858, -640, 104), (4, 12, 4), BLACK)
        m.quad([(X0 + 1, -612, 92), (X0 + 1, -730, 92), (X0 + 1, -730, 144), (X0 + 1, -612, 144)], "#b9cbc6" if level == 1 else "#c9b98a", (1, 0, 0))

    # ---- the shower ----
    hx, hy = -858, -560
    tile, tile2 = [("#a8b8a0", "#97a890"), ("#dfe6e8", "#c8d4d8"), ("#3b4048", "#474d56")][level]
    m.box(((X0 - 800) / 2, -606, HIGH / 2), (X0 * -1 - 800, 10, HIGH), wall)
    for i in range(3):
        for k in range(8):
            y, z = -600 + i * 29, k * 27
            m.box((X0 + .6, y + 14.5, z + 13.5), (1.2, 28, 26), tile if (i + k) % 2 else tile2)
            x = X0 + 2 + i * 31
            m.box((x + 15.5, -600.4, z + 13.5), (30, 1.2, 26), tile2 if (i + k) % 2 else tile)
    m.box((hx, hy, 5), (76, 78, 8), "#e9ebea" if level else "#c9c3ab")
    pipe = STEEL if level < 2 else GOLD
    m.beam((hx, -599, 208), (hx, hy, 208), 2.4, 2.4, pipe)
    m.beam((hx, -598, 100), (hx, -598, 208), 2.4, 2.4, pipe)
    m.loft([tube_ring((hx, hy, h), (0, 0, 1), r, r, 14) for h, r in ((207, 3), (200, [7, 9, 16][level]), (197, [7, 9, 16][level]))], pipe, smooth=False)
    m.box((hx, -597, 104), (14, 5, 6), pipe)
    # basin with a mirror
    m.rbox((-874, -430, 82), (42, 52, 14), WHITE, 5)
    m.box((-880, -430, 38), (12, 14, 76), WHITE)
    m.beam((-888, -430, 88), (-876, -430, 98), 2.2, 2.2, pipe)
    m.box((X0 + 1, -430, 150), (2, 50, 66), pipe if level == 2 else frame)
    m.box((X0 + 2.2, -430, 150), (1, 45, 61), GLASS)
    if level == 0:
        disc(m, -820, -480, .7, 24, "#5f6a68")                             # a puddle, just like at home

    # ---- wardrobe and mirror ----
    if level == 0:
        for y in (-628, -548):
            m.box((X1 - 26, y, 88), (4, 4, 176), STEEL)
        m.box((X1 - 26, -588, 176), (4, 84, 4), STEEL)
        for i, c in enumerate(("#27405f", "#2b2d33", "#6b2f2f", "#c9c4b6")):
            y = -616 + i * 18
            m.slab([(X1 - 48, y - 3, 170), (X1 - 4, y + 3, 170), (X1 - 2, y + 4, 96), (X1 - 50, y - 4, 96)], 5, c)
    else:
        c = "#c9b291" if level == 1 else "#2f3238"
        m.box((X1 - 30, -580, 108), (58, 130, 216), c)
        for y in (-623, -580, -537):
            m.box((X1 - 59.6, y, 108), (.8, 1.2, 212), DARK)
        for y in (-612, -591, -548):
            m.box((X1 - 60.4, y, 108), (2, 1.8, 22), STEEL if level == 1 else GOLD)
    m.box((X1 - 1.5, -700, 108), (3, 74, 170), WOOD if level == 0 else c if level == 1 else GOLD)
    m.box((X1 - 3.4, -700, 108), (1.4, 66, 162), GLASS)

    # ---- television, opposite the sofa ----
    if level == 0:
        m.box((-650, FRONT - 26, 16), (60, 40, 32), OAK)
        m.rbox((-650, FRONT - 28, 56), (56, 46, 46), DARK, 4)
        m.box((-656, FRONT - 51.5, 57), (38, 1, 32), "#4c5a52")
        m.beam((-650, FRONT - 24, 79), (-672, FRONT - 20, 112), 1, 1, STEEL)
        m.beam((-648, FRONT - 24, 79), (-622, FRONT - 20, 108), 1, 1, STEEL)
    else:
        w = 118 if level == 1 else 196
        m.box((-650, FRONT - 20, 20), (w + 44, 38, 34), WHITE if level == 1 else "#3a3d44")
        m.box((-650, FRONT - 5, 84 + w * .16), (w, 5, w * .56), BLACK)
        m.box((-650, FRONT - 7.8, 84 + w * .16), (w - 5, .8, w * .56 - 5), "#263844")
    # ---- the door out, from inside ----
    m.box((DOOR, FRONT - 1, 104), (98, 4, 208), [OAK, WHITE, "#3a3d44"][level])
    m.box((DOOR, FRONT - 3.4, 102), (86, 2, 200), ["#9a7a50", "#e2dfd6", "#2b2d33"][level])
    m.box((DOOR + 34, FRONT - 7, 104), (14, 4, 3), STEEL if level < 2 else GOLD)
    m.box((DOOR, FRONT - 40, .9), (70, 44, 1.4), "#4d4a42")
    if level != 1:
        m.text("Grüezi" if level == 0 else "SALUT", (DOOR, FRONT - 40, 2), 14, "#c9c2ac")

    # ---- and what makes it a home ----
    if level == 0:
        board(m, (X0 + 1.4, -330, 168), 0, ["Waschplan:", "Mo Fr. Keller", "Di Fr. Keller", "Mi Fr. Keller", "Do Fr. Keller", "Du: nie"], 7, WHITE, DARK)
        disc(m, -330, -500, HIGH - .6, 34, "#a2966f")
        m.beam((-560, -540, HIGH), (-560, -540, 214), .8, .8, DARK)
        m.loft([tube_ring((-560, -540, h), (0, 0, 1), r, r, 10) for h, r in ((214, 2), (209, 3.6), (204, 1.6))], "#fff2c4", smooth=False)
        for i in range(8):
            m.rbox((-470 + i * 11, BACK + 12, 46), (9, 12, 62), "#dcd8cc", 3)      # a radiator, on or off, nobody knows
        m.box((-300, -770, 22), (60, 40, 44), "#b08d5e", yaw=8)                    # boxes that he will unpack some day
        m.box((-296, -768, 58), (46, 34, 28), "#a5824f", yaw=-6)
        m.text("KÜCHE", (-300, -749.4, 24), 9, DARK, yaw=98)
    elif level == 1:
        for i, z in enumerate((40, 82, 124, 166)):
            m.box((-430, BACK + 15, z), (110, 28, 3), OAK)
            x = -480
            while x < -388 and i < 3:
                w, h = rng.uniform(3, 7), rng.uniform(20, 31)
                m.box((x + w / 2, BACK + 14, z + 1.5 + h / 2), (w, 20, h), rng.choice((RED, BLUE, "#d9a13a", GREEN, "#6b4a72", "#c9c4b6", DARK)))
                x += w + .8
        for x in (-486, -374):
            m.box((x, BACK + 15, 95), (3, 28, 190), OAK)
        m.loft([tube_ring((-430, BACK + 15, h), (0, 0, 1), r, r, 10) for h, r in ((168, 6), (180, 8))], RED, smooth=False)
        plant(m, -300, -765, 1)
        m.box((X0 + 1, -340, 160), (2, 60, 44), DARK)
        m.box((X0 + 2.2, -340, 160), (1, 54, 38), "#d8c9a4")
        m.box((X0 + 3, -340, 154), (.8, 34, 10), RED)                               # a poster of a red car. Of course
        m.box((X0 + 3, -342, 162), (.8, 18, 8), RED)
        m.beam((-560, -540, HIGH), (-560, -540, 205), .8, .8, DARK)
        m.loft([tube_ring((-560, -540, h), (0, 0, 1), r, r, 16) for h, r in ((206, 6), (182, 20))], "#f0e2bd", smooth=False, cap0=False)
    else:
        plant(m, -285, -765, 1.25)
        for i in range(5):
            m.box((-740 + i * 90, -540, HIGH - 1), (12, 12, 2), "#fff2d8")
        # a fire that needs no wood, only a remote control
        m.box((X1 - 6, -420, 70), (12, 130, 60), BLACK)
        m.box((X1 - 13, -420, 45), (6, 118, 6), "#d9d4c8")
        for i in range(9):
            y = -470 + i * 12.5
            m.quad([(X1 - 13, y - 5, 48), (X1 - 13, y + 5, 48), (X1 - 13, y + rng.uniform(-3, 3), 66 + rng.uniform(0, 14))], rng.choice(("#f08a24", "#f6b73c", "#e4571b")), (-1, 0, 0))
        m.box((X1 - 2, -420, 160), (3, 120, 74), GOLD)
        m.box((X1 - 4, -420, 160), (1.4, 114, 68), WHITE)
        for y, z, w, h, c in ((-450, 168, 34, 40, RED), (-414, 150, 28, 30, BLACK), (-392, 172, 30, 22, BLUE), (-424, 178, 12, 14, YELLOW)):
            m.box((X1 - 5, y, z), (1, w, h), c)                                     # art. CHF 40,000. Luka could do that
        m.loft([tube_ring((-500, -745, h), (0, 0, 1), r, r, 12) for h, r in ((0, 16), (3, 16), (4, 1.2), (150, 1.2))], GOLD, smooth=False)
        m.loft([tube_ring((-500, -745, h), (0, 0, 1), r, r, 16) for h, r in ((150, 24), (182, 17))], "#fff0cf", smooth=False)
    return m


def plant(m, x, y, k):
    m.loft([tube_ring((x, y, h), (0, 0, 1), r, r, 12) for h, r in ((0, 14 * k), (34 * k, 19 * k))], WHITE, smooth=False)
    disc(m, x, y, 34.4 * k, 17 * k, "#4b382a")
    rng = random.Random(3)
    for i in range(15):
        a, up = i * 2.4, rng.uniform(.5, 1.25)
        dx, dy = math.cos(a), math.sin(a)
        r, z = 44 * k * (1.45 - up), 34 * k + 78 * k * up
        mid = (x + dx * r * .5, y + dy * r * .5, 34 * k + 52 * k * up)
        w = 7 * k
        for s in (1, -1):
            m.quad([(x, y, 34 * k), (mid[0] - dy * w, mid[1] + dx * w, mid[2]), (x + dx * r, y + dy * r, z * .95), (mid[0] + dy * w, mid[1] - dx * w, mid[2])], "#4f7d3c" if i % 2 else "#3f6b35", (0, 0, s))


# ---------------------------------------------------------------------------------------------
# Outside. Origin = on the ground at the wall, +X = away from the house
# ---------------------------------------------------------------------------------------------

def door():
    """Only where no door is painted on the house"""
    m = Model("FlatDoor")
    m.box((2, 0, 112), (4, 156, 224), "#8f8a80")
    for s in (-1, 1):
        m.box((5, s * 35, 109), (3, 68, 214), "#5e3f28")
        m.box((7, s * 35, 160), (1, 46, 84), "#2c3b47")
        m.box((7, s * 35, 60), (1, 46, 74), "#4c321f")
        m.box((9, s * 7, 104), (4, 3, 26), "#c9a23c")
    m.box((8, 0, 2), (18, 156, 4), "#7d7a74")
    m.box((3, -104, 140), (6, 26, 40), "#b9bdc0")
    for i in range(6):
        m.box((6.4, -110 + (i % 2) * 12, 152 - (i // 2) * 11), (1, 8, 5), WHITE)
    return m


def sign():
    m = Model("FlatSign")
    board(m, (3, 128, 150), 0, ["Zu verkaufen", "Wohnung mit", "Parkplatz", "Bitte klingeln"], 8.5, WHITE, RED)
    return m


def bay():
    """A parking space with a border. +X = the nose of the car"""
    m = Model("FlatBay")
    for s in (-1, 1):
        m.quad([(-260, s * 125 - 5, 1.4), (260, s * 125 - 5, 1.4), (260, s * 125 + 5, 1.4), (-260, s * 125 + 5, 1.4)], "#3f72b8", (0, 0, 1))
        m.quad([(s * 255 - 5, -125, 1.4), (s * 255 + 5, -125, 1.4), (s * 255 + 5, 125, 1.4), (s * 255 - 5, 125, 1.4)], "#3f72b8", (0, 0, 1))
    return m


def build_all():
    return [room(0), room(1), room(2), door(), sign(), bay()]
