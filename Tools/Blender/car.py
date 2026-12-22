"""Hasan's first car: a tired 1990s hatchback. Brand and model are made up: 'Göppel GTI'
(Göppel is Swiss German for an old rattling vehicle).

Model space: ground at z = 0, middle of the wheelbase at x = 0. The exporter shifts it down so it
fits the physics box of AHasanCar.
"""
import math

from mathutils import Vector

from lowpoly import Model, tube_ring

# Must match AHasanCar (wheel mounts and WheelRadius)
WHEEL_X, WHEEL_Y, WHEEL_R = 125, 74, 31

PAINT = "#a3241d"      # recoloured in code by AHasanCar::BodyColor
PAINT_DARK = "#74160f"
PRIMER, GLASS, PLASTIC, INSIDE = "#77797c", "#1c2a33", "#24252a", "#35343a"
SEAT, CHROME, LAMP, AMBER, TAIL = "#4a4552", "#b9bcc0", "#e9ecdf", "#d9811f", "#8e0f12"
RUST, WHITE, BLACK = "#7a4426", "#ecebe6", "#121214"


def arch(x):
    """Height of the wheel opening at x, or the sill height."""
    for w in (WHEEL_X, -WHEEL_X):
        d = abs(x - w)
        if d <= 37:
            return WHEEL_R + math.sqrt(max(37 ** 2 - d * d, 0))
    return 19


def deck(x):
    """Height of bonnet / belt line / boot edge."""
    pts = [(-200, 78), (-194, 88), (-150, 90), (0, 89), (76, 88), (150, 79), (190, 71), (200, 60)]
    for (x0, z0), (x1, z1) in zip(pts, pts[1:]):
        if x0 <= x <= x1:
            return z0 + (z1 - z0) * (x - x0) / (x1 - x0)
    return pts[-1][1]


def build():
    m = Model("CarBody")

    # ---- lower body: slices from back to front ----
    stations = [(-200, 0), (-194, 0), (-162.1, 0)]
    for w in (-WHEEL_X, WHEEL_X):
        stations += [(w - 37, 1), (w - 34, 1), (w - 19, 1), (w, 1), (w + 19, 1), (w + 34, 1), (w + 37, 1)]
        if w < 0:
            stations += [(-87.9, 0), (-45, 0), (0, 0), (50, 0), (87.9, 0)]
    stations += [(162.1, 0), (192, 0), (200, 0)]
    rows = []
    for x, in_arch in stations:
        low = arch(x) if in_arch else 19
        top = deck(x)
        nose = 1 - 0.05 * max(0, (abs(x) - 150) / 50) ** 2
        side = []
        for i, (y, z) in enumerate(((78, low), (83, 40), (84, 64), (81, top - 5), (74, top))):
            side.append(Vector((x, y * nose, max(z, low + i * 1.5))))
        rows.append([Vector((x, 0, low))] + side + [Vector((x, 0, top))])

    for s in (1, -1):
        pts = [Vector((p.x, p.y * s, p.z)) for row in rows for p in row]
        k = 7
        faces, cols = [], []
        for r in range(len(rows) - 1):
            x0, x1 = rows[r][0].x, rows[r + 1][0].x
            if x1 - x0 < 0.2:
                continue
            for i in range(1, k - 1):  # no floor pan here
                if i == 5 and x0 >= -194 and x1 <= 88:  # open under the glass house
                    continue
                faces.append([r * k + i, (r + 1) * k + i, (r + 1) * k + i + 1, r * k + i + 1])
                left_fender = s > 0 and x0 >= 87 and i in (2, 3)
                cols.append(PRIMER if left_fender else PAINT_DARK if i == 1 else PAINT)
        # flip so it faces outwards
        a, b, c = (pts[faces[0][i]] for i in range(3))
        if (b - a).cross(c - a).y * s < 0:
            faces = [f[::-1] for f in faces]
        m.add(pts, faces, cols, closed=False)
        # close nose and tail
        for r, f in ((0, -1), (len(rows) - 1, 1)):
            m.quad([Vector((p.x, p.y * s, p.z)) for p in rows[r]], PAINT, (f, 0, 0))
        # wheel wells
        for w in (WHEEL_X, -WHEEL_X):
            ringpts = [(w + 37 * math.cos(math.radians(a)), WHEEL_R + 37 * math.sin(math.radians(a))) for a in range(-18, 199, 27)]
            for (xa, za), (xb, zb) in zip(ringpts, ringpts[1:]):
                m.quad([(xa, 82 * s, za), (xb, 82 * s, zb), (xb, 46 * s, zb), (xa, 46 * s, za)], BLACK, (w - (xa + xb) / 2, 0, WHEEL_R - (za + zb) / 2))
            m.quad([(x, 46 * s, z) for x, z in ringpts], BLACK, (0, s, 0))

    # ---- inside: floor, side trims, dashboard, seats, steering wheel (left-hand drive) ----
    m.box((0, 0, 21), (396, 150, 4), PLASTIC)
    for s in (1, -1):
        m.quad([(-150, 73 * s, 23), (78, 73 * s, 23), (78, 73 * s, 89), (-150, 73 * s, 89)], INSIDE, (0, -s, 0))
        m.beam((-190, 74 * s, 89), (80, 74 * s, 88), 5, 3, PLASTIC)
    m.box((66, 0, 62), (28, 144, 50), INSIDE)
    m.box((-152, 0, 56), (6, 146, 66), INSIDE)
    for s in (1, -1):
        m.box((-20, 36 * s, 34), (50, 46, 14), SEAT)
        m.box((-50, 36 * s, 66), (12, 46, 62), SEAT, pitch=-12, taper=0.85)
        m.box((-59, 36 * s, 106), (8, 24, 15), SEAT, pitch=-12)
    m.box((-118, 0, 52), (14, 130, 60), SEAT, pitch=-14)
    hub, axis = Vector((31, 36, 78)), Vector((-1, 0, 0.45)).normalized()
    rim = tube_ring(hub, axis, 17, 17, 12, ref=(0, 1, 0))
    for a, b in zip(rim, rim[1:] + rim[:1]):
        m.beam(a, b, 2.4, 2.4, BLACK, up=axis)
    m.beam(rim[0], rim[6], 3, 2, PLASTIC, up=axis)
    m.beam(hub, hub - axis * 26, 4, 4, PLASTIC, up=(0, 1, 0))

    # ---- glass house: roof, pillars, windows. Front side windows are open (broken since 2019) ----
    base, roof = 88, 137
    A0, A1, C0, C1, by, ry = 78, 26, -186, -140, 74, 60
    m.loft([[(A1 + 4, -ry - 1, roof - 3), (A1 + 4, ry + 1, roof - 3), (C1 - 5, ry + 1, roof - 4), (C1 - 5, -ry - 1, roof - 4)],
            [(A1 - 8, -ry + 7, roof + 2.5), (A1 - 8, ry - 7, roof + 2.5), (C1 + 8, ry - 7, roof + 1.5), (C1 + 8, -ry + 7, roof + 1.5)]],
           PAINT, smooth=False)
    front = [(A0, -by, base), (A0, by, base), (A1, ry, roof - 2), (A1, -ry, roof - 2)]
    rear = [(C0, -by, base), (C0, by, base), (C1, ry, roof - 2), (C1, -ry, roof - 2)]
    m.slab(front, 1.5, GLASS)
    m.slab(rear, 1.5, GLASS)
    m.box((C0 + 23, 0, base + 1), (72, 146, 2), PAINT_DARK)
    bt = lambda y, z: y + (ry - by) * (z - base) / (roof - 2 - base) * (1 if y > 0 else -1)
    for s in (1, -1):
        m.beam((A0, by * s, base), (A1, ry * s, roof - 1), 6, 6, PAINT)
        m.beam((C0, by * s, base), (C1, ry * s, roof - 1), 11, 9, PAINT)
        m.beam((-50, by * s, base), (-52, ry * s, roof - 1), 4, 9, PLASTIC, up=(1, 0, 0))
        m.slab([(-52, by * s, base), (C0 + 8, by * s, base), (C1 + 3, ry * s, roof - 2), (-54, ry * s, roof - 2)], 1.5, GLASS)
        # door gap, handle, rub strip, mirror, sill rust
        for x in (52, -52):
            m.box((x, 83.7 * s, 60), (1.2, 1.6, 48), BLACK)
        m.box((-38, 84.2 * s, 73), (13, 2.4, 3.4), PLASTIC)
        m.box((0, 84.3 * s, 52), (174, 2.6, 6), PLASTIC)
        m.box((57, 86 * s, 93), (9, 17, 11), PLASTIC if s > 0 else PAINT, taper=0.8)
        m.box((-70, 81.8 * s, 27), (26, 2, 9), RUST)

    # ---- front ----
    m.box((198, 0, 37), (16, 164, 21), PLASTIC, taper=0.96)
    m.box((201, 0, 56), (3, 92, 11), BLACK)
    m.box((202.5, 0, 56), (1.5, 92, 1.4), TAIL)
    for s in (1, -1):
        m.loft([tube_ring((198, 58 * s, 56.5), (1, 0, 0), 7.6, 7.6, 10, ref=(0, 1, 0)), tube_ring((203.5, 58 * s, 56.5), (1, 0, 0), 7, 7, 10, ref=(0, 1, 0))],
               lambda r, sg: CHROME, smooth=False)
        m.quad(tube_ring((203.8, 58 * s, 56.5), (1, 0, 0), 5.8, 5.8, 10, ref=(0, 1, 0)), LAMP if s > 0 else AMBER, (1, 0, 0))
        m.box((200, 72.5 * s, 56.5), (4, 9, 11), AMBER)
    m.text("G", (203.6, 0, 56.5), 13, CHROME)
    for y, half in ((-47, 7), (-30, 2.5)):  # go-faster stripes, only on one side (ran out of tape)
        for x0, x1 in ((88, 150), (150, 190)):
            m.quad([(x0, y - half, deck(x0) + .5), (x1, y - half, deck(x1) + .5),
                    (x1, y + half, deck(x1) + .5), (x0, y + half, deck(x0) + .5)], WHITE, (0, 0, 1))

    # ---- back: lamps, plates, badge, too much exhaust, too much spoiler ----
    m.box((-199, 0, 37), (16, 164, 21), PLASTIC, taper=0.96)
    for s in (1, -1):
        m.box((-200, 65 * s, 63), (4, 26, 17), TAIL)
        m.box((-201, 60 * s, 58), (4, 14, 5), LAMP)
        m.box((-168, 48 * s, 146), (10, 4, 20), PLASTIC)
    m.box((-174, 0, 157), (30, 138, 3), PAINT, pitch=-8)
    m.text("GÖPPEL GTI", (-200.6, -22, 73), 9, CHROME, yaw=180)
    m.loft([tube_ring((-190, -48, 25), (-1, 0, 0), 6, 6, 10, ref=(0, 1, 0)), tube_ring((-214, -48, 26), (-1, 0, 0), 7, 7, 10, ref=(0, 1, 0))],
           CHROME, smooth=False)
    m.quad(tube_ring((-214.3, -48, 26), (-1, 0, 0), 5.5, 5.5, 10, ref=(0, 1, 0)), BLACK, (-1, 0, 0))
    for x, yaw in ((206.4, 0), (-207.4, 180)):
        d = 1 if yaw == 0 else -1
        m.box((x, 0, 39), (1.2, 50, 12), WHITE)
        m.text("ZH HASAN", (x + d, 0, 39), 9.5, BLACK, yaw=yaw)
    return m


def build_wheel():
    """One wheel around the origin, axle along Y. Looks the same from both sides."""
    m = Model("CarWheel")
    n = 16
    tyre, rim = "#17171a", "#a9adb3"
    prof = [(-9.5, 20), (-9.5, 28), (-7, 31), (7, 31), (9.5, 28), (9.5, 20)]
    rings = [[(r * math.cos(2 * math.pi * i / n), y, r * math.sin(2 * math.pi * i / n)) for i in range(n)] for y, r in prof]
    m.loft(rings, tyre, smooth=True)
    for s in (1, -1):
        disc = [(18.5 * math.cos(2 * math.pi * i / n), 9.8 * s, 18.5 * math.sin(2 * math.pi * i / n)) for i in range(n)]
        m.quad(disc, "#3a3b40", (0, s, 0))
        for i in range(5):
            a = 2 * math.pi * i / 5
            c, sn = math.cos(a), math.sin(a)
            px, pz = -sn, c
            spoke = [(4 * c + 4 * px, 4 * sn + 4 * pz), (18.5 * c + 2.6 * px, 18.5 * sn + 2.6 * pz),
                     (18.5 * c - 2.6 * px, 18.5 * sn - 2.6 * pz), (4 * c - 4 * px, 4 * sn - 4 * pz)]
            m.quad([(x, 10.6 * s, z) for x, z in spoke], rim, (0, s, 0))
        m.quad([(5 * math.cos(2 * math.pi * i / 8), 11.2 * s, 5 * math.sin(2 * math.pi * i / 8)) for i in range(8)], "#d3a53a", (0, s, 0))
    return m
