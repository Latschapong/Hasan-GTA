"""Cousin Edi's car wash in Dietikon. Origin = the middle of the place on the ground, +X = to the road. Centimetres.

Needs a flat place of 24 x 20 m. The numbers here are the same as in CarWash.cpp, but there +Y is right.
"""
import math

from hall import board, tyre
from lowpoly import Model, tube_ring

HALF_X, HALF_Y = 1200, 1000
TUNNEL_X, TUNNEL_Y, LONG, WIDE, HIGH = -350, 480, 1100, 520, 330     # the wash itself: its middle, and its size
HOUSE_X, HOUSE_Y, DEEP, BROAD, UP = -650, -420, 620, 860, 340        # office, phone repairs, shisha lounge

ASPHALT, WET, CONCRETE, WALL, GREEN, PINK, GOLD = "#55565a", "#3f4348", "#9b978f", "#d9d5c9", "#1f6b5a", "#e0559a", "#d6a637"
WHITE, DARK, STEEL, GLASS, BLUE, RED, YELLOW, LEAF = "#efece4", "#2a2b30", "#85898c", "#2c3b47", "#2f6fa8", "#b3271e", "#e2b71c", "#4d7236"


def brush(m, x, y, z0, z1, r, color, axis="z"):
    """A roll of bristles"""
    n = 18
    rings = []
    steps = max(2, int((z1 - z0) / 22))
    for i in range(steps + 1):
        h = z0 + (z1 - z0) * i / steps
        ring = []
        for k in range(n):
            a = 2 * math.pi * k / n
            q = r * (1.0 if (k + i) % 2 else .78)
            ring.append((x + q * math.cos(a), y + q * math.sin(a), h) if axis == "z" else (x + q * math.cos(a), h, y + q * math.sin(a)))
        rings.append(ring)
    m.loft(rings, lambda r_, s: color if (r_ + s // 3) % 2 else WHITE, smooth=False)


def palm(m, x, y):
    """Plastic. It came with the shisha lounge"""
    m.loft([tube_ring((x, y, h), (0, 0, 1), r, r, 10) for h, r in ((0, 34), (52, 42), (56, 42))], "#8d8a84", smooth=False)
    rings = [tube_ring((x + 10 * math.sin(i * .45), y, 50 + i * 38), (0, 0, 1), 11 - i * .7, 11 - i * .7, 8) for i in range(8)]
    m.loft(rings, "#7b5a3a", smooth=False)
    tx, tz = x + 10 * math.sin(7 * .45), 50 + 7 * 38
    for k in range(9):
        a = 2 * math.pi * k / 9
        c, s = math.cos(a), math.sin(a)
        prev = None
        for i in range(5):
            t = i / 4
            out, down, half = 8 + 135 * t, 26 * math.sin(t * 2.2) - 60 * t * t, 15 * math.sin(math.pi * min(1, .15 + t * .85)) + 1
            q = [(tx + c * out - s * half, y + s * out + c * half, tz + down - 6), (tx + c * out, y + s * out, tz + down), (tx + c * out + s * half, y + s * out - c * half, tz + down - 6)]
            if prev:
                for u in (0, 1):
                    f = [prev[u], prev[u + 1], q[u + 1], q[u]]
                    m.quad(f, LEAF if k % 2 else "#5f8340", (0, 0, 1))
                    m.quad(f, "#3b5a2c", (0, 0, -1))
            prev = q


def carwash():
    m = Model("CarWash")
    hx, hy = HALF_X, HALF_Y
    m.quad([(-hx, -hy, 1), (hx, -hy, 1), (hx, hy, 1), (-hx, hy, 1)], ASPHALT, (0, 0, 1))
    for y0, y1, x in ((-hy, hy, -hx),):
        m.box((x, (y0 + y1) / 2, 60), (16, y1 - y0, 120), CONCRETE)
    for s in (-1, 1):
        m.box((-200, s * hy, 60), (2 * hx - 400, 16, 120), CONCRETE)

    # ---- the wash: a tunnel, open at both ends ----
    x, y = TUNNEL_X, TUNNEL_Y
    a, b = x - LONG / 2, x + LONG / 2
    m.quad([(a, y - WIDE / 2, 1.6), (b, y - WIDE / 2, 1.6), (b, y + WIDE / 2, 1.6), (a, y + WIDE / 2, 1.6)], WET, (0, 0, 1))
    for k in (-95, 95):
        m.box((x, y + k, 4), (LONG, 12, 6), STEEL)
    for s in (-1, 1):
        m.box((x, y + s * WIDE / 2, HIGH / 2), (LONG, 22, HIGH), WALL)
        for i in range(4):
            m.box((a + LONG * (i + .5) / 4, y + s * (WIDE / 2 + (11.5 if s > 0 else 11.5)), 190), (180, 2, 120), GLASS)
            m.box((a + LONG * (i + .5) / 4, y + s * (WIDE / 2 - 11.5), 190), (180, 2, 120), GLASS)
        m.box((x, y + s * (WIDE / 2 - 11.4), 55), (LONG, 1.2, 100), BLUE)
    m.box((x, y, HIGH + 14), (LONG + 60, WIDE + 60, 30), GREEN)
    m.box((x, y, HIGH - 2), (LONG, WIDE - 22, 2), WALL)
    for e, s in ((a, -1), (b, 1)):
        for k in range(12):                                                     # rubber strips over the entrance
            yy = y - WIDE / 2 + 30 + k * (WIDE - 60) / 11
            m.box((e + s * 4, yy, HIGH - 42), (2, 36, 84), RED if k % 2 else WHITE)
    for px in (x - 180, x + 150):
        for s in (-1, 1):
            brush(m, px, y + s * 190, 14, 215, 46, BLUE if px < x else RED)
            m.box((px, y + s * 190, 225), (10, 10, 190), STEEL)
        m.box((px, y, HIGH - 26), (60, WIDE - 30, 26), STEEL)
    brush(m, x - 15, 262, y - 150, y + 150, 44, BLUE, axis="y")
    m.box((b + 32, y, HIGH + 72), (16, 600, 96), GREEN)
    m.text("EDIS AUTOWÄSCHE", (b + 41, y, HIGH + 88), 52, GOLD)
    m.text("Premium. Diamant. Lifestyle.", (b + 41, y, HIGH + 44), 24, WHITE)

    # ---- the house: three businesses, no customers ----
    x, y = HOUSE_X, HOUSE_Y
    front = x + DEEP / 2
    m.box((x, y, UP / 2), (DEEP, BROAD, UP), WALL)
    m.box((x, y, UP + 12), (DEEP + 60, BROAD + 40, 24), DARK)
    m.box((x, y, 16), (DEEP + 6, BROAD + 6, 32), CONCRETE)
    m.box((front + 60, y, UP - 34), (130, BROAD, 10), GREEN)
    for i in range(10):
        m.box((front + 126, y - BROAD / 2 + 43 + i * 86, UP - 52), (2, 43, 30), WHITE)
    for k, (name, c) in enumerate((("SHISHA LOUNGE VIP", PINK), ("HANDY KLINIK", BLUE), ("BÜRO", GOLD))):
        cy = y - BROAD / 2 + 150 + k * 280
        m.box((front + 2, cy, 135), (4, 236, 206), DARK)
        m.box((front + 4, cy - 34, 142), (3, 150, 170), GLASS)
        m.box((front + 4, cy + 80, 118), (3, 62, 216 - 8), GLASS if k < 2 else "#54707a")
        m.box((front + 7, cy + 56, 118), (4, 4, 30), STEEL)
        m.text(name, (front + 5, cy, 262), 24, c)
    board(m, (front + 8, y - BROAD / 2 + 116, 150), 0, ["Heute geschlossen.", "Morgen auch."], 9, WHITE)
    board(m, (front + 8, y - BROAD / 2 + 396, 150), 0, ["Display 99.-", "Schutzfolie 89.-", "Daten: weg"], 9, YELLOW)
    # neon above the roof
    m.box((front - 20, y, UP + 86), (12, 520, 110), DARK)
    m.text("OPEN 24/7", (front - 13, y, UP + 86), 92, PINK)
    for s in (-1, 1):
        m.box((front - 24, y + s * 200, UP + 30), (8, 8, 30), STEEL)

    # ---- the table where he counts, chairs, an umbrella ----
    tx, ty = -130, -330
    m.loft([tube_ring((tx, ty, h), (0, 0, 1), r, r, 20) for h, r in ((72, 58), (76, 58))], WHITE, smooth=False)
    m.box((tx, ty, 37), (8, 8, 72), STEEL)
    m.loft([tube_ring((tx, ty, h), (0, 0, 1), r, r, 12) for h, r in ((1, 26), (5, 26))], DARK, smooth=False)
    m.loft([tube_ring((tx, ty, 70 + h), (0, 0, 1), 3, 3, 8) for h in (0, 170)], WHITE)
    n = 10
    rim = [(tx + 150 * math.cos(2 * math.pi * i / n), ty + 150 * math.sin(2 * math.pi * i / n), 214) for i in range(n)]
    for i in range(n):
        q = (rim[i], rim[(i + 1) % n], (tx, ty, 254))
        m.quad(q, GREEN if i % 2 else WHITE, (0, 0, 1))
        m.quad(q, "#174f43" if i % 2 else "#c9c6bd", (0, 0, -1))
    for ang in (100, 190, 340):
        c, s = math.cos(math.radians(ang)), math.sin(math.radians(ang))
        cx, cy = tx + 105 * c, ty + 105 * s
        m.rbox((cx, cy, 44), (46, 46, 5), WHITE, 2, yaw=ang)
        m.rbox((cx + 24 * c, cy + 24 * s, 70), (5, 46, 52), WHITE, 2, yaw=ang)
        for u in (-1, 1):
            for v in (-1, 1):
                m.box((cx + 19 * (u * c - v * s), cy + 19 * (u * s + v * c), 22), (4, 4, 44), WHITE)
    m.box((tx + 12, ty - 20, 79), (18, 9, 5), "#7f9a6a", yaw=20)                 # money
    m.box((tx - 8, ty - 24, 78.5), (18, 9, 4), "#a56f86", yaw=-30)
    m.box((tx - 20, ty + 14, 78), (17, 9, 2.2), DARK, yaw=50)
    m.loft([tube_ring((tx + 22, ty + 18, h), (0, 0, 1), r, r, 10) for h, r in ((76, 9), (84, 11), (92, 5), (112, 2.5), (118, 7), (124, 7))], PINK)     # a shisha

    # ---- vacuum cleaners, price list, palms, tyres ----
    for i in range(3):
        vx = 150 + i * 330
        m.rbox((vx, 900, 88), (62, 56, 176), BLUE, 5)
        m.box((vx, 871, 120), (44, 2, 40), WHITE)
        m.text("SUUGER", (vx, 869.5, 126), 11, DARK, yaw=-90)
        m.text("1.-", (vx, 869.5, 112), 12, RED, yaw=-90)
        m.loft([tube_ring((vx - 36, 880 - 6 * math.sin(k * .8), 150 - k * 18), (0, 0, 1), 4, 4, 8) for k in range(8)], DARK)
        for s in (-1, 1):
            m.quad([(vx + s * 150 - 4, 560, 1.8), (vx + s * 150 + 4, 560, 1.8), (vx + s * 150 + 4, 850, 1.8), (vx + s * 150 - 4, 850, 1.8)], WHITE, (0, 0, 1))
    px, py = hx - 110, -160
    for s in (-1, 1):
        m.box((px, py + s * 88, 90), (10, 10, 180), STEEL)
    m.box((px, py, 262), (16, 240, 250), GREEN)
    for side in (0, 180):
        f = 1 if side == 0 else -1
        for i, (t, c, z) in enumerate((("EDIS", GOLD, 44), ("BASIC        9.-", WHITE, 19), ("PREMIUM   29.-", WHITE, 19), ("DIAMANT   89.-", WHITE, 19), ("(s gliiche wie Basic)", WHITE, 13))):
            m.text(t, (px + f * 8.8, py, 350 - i * 44 + (6 if i == 0 else 0)), z, c, yaw=side)
    palm(m, 640, -880)
    palm(m, -250, -880)
    for i, (gx, gy) in enumerate(((-1080, 100), (-1010, 110), (-1045, 50))):
        for k in range(4 - i):
            tyre(m, gx, gy, 12 + k * 21)
    return m


def build_all():
    return [carwash()]
