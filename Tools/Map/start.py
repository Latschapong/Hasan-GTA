"""The ground plan of the demo street where Hasan starts, in centimetres from the start point (x east, y north).

Both sides build from it: Tools/Blender/world.py makes Garage Bünzli and everything small, surfaces.py and buildings.py make
the asphalt, the lawns, the houses and the trees, so that the start looks like the rest of the island."""

# The road is a ring: middle lines at these x/y values, 800 wide
RX0, RX1, RY0, RY1, HALF = 2100, 9900, -6000, 6000, 400
PAVE = 220     # width of the pavement
GATE_X = 2060  # middle of the roads that leave to the north and south; the third leaves to the east at y = 0
BOUNDS = (-4000, 14000, -9800, 9800)

X0, X1, Y0, Y1 = RX0 - HALF, RX1 + HALF, RY0 - HALF, RY1 + HALF


def ring(more):
    """The road (more = 0) or the road with its pavements, as four strips: x from, x to, y from, y to."""
    g, i = more, 2 * HALF + more
    return [(X0 - g, X0 + i, Y0 - g, Y1 + g), (X1 - i, X1 + g, Y0 - g, Y1 + g), (X0 + i, X1 - i, Y0 - g, Y0 + i), (X0 + i, X1 - i, Y1 - i, Y1 + g)]


EXITS = [(GATE_X - HALF, GATE_X + HALF, Y1, BOUNDS[3]), (GATE_X - HALF, GATE_X + HALF, BOUNDS[2], Y0), (X1, BOUNDS[1], -HALF, HALF)]
YARDS = [(-1500, X0, -1500, 1100), (-740, 1440, 1100, 2440), (2900, 9100, -1900, 1500), (X0 + 2 * HALF, 2900, -500, 100),
         (-970, 970, -5720, -4080), (970, X0, -5260, -4540)]  # the garage of number 14 and its way out; before that: in front of the garage, below it, the parking lot and its entrance

# Apartment blocks: middle, width, depth, floors, colour, colour of the balconies, side of the balconies (Y = north)
BLOCKS = [
    (3800, 3900, 1900, 1150, 6, "#c9bfa8", "#a4553b", 'y'), (7600, 3900, 2300, 1150, 8, "#b8b4ab", "#47678a", 'y'),
    (3800, -4100, 1900, 1150, 5, "#d1b98e", "#6b7a4a", 'Y'), (8000, -4100, 2300, 1150, 7, "#c4c0b8", "#a4553b", 'Y'),
    (400, -3300, 1900, 1100, 5, "#b9a58d", "#47678a", 'Y'), (400, -6500, 1900, 1100, 7, "#c7c3bb", "#8a7a3c", 'Y'),
    (300, 5200, 1900, 1100, 6, "#cbb7a0", "#5d6b78", 'y'), (3500, 7900, 2100, 1100, 6, "#bdb7aa", "#a4553b", 'y'),
    (8200, 7900, 2100, 1100, 9, "#c9c4bb", "#47678a", 'y'), (4200, -7900, 2300, 1100, 6, "#c6b9a2", "#6b7a4a", 'Y'),
    (9000, -7900, 2100, 1100, 5, "#b7b0a5", "#a4553b", 'Y'), (12000, 3500, 1500, 1700, 8, "#bcb8b0", "#8a7a3c", 'y'),
    (12000, -3000, 1500, 1700, 6, "#cdbf9f", "#47678a", 'y')]

TREES = [(3000, 5200), (5700, 4700), (5700, 3300), (5800, -4600), (5900, -3500), (4050, -3300), (4600, -2500), (6200, -2600),
         (7800, -2400), (9000, -2700), (3100, 2300), (4700, 2300), (6300, 2200), (9000, 4200), (9000, 3300), (-1100, -1900),
         (-1700, 300), (-1800, 3300), (-1200, 7200), (1000, 7000), (-2500, -5000), (11200, 900), (12700, 700), (13500, -7700),
         (12500, 6200), (6300, 8600), (6200, -8500), (1200, -8600), (-2500, 1500), (-2600, -1500)]
