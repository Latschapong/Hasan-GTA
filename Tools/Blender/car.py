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


# The driver's door: from its hinges (front) to the handle side
DOOR_X, DOOR_Y = (-52, 52), 80


def body_rows():
    """Slices through the lower body from back to front. Every slice runs from the sill up and over to the middle."""
    stations = [(-200, 0), (-197, 0), (-190, 0), (-176, 0), (-162.1, 0)]
    for w in (-WHEEL_X, WHEEL_X):
        stations += [(w + d, 1) for d in (-37, -34, -27, -15, 0, 15, 27, 34, 37)]
        if w < 0:
            stations += [(-87.9, 0), (DOOR_X[0], 0), (-20, 0), (18, 0), (DOOR_X[1], 0), (80, 0), (87.9, 0)]
    stations += [(162.1, 0), (178, 0), (190, 0), (197, 0), (200, 0)]
    rows = []
    for x, in_arch in stations:
        low, top = arch(x) if in_arch else 19, deck(x)
        nose = 1 - 0.07 * max(0, (abs(x) - 140) / 60) ** 2.5
        # a small lip around the wheel openings
        lip = 1.6 if in_arch else 0
        side = [(77.5 + lip, low), (81.5 + lip, 32), (83.6 + lip * .5, 46), (84.4, 60), (83.6, 71), (81.0, top - 6), (77.5, top - 1.6), (72, top)]
        row = [Vector((x, y * nose, max(z, low + i * 1.2))) for i, (y, z) in enumerate(side)]
        crown = 2.2 if x > 60 else 0.0
        row += [Vector((x, y * nose, top + crown * (1 - (y / 72) ** 2))) for y in (48, 24, 0)]
        rows.append(row)
    return rows


def door_faces(outside):
    """The body skin, either without the driver's door or only the door."""
    rows = body_rows()
    k = len(rows[0])
    out = []
    for s in (1, -1):
        faces, cols = [], []
        for r in range(len(rows) - 1):
            x0, x1 = rows[r][0].x, rows[r + 1][0].x
            if x1 - x0 < 0.2:
                continue
            for i in range(k - 1):
                if i >= 7 and x0 >= -190 and x1 <= 80:          # open under the glass house
                    continue
                is_door = s > 0 and x0 >= DOOR_X[0] and x1 <= DOOR_X[1] and i >= 1
                if is_door == outside:
                    continue
                faces.append([r * k + i, (r + 1) * k + i, (r + 1) * k + i + 1, r * k + i + 1])
                fender = s > 0 and x0 >= 80 and 1 <= i <= 5
                cols.append(PRIMER if fender else PAINT)
        if faces:
            pts = [Vector((p.x, p.y * s, p.z)) for row in rows for p in row]
            a, b, c = (pts[faces[0][i]] for i in range(3))
            if (b - a).cross(c - a).y * s < 0:
                faces = [f[::-1] for f in faces]
            used = sorted({i for f in faces for i in f})
            back = {u: n for n, u in enumerate(used)}
            out.append(([pts[u] for u in used], [[back[i] for i in f] for f in faces], cols, s))
    return rows, out


def build_door():
    """The driver's door. Its origin is the front edge (the hinges) at road height."""
    m = Model("CarDoor")
    shift = Vector((DOOR_X[1], DOOR_Y, 0))
    rows, skins = door_faces(outside=False)
    for pts, faces, cols, _ in skins:
        m.add(pts, faces, cols, smooth=True, closed=False)
    x0, x1 = DOOR_X
    # inner trim, edges, arm rest, window crank
    m.quad([(x0, 74, 33), (x1, 74, 33), (x1, 74, 89), (x0, 74, 89)], INSIDE, (0, -1, 0))
    for x, f in ((x0, -1), (x1, 1)):
        m.quad([(x, 74, 33), (x, 82.5, 33), (x, 84, 60), (x, 77, 88), (x, 74, 89)], PAINT_DARK, (f, 0, 0))
    m.quad([(x0, 74, 33), (x1, 74, 33), (x1, 81.5, 33), (x0, 81.5, 33)], PAINT_DARK, (0, 0, -1))
    m.beam((x0, 75.5, 88.5), (x1, 75.5, 88.5), 6, 3, PLASTIC)
    m.box((-8, 70.5, 62), (52, 7, 6), PLASTIC)
    m.box((26, 72.5, 58), (4, 3, 14), CHROME)
    # handle, rub strip, mirror
    m.box((-40, 84.6, 74), (15, 2.6, 3.4), PLASTIC)
    m.box((0, 85.0, 52), (103, 2.4, 6), PLASTIC)
    m.box((46, 88, 95), (9, 17, 11), PLASTIC, taper=0.8)
    m.beam((47, 78, 90), (47, 84, 93), 3, 3, PLASTIC)
    m.verts = [v - shift for v in m.verts]
    return m


def build():
    m = Model("CarBody")

    # ---- lower body without the driver's door ----
    rows, skins = door_faces(outside=True)
    for pts, faces, cols, _ in skins:
        m.add(pts, faces, cols, smooth=True, closed=False)
    for s in (1, -1):
        for r, f in ((0, -1), (len(rows) - 1, 1)):
            m.quad([Vector((p.x, p.y * s, p.z)) for p in rows[r]] + [Vector((rows[r][0].x, 0, rows[r][0].z))], PAINT, (f, 0, 0))
        # wheel wells
        for w in (WHEEL_X, -WHEEL_X):
            ringpts = [(w + 37 * math.cos(math.radians(a)), WHEEL_R + 37 * math.sin(math.radians(a))) for a in range(-18, 199, 27)]
            for (xa, za), (xb, zb) in zip(ringpts, ringpts[1:]):
                m.quad([(xa, 82 * s, za), (xb, 82 * s, zb), (xb, 46 * s, zb), (xa, 46 * s, za)], BLACK, (w - (xa + xb) / 2, 0, WHEEL_R - (za + zb) / 2))
            m.quad([(x, 46 * s, z) for x, z in ringpts], BLACK, (0, s, 0))
    # door frame on the driver's side
    for x, f in ((DOOR_X[0], 1), (DOOR_X[1], -1)):
        m.quad([(x, 66, 24), (x, 82, 30), (x, 84, 60), (x, 77, 88), (x, 66, 88)], PAINT_DARK, (f, 0, 0))
    m.quad([(DOOR_X[0], 66, 24), (DOOR_X[1], 66, 24), (DOOR_X[1], 81.5, 32), (DOOR_X[0], 81.5, 32)], PAINT_DARK, (0, 0, 1))

    # ---- inside: floor, side trims, dashboard, seats, steering wheel (left-hand drive) ----
    m.box((0, 0, 21), (396, 150, 4), PLASTIC)
    for s in (1, -1):
        for xa, xb in ((-150, DOOR_X[0]), DOOR_X, (DOOR_X[1], 78)):
            if s > 0 and (xa, xb) == DOOR_X:
                continue                                  # that is where the driver's door is
            m.quad([(xa, 73 * s, 23), (xb, 73 * s, 23), (xb, 73 * s, 89), (xa, 73 * s, 89)], INSIDE, (0, -s, 0))
            m.beam((xa if xa > -150 else -190, 74 * s, 89), (xb, 74 * s, 88), 5, 3, PLASTIC)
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
        for x in (52.6, -52.6):
            m.box((x, 83.6 * s, 60), (1.0, 1.6, 48), BLACK)
        m.box((-70, 81.6 * s, 27), (26, 2.4, 9), RUST)
        for xa, xb in ((-87, -53.4), (53.4, 87)):
            m.box(((xa + xb) / 2, 85.0 * s, 52), (xb - xa, 2.4, 6), PLASTIC)
    # passenger side: handle, strip and a mirror from the scrapyard
    m.box((-40, -84.6, 74), (15, 2.6, 3.4), PLASTIC)
    m.box((0, -85.0, 52), (103, 2.4, 6), PLASTIC)
    m.box((46, -88, 95), (9, 17, 11), "#2f5c86", taper=0.8)
    m.beam((47, -78, 90), (47, -84, 93), 3, 3, PLASTIC)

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
    top = lambda x, y: deck(x) + 2.2 * (1 - (y / 72) ** 2) + 0.35
    for y, half in ((-47, 7), (-30, 2.5)):  # go-faster stripes, only on one side (ran out of tape)
        xs = (88, 110, 130, 150, 170, 188)
        for x0, x1 in zip(xs, xs[1:]):
            m.quad([(x0, y - half, top(x0, y - half)), (x1, y - half, top(x1, y - half)),
                    (x1, y + half, top(x1, y + half)), (x0, y + half, top(x0, y + half))], WHITE, (0, 0, 1))

    # ---- back: lamps, plates, badge, too much exhaust, too much spoiler ----
    m.box((-199, 0, 37), (16, 164, 21), PLASTIC, taper=0.96)
    for s in (1, -1):
        m.box((-200, 65 * s, 63), (4, 26, 17), TAIL)
        m.box((-201, 60 * s, 58), (4, 14, 5), LAMP)
        # spoiler legs: from the back edge of the roof up into the wing
        m.loft([[(x, y * s, z) for x, y, z in ((-128, 46, 134), (-128, 50, 134), (-143, 50, 132), (-143, 46, 132))],
                [(x, y * s, z) for x, y, z in ((-162, 46, 157), (-162, 50, 157), (-182, 50, 156), (-182, 46, 156))]], PLASTIC, smooth=False)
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
