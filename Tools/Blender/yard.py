"""The yard where the police keep cars. Origin = its middle on the ground, +X = out through the gate, to the road. Centimetres.

Two parts: everything that stands still, and the gate, which slides to the right (seen from the road) or breaks off.
The numbers here are the same as in ImpoundYard.cpp.
"""
import math

from lowpoly import Model, tube_ring

HALF_X, HALF_Y, FENCE = 950, 1000, 220
GATE_LOW, GATE_HIGH = -500, 60                 # the opening, along Y (here +Y is left)
HUT_X, HUT_Y, HUT_DEEP, HUT_WIDE = 830, -680, 260, 320

ASPHALT, CONCRETE, SHEET, SHEET2, POST = "#55565a", "#9b978f", "#6d7a74", "#64716b", "#4c5357"
WALL, ROOF, GLASS, FRAME, DARK = "#c8c3b3", "#3a3d42", "#2c3b47", "#e4e0d6", "#2a2b30"
BLUE, WHITE, YELLOW, STEEL, RUBBER, LAMP = "#1f4f9c", "#efece4", "#e2b71c", "#85898c", "#1c1c1f", "#f2efe0"


def sheet_fence(m, a, b):
    """Corrugated sheet metal between posts, seen from both sides, on a low concrete wall."""
    (x0, y0), (x1, y1) = a, b
    length = math.hypot(x1 - x0, y1 - y0)
    dx, dy = (x1 - x0) / length, (y1 - y0) / length
    nx, ny = -dy, dx
    count = round(length / 13)
    line = [(x0 + dx * length * i / count + nx * (2.2 if i % 4 in (0, 1) else -2.2), y0 + dy * length * i / count + ny * (2.2 if i % 4 in (0, 1) else -2.2))
            for i in range(count + 1)]
    for side in (1, -1):
        grid = [[(x + nx * .3 * side, y + ny * .3 * side, z) for x, y in line] for z in (28, FENCE - 4)]
        m.patch(grid, lambda r, c: SHEET if c // 16 % 2 else SHEET2, (nx * side, ny * side, 0), smooth=False)
    yaw = math.degrees(math.atan2(dy, dx))
    mid = ((x0 + x1) / 2, (y0 + y1) / 2)
    m.box((*mid, 14), (length, 16, 30), CONCRETE, yaw=yaw)
    m.box((*mid, FENCE - 2), (length, 7, 4), POST, yaw=yaw)
    posts = max(1, round(length / 250))
    for i in range(posts + 1):
        m.box((x0 + dx * length * i / posts, y0 + dy * length * i / posts, FENCE / 2), (9, 9, FENCE + 2), POST, yaw=yaw)


def board(m, x, y, z, w, lines, back, ink, size, facing=0):
    """A flat board with text on the outside of something."""
    h = len(lines) * size * 1.25 + size * .8
    s = 1 if facing == 0 else -1
    m.box((x, y, z), (3, w, h), back)
    for i, line in enumerate(lines):
        m.text(line, (x + 1.9 * s, y, z + ((len(lines) - 1) / 2 - i) * size * 1.25), size, ink, yaw=facing)


def yard():
    m = Model("ImpoundYard")
    m.quad([(-HALF_X, -HALF_Y, 1), (HALF_X, -HALF_Y, 1), (HALF_X, HALF_Y, 1), (-HALF_X, HALF_Y, 1)], ASPHALT, (0, 0, 1))
    m.quad([(HALF_X, GATE_LOW - 30, 1), (HALF_X + 520, GATE_LOW - 90, 1), (HALF_X + 520, GATE_HIGH + 90, 1), (HALF_X, GATE_HIGH + 30, 1)], ASPHALT, (0, 0, 1))
    for i in range(6):                                                          # five places along the back
        y = -800 + i * 300
        m.quad([(-920, y - 5, 1.8), (-460, y - 5, 1.8), (-460, y + 5, 1.8), (-920, y + 5, 1.8)], WHITE, (0, 0, 1))
    m.box((HALF_X, (GATE_LOW + GATE_HIGH) / 2, 1), (10, GATE_HIGH - GATE_LOW, 3), STEEL)

    sheet_fence(m, (-HALF_X, -HALF_Y), (-HALF_X, HALF_Y))
    sheet_fence(m, (-HALF_X, HALF_Y), (HALF_X, HALF_Y))
    sheet_fence(m, (HALF_X, -HALF_Y), (-HALF_X, -HALF_Y))
    sheet_fence(m, (HALF_X, HALF_Y), (HALF_X, GATE_HIGH))
    sheet_fence(m, (HALF_X, HUT_Y - HUT_WIDE / 2), (HALF_X, -HALF_Y))
    for y in (GATE_LOW - 8, GATE_HIGH + 8):
        m.box((HALF_X, y, 122), (18, 18, 244), POST)
        m.box((HALF_X, y, 250), (14, 14, 12), YELLOW)

    # The hut of the guard, part of the front
    x, y, z = HUT_X, HUT_Y, 262
    m.box((x, y, z / 2), (HUT_DEEP, HUT_WIDE, z), WALL)
    m.box((x, y, z + 8), (HUT_DEEP + 50, HUT_WIDE + 40, 16), ROOF)
    m.box((x, y, 14), (HUT_DEEP + 6, HUT_WIDE + 6, 28), CONCRETE)
    front = x + HUT_DEEP / 2
    m.box((front + 1, y + 30, 158), (4, 190, 104), FRAME)
    m.box((front + 2.5, y + 30, 158), (4, 178, 92), GLASS)
    m.box((front + 5, y + 30, 158), (3, 5, 92), FRAME)
    m.box((front + 5, y + 30, 123), (2, 60, 16), DARK)                           # the slot for the money
    m.box((front + 16, y + 30, 103), (34, 200, 6), STEEL)
    board(m, front + 2, y - 108, 160, 82, ["Mo bis Fr", "08:00 - 11:47", "13:30 - 16:02", "", "Bitte warten.", "Immer."], WHITE, DARK, 11)
    m.box((x - HUT_DEEP / 2 - 1, y - 60, 105), (4, 92, 205), ROOF)                # the door, inside the yard
    m.box((x - HUT_DEEP / 2 - 4, y - 24, 105), (4, 10, 3), STEEL)
    m.box((x, y + HUT_WIDE / 2 + 1, 160), (120, 4, 80), GLASS)
    m.box((front + 6, y, z + 46), (10, HUT_WIDE + 30, 60), BLUE)
    m.text("Kantonspolizei Tsüri", (front + 11.4, y, z + 58), 27, WHITE)
    m.text("Fahrzeugverwahrung", (front + 11.4, y, z + 33), 21, WHITE)

    # The box with the lock of the gate
    m.box((HALF_X + 26, GATE_HIGH + 34, 55), (9, 9, 110), POST)
    m.rbox((HALF_X + 28, GATE_HIGH + 34, 124), (15, 24, 32), STEEL, 1.5)
    m.box((HALF_X + 36, GATE_HIGH + 34, 128), (1, 15, 12), DARK)
    m.box((HALF_X + 36, GATE_HIGH + 34, 114), (1.4, 5, 5), YELLOW)

    board(m, HALF_X + 6, 330, 142, 260, ["Der Hund hat Ferien.", "Bitte trotzdem Angst haben."], YELLOW, DARK, 16)

    # A lamp in the corner, tyres, a barrel
    m.loft([tube_ring((-820, 860, 0), (0, 0, 1), 8, 8, 8), tube_ring((-820, 860, 560), (0, 0, 1), 5, 5, 8)], POST)
    m.beam((-820, 860, 556), (-720, 780, 580), 7, 7, POST)
    m.box((-700, 764, 582), (70, 34, 9), POST, yaw=-39)
    m.box((-700, 764, 577), (58, 26, 2), LAMP, yaw=-39)
    for tx, ty, n in ((520, 900, 4), (590, 905, 3), (555, 842, 2)):
        for i in range(n):
            r = [[(tx + 32 * f * math.cos(a), ty + 32 * f * math.sin(a), 12 + i * 21 + g) for a in (k * math.pi / 6 for k in range(12))]
                 for f, g in ((.85, -10.5), (1, -5), (1, 5), (.85, 10.5))]
            m.loft(r, RUBBER, smooth=False)
    m.loft([tube_ring((690, 900, h), (0, 0, 1), k, k, 14) for h, k in ((1, 28), (30, 28), (31, 29.5), (33, 28), (58, 28), (59, 29.5), (61, 28), (88, 28))], BLUE)
    return m


def gate():
    """Origin = the middle of the opening on the ground."""
    m = Model("ImpoundGate")
    wide = GATE_HIGH - GATE_LOW
    for z in (14, 112, 208):
        m.box((0, 0, z), (6, wide, 7), POST)
    for y in (-wide / 2 + 4, wide / 2 - 4, 0):
        m.box((0, y, 111), (7, 7, 200), POST)
    bars = 36
    for i in range(1, bars):
        y = -wide / 2 + wide * i / bars
        m.box((0, y, 111), (2.6, 2.6, 194), STEEL, faces="xXyY")
    m.box((4.5, 0, 150), (2, 150, 40), WHITE)
    m.text("Usfahrt freihalte!", (5.7, 0, 150), 17, DARK)
    for y in (-wide / 2 + 60, wide / 2 - 60):
        m.loft([tube_ring((-4, y, 6), (1, 0, 0), 6, 6, 10, ref=(0, 1, 0)), tube_ring((4, y, 6), (1, 0, 0), 6, 6, 10, ref=(0, 1, 0))], DARK)
    return m


def build_all():
    return [yard(), gate()]
