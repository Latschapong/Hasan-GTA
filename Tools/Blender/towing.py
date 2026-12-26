"""The crane on the back of the tow car, its hook, the job board in front of the garage and a pizza box. Centimetres.

Crane: origin = the middle of the car's physics box, +X forward, like car.py. Hook: origin = the tip of the crane, hangs down.
Board: origin = the ground below its middle, +X = to whoever reads it. The numbers here are the same as in TowCrane.cpp and JobBoard.cpp.
"""
import math

from lowpoly import Model, tube_ring

YELLOW, BLACK, STEEL, DARK, ORANGE, RED = "#e2a91c", "#1f2023", "#85898c", "#2a2b30", "#f08a1c", "#b3271e"
WHITE, WOOD, PAPER, INK, CARTON, GREEN = "#efece4", "#7b5a3a", "#f3efe2", "#2a2b30", "#b98d5e", "#3d6b47"

TIP = (-296, 0, 92)             # where the chain leaves the crane
CHAIN = 84                      # how long it is: the hook then holds a car by its bumper
CARDS = (-82.5, -27.5, 27.5, 82.5)   # the four jobs on the board, along Y


def striped(m, a, b, size, count):
    """A square tube with black and yellow stripes"""
    for i in range(count):
        p = [a[k] + (b[k] - a[k]) * i / count for k in range(3)]
        q = [a[k] + (b[k] - a[k]) * (i + 1) / count for k in range(3)]
        m.beam(p, q, size, size, YELLOW if i % 2 == 0 else BLACK)


def crane():
    m = Model("TowCrane")
    for s in (-1, 1):
        m.box((-206, s * 46, -28), (16, 14, 18), DARK)                       # bolted to the bumper
        striped(m, (-207, s * 46, -28), (-207, s * 40, 104), 8, 7)
        m.beam((-207, s * 40, 100), (-96, s * 40, 84), 6, 6, STEEL)          # down to the roof
        m.box((-96, s * 40, 80), (14, 12, 7), DARK)
        m.beam((-207, s * 40, 102), (TIP[0], s * 5, TIP[2] + 6), 7, 7, YELLOW)
        m.beam((-207, s * 43, 18), (-207, -s * 41, 84), 4, 4, STEEL)         # a cross, or it folds up at the first car
    m.beam((-207, -44, 102), (-207, 44, 102), 9, 9, YELLOW)
    m.box((TIP[0], 0, TIP[2] + 4), (14, 20, 12), BLACK)
    m.loft([tube_ring((TIP[0], y, TIP[2] + 2), (0, 1, 0), 8, 8, 10) for y in (-4, 4)], STEEL, smooth=False)
    m.loft([tube_ring((-190, y, 88), (0, 1, 0), r, r, 12) for y, r in ((-20, 15), (-18, 15), (-18, 9), (18, 9), (18, 15), (20, 15))], DARK, smooth=False)  # the winch
    m.beam((-190, 0, 96), (TIP[0], 0, TIP[2] + 10), 2, 2, STEEL)
    # On the roof: two lamps, and the name of the firm
    m.box((-20, 0, 79), (10, 96, 4), DARK)
    m.box((-20, 0, 92), (8, 60, 24), WHITE)
    for s in (-1, 1):
        m.box((-20, s * 30.5, 92), (9, 1.5, 25), RED)
        m.text("BÜNZLI", (-20 + s * 4.6, 0, 97), 13, RED, yaw=0 if s > 0 else 180)
        m.text("holt alles", (-20 + s * 4.6, 0, 85.5), 8, INK, yaw=0 if s > 0 else 180)
        m.loft([tube_ring((-20, s * 42, z), (0, 0, 1), r, r, 10) for z, r in ((81, 7), (84, 7), (95, 5.6), (97, 3))], ORANGE, smooth=False)
    return m


def hook():
    m = Model("TowHook")
    for i in range(9):
        z = -4 - i * 6.2
        flat = i % 2
        m.box((0, 0, z), (1.6 if flat else 5, 5 if flat else 1.6, 7.6), STEEL)
    m.beam((0, -46, -62), (0, 46, -62), 6, 6, YELLOW)                        # the bar that spreads the two straps
    for s in (-1, 1):
        m.beam((0, 0, -56), (0, s * 40, -61), 2.2, 2.2, STEEL)
        m.beam((0, s * 40, -62), (6, s * 40, -84), 7, 1.2, RED, up=(1, 0, 0))
        m.beam((6, s * 40, -84), (-7, s * 40, -89), 5, 4, DARK, up=(0, 1, 0))
    return m


def board():
    m = Model("JobBoard")
    for s in (-1, 1):
        m.beam((0, s * 108, 0), (0, s * 108, 212), 7, 7, WOOD)
        m.beam((-34, s * 108, 0), (0, s * 108, 120), 5, 5, WOOD)
        m.beam((34, s * 108, 0), (0, s * 108, 60), 5, 5, WOOD)
    m.box((0, 0, 138), (4, 222, 106), GREEN)
    for z in (85, 191):
        m.box((0, 0, z), (8, 228, 6), WOOD)
    for s in (-1, 1):
        m.box((0, s * 112, 138), (8, 6, 106), WOOD)
    m.box((0, 0, 209), (5, 210, 28), RED)
    m.text("ÄMTLIPLAN LEHRLING", (2.7, 0, 209), 17, WHITE)
    titles = (("PIZZA", "Pneu + Pizza", "3 Lieferige"), ("TAXI", "nur bar", "Trinkgeld: teile"), ("ABSCHLEPPE", "Chrane fahre", "langsam!!"), ("REPARATUR", "3 Sache", "nüt abbreche"))
    for i, (y, words) in enumerate(zip(CARDS, titles)):
        z = 137 + (3 if i % 2 else -2)
        m.box((2.8, y, z), (1, 47, 66), PAPER)   # the first one is on the left for whoever stands in front of it
        m.box((3.6, y, z + 29), (1.6, 4, 4), RED)
        m.text(words[0], (3.6, y, z + 17), 8.2 if len(words[0]) > 8 else 11, RED)
        m.text(words[1], (3.6, y, z + 1), 6.4, INK)
        m.text(words[2], (3.6, y, z - 9), 6.4, INK)
        m.box((3.4, y, z - 21), (.6, 34, .8), INK)
        m.box((3.4, y, z - 26), (.6, 26, .8), INK)
    return m


def pizza():
    m = Model("PizzaBox")
    m.box((0, 0, 2), (34, 34, 4), CARTON)
    m.box((0, 0, 4.2), (33, 33, .5), WHITE)
    n = 20
    m.loft([[(r * math.cos(2 * math.pi * i / n), r * math.sin(2 * math.pi * i / n), z) for i in range(n)] for r, z in ((11, 4.4), (11, 4.8))], RED, smooth=False)
    m.loft([[(r * math.cos(2 * math.pi * i / n), r * math.sin(2 * math.pi * i / n), z) for i in range(n)] for r, z in ((8.5, 4.7), (8.5, 5.0))], WHITE, smooth=False)
    return m


def build_all():
    return [crane(), hook(), board(), pizza()]
