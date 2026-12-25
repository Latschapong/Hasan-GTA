"""Where Hasan gets muscles, or a bar on his chest: "Muckibude Limmat". The same house as the shops in stylists.py, and the bar and its plates.
Origin of the house = the middle on the ground, +X = out through the door, to the road. Centimetres.
"""
import math
import random

from hall import board
from laedeli import BACK, FRONT, HALF_Y, HIGH
from lowpoly import Model, tube_ring
from stylists import BLACK, BLUE, CONCRETE, DARK, GOLD, GREEN, MIRROR, PAPER, PINK, RED, STEEL, WHITE, WOOD, YELLOW, lamps, shell

RUBBER, MAT, PAD, CHROME, IRON = "#202225", "#2b2e33", "#a31f22", "#b9bec2", "#2c2e31"
# The bench: the hips of whoever lies on it, looking to +X. The game puts him there
BENCH_X, BENCH_Y, BENCH_Z = -215, -200, 47
# The running belt: its middle. One runs to +X, to the window
BELT_X, BELT_Y, BELT_Z = 150, 75, 17


def dumbbell(m, x, y, z, r, color):
    m.rbeam((x - 7, y, z), (x + 7, y, z), 3, 3, CHROME, n=6)
    for s in (-1, 1):
        m.loft([tube_ring((x + s * q, y, z), (s, 0, 0), a, a, 8, ref=(0, 0, 1)) for q, a in ((6, r * .8), (6.5, r), (12, r), (12.5, r * .8))], color, smooth=False)


def bench(m):
    x, y, z = BENCH_X, BENCH_Y, BENCH_Z
    m.rbox((x - 34, y, z - 4), (122, 29, 8), PAD, 3)
    m.box((x - 34, y, z - 10), (112, 12, 5), IRON)
    for a in (x - 80, x + 14):
        m.box((a, y, (z - 12) / 2), (6, 8, z - 12), IRON)
        m.box((a, y, 4), (8, 58, 5), IRON)
    for s in (-1, 1):               # where the bar rests
        m.box((x - 76, y + s * 52, 60), (6, 6, 120), IRON)
        m.box((x - 60, y + s * 52, 4), (62, 7, 5), IRON)
        m.box((x - 71, y + s * 52, 107), (12, 7, 4), YELLOW)
        m.box((x - 66, y + s * 52, 111), (3, 7, 7), YELLOW)
    m.box((x - 76, y, 96), (4, 104, 5), IRON)


def treadmill(m):
    x, y, z = BELT_X, BELT_Y, BELT_Z
    m.rbox((x, y, 9), (184, 84, 14), IRON, 3)
    m.box((x - 6, y, z - .4), (164, 54, 1.6), "#141516")
    for i in range(9):
        m.box((x - 76 + i * 18, y, z + .45), (2, 52, .3), "#2a2c2f")
    for s in (-1, 1):
        m.box((x, y + s * 35, z + 1), (176, 13, 4), "#4a4e53")
        m.rbeam((x + 72, y + s * 36, 16), (x + 86, y + s * 36, 122), 5, 5, STEEL, n=8)
        m.rbeam((x + 84, y + s * 36, 104), (x + 38, y + s * 36, 98), 4.4, 4.4, BLACK, n=8)
    m.rbox((x + 88, y, 126), (12, 82, 26), IRON, 4, pitch=-18)
    m.box((x + 80.6, y, 128), (1, 44, 15), "#0d2b2e", pitch=-18)
    m.text("8.0 KM/H", (x + 79.8, y, 128), 7, "#57e0d2", yaw=180)
    m.box((x + 81.6, y + 32, 122), (1.4, 9, 7), RED, pitch=-18)


def gym():
    m = Model("GymHouse")
    rng = random.Random(41)
    h = HALF_Y
    ox, oy, up = shell(m, "#4c5358", "#c9cbc8", RUBBER, BLACK, "#33363a", "#b7b9b6")
    for i in range(9):
        for k in range(11):
            if (i + k) % 2:
                x, y = BACK + i * 78, -h + k * 80
                m.quad([(x, y, 2.3), (min(x + 78, FRONT), y, 2.3), (min(x + 78, FRONT), y + 80, 2.3), (x, y + 80, 2.3)], MAT, (0, 0, 1))
    m.box((BACK + .8, 0, 250), (1.4, 2 * h, 34), RED)
    m.text("SCHMERZ ISCH NUR ES GFÜHL", (BACK + 2, 0, 250), 21, WHITE)
    # ---- outside ----
    m.box((ox + 5, 0, up - 8), (12, 2 * h - 30, 60), "#17191b")
    m.text("MUCKIBUDE LIMMAT", (ox + 12, 0, up - 2), 40, YELLOW)
    m.text("Probetraining gratis   -   Austreten unmöglich", (ox + 12, 0, up - 28), 13, WHITE)
    board(m, (ox + 1, 330, 150), 0, ["Heute:", "Beine", "(fällt aus)"], 13, WHITE)
    # ---- a mirror over the whole wall, and everybody looks into it ----
    m.box((BACK + 2, 0, 138), (3, 760, 168), DARK)
    for i in range(5):
        y = -300 + i * 150
        m.quad([(BACK + 4, y - 72, 58), (BACK + 4, y + 72, 58), (BACK + 4, y + 72, 218), (BACK + 4, y - 72, 218)], MIRROR, (1, 0, 0))
        m.quad([(BACK + 4.2, y - 20, 90), (BACK + 4.2, y + 6, 90), (BACK + 4.2, y + 52, 206), (BACK + 4.2, y + 26, 206)], "#c3d2d9", (1, 0, 0))
    bench(m)
    treadmill(m)
    # ---- the shelf with the dumbbells, two rows, sorted by nobody ----
    for z in (38, 76):
        m.box((BACK + 32, 130, z), (34, 260, 5), IRON, pitch=8)
        for i in range(8):
            dumbbell(m, BACK + 32, 22 + i * 31, z + 9 + (i % 3), 5 + (i % 4) * 1.5, rng.choice((IRON, IRON, DARK, BLUE)))
    for y in (4, 256):
        m.box((BACK + 30, y, 44), (30, 5, 88), IRON)
    # ---- plates against the wall, a ball, a rope ----
    for i, (r, c) in enumerate(((23, IRON), (23, RED), (20, BLUE), (17, YELLOW), (14, GREEN))):
        m.loft([tube_ring((-120 + i * 34, -h + q, r + 2), (0, 1, 0), a, a, 20) for q, a in ((3, r), (8, r), (8, r * .75), (6.4, r * .7), (6.4, 3))], c, smooth=False)
    m.loft([tube_ring((-10, 330, 32 + 31 * math.sin(a)), (0, 0, 1), max(.5, 32 * math.cos(a)), max(.5, 32 * math.cos(a)), 18) for a in (math.pi * (k / 9 - .5) for k in range(10))], PINK)
    # ---- the bag that everybody hits ----
    bx, by = -190, 330
    m.rbeam((bx, by, HIGH), (bx, by, 205), 1.6, 1.6, STEEL, n=6)
    for a in range(4):
        m.rbeam((bx, by, 206), (bx + 15 * math.cos(a * 1.57), by + 15 * math.sin(a * 1.57), 184), 1, 1, STEEL, n=5)
    m.loft([tube_ring((bx, by, z), (0, 0, 1), r, r, 16) for z, r in ((70, 10), (74, 18), (110, 19.5), (178, 18.5), (184, 16), (185, 4))], "#5c1f20")
    m.box((bx + 18, by, 140), (3, 26, 12), "#c9c5b8")
    m.text("CHEF", (bx + 20, by, 140), 8, BLACK)
    # ---- the counter with Kevin's own production ----
    m.box((165, 352, 47), (64, 150, 90), "#33363a")
    m.box((165, 352, 95), (74, 160, 6), WOOD)
    m.box((165, 300, 104), (34, 38, 12), DARK)
    for i in range(4):
        y = 338 + i * 24
        m.loft([tube_ring((158, y, 98 + q), (0, 0, 1), r, r, 12) for q, r in ((0, 8), (22, 8), (23, 9), (28, 9), (28.5, 8))], ("#e8e4d8", "#e8e4d8", "#d9b98a", "#e8e4d8")[i], smooth=False)
        m.box((149.6, y, 110), (.8, 9, 9), GREEN)
    board(m, (128, 372, 58), 180, ["Kevins", "Protein-Shake", "\"legal\""], 11, "#1d1f23", YELLOW)
    m.box((FRONT - 26, 400, 92), (40, 62, 180), "#dfe3e4")
    m.box((FRONT - 47, 400, 96), (2, 52, 150), "#1c2f38")
    for i in range(12):
        m.box((FRONT - 48.4, 382 + (i % 4) * 12, 60 + (i // 4) * 36), (1, 7, 18), rng.choice((GREEN, YELLOW, WHITE, BLUE)))
    # ---- what hangs on the walls ----
    board(m, (-60, h - 1.2, 190), -90, ["1  Nöd schreie", "2  Nöd filme", "3  Gwicht versorge", "4  Kevin nöd fuettere"], 13, "#1d1f23", WHITE, wide=250)
    board(m, (-20, -h + 1.2, 196), 90, ["Mitglied des Monats:", "Kevin M.", "(het nie zahlt)"], 12, PAPER)
    board(m, (150, -h + 1.2, 190), 90, ["Ohni Handtuech", "kei Muskle."], 14, WHITE)
    m.box((235, -h + 40, 24), (60, 60, 44), "#59616a")                   # lost property
    board(m, (204, -h + 40, 34), 180, ["Fundsache:", "3 Socke"], 7, WHITE)
    lamps(m, ((-250, 200), (-215, -200), (-40, 60), (-40, -250), (150, 75), (165, 330)), YELLOW)
    return m


def barbell():
    """Lies along Y, the middle in the origin"""
    m = Model("GymBar")
    m.rbeam((0, -66, 0), (0, 66, 0), 2.8, 2.8, CHROME, n=10)
    for s in (-1, 1):
        m.rbeam((0, s * 66, 0), (0, s * 104, 0), 5, 5, CHROME, n=10)
        m.rbeam((0, s * 63.5, 0), (0, s * 66, 0), 8, 8, STEEL, n=12)
        m.rbeam((0, s * 26, 0), (0, s * 44, 0), 3.1, 3.1, "#6f7478", n=10)
    return m


def plate():
    m = Model("GymPlate")
    m.loft([tube_ring((0, q, 0), (0, 1, 0), r, r, 22) for q, r in ((-2.6, 2.6), (-2.6, 9), (-1.2, 10), (-1.2, 18), (-2.8, 19), (-2.8, 22), (2.8, 22), (2.8, 19), (1.2, 18), (1.2, 10), (2.6, 9), (2.6, 2.6))], IRON, smooth=False)
    return m


def build_all():
    return [gym(), barbell(), plate()]
