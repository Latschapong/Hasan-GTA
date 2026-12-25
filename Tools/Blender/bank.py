"""The bank: a hall with a counter behind glass, and a vault with a round door behind it.
Origin = its middle on the ground, +X = out through the door, to the road. Centimetres. Needs a flat place of 11.6 x 12.8 m.

Parts: the bank, its glass door, the round door of the vault (closed), its wheel, and a pile of notes.
The numbers here are the same as in Bank.cpp, but there +Y is right. The outer walls and the door are those of every shop, see laedeli.py.
"""
import math

from hall import board
from laedeli import BACK, DOOR_HIGH, DOOR_LOW, DOOR_UP, FRONT, HALF_Y, HIGH, PANE, THICK
from lowpoly import Model, tube_ring

COUNTER = -10                                                     # its middle along X
GATE_LOW, GATE_HIGH = -300, -205                                  # the way to the other side of it
VAULT = -265                                                      # middle of the wall in front of the vault, 30 thick
VAULT_Y, VAULT_Z, VAULT_R = -40, 108, 100                         # middle of the round door
TELLER_Y = 250
PILES = [(-372, -330), (-372, -185), (-372, 130), (-372, 310)]    # the trolleys with the money

STONE, STONE2, STONE3, GOLD, MARBLE, MARBLE2 = "#c9bfa8", "#b3a88f", "#958a72", "#c9a24a", "#e4e0d6", "#8f9a94"
WALL, WALNUT, WALNUT2, GREEN, CARPET, CEILING = "#e9e4d8", "#5b3d28", "#442c1c", "#1f4a3a", "#2c5a48", "#efece4"
STEEL, STEEL2, DARK, WHITE, RED, LAMP, LEATHER, LEAF, BRASS = "#9aa0a4", "#6f767b", "#26272b", "#f1eee6", "#a8261f", "#f6f0da", "#2d2a28", "#3f7a3a", "#b08d3c"
NOTE, NOTE2, BAND = "#7fa08a", "#b6785c", "#e9e2c8"


def bank():
    m = Model("Bank")
    b, f, h, up, t = BACK, FRONT, HALF_Y, HIGH, THICK
    cx = COUNTER

    # ---- floor: marble with a pattern, a carpet to the counter ----
    m.quad([(b, -h, 2), (f + t, -h, 2), (f + t, h, 2), (b, h, 2)], MARBLE, (0, 0, 1))
    for i in range(4):
        for k in range(11):
            x, y = cx + 45 + i * 80, -h + 40 + k * 80
            m.quad([(x, y - 13, 2.3), (x + 13, y, 2.3), (x, y + 13, 2.3), (x - 13, y, 2.3)], MARBLE2, (0, 0, 1))
    m.quad([(cx + 44, TELLER_Y - 62, 2.6), (240, TELLER_Y - 62, 2.6), (240, TELLER_Y + 62, 2.6), (cx + 44, TELLER_Y + 62, 2.6)], CARPET, (0, 0, 1))
    for s in (-1, 1):
        m.quad([(cx + 44, TELLER_Y + s * 56 - 2, 2.9), (240, TELLER_Y + s * 56 - 2, 2.9), (240, TELLER_Y + s * 56 + 2, 2.9), (cx + 44, TELLER_Y + s * 56 + 2, 2.9)], GOLD, (0, 0, 1))
    m.quad([(b, -h, 2.4), (VAULT, -h, 2.4), (VAULT, h, 2.4), (b, h, 2.4)], STEEL2, (0, 0, 1))
    m.box((f + 70, (DOOR_LOW + DOOR_HIGH) / 2, 1), (110, 230, 4), STONE2)
    m.box((f - 48, (DOOR_LOW + DOOR_HIGH) / 2, 2.6), (72, 128, 1.4), GREEN)
    m.quad([(b, -h, up), (f, -h, up), (f, h, up), (b, h, up)], CEILING, (0, 0, -1))
    for x in (60, 180):                                                          # beams below the ceiling
        m.box((x, 0, up - 7), (16, 2 * h, 14), WHITE)

    # ---- walls ----
    def wall(a, c, n, color=WALL, low=0, high=up, wood=True):
        m.quad([(*a, low), (*c, low), (*c, high), (*a, high)], color, (*n, 0))
        if wood:
            u = lambda p, d: (p[0] + n[0] * d, p[1] + n[1] * d)
            m.quad([(*u(a, .6), 0), (*u(c, .6), 0), (*u(c, .6), 92), (*u(a, .6), 92)], WALNUT, (*n, 0))
            m.quad([(*u(a, 1.6), 92), (*u(c, 1.6), 92), (*u(c, 1.6), 98), (*u(a, 1.6), 98)], WALNUT2, (*n, 0))
    front = VAULT + 15
    wall((front, -h), (f, -h), (0, 1))
    wall((front, h), (f, h), (0, -1))
    wall((b, -h), (VAULT - 15, -h), (0, 1), STEEL, wood=False)
    wall((b, h), (VAULT - 15, h), (0, -1), STEEL, wood=False)
    wall((b, -h), (b, h), (1, 0), STEEL, wood=False)

    # the wall in front of the vault with its round hole
    vy, vz, vr, half = VAULT_Y, VAULT_Z, VAULT_R - 6, 118
    corner = math.atan2(-vz, half)
    angles = sorted([2 * math.pi * i / 32 for i in range(33)] + [math.pi / 4, 3 * math.pi / 4, 2 * math.pi + corner, math.pi - corner])
    for x, face in ((VAULT + 15, 1), (VAULT - 15, -1)):
        c = WALL if face > 0 else STEEL
        for y0, y1 in ((-h, vy - half), (vy + half, h)):
            m.quad([(x, y0, 0), (x, y1, 0), (x, y1, up), (x, y0, up)], c, (face, 0, 0))
        m.quad([(x, vy - half, vz + half), (x, vy + half, vz + half), (x, vy + half, up), (x, vy - half, up)], c, (face, 0, 0))
        for a0, a1 in zip(angles, angles[1:]):
            if a1 - a0 < 1e-6:
                continue
            def edge(a):
                q = min(half / max(abs(math.cos(a)), 1e-9), (half if math.sin(a) > 0 else vz) / max(abs(math.sin(a)), 1e-9))
                return (x, vy + q * math.cos(a), vz + q * math.sin(a))
            def hole(a):
                return (x, vy + vr * math.cos(a), vz + vr * math.sin(a))
            m.quad([hole(a0), edge(a0), edge(a1), hole(a1)], STEEL2 if face > 0 else STEEL, (face, 0, 0))
    m.loft([tube_ring((x, vy, vz), (1, 0, 0), r, r, 40, ref=(0, 1, 0)) for x, r in
            ((VAULT + 15, vr + 22), (VAULT + 21, vr + 20), (VAULT + 21, vr + 2), (VAULT + 15, vr), (VAULT - 15, vr), (VAULT - 18, vr + 10), (VAULT - 15, vr + 12))], STEEL, smooth=False, cap0=False, cap1=False)
    m.box((VAULT, vy, 11), (30, 110, 20), STEEL2)                                  # a step, so that nobody stumbles
    m.box((VAULT + 26, vy, 6), (22, 100, 9), STEEL2)
    m.box((VAULT - 26, vy, 6), (22, 100, 9), STEEL2)
    m.box((front + 1, vy, 246), (3, 170, 20), DARK)
    m.text("TRESOR  1934", (front + 3, vy, 246), 12, GOLD)
    m.quad([(front + .6, vy + half, 0), (front + .6, h, 0), (front + .6, h, 92), (front + .6, vy + half, 92)], WALNUT, (1, 0, 0))
    m.quad([(front + .6, -h, 0), (front + .6, vy - half, 0), (front + .6, vy - half, 92), (front + .6, -h, 92)], WALNUT, (1, 0, 0))

    # ---- the counter: walnut and marble, glass above it ----
    low, last = GATE_HIGH, h
    m.box((cx, (low + last) / 2, 50), (52, last - low, 96), WALNUT)
    m.box((cx, (low + last) / 2, 101), (66, last - low + 4, 7), MARBLE)
    m.box((cx + 27, (low + last) / 2, 8), (3, last - low, 16), WALNUT2)
    k = 7
    for i in range(k):
        y = low + (i + .5) * (last - low) / k
        m.box((cx + 27, y, 55), (2.4, (last - low) / k - 14, 66), WALNUT2)
        m.box((cx + 28.4, y, 55), (.8, (last - low) / k - 24, 56), WALNUT)
    for y in (low + 3, 25, TELLER_Y - 75, TELLER_Y + 75, last - 3):
        m.box((cx, y, 162), (5, 5, 116), BRASS)
    m.box((cx, (low + last) / 2, 221), (7, last - low, 6), BRASS)
    for y0, y1, z0 in ((low + 6, 22, 105), (28, TELLER_Y - 78, 105), (TELLER_Y - 72, TELLER_Y + 72, 122), (TELLER_Y + 78, last - 6, 105)):
        for s in (-1, 1):
            m.quad([(cx + s * .5, y0, z0), (cx + s * .5, y1, z0), (cx + s * .5, y1, 218), (cx + s * .5, y0, 218)], PANE, (s, 0, 0))
    m.box((cx, TELLER_Y, 105.4), (40, 44, 1.6), STEEL)                            # the tray
    m.box((cx + 6, TELLER_Y + 96, 113), (18, 12, 16), DARK)
    board(m, (cx + 6, TELLER_Y, 236), 0, ["SCHALTER 1"], 11, GREEN, GOLD, wide=120)
    board(m, (cx + 6, 100, 236), 0, ["SCHALTER 2"], 11, GREEN, GOLD, wide=120)
    board(m, (cx + 4, 100, 150), 0, ["GESCHLOSSEN", "seit 2009"], 9, WHITE)
    board(m, (cx + 29, TELLER_Y, 70), 0, ["Diskretion:", "2 Meter, bitte."], 7, GREEN, GOLD)
    # what is behind it
    m.box((cx - 46, TELLER_Y + 70, 74), (44, 110, 4), WALNUT2)
    m.box((cx - 46, TELLER_Y + 118, 37), (40, 5, 74), WALNUT2)
    m.box((cx - 40, TELLER_Y + 70, 96), (5, 46, 32), DARK, yaw=8)
    m.box((cx - 43, TELLER_Y + 70, 96), (1, 42, 28), "#4f86a8", yaw=8)
    m.box((cx - 40, TELLER_Y + 70, 78), (14, 14, 5), DARK)
    m.box((cx - 60, TELLER_Y + 56, 77), (14, 38, 2.4), DARK)
    for i, c in enumerate(("#a8261f", "#2f6fa8", "#3f7a4a", "#c9a24a", "#a8261f", "#6d5033")):
        m.box((front + 16, 150 + i * 12, 141), (24, 9, 32), c)
        m.box((front + 28.3, 150 + i * 12, 148), (.6, 6, 10), WHITE)
    m.box((front + 16, 205, 122), (30, 160, 4), WALNUT2)
    m.box((front + 16, 205, 60), (30, 160, 120), WALNUT)
    for i in range(3):
        for j in range(3):
            m.box((front + 31.6, 152 + i * 53, 24 + j * 36), (1.4, 48, 31), WALNUT2)
            m.box((front + 33, 152 + i * 53, 28 + j * 36), (2, 14, 2), BRASS)

    # ---- beside the way through: a wall, and a rope ----
    m.box((cx, (-h + GATE_LOW) / 2, up / 2), (16, GATE_LOW + h, up), WALL)
    m.box((cx + 8.6, (-h + GATE_LOW) / 2, 46), (1.6, GATE_LOW + h, 92), WALNUT)
    m.box((cx, (GATE_LOW + GATE_HIGH) / 2, 252), (16, GATE_HIGH - GATE_LOW, 76), WALL)
    for y in (GATE_LOW + 2, GATE_HIGH - 2):
        m.box((cx, y, 107), (20, 5, 214), WALNUT2)
    m.box((cx, (GATE_LOW + GATE_HIGH) / 2, 212), (20, GATE_HIGH - GATE_LOW, 6), WALNUT2)
    board(m, (cx + 9.4, (GATE_LOW + GATE_HIGH) / 2, 238), 0, ["NUR PERSONAL", "UND GELD"], 9, GREEN, GOLD)
    portrait(m, (cx + 9.4, -372, 170))

    # ---- the hall ----
    def post(x, y):
        m.loft([tube_ring((x, y, z), (0, 0, 1), r, r, 10) for z, r in ((2, 15), (5, 15), (7, 4), (9, 2.2), (92, 2.2), (94, 4), (99, 4), (101, 1))], BRASS, smooth=False)
    ropes = [(80, TELLER_Y - 74), (158, TELLER_Y - 74), (235, TELLER_Y - 74)]
    for p in ropes:
        post(*p)
    for p, q in zip(ropes, ropes[1:]):
        for i in range(8):
            s0, s1 = i / 8, (i + 1) / 8
            sag = lambda s: 90 - 26 * 4 * s * (1 - s) * .8
            m.beam((p[0] + (q[0] - p[0]) * s0, p[1], sag(s0)), (p[0] + (q[0] - p[0]) * s1, p[1], sag(s1)), 3.4, 3.4, RED)
    # a sofa for those who wait, and a table with what they may read
    m.rbox((150, -h + 48, 26), (170, 74, 28), LEATHER, 6)
    m.rbox((150, -h + 18, 56), (170, 24, 58), LEATHER, 7)
    for s in (-1, 1):
        m.rbox((150 + s * 82, -h + 46, 42), (20, 74, 36), LEATHER, 6)
        m.rbox((150 + s * 36, -h + 52, 43), (68, 58, 12), "#383431", 5)
    # number machine, brochures, plants
    m.box((250, -108, 62), (20, 26, 124), GREEN)
    m.box((239, -108, 108), (2, 18, 14), WHITE)
    m.text("43", (237.8, -108, 108), 10, RED, yaw=180)
    board(m, (239, -108, 84), 180, ["NUMMERE", "ZIEH"], 5, GREEN, GOLD)
    m.box((250, 60, 70), (24, 70, 136), WALNUT)
    for j in range(3):
        for i in range(4):
            c = ("#a8261f", "#2f6fa8", "#c9a24a", "#3f7a4a")[(i + j) % 4]
            m.box((236.5, 35 + i * 16.6, 40 + j * 40), (2, 13, 26), c)
            m.box((235.3, 35 + i * 16.6, 46 + j * 40), (.6, 9, 5), WHITE)
    for x, y in ((258, -340), (258, h - 34), (44, h - 34)):
        plant(m, x, y)
    # what hangs on the walls
    for x, lines, back, ink in ((60, ["Ihr Geld", "ist bei uns", "sicher.", "Meistens."], GREEN, GOLD), (190, ["SÄULE 3b", "Sparen, bis Sie", "87 sind."], WHITE, DARK)):
        m.box((x, h - 2, 175), (104, 4, 74), WALNUT2)
        board(m, (x, h - 4.6, 175), -90, lines, 11, back, ink, wide=96)
    m.box((150, -h + 2, 178), (180, 4, 74), WALNUT2)                              # a painting: a mountain and a lake
    m.quad([(66, -h + 4.4, 145), (234, -h + 4.4, 145), (234, -h + 4.4, 211), (66, -h + 4.4, 211)], "#9cc3da", (0, 1, 0))
    for x0, x1, x2, z in ((80, 130, 190, 204), (140, 200, 234, 194)):
        m.quad([(x0, -h + 4.8, 166), (x2, -h + 4.8, 166), (x1, -h + 4.8, z)], "#7d8b95", (0, 1, 0))
        m.quad([(x1 - 11, -h + 5.2, z - 9), (x1 + 11, -h + 5.2, z - 9), (x1, -h + 5.2, z)], WHITE, (0, 1, 0))
    m.quad([(66, -h + 5.2, 145), (234, -h + 5.2, 145), (234, -h + 5.2, 166), (66, -h + 5.2, 166)], "#2f6f8a", (0, 1, 0))
    m.loft([tube_ring((front + z, 345, 250), (1, 0, 0), 20, 20, 24, ref=(0, 1, 0)) for z in (.5, 5)], WHITE, smooth=False)
    m.box((front + 5.6, 345, 256), (.6, 1.8, 12), DARK)
    m.box((front + 5.6, 352, 250), (.6, 15, 1.8), DARK)
    for x, y in ((120, -220), (120, 120), (120, 340), (-140, 150), (-140, -250), (-335, 60)):   # round lamps
        m.loft([tube_ring((x, y, z), (0, 0, 1), r, r, 16) for z, r in ((up - 18, 24), (up - 14, 28), (up, 28))], BRASS, smooth=False)
        m.loft([tube_ring((x, y, z), (0, 0, 1), r, r, 16) for z, r in ((up - 20, 1), (up - 19, 23), (up - 17, 25))], LAMP)
    for x, y, yaw in ((f - 14, 415, 215), (front + 14, -415, 40)):                # cameras
        m.box((x, y, 262), (22, 10, 10), WHITE, yaw=yaw, pitch=18)
        m.box((x, y, 272), (6, 6, 12), STEEL)

    # ---- the vault: boxes for whoever has something to hide, trolleys ----
    for i in range(22):
        for j in range(7):
            y, z = -h + 20 + i * 40, 30 + j * 34
            m.box((b + 3, y, z), (6, 37, 31), STEEL if (i * 5 + j * 3) % 7 else STEEL2)
            m.box((b + 6.6, y + 9, z), (1.4, 5, 7), BRASS)
            m.box((b + 6.4, y - 8, z + 7), (.8, 10, 5), WHITE)
    for x, y in PILES:
        m.box((x + 4, y, 62), (44, 66, 4), STEEL2)
        m.box((x + 4, y, 22), (44, 66, 4), STEEL2)
        for sx in (-1, 1):
            for sy in (-1, 1):
                m.box((x + 4 + sx * 20, y + sy * 31, 42), (3, 3, 74), DARK)
                m.loft([tube_ring((x + 4 + sx * 20, y + sy * 31 + d, 6), (0, 1, 0), 4.5, 4.5, 8) for d in (-1.5, 1.5)], DARK, smooth=False)
    m.box((-350, h - 60, 36), (60, 70, 68), "#b58d5c")
    board(m, (-318, h - 60, 40), 0, ["STEUER-CDs", "Nöd nach", "Dütschland!"], 5, WHITE)

    outside(m)
    return m


def portrait(m, p):
    """The founder. He looks as if he knew what you earn."""
    x, y, z = p
    m.box((x, y, z), (4, 76, 96), BRASS)
    m.box((x + 2.2, y, z), (1, 64, 84), "#33413c")
    m.quad([(x + 3, y - 28, z - 41), (x + 3, y + 28, z - 41), (x + 3, y + 21, z - 14), (x + 3, y + 7, z - 7), (x + 3, y - 7, z - 7), (x + 3, y - 21, z - 14)], DARK, (1, 0, 0))
    m.quad([(x + 3.2, y - 6, z - 9), (x + 3.2, y, z - 30), (x + 3.2, y + 6, z - 9)], WHITE, (1, 0, 0))
    m.quad([(x + 3.3 + 0, y + 11 * math.cos(a), z + 8 + 15 * math.sin(a)) for a in (2 * math.pi * i / 16 for i in range(16))], "#d9ab8b", (1, 0, 0))
    m.quad([(x + 3.6, y - 12, z + 13), (x + 3.6, y + 12, z + 13), (x + 3.6, y + 9, z + 24), (x + 3.6, y - 9, z + 24)], "#d8d5cc", (1, 0, 0))
    m.box((x + 3.8, y, z), (.6, 12, 4), "#d8d5cc")
    for s in (-1, 1):
        m.box((x + 3.8, y + s * 4.5, z + 9), (.6, 3, 1.6), DARK)


def plant(m, x, y):
    m.loft([tube_ring((x, y, z), (0, 0, 1), r, r, 12) for z, r in ((2, 15), (30, 20), (34, 20), (34, 17), (31, 16))], WHITE, smooth=False)
    m.loft([tube_ring((x, y, z), (0, 0, 1), r, r, 12) for z, r in ((31, 17), (32, 1))], "#4a3524")
    for i in range(14):
        a, tall, lean = i * 2.4, 70 + 38 * ((i * 7) % 5) / 4, 14 + 16 * ((i * 3) % 4) / 3
        c, s = math.cos(a), math.sin(a)
        p0, p1, p2 = (x, y, 32), (x + c * lean * .4, y + s * lean * .4, 32 + tall * .6), (x + c * lean, y + s * lean, 32 + tall)
        for n in (-1, 1):
            m.quad([(p0[0] - s * 2, p0[1] + c * 2, p0[2]), (p0[0] + s * 2, p0[1] - c * 2, p0[2]), (p1[0] + s * 6, p1[1] - c * 6, p1[2]), (p1[0] - s * 6, p1[1] + c * 6, p1[2])], LEAF, (c * n, s * n, .1 * n))
            m.quad([(p1[0] - s * 6, p1[1] + c * 6, p1[2]), (p1[0] + s * 6, p1[1] - c * 6, p1[2]), p2], "#4d8c45", (c * n, s * n, .1 * n))


def outside(m):
    b, f, h, up, t = BACK, FRONT, HALF_Y, HIGH, THICK
    ox, oy, bx, top = f + t, h + t, b - t, up + 34
    m.quad([(bx, -oy, 0), (ox, -oy, 0), (ox, -oy, top), (bx, -oy, top)], STONE, (0, -1, 0))
    m.quad([(bx, oy, 0), (ox, oy, 0), (ox, oy, top), (bx, oy, top)], STONE, (0, 1, 0))
    m.quad([(bx, -oy, 0), (bx, oy, 0), (bx, oy, top), (bx, -oy, top)], STONE, (-1, 0, 0))
    for s in (-1, 1):                                                            # blind windows with bars
        m.box(((bx + ox) / 2, s * (oy + 2), 24), (ox - bx + 8, 6, 48), STONE3)
        for x in (-280, -60, 160):
            m.box((x, s * (oy + 1), 170), (96, 4, 130), STONE2)
            m.box((x, s * (oy + 3), 170), (78, 2, 112), DARK)
            for i in range(6):
                m.box((x - 32 + i * 13, s * (oy + 5), 170), (2.4, 2.4, 112), STEEL2)
    m.box((bx - 2, 0, 24), (6, 2 * oy, 48), STONE3)

    mid = f + t / 2
    def pier(y0, y1, z0=0, z1=top):
        m.box((mid, (y0 + y1) / 2, (z0 + z1) / 2), (t, y1 - y0, z1 - z0), STONE)
        m.box((f - .3, (y0 + y1) / 2, (z0 + min(z1, up)) / 2), (1, y1 - y0, min(z1, up) - z0), WALL)
    pier(-oy, DOOR_LOW)
    pier(DOOR_HIGH, DOOR_HIGH + 24)
    pier(DOOR_LOW, DOOR_HIGH, DOOR_UP, top)
    pier(DOOR_HIGH + 24, 170, 0, 78)
    pier(DOOR_HIGH + 24, 170, DOOR_UP, top)
    pier(170, oy)
    for y in (DOOR_HIGH + 27, 20, 167):
        m.box((mid, y, (78 + DOOR_UP) / 2), (9, 6, DOOR_UP - 78), BRASS)
    for z in (81, DOOR_UP - 3):
        m.box((mid, 22, z), (9, 292, 6), BRASS)
    for n in (-1, 1):
        m.quad([(mid + n * .4, DOOR_HIGH + 27, 81), (mid + n * .4, 167, 81), (mid + n * .4, 167, DOOR_UP - 3), (mid + n * .4, DOOR_HIGH + 27, DOOR_UP - 3)], PANE, (n, 0, 0))
    for y in (DOOR_LOW + 2, DOOR_HIGH - 2):
        m.box((mid, y, DOOR_UP / 2), (t + 2, 4, DOOR_UP), BRASS)
    m.box((f - 9, (DOOR_LOW + DOOR_HIGH) / 2 + 68, DOOR_UP + 8), (14, 290, 18), BRASS)

    # columns, and a gable like a temple
    for y in (-430, -318, -128, 190, 310, 430):
        m.box((ox + 14, y, 12), (34, 40, 24), STONE3)
        m.loft([tube_ring((ox + 14, y, z), (0, 0, 1), r, r, 14) for z, r in ((24, 16), (30, 16), (32, 14), (150, 13.4), (262, 12), (264, 15), (270, 16))], STONE)
        m.box((ox + 14, y, 275), (36, 38, 10), STONE2)
    m.box((ox + 13, 0, 297), (40, 2 * oy + 10, 34), STONE)
    m.box((ox + 14, 0, 317), (48, 2 * oy + 26, 8), STONE2)
    m.box(((bx + ox) / 2, 0, top + 4), (ox - bx + 30, 2 * oy + 26, 8), STONE2)
    for x, face in ((ox + 28, 1), (ox + 2, -1)):
        m.quad([(x, -oy, top + 4), (x, oy, top + 4), (x, 0, top + 92)], STONE, (face, 0, 0))
    for s in (-1, 1):
        m.quad([(ox + 38, s * (oy + 13), top + 2), (ox - 6, s * (oy + 13), top + 2), (ox - 6, 0, top + 104), (ox + 38, 0, top + 104)], STONE3, (0, s * .2, 1))
        m.quad([(ox + 38, s * (oy + 13), top + 2), (ox + 38, 0, top + 104), (ox + 38, 0, top + 92), (ox + 38, s * (oy - 34), top + 2)], STONE2, (1, 0, 0))
    m.loft([tube_ring((x, 0, top + 40), (1, 0, 0), r, r, 24, ref=(0, 1, 0)) for x, r in ((ox + 28, 27), (ox + 32, 27), (ox + 32, 23), (ox + 30, 22), (ox + 30, .1))], GOLD, smooth=False)
    m.text("5.-", (ox + 31, 0, top + 40), 24, GREEN)
    m.text("KANTÖNLIBANK", (ox + 34, 0, 297), 27, GREEN)
    board(m, (ox + 1, 250, 160), 0, ["Mir hüeted dis Gäld.", "Und wänn's wäg isch,", "isch es wäg."], 6.6, GREEN, GOLD)
    board(m, (ox + 1, -376, 158), 0, ["OFFEN", "8.30 - 17.30", "Mittag: 12 - 13.30", "(nur Nerven)"], 6.2, GREEN, GOLD)


def door():
    """Origin = the middle of the opening, on the floor. It slides like the ones of the shops"""
    m = Model("BankDoor")
    w, h = DOOR_HIGH - DOOR_LOW + 10, DOOR_UP
    for s in (-1, 1):
        m.box((0, s * (w / 2 - 4), h / 2), (5, 8, h - 4), BRASS)
    for z in (8, h - 8):
        m.box((0, 0, z), (5, w - 12, 12), BRASS)
    for n in (-1, 1):
        m.quad([(n * .4, 8 - w / 2, 14), (n * .4, w / 2 - 8, 14), (n * .4, w / 2 - 8, h - 14), (n * .4, 8 - w / 2, h - 14)], PANE, (n, 0, 0))
        m.box((n * 5, w / 2 - 16, 105), (2, 3, 50), BRASS)
    board(m, (3, 0, 150), 0, ["KANTÖNLIBANK"], 9, GREEN, GOLD)
    board(m, (-3, 0, 150), 180, ["Uf Wiederluege.", "Uf Ihres Gäld au."], 7, GREEN, GOLD)
    return m


def vault_door():
    """Origin = its hinge, at the height of its middle. Closed it looks to +X and reaches to +Y."""
    m = Model("VaultDoor")
    c = VAULT_R + 5
    g = VAULT_R / 80
    ring = lambda x, r: tube_ring((x, c, 0), (1, 0, 0), r * g, r * g, 44, ref=(0, 1, 0))
    m.loft([ring(x, r) for x, r in ((-20, .1), (-20, 69), (-16, 72), (4, 73), (4, 79), (8, 80), (17, 80), (20, 77), (20, 60), (17, 58), (17, .1))], STEEL, smooth=False)
    m.loft([ring(x, r) for x, r in ((17.2, 44), (21, 43), (21, 36), (17.2, 35))], BRASS, smooth=False, cap0=False, cap1=False)
    for i in range(12):                                                          # bolts all around
        a = 2 * math.pi * i / 12
        y, z = math.cos(a), math.sin(a)
        m.loft([tube_ring((-8, c + y * r * g, z * r * g), (0, y, z), 5, 5, 10, ref=(1, 0, 0)) for r in (66, 77.5)], BRASS, smooth=False)
        m.loft([tube_ring((x, c + 69 * g * y, 69 * g * z), (1, 0, 0), r, r, 8, ref=(0, 1, 0)) for x, r in ((20, 3.6), (22.4, 3.2), (22.6, .1))], STEEL2, smooth=False)
    for z in (-44, 44):                                                          # hinges
        m.loft([tube_ring((6, 0, z + d), (0, 0, 1), 7, 7, 12) for d in (-16, 16)], STEEL2, smooth=False)
        m.box((10, 14, z), (8, 26, 18), STEEL2)
    m.text("SCHRÄNKLI & CIE", (17.4, c, 64), 7.5, GREEN)
    m.text("ZÜRICH 1934", (17.4, c, -64), 6.6, GREEN)
    return m


def vault_wheel():
    """Origin = its middle. It turns around X."""
    m = Model("VaultWheel")
    m.loft([tube_ring((x, 0, 0), (1, 0, 0), r, r, 16, ref=(0, 1, 0)) for x, r in ((0, 9), (12, 7), (15, 6), (16, .1))], BRASS, smooth=False)
    n = 24
    for i in range(n):
        a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
        m.beam((13, 27 * math.cos(a0), 27 * math.sin(a0)), (13, 27 * math.cos(a1), 27 * math.sin(a1)), 3.4, 3.4, STEEL2)
    for i in range(5):
        a = 2 * math.pi * i / 5
        c, s = math.cos(a), math.sin(a)
        m.beam((12, 5 * c, 5 * s), (13, 33 * c, 33 * s), 3, 3, STEEL2)
        m.rbox((13, 34 * c, 34 * s), (6, 6, 6), DARK, 2.5)
    return m


def cash_pile():
    """What is on one of the trolleys. Origin = the middle of its underside"""
    m = Model("CashPile")
    for j, (nx, ny) in enumerate(((3, 4), (3, 4), (3, 3), (2, 2))):
        for i in range(nx):
            for k in range(ny):
                q = (i * 7 + k * 3 + j * 5) % 11
                x, y = (i - (nx - 1) / 2) * 13, (k - (ny - 1) / 2) * 15.6
                m.box((x, y, 3 + j * 6), (12, 14.6, 5.6), NOTE if q % 3 else NOTE2, yaw=q * .8 - 4)
                m.box((x, y, 3 + j * 6), (12.3, 3.2, 5.9), BAND, yaw=q * .8 - 4)
    return m


def build_all():
    return [bank(), door(), vault_door(), vault_wheel(), cash_pile()]
