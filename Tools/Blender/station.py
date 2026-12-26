"""The petrol station in front of its shop: a roof on two columns, two islands with pumps, and a column with prices that hurt.
Origin = the middle below the roof on the ground, +X = to the road. Centimetres. Needs a flat place of 17 x 14 m, and the shop stands behind it.

Parts: the forecourt, one pump (there are four), what is left of one, and the nozzle.
The numbers here are the same as in PetrolStation.cpp, but there +Y is right.
"""
import math

from hall import board, disc
from lowpoly import Model, tube_ring

ROOF_X, ROOF_Y, ROOF_Z = 430, 620, 470                            # half of the roof, and its underside
ISLANDS = (-215, 215)                                             # along X
PUMPS = 230                                                       # so far from the middle along Y, one on each side
TOTEM = (520, 640)

ORANGE, ORANGE2, WHITE, DARK, STEEL, STEEL2, CONCRETE, KERB, ASPHALT = "#e0641e", "#b84d14", "#f0eee8", "#26272b", "#9aa0a4", "#6f767b", "#a5a29a", "#c9c6bd", "#55575c"
LAMP, RED, YELLOW, GREEN, BLUE, RUBBER, SCREEN, OIL, BURNT, BURNT2 = "#f6f3e6", "#b3271e", "#e8c022", "#3f8a4a", "#2f6fa8", "#1b1b1d", "#8fb39a", "#3e4045", "#1d1a18", "#3b2a20"


def forecourt():
    m = Model("Forecourt")
    m.quad([(-ROOF_X - 160, -700, 1.5), (ROOF_X + 130, -700, 1.5), (ROOF_X + 130, 700, 1.5), (-ROOF_X - 160, 700, 1.5)], ASPHALT, (0, 0, 1))
    for y in (-350, 0, 350):
        m.box((-15, y, 1.7), (ROOF_X * 2 + 280, 3, .8), "#4a4c51")
    for x, y, r in ((-60, 260, 38), (40, -210, 30), (400, 180, 34), (-390, -260, 28), (330, -330, 20)):
        disc(m, x, y, 2.4, r, OIL)
    for x in (-420, 20, 400):                                                    # arrows
        m.box((x, 520, 2.4), (10, 90, .8), WHITE)
        m.quad([(x - 24, 475, 2.9), (x + 24, 475, 2.9), (x, 430, 2.9)], WHITE, (0, 0, 1))
    m.box((-ROOF_X - 100, 0, 2.2), (70, 900, 1), "#c7c3b5")                      # the way to the shop, along its door
    for i in range(9):
        m.box((-ROOF_X - 100, -400 + i * 100, 2.9), (70, 46, .8), YELLOW)

    # ---- islands, columns, what stands around on them ----
    for x in ISLANDS:
        m.rbox((x, 0, 8), (112, 640, 16), KERB, 5)
        for y in (-318, 318):
            m.loft([tube_ring((x, y, z), (0, 0, 1), 9, 9, 12) for z in (0, 92)], YELLOW, smooth=False)
            for z in (30, 62):
                m.loft([tube_ring((x, y, z + d), (0, 0, 1), 9.3, 9.3, 12) for d in (-7, 7)], DARK, smooth=False)
        m.box((x, 0, ROOF_Z / 2), (44, 60, ROOF_Z), WHITE)
        m.box((x, 0, 60), (47, 63, 88), ORANGE)
        for s in (-1, 1):
            board(m, (x + s * 23, 0, 175), 0 if s > 0 else 180, ["MOTOR AB", "HIRN AN"], 9, WHITE, RED)
        # a bucket for the windows, paper, a bin
        m.loft([tube_ring((x - 20, 62, z), (0, 0, 1), r, r, 12) for z, r in ((16, 11), (44, 14), (44, 12), (22, 10))], BLUE, smooth=False)
        m.beam((x - 16, 62, 26), (x - 30, 70, 74), 2.4, 2.4, WHITE)
        m.box((x - 31, 71, 75), (4, 24, 5), DARK, yaw=20)
        m.rbox((x + 10, 66, 52), (34, 30, 72), DARK, 3)
        m.box((x + 10, 66, 82), (35, 24, 7), "#4a4b50")
        for i, c in enumerate((RED, YELLOW, GREEN, BLUE)):                       # oil cans
            m.box((x + 2, -52 - i * 10, 82), (18, 9, 24), c)
        m.box((x + 2, -67, 67), (24, 46, 3), STEEL)
        m.box((x + 2, -67, 41), (20, 42, 50), STEEL2)

    # ---- the roof ----
    for z0, z1, grow, c in ((0, 14, 0, WHITE), (14, 66, 6, ORANGE), (66, 74, 9, WHITE)):
        m.box((0, 0, ROOF_Z + (z0 + z1) / 2), (2 * (ROOF_X + grow), 2 * (ROOF_Y + grow), z1 - z0), c)
    m.quad([(-ROOF_X + 8, -ROOF_Y + 8, ROOF_Z - .5), (ROOF_X - 8, -ROOF_Y + 8, ROOF_Z - .5), (ROOF_X - 8, ROOF_Y - 8, ROOF_Z - .5), (-ROOF_X + 8, ROOF_Y - 8, ROOF_Z - .5)], "#dfe1e0", (0, 0, -1))
    for x in (-330, 0, 330):
        for y in (-440, -150, 150, 440):
            m.box((x, y, ROOF_Z - 3), (78, 78, 6), STEEL)
            m.box((x, y, ROOF_Z - 6.6), (66, 66, 1.4), LAMP)
    m.text("SPRITZLI", (ROOF_X + 7, 120, ROOF_Z + 40), 44, WHITE)
    m.text("Tanke bis es weh tuet", (ROOF_X + 7, -330, ROOF_Z + 38), 20, WHITE)
    for s in (-1, 1):
        m.text("SPRITZLI", (-150, s * (ROOF_Y + 7), ROOF_Z + 40), 44, WHITE, yaw=90 * s)
        drop(m, 160, s * (ROOF_Y + 6.8), ROOF_Z + 38, s)
    for i, y in enumerate((PUMPS, -PUMPS)):                                      # numbers above the pumps
        for k, x in enumerate(ISLANDS):
            for s in (-1, 1):
                m.box((x, y, ROOF_Z - 34), (5, 42, 42), ORANGE)
                m.text(str(1 + i + 2 * k), (x + s * 3, y, ROOF_Z - 34), 30, WHITE, yaw=0 if s > 0 else 180)
            m.box((x, y, ROOF_Z - 7), (3, 3, 14), STEEL)

    # ---- the prices ----
    tx, ty = TOTEM
    m.box((tx, ty, 6), (70, 190, 12), CONCRETE)
    m.box((tx, ty, 290), (34, 160, 560), ORANGE)
    m.box((tx, ty, 500), (37, 164, 110), WHITE)
    for s in (-1, 1):
        yaw = 0 if s > 0 else 180
        m.text("SPRITZLI", (tx + s * 19, ty, 524), 25, ORANGE, yaw=yaw)
        m.text("am Limit", (tx + s * 19, ty, 482), 17, DARK, yaw=yaw)
        for i, (name, price) in enumerate((("Bleifrei", "2.29"), ("Super", "2.49"), ("Diesel", "2.59"), ("Kafi", "5.80"), ("Luft", "1.-"))):
            z = 400 - i * 62
            m.box((tx + s * 18, ty, z), (2, 146, 52), DARK)
            m.text(name, (tx + s * 19.4, ty + s * 34, z), 15, WHITE, yaw=yaw)
            m.text(price, (tx + s * 19.4, ty - s * 38, z), 24, YELLOW, yaw=yaw)
    # air and water, a rack with gas bottles beside it
    m.rbox((-ROOF_X - 40, 640, 70), (40, 50, 140), RED, 4)
    board(m, (-ROOF_X - 19, 640, 104), 0, ["LUFT 1.-", "Schnuufe", "gratis"], 7, WHITE)
    return m


def drop(m, x, y, z, s):
    """The sign: a drop with a face"""
    pts = [(math.sin(a) * 20 * (1 - .0 * a), -math.cos(a) * 20) for a in (math.radians(d) for d in range(-140, 141, 20))]
    m.quad([(x + p, y, z - 4 + q) for p, q in pts] + [(x, y, z + 26)], WHITE, (0, s, 0))
    for k in (-1, 1):
        m.box((x + k * 7, y + s * .4, z), (4, .8, 6), DARK)
    m.box((x, y + s * .4, z - 11), (12, .8, 2.4), DARK)


def pump():
    """Origin = its middle on top of the island. Customers stand on both sides, +X and -X"""
    m = Model("Pump")
    m.box((0, 0, 4), (58, 108, 8), DARK)
    m.rbox((0, 0, 66), (50, 100, 120), WHITE, 5)
    m.rbox((0, 0, 148), (44, 104, 46), ORANGE, 5)
    m.box((0, 0, 172), (30, 80, 3), DARK)
    for s in (-1, 1):
        yaw = 0 if s > 0 else 180
        m.box((s * 22.6, 0, 150), (1.4, 74, 30), DARK)
        for i, t in enumerate(("  87.40", "  38.17")):
            m.box((s * 23.6, 0, 157 - i * 14), (.8, 50, 11), SCREEN)
            m.text(t.strip(), (s * 24.2, s * -6, 157 - i * 14), 8.5, DARK, yaw=yaw)
        m.text("SPRITZLI", (s * 25.6, 0, 112), 13, ORANGE, yaw=yaw)
        for i, c in enumerate((GREEN, BLUE, DARK)):                              # three nozzles, with hoses
            y = -30 + i * 30
            m.box((s * 26, y, 84), (3, 20, 34), STEEL2)
            nozzle_at(m, (s * 29, y, 86), s, c)
            pts = [(s * 29, y + 2, 71), (s * 33, y + 4, 40), (s * 35, y + 8, 20), (s * 31, y + 12, 26), (s * 26, y + 13, 46)]
            for a, b in zip(pts, pts[1:]):
                m.rbeam(a, b, 3.2, 3.2, RUBBER)
        m.box((s * 25.4, 36, 124), (.8, 16, 12), YELLOW)
        m.text("!", (s * 26, 36, 124), 9, DARK, yaw=yaw)
    for s in (-1, 1):
        m.box((0, s * 51, 70), (30, 2, 90), ORANGE)
    return m


def nozzle_at(m, p, s, color):
    x, y, z = p
    m.rbox((x, y, z), (6, 7, 20), color, 1.5)
    m.rbeam((x, y, z + 8), (x + s * 5, y, z + 15), 4.5, 4.5, color)
    m.rbeam((x + s * 5, y, z + 15), (x + s * 1, y, z + 24), 2.6, 2.6, STEEL)


def nozzle():
    """In his right hand. Origin = the grip, the pipe looks to +X and down"""
    m = Model("Nozzle")
    m.rbeam((-10, 0, -1), (7, 0, 2), 5, 5, GREEN)
    m.rbeam((7, 0, 2), (15, 0, 4), 4, 4, STEEL2)
    m.rbeam((15, 0, 4), (32, 0, -8), 2.8, 2.8, STEEL)
    m.rbeam((-8, 0, -6), (6, 0, -5), 1.6, 1.6, DARK)
    m.rbeam((-10, 0, -1), (-8, 0, -6), 1.6, 1.6, DARK)
    m.rbeam((6, 0, -5), (8, 0, 1), 1.6, 1.6, DARK)
    return m


def wreck():
    """What is left of a pump"""
    m = Model("PumpWreck")
    m.box((0, 0, 4), (58, 108, 8), BURNT)
    n = 14
    rings = []
    for z, k in ((8, 1.0), (26, .96), (44, .86)):
        ring = []
        for i in range(n):
            a = 2 * math.pi * i / n
            c, s = math.cos(a), math.sin(a)
            q = 1 / max(abs(c) / 25, abs(s) / 49)
            j = 0 if z < 40 else 13 * math.sin(i * 2.7) + 9 * math.sin(i * 5.1)
            ring.append((c * q * k, s * q * k, z + j))
        rings.append(ring)
    m.loft(rings, lambda r, s: BURNT if (s + r) % 3 else BURNT2, smooth=False, cap0=False, cap1=False)
    m.loft([[(x * .93, y * .96, z - .5) for x, y, z in r] for r in rings[::-1]], BURNT2, smooth=False, cap0=False, cap1=False)
    m.rbox((4, -10, 22), (26, 40, 26), "#2b2723", 3, yaw=24)
    for i in range(7):
        a = i * .9
        m.rbeam((6 * math.cos(a), 22 * math.sin(a), 10), (18 * math.cos(a * 2), 36 * math.sin(a), 46 + 9 * math.sin(i * 3)), 2, 2, STEEL2 if i % 2 else BURNT)
    m.box((44, 46, 3), (46, 60, 2), BURNT2, yaw=33, pitch=6)
    m.box((-46, -30, 4), (40, 52, 2), ORANGE2, yaw=-20, pitch=-7)
    return m


def build_all():
    return [forecourt(), pump(), wreck(), nozzle()]
