"""The garage of house number 14, where Hasan lives. Origin = the middle of its floor on the ground, +X = out through the gate, to the road. Centimetres.

Two parts: the hall itself, and Hasan's corner in it (made only once, by hand, out of what others threw away).
The numbers here are the same as in Tiefgarage.cpp, but there +Y is right.
"""
import math

from lowpoly import Model, tube_ring

HALF_X, HALF_Y, HIGH, ROOF = 950, 800, 285, 45     # inside; the roof is as thick as ROOF
GATE, GATE_HIGH = 260, 245                         # half of its width
LANE = 290                                         # half of the lane, behind it are the bays
BAY, FIRST = 250, -900
COLUMNS = [(x, s * 312) for x in (-650, -150, 350, 850) for s in (-1, 1)]
LAMPS = [(-690, 0), (-230, 0), (230, 0), (690, 0)]
FUSES = (-HALF_X + 14, 180, 150)

FLOOR, FLOOR2, WALL, WALL2, OUTSIDE, CEILING = "#74757a", "#5e6066", "#cfcabb", "#5f7f8a", "#a19d94", "#b4b1a8"
LINE, YELLOW, DARK, STEEL, WHITE, RED, BLUE = "#e6e3da", "#e2b71c", "#2a2b30", "#85898c", "#efece4", "#b3271e", "#1f4f9c"
GRASS, GRAVEL, WOOD, LAMP, OIL, RUBBER = "#6f8a4a", "#8d8a84", "#7b5a3a", "#f2efe0", "#3c3d42", "#1c1c1f"


def board(m, center, yaw, lines, size, back=WHITE, ink=DARK, wide=0):
    """A flat sign with text, seen from where yaw points."""
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    high = len(lines) * size * 1.3 + size
    wide = wide or max(len(l) for l in lines) * size * 0.56 + size
    m.box(center, (2, wide, high), back, yaw=yaw)
    for i, line in enumerate(lines):
        if line:
            m.text(line, (center[0] + c * 1.4, center[1] + s * 1.4, center[2] + ((len(lines) - 1) / 2 - i) * size * 1.3), size, ink, yaw=yaw)


def disc(m, x, y, z, r, color, n=14):
    m.quad([(x + r * math.cos(2 * math.pi * i / n) * (1 + .14 * math.sin(i * 2.4)), y + r * math.sin(2 * math.pi * i / n) * (1 + .1 * math.cos(i * 1.7)), z) for i in range(n)], color, (0, 0, 1))


def tyre(m, x, y, z, flat=True):
    axis, ref = ((0, 0, 1), (1, 0, 0)) if flat else ((1, 0, 0), (0, 1, 0))
    d = (0, 0, 1) if flat else (1, 0, 0)
    m.loft([tube_ring((x + d[0] * g, y, z + d[2] * g), axis, 32 * f, 32 * f, 14, ref=ref) for f, g in ((.55, -8), (.86, -10.5), (1, -5), (1, 5), (.86, 10.5), (.55, 8))], RUBBER, smooth=False)


def hall():
    m = Model("Tiefgarage")
    hx, hy = HALF_X, HALF_Y

    # ---- floor, bays, the way out ----
    m.quad([(-hx, -hy, 1), (hx, -hy, 1), (hx, hy, 1), (-hx, hy, 1)], FLOOR, (0, 0, 1))
    m.quad([(hx, -GATE - 40, 1), (hx + 180, -GATE - 90, 1), (hx + 180, GATE + 90, 1), (hx, GATE + 40, 1)], "#55565a", (0, 0, 1))
    m.quad([(-hx, -LANE, 1.4), (hx, -LANE, 1.4), (hx, LANE, 1.4), (-hx, LANE, 1.4)], FLOOR2, (0, 0, 1))
    for s in (-1, 1):
        for i in range(8):
            x = FIRST + i * BAY
            if x < hx:
                m.quad([(x - 5, s * LANE, 1.9), (x + 5, s * LANE, 1.9), (x + 5, s * (hy - 12), 1.9), (x - 5, s * (hy - 12), 1.9)], LINE, (0, 0, 1))
        for i in range(7):
            if s < 0 and i < 2:
                continue                                                        # Hasan lives there
            m.text(str((i + 1) + (7 if s > 0 else 0)), (FIRST + (i + .5) * BAY, s * (hy - 10.5), 170), 42, DARK, yaw=-90 * s)
    for i in range(3):                                                          # arrows to the exit
        x = -520 + i * 470
        m.quad([(x, 118, 2), (x + 110, 118, 2), (x + 110, 132, 2), (x, 132, 2)], LINE, (0, 0, 1))
        m.quad([(x + 110, 100, 2), (x + 160, 125, 2), (x + 110, 150, 2)], LINE, (0, 0, 1))
    for x, y, r in ((-275, 520, 34), (240, -560, 46), (480, 505, 28), (735, -470, 38), (-40, -40, 25)):
        disc(m, x, y, 2.2, r, OIL)

    # ---- walls: light above, a painted strip below ----
    def wall(x0, y0, x1, y1, facing):
        n = (*facing, 0)
        for z0, z1, c in ((0, 105, WALL2), (105, 112, YELLOW), (112, HIGH, WALL)):
            m.quad([(x0, y0, z0), (x1, y1, z0), (x1, y1, z1), (x0, y0, z1)], c, n)
    wall(-hx, -hy, hx, -hy, (0, 1))
    wall(-hx, hy, hx, hy, (0, -1))
    wall(-hx, -hy, -hx, hy, (1, 0))
    wall(hx, -hy, hx, -GATE, (-1, 0))
    wall(hx, GATE, hx, hy, (-1, 0))
    m.quad([(-hx, -hy, HIGH), (hx, -hy, HIGH), (hx, hy, HIGH), (-hx, hy, HIGH)], CEILING, (0, 0, -1))
    m.quad([(hx, -GATE, GATE_HIGH), (hx, GATE, GATE_HIGH), (hx, GATE, HIGH), (hx, -GATE, HIGH)], WALL, (-1, 0, 0))
    out = 24                                                                    # the walls are this thick
    ox, oy, top = hx + out, hy + out, HIGH + ROOF
    for a, b, n in (((-ox, -oy), (ox, -oy), (0, -1)), ((-ox, oy), (ox, oy), (0, 1)), ((-ox, -oy), (-ox, oy), (-1, 0))):
        m.quad([(*a, 0), (*b, 0), (*b, top), (*a, top)], OUTSIDE, (*n, 0))
    for a, b in ((-oy, -GATE), (GATE, oy)):
        m.quad([(ox, a, 0), (ox, b, 0), (ox, b, top), (ox, a, top)], OUTSIDE, (1, 0, 0))
    m.quad([(ox, -GATE, GATE_HIGH), (ox, GATE, GATE_HIGH), (ox, GATE, top), (ox, -GATE, top)], OUTSIDE, (1, 0, 0))
    m.quad([(hx, -GATE, GATE_HIGH), (ox, -GATE, GATE_HIGH), (ox, GATE, GATE_HIGH), (hx, GATE, GATE_HIGH)], CEILING, (0, 0, -1))
    for s in (-1, 1):
        m.quad([(hx, s * GATE, 0), (ox, s * GATE, 0), (ox, s * GATE, GATE_HIGH), (hx, s * GATE, GATE_HIGH)], OUTSIDE, (0, -s, 0))
        for k in range(6):                                                      # black and yellow: here many have scratched along
            m.box((ox + 1, s * (GATE + 9), 14 + k * 26), (3, 16, 26), YELLOW if k % 2 else DARK)
    for i in range(1, 6):                                                       # joints in the concrete
        x = -ox + 2 * ox * i / 6
        for s in (-1, 1):
            m.box((x, s * (oy + .3), top / 2), (3, 1, top), "#7f7b73")

    # ---- the roller gate, stuck at the top since 2019 ----
    m.box((hx - 26, 0, GATE_HIGH + 20), (46, 2 * GATE + 30, 40), STEEL)
    for s in (-1, 1):
        m.box((hx - 6, s * (GATE + 6), GATE_HIGH / 2), (12, 12, GATE_HIGH), STEEL)
    m.box((hx - 4, 0, GATE_HIGH - 8), (5, 2 * GATE, 16), "#9da1a3")
    board(m, (hx - 3, -GATE - 95, 150), 180, ["Tor defekt.", "Techniker ist", "informiert.", "(2019)"], 11, YELLOW)

    # ---- columns ----
    for x, y in COLUMNS:
        m.box((x, y, HIGH / 2), (34, 34, HIGH), "#bdb9ae", faces="xXyY")
        for k in range(4):
            m.box((x, y, 16 + k * 30), (35.5, 35.5, 30), YELLOW if k % 2 else DARK, faces="xXyY")

    # ---- below the ceiling: beams, pipes, a cable tray, lamps ----
    for x in (-650, -150, 350, 850):
        m.box((x, 0, HIGH - 12), (30, 2 * hy, 24), "#a8a59c", faces="xXyYz")
    for y, z, r, c in ((-262, HIGH - 34, 7, RED), (-240, HIGH - 31, 4, STEEL), (262, HIGH - 36, 10, "#c9ccc6")):
        m.loft([tube_ring((-hx, y, z), (1, 0, 0), r, r, 8, ref=(0, 1, 0)), tube_ring((hx, y, z), (1, 0, 0), r, r, 8, ref=(0, 1, 0))], c, cap0=False, cap1=False)
    m.box((0, 205, HIGH - 30), (2 * hx, 26, 5), STEEL)
    for x, y in LAMPS:
        m.box((x, y, HIGH - 20), (150, 18, 8), WHITE)
        m.box((x, y, HIGH - 25), (144, 7, 4), LAMP)
        m.box((x + 86, y, HIGH - 24), (9, 9, 9), DARK)                          # the sensor
        m.box((x, y, HIGH - 8), (4, 4, 18), STEEL)

    # ---- on the back wall: door to the stairs, fuses, bins ----
    m.box((-hx + 3, -60, 105), (6, 100, 210), "#54707a")
    m.box((-hx + 7, -20, 104), (5, 12, 4), STEEL)
    m.text("TREPPENHAUS", (-hx + 2, -60, 226), 17, DARK)
    x, y, z = FUSES
    m.box((x, y, z), (22, 62, 84), "#b9bcb8")
    m.box((x + 11.5, y + 24, z), (2, 5, 9), DARK)
    m.quad([(x + 11.6, y - 12, z + 24), (x + 11.6, y + 12, z + 24), (x + 11.6, y, z + 44)], YELLOW, (1, 0, 0))
    m.text("Licht", (x + 11.8, y, z - 14), 11, DARK)
    board(m, (-hx + 2, 330, 172), 0, ["Hausordnung", "Art. 7: Keine Reparaturen", "in der Einstellhalle.", "Art. 8: Nicht wohnen.", "Art. 9: Auch nicht kurz."], 9.5, BLUE, WHITE)
    for i, c in enumerate(("#4d7236", "#8a5a30", STEEL)):
        yy = 442 + i * 84
        m.box((-hx + 46, yy, 52), (62, 70, 100), c, taper=1.08)
        m.box((-hx + 46, yy, 106), (72, 78, 8), DARK)

    # ---- what people keep in a garage ----
    def cage(cx, cy, wide):
        for a in (-1, 1):
            for b in (-1, 1):
                m.box((cx + a * wide / 2, cy + b * 34, 95), (4, 4, 190), STEEL)
        for h in (6, 98, 188):
            m.box((cx, cy, h), (wide, 68, 4), STEEL)
    cage(-275, hy - 46, 180)
    for i in range(4):
        tyre(m, -340 + i * 44, hy - 46, 41, flat=False)
        tyre(m, -340 + i * 44, hy - 46, 133, flat=False)
    m.rbox((600, hy - 40, 232), (190, 62, 36), DARK, 14)                         # a ski box that never comes home
    for s in (-1, 1):
        m.box((600 + s * 60, hy - 34, 206), (6, 50, 8), STEEL)
    for k, c in enumerate((RED, WHITE)):
        m.beam((840 + k * 9, hy - 12, 4), (820 + k * 9, hy - 6, 178), 8, 2.5, c)

    # ---- outside ----
    m.box((ox + 6, 0, GATE_HIGH + 42), (10, 660, 62), BLUE)
    m.text("TIEFGARAGE  Nr. 14", (ox + 11.6, 0, GATE_HIGH + 55), 34, WHITE)
    m.text("Wegen Grundwasser ebenerdig.", (ox + 11.6, 0, GATE_HIGH + 25), 17, WHITE)
    board(m, (ox + 2, -430, 165), 0, ["Hausordnung", "22:00 - 07:00 Nachtruhe", "12:00 - 13:00 Mittagsruhe", "Sonntag: Ruhe", "Montag: Vorbereitung", "auf die Ruhe"], 12, WHITE)
    board(m, (ox + 2, 420, 170), 0, ["Besucher", "max. 11 Minuten"], 17, YELLOW)

    # ---- the roof is a garden: lawn, a clothes dryer, the laundry room ----
    m.quad([(-ox, -oy, top), (ox, -oy, top), (ox, oy, top), (-ox, oy, top)], GRAVEL, (0, 0, 1))
    m.quad([(-ox + 70, -oy + 70, top + 2), (ox - 70, -oy + 70, top + 2), (ox - 70, oy - 70, top + 2), (-ox + 70, oy - 70, top + 2)], GRASS, (0, 0, 1))
    for s in (-1, 1):
        m.box((0, s * (oy - 9), top + 22), (2 * ox, 18, 44), OUTSIDE)
        m.box((s * (ox - 9), 0, top + 22), (17.5, 2 * oy - 36, 44), OUTSIDE)
    m.box((-620, 420, top + 115), (420, 380, 230), "#c9bfa8")
    m.box((-620, 420, top + 238), (460, 420, 16), DARK)
    m.box((-409, 470, top + 104), (4, 92, 204), "#54707a")
    m.box((-409, 330, top + 150), (4, 90, 60), "#2c3b47")
    m.text("WASCHKÜCHE", (-408, 420, top + 218), 15, DARK)
    board(m, (-407, 330, top + 95), 0, ["Waschplan", "Mo: Hufschmid", "Di: Hufschmid", "Mi: Reserve", "(Hufschmid)"], 7, WHITE)
    sx, sy = 260, 260                                                           # the dryer: one pole, four arms, too many lines
    m.box((sx, sy, top + 95), (6, 6, 190), STEEL)
    for a in range(4):
        c, s = math.cos(math.pi / 4 + a * math.pi / 2), math.sin(math.pi / 4 + a * math.pi / 2)
        m.beam((sx, sy, top + 130), (sx + 150 * c, sy + 150 * s, top + 188), 4, 4, STEEL)
        c2, s2 = math.cos(3 * math.pi / 4 + a * math.pi / 2), math.sin(3 * math.pi / 4 + a * math.pi / 2)
        for r in (60, 90, 120, 148):
            h = top + 130 + 58 * r / 150
            m.beam((sx + r * c, sy + r * s, h), (sx + r * c2, sy + r * s2, h), 1, 1, WHITE)
    for k, (dx, w, h, c) in enumerate(((-70, 46, 60, WHITE), (-10, 40, 70, "#a56f86"), (45, 50, 48, "#c9d6e4"))):
        m.slab([(sx + dx - w / 2, sy + 104, top + 184 - h), (sx + dx + w / 2, sy + 104, top + 184 - h), (sx + dx + w / 2, sy + 104, top + 184), (sx + dx - w / 2, sy + 104, top + 184)], 1.2, c)
    for gx, gy in ((640, -420), (-500, -460)):                                  # air shafts
        m.box((gx, gy, top + 34), (120, 120, 68), OUTSIDE)
        m.box((gx, gy, top + 74), (140, 140, 10), STEEL)
    m.loft([tube_ring((760, 90, top + 2), (0, 0, 1), 5, 5, 8), tube_ring((760, 90, top + 50), (0, 0, 1), 5, 5, 8)], RED)     # a gnome keeps watch
    m.loft([tube_ring((760, 90, top + h), (0, 0, 1), r, r, 10) for h, r in ((2, 13), (22, 15), (36, 9), (44, 10), (54, 8))], BLUE)
    m.loft([tube_ring((760, 90, top + h), (0, 0, 1), r, r, 10) for h, r in ((53, 10), (60, 8), (84, 1))], RED)
    return m


def home():
    """Hasan's corner: two bays at the back on the right (seen from the gate: -Y). His car stands in the next one."""
    m = Model("HasansHome")
    x0, x1, back = -900, -400, -HALF_Y
    # a carpet from the bulky waste collection
    m.quad([(-800, -700, 3), (-520, -720, 3), (-505, -470, 3), (-790, -455, 3)], "#6d2b30", (0, 0, 1))
    m.quad([(-780, -685, 3.4), (-538, -702, 3.4), (-525, -488, 3.4), (-771, -473, 3.4)], "#8c6a3a", (0, 0, 1))
    m.quad([(-762, -667, 3.8), (-556, -684, 3.8), (-543, -505, 3.8), (-752, -491, 3.8)], "#5a2328", (0, 0, 1))
    # the sofa: the back seat of a Göppel, on pallets
    for k in range(3):
        m.box((-650, -772 + k * 34, 8), (200, 14, 12), WOOD)
    m.box((-650, -738, 17), (205, 92, 5), WOOD)
    for i in range(3):
        m.rbox((-714 + i * 64, -730, 32), (62, 66, 26), "#33363d", 8)
        m.rbox((-714 + i * 64, -772, 66), (62, 22, 62), "#33363d", 8)
    for i in (0, 2):
        m.rbox((-714 + i * 64, -774, 103), (26, 9, 18), "#26282d", 4)
    m.box((-690, -712, 46), (34, 30, 3), "#b3271e", yaw=20)                     # a pillow
    # a table out of a wheel and a pane of glass, and what was for dinner
    tyre(m, -655, -585, 13)
    tyre(m, -655, -585, 35)
    m.rbox((-655, -585, 48), (88, 62, 3), "#2c3b47", 1)
    m.box((-672, -590, 52), (30, 30, 4), "#c9a26a", yaw=12)
    m.loft([tube_ring((-630, -575, h), (0, 0, 1), r, r, 8) for h, r in ((50, 3.2), (62, 3.2), (65, 1.4), (70, 1.4))], "#3f6b35")
    # fridge with everything that matters
    m.rbox((-866, -762, 62), (56, 58, 124), "#e4e2dc", 4)
    m.box((-837, -762, 88), (2, 56, 2), STEEL)
    m.box((-835, -782, 104), (4, 4, 26), STEEL)
    for y, z, c in ((-770, 60, RED), (-752, 48, YELLOW), (-766, 34, "#3a78a8")):
        m.box((-837, y, z), (1.5, 13, 10), c, yaw=0)
    m.box((-866, -762, 131), (40, 34, 14), DARK)                                # a radio on top
    # the shower: a hose, a bucket, a curtain with ducks
    hx, hy = -858, -560
    for a, b in ((-40, -40), (40, -40), (40, 40), (-40, 40)):
        m.box((hx + a, hy + b, 108), (4, 4, 216), STEEL)
    for a, b, wx, wy in ((0, -40, 80, 4), (0, 40, 80, 4), (40, 0, 4, 80)):
        m.box((hx + a, hy + b, 215), (wx, wy, 4), STEEL)
    m.box((hx, hy, 5), (84, 84, 8), "#9fb0b5")
    grid = [[(hx - 40 + 80 * i / 16, hy - 41 - 2.5 * (i % 2), z) for i in range(17)] for z in (22, 210)]
    m.patch(grid, "#d8d2a0", (0, -1, 0), smooth=False)
    grid = [[(hx - 40 + 80 * i / 16, hy - 40.4 - 2.5 * (i % 2), z) for i in range(17)] for z in (22, 210)]
    m.patch(grid, "#c7c08c", (0, 1, 0), smooth=False)
    m.beam((hx - 36, hy + 10, 208), (hx, hy + 4, 204), 3, 3, "#3f6b35")
    m.loft([tube_ring((hx, hy + 4, h), (0, 0, 1), r, r, 10) for h, r in ((203, 3), (198, 8), (195, 8))], "#3f6b35")
    m.loft([tube_ring((hx - 2, hy + 6, h), (0, 0, 1), r, r, 12) for h, r in ((9, 11), (34, 14))], BLUE, cap1=False)
    # the wardrobe: a clothes line between two shelves
    for x in (-486, -408):
        for y in (-786, -756):
            m.box((x, y, 92), (4, 4, 184), STEEL)
    for h in (22, 150, 182):
        m.box((-447, -771, h), (84, 34, 4), STEEL)
    for i, (c, w, h) in enumerate((("#27405f", 30, 78), ("#2b2d33", 34, 66), ("#6b2f2f", 30, 60), ("#c9c4b6", 28, 54))):
        x = -478 + i * 20
        m.slab([(x - 3, -771 - w / 2 + 14, 146), (x + 3, -771 + w / 2 + 6, 146), (x + 4, -771 + w / 2 + 4, 146 - h), (x - 4, -771 - w / 2 + 12, 146 - h)], 7, c)
    m.box((-466, -771, 32), (26, 24, 14), "#e4e2dc")
    m.box((-428, -771, 30), (24, 26, 11), "#1c1c1f")
    m.quad([(-505, -789.5, 60), (-560, -789.5, 60), (-560, -789.5, 168), (-505, -789.5, 168)], "#9fb7c2", (0, 1, 0))       # a mirror
    # a string of lights and a calendar with a tractor on it
    for i in range(12):
        t = i / 11
        x, z = x0 + 20 + (x1 - x0 - 40) * t, 236 - 22 * math.sin(math.pi * t)
        m.box((x, back + 9, z), (5, 5, 7), (RED, YELLOW, "#3f8a4a", BLUE)[i % 4])
        if i:
            t2 = (i - 1) / 11
            m.beam((x0 + 20 + (x1 - x0 - 40) * t2, back + 8, 240 - 22 * math.sin(math.pi * t2)), (x, back + 8, 240 - 22 * math.sin(math.pi * t)), 1, 1, DARK)
    m.box((-790, back + 2, 178), (46, 1.5, 62), WHITE)
    m.box((-790, back + 3, 192), (42, 1, 30), "#6f8a4a")
    m.box((-792, back + 4, 188), (20, 1, 10), RED)
    m.box((-612, back + 2, 180), (30, 1.5, 42), WHITE)                          # a drawing of a race car, from Luka
    m.box((-612, back + 3, 176), (20, 1, 6), BLUE)
    m.box((-612, back + 3, 181), (9, 1, 5), BLUE)
    for d in (-6, 6):
        m.box((-612 + d, back + 3.4, 172), (4, 1, 4), DARK)
    m.box((-612, back + 3, 194), (12, 1, 4), YELLOW)
    return m


def build_all():
    return [hall(), home()]
