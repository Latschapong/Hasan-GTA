"""The police helicopter, in centimetres: +X forward, +Y left, +Z up. The origin is on the axis of the main rotor, on the floor of the cabin.
The rotors and the searchlight are models of their own, because they turn."""
import math

from mathutils import Vector
from mathutils.bvhtree import BVHTree

from lowpoly import Model

WHITE, ORANGE, NAVY = "#c9ccc9", "#e0661a", "#1c2b52"
GLASS, FRAME, DARK, STEEL = "#18222b", "#16171a", "#26282d", "#7d8288"
LENS, RED, GREEN = "#fff6dc", "#b31414", "#1f9a45"

N = 32                      # segments around the cabin
ROTOR = 212.0               # height of the main rotor
TAIL = (-598.0, 0.0, 168.0) # hub of the tail rotor


def ring(x, y, low, high, power=2.7):
    """Half width y, from low to high. Segment 0 starts on the left and goes up."""
    mid, half = (low + high) / 2, (high - low) / 2
    points = []
    for i in range(N):
        a = 2 * math.pi * i / N
        c, s = math.cos(a), math.sin(a)
        points.append((x, math.copysign(abs(c) ** (2 / power), c) * y, mid + math.copysign(abs(s) ** (2 / power), s) * half))
    return points


def write(m, skin, string, middle, size, color, side):
    """Lettering that lies on the round sheet metal. middle: (x, z), side: 1 = left"""
    first = len(m.verts)
    m.text(string, (middle[0], 0, middle[1]), size, color, yaw=90 * side, curves=4)
    for i in range(first, len(m.verts)):
        x, _, z = m.verts[i]
        m.verts[i] = skin.ray_cast(Vector((x, 200 * side, z)), Vector((0, -side, 0)))[0] + Vector((0, 1.6 * side, 0))


def build():
    m = Model("Helicopter")
    # nose, windscreen, cabin with two doors on each side, engine bay
    shape = [(252, 6, 32, 48), (246, 26, 18, 66), (230, 47, 6, 92), (204, 64, -3, 118), (170, 75, -9, 143), (132, 81, -12, 158),
             (112, 83, -13, 162), (106, 83, -13, 163), (40, 85, -14, 166), (34, 85, -14, 166), (-32, 84, -14, 166), (-40, 84, -13, 165),
             (-92, 78, -8, 163), (-150, 62, 14, 158), (-196, 42, 48, 152), (-226, 28, 78, 148)]
    rings = [ring(*s) for s in shape]

    def color(r, s):
        up = 2 * math.pi * (s + 0.5) / N
        height = math.sin(up)
        if 1 <= r <= 4 and height > 0.2:
            return FRAME if r > 1 and abs(math.cos(up)) < 0.12 else GLASS
        if r in (6, 8, 10) and 0.08 < height < 0.80:
            return GLASS if r != 10 else WHITE
        if r in (7, 9) and 0.08 < height < 0.80:
            return FRAME
        if r == 5 and 0.08 < height < 0.80:
            return FRAME
        if r >= 5 and -0.42 < height < -0.02:
            return ORANGE
        if r >= 5 and -0.62 < height <= -0.42:
            return NAVY
        return WHITE
    m.loft(rings, color, smooth=True)
    skin = BVHTree.FromPolygons(m.verts, m.faces)

    # tail boom, fin with a ring around the tail rotor, tail plane
    m.loft([ring(-205, 27, 92, 146), ring(-330, 21, 112, 150, 2.2), ring(-470, 16, 128, 156, 2.2), ring(-545, 13, 138, 160, 2.2)],
           lambda r, s: ORANGE if abs(math.sin(2 * math.pi * (s + 0.5) / N)) < 0.36 and r > 0 else WHITE, smooth=True)
    steps = 28
    for s in (1, -1):
        m.quad([(TAIL[0] + 58 * math.cos(2 * math.pi * i / steps), 0.4 * s, TAIL[2] + 58 * math.sin(2 * math.pi * i / steps)) for i in range(steps)], DARK, (0, s, 0))
    profile = [(56, -11), (56, 11), (63, 12.5), (74, 10), (78, 0), (74, -10), (63, -12.5)]
    m.loft([[(TAIL[0] + r * math.cos(2 * math.pi * i / steps), y, TAIL[2] + r * math.sin(2 * math.pi * i / steps)) for r, y in profile] for i in range(steps)]
           + [[(TAIL[0] + r, y, TAIL[2]) for r, y in profile]], ORANGE, smooth=True, cap0=False, cap1=False)
    m.loft([[(-570, 9, 232), (-650, 4, 232), (-650, -4, 232), (-570, -9, 232)], [(-640, 5, 318), (-690, 2.5, 318), (-690, -2.5, 318), (-640, -5, 318)]], NAVY, smooth=False)
    m.loft([[(-585, 7, 106), (-640, 3, 106), (-640, -3, 106), (-585, -7, 106)], [(-618, 4, 62), (-650, 2, 62), (-650, -2, 62), (-618, -4, 62)]], NAVY, smooth=False)
    m.rbox((-488, 0, 150), (48, 250, 5), WHITE, 2.4)
    for s in (1, -1):
        m.rbox((-492, 125 * s, 154), (66, 4, 56), ORANGE, 2)
        m.rbox((-456, 128 * s, 170), (6, 5, 6), RED if s > 0 else GREEN, 2)

    # engine cover and the mast
    m.loft([ring(96, 20, 156, 168), ring(66, 44, 154, 188), ring(-20, 50, 152, 200), ring(-110, 42, 146, 194), ring(-176, 24, 138, 172)], WHITE, smooth=True)
    for s in (1, -1):
        m.rbox((58, 36 * s, 180), (9, 22, 13), FRAME, 3)
        m.rbeam((-120, 33 * s, 176), (-168, 47 * s, 182), 17, 17, STEEL, power=2.0)
        m.rbeam((-168, 47 * s, 182), (-168.5, 47.1 * s, 182), 13, 13, FRAME, power=2.0)
    m.rbeam((0, 0, 192), (0, 0, ROTOR + 4), 13, 13, STEEL, up=(1, 0, 0), power=2.0)

    # skids
    for s in (1, -1):
        path = [(170, 96, -46), (146, 96, -60), (118, 96, -64), (-130, 96, -64), (-150, 96, -62)]
        for a, b in zip(path, path[1:]):
            m.rbeam((a[0], a[1] * s, a[2]), (b[0], b[1] * s, b[2]), 7.5, 7.5, DARK, power=2.0)
        for x in (88, -78):
            m.rbeam((x, 42 * s, -8), (x, 82 * s, -30), 8, 6, DARK, power=2.0)
            m.rbeam((x, 82 * s, -30), (x, 96 * s, -62), 8, 6, DARK, power=2.0)
        m.rbox((5, 93 * s, -40), (150, 17, 3.5), DARK, 1.4)          # step
        for x in (40, -34):
            m.rbox((x - 10, 85.6 * s, 82), (13, 2.4, 3), FRAME, 1)   # door handles
        write(m, skin, "POLIZEI", (0, 52), 40, WHITE, s)
        write(m, skin, "117", (-124, 112), 30, NAVY, s)
    m.rbeam((226, 0, -6), (226, 0, 6), 14, 14, FRAME, up=(1, 0, 0), power=2.0)  # carries the searchlight
    m.rbox((-560, 0, 172), (5, 5, 7), RED, 2)
    return m


def build_rotor():
    """Four blades around the origin."""
    m = Model("HelicopterRotor")
    m.rbox((0, 0, 0), (34, 34, 12), STEEL, 4)
    for i in range(4):
        a = math.pi / 2 * i
        c, s = math.cos(a), math.sin(a)

        def at(r, side, up):
            return (r * c - side * s, r * s + side * c, up)
        m.loft([[at(r, w, z + 1.6), at(r, -w, z + 0.4), at(r, -w, z - 0.6), at(r, w, z - 0.6)] for r, w, z in ((14, 5, 0), (62, 6, 1), (78, 14, 1.5), (300, 14, 5), (508, 13, 12))],
               DARK, smooth=False)
        m.loft([[at(r, w, z + 1.8), at(r, -w, z + 0.6), at(r, -w, z - 0.8), at(r, w, z - 0.8)] for r, w, z in ((468, 13.4, 10.8), (510, 13.4, 12.2))], "#d8b21c", smooth=False)
    return m


def build_tail_rotor():
    """Small blades that turn inside the ring of the fin, axis along Y."""
    m = Model("HelicopterTailRotor")
    m.rbox((0, 0, 0), (16, 20, 16), STEEL, 4)
    for i in range(8):
        a = 2 * math.pi * i / 8
        c, s = math.cos(a), math.sin(a)
        m.loft([[(r * c - w * s, y + d, r * s + w * c), (r * c + w * s, y - d, r * s - w * c), (r * c + w * s, y - d - 1.4, r * s - w * c), (r * c - w * s, y + d - 1.4, r * s + w * c)]
                for r, w, y, d in ((6, 3, 0.7, 2), (54, 5, 0.7, 3))], STEEL, smooth=False)
    return m


def build_light():
    """The searchlight under the nose: it shines along +X and turns around the origin."""
    m = Model("HelicopterLight")

    def circle(x, r):
        return [(x, r * math.cos(2 * math.pi * i / 20), r * math.sin(2 * math.pi * i / 20)) for i in range(20)]
    m.loft([circle(-20, 5), circle(-18, 12), circle(-4, 17), circle(17, 18), circle(19, 17.5), circle(18, 15.5)], FRAME, smooth=True, cap1=False)
    m.quad(circle(17.5, 15.6), LENS, (1, 0, 0))
    m.rbox((0, 0, 21), (9, 36, 5), STEEL, 2)
    for s in (1, -1):
        m.rbox((0, 19.5 * s, 11), (7, 3, 24), STEEL, 1.2)
    return m


def build_all():
    return [build(), build_rotor(), build_tail_rotor(), build_light()]
