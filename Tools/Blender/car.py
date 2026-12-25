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
WELL_IN, WELL_OUT = 41, 82.2      # the hollow the wheel moves in: from here to the back of the fender skin

PAINT = "#a3241d"      # recoloured in code by AHasanCar::SetBodyColor
PAINT_DARK = "#74160f"
PRIMER, PLASTIC, INSIDE = "#77797c", "#24252a", "#35343a"
SEAT, CHROME, LAMP, AMBER, TAIL = "#4a4552", "#b9bcc0", "#e9ecdf", "#d9811f", "#8e0f12"
RUST, WHITE, BLACK, GAP = "#7a4426", "#ecebe6", "#121214", "#1a0f0e"
ENGINE, ALLOY = "#3a3c40", "#8b8e92"
# Every lamp that can break has its own shade too: head lamps left and right, tail lamps left and right
HEAD_LEFT, HEAD_RIGHT, TAIL_LEFT, TAIL_RIGHT = "#e9ecde", "#d98120", "#8e0f13", "#8e0f14"
SIGNAL_LEFT, SIGNAL_RIGHT = "#d98121", "#d98122"
RING_LEFT, RING_RIGHT, LETTERS = "#b9bcc1", "#b9bcc2", "#b9bcc3"            # chrome that goes dull when its lamp breaks
# Every window has its own shade, so each becomes its own section and can break by itself (see AHasanCar)
GLASS_FRONT, GLASS_REAR, GLASS_LEFT, GLASS_RIGHT = "#1c2a33", "#1c2a34", "#1c2a35", "#1c2a36"
DOOR_GLASS_LEFT, DOOR_GLASS_RIGHT = "#1c2a37", "#1c2a38"

# The two doors: from their hinges (front) to the handle side
DOOR_X, DOOR_Y = (-52, 52), 80
# The bonnet, from its hinges to the front edge. It is a part of its own: it bends and opens in a crash
BONNET_X = (81.5, 189.4)
HANDLE_Z = 77
# Glass house: bottom front, top front, bottom rear, top rear (x); half width at the belt and at the roof
A0, A1, C0, C1, BELT_Y, ROOF_Y, BELT, ROOF = 78, 25, -184, -140, 73, 60.5, 88, 133


def curve(pts, x):
    """Smooth line through points (monotone cubic), for profiles seen from the side or from above."""
    if x <= pts[0][0]:
        return pts[0][1]
    if x >= pts[-1][0]:
        return pts[-1][1]
    d = [(b[1] - a[1]) / (b[0] - a[0]) for a, b in zip(pts, pts[1:])]
    m = [d[0]] + [0 if a * b <= 0 else 2 * a * b / (a + b) for a, b in zip(d, d[1:])] + [d[-1]]
    for k, (a, b) in enumerate(zip(pts, pts[1:])):
        if a[0] <= x <= b[0]:
            h = b[0] - a[0]
            t = (x - a[0]) / h
            return ((2 * t ** 3 - 3 * t * t + 1) * a[1] + (t ** 3 - 2 * t * t + t) * h * m[k]
                    + (3 * t * t - 2 * t ** 3) * b[1] + (t ** 3 - t * t) * h * m[k + 1])


def arch(x):
    """Lower edge of the body at x: the wheel openings, or the sill that rises to both ends."""
    for w in (WHEEL_X, -WHEEL_X):
        d = abs(x - w)
        if d <= 37:
            return WHEEL_R + math.sqrt(max(37 ** 2 - d * d, 0))
    return 19 + 13 * max(0, (abs(x) - 162) / 40)


def well_ring(w):
    """The roof of a wheel well, seen from the side: wider than the opening, so the wheel can go up when the car lands."""
    out = []
    for a in range(-18, 199, 12):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        out.append((w + 39 * c, WHEEL_R + 38.5 * s + 9.5 * max(0.0, s) ** 0.6))
    return out


def round_end(x):
    """0 along the car, rising to 1 where the nose and the tail curve inwards."""
    u = min(1.0, max(0.0, (abs(x) - 184) / 18))
    return 1 - math.sqrt(max(0.0, 1 - u * u))


def deck(x):
    """Height of bonnet / belt line / boot edge."""
    return curve([(-202, 86), (-190, 89), (-150, 90), (0, 89), (76, 88), (120, 84), (160, 78), (202, 70)], x) - 9 * round_end(x)


def side_y(x, z):
    """Half width of the body: a soft belly, wider around the wheels, narrower towards nose and tail."""
    y = curve([(16, 76), (24, 79.5), (34, 82), (48, 84), (60, 84.4), (70, 83.6), (82, 80.5)], z)
    for w in (WHEEL_X, -WHEEL_X):
        r = math.hypot(x - w, z - WHEEL_R)
        y += 2.6 * math.exp(-((r - 38) / 7) ** 2)
    t = max(0.0, (abs(x) - 120) / 82)
    return y * (1 - 0.075 * t ** 2.4 - 0.13 * round_end(x))


SIDE, SHOULDER = 11, 4     # points up the side, points around the shoulder


def body_row(x):
    """One slice through the lower body: from the sill up, around the shoulder and over to the middle."""
    low, top = arch(x), deck(x)
    knee = top - 7
    row = []
    for i in range(SIDE):
        z = low + (knee - low) * i / (SIDE - 1)
        row.append(Vector((x, side_y(x, z), z)))
    y0 = row[-1].y
    for i in range(1, SHOULDER + 1):
        a = math.pi / 2 * i / SHOULDER
        row.append(Vector((x, y0 - 8.5 * (1 - math.cos(a)), knee + 7 * math.sin(a))))
    y1 = row[-1].y
    crown = 2.6 * min(1.0, max(0.0, (x - 60) / 30)) if x > 0 else 1.0
    for f in (0.88, 0.75, 0.62, 0.5, 0.38, 0.25, 0.12, 0.0):
        row.append(Vector((x, y1 * f, top + crown * (1 - f * f))))
    return row


def stations():
    out = {-202, -201, -199, -195.5, -190, -184, -176, -169, 169, 176, 184, 190, 195.5, 199, 201, 202, 80, 66, DOOR_X[0], DOOR_X[1], -70, 80}
    out |= {-36, -18, 0, 18, 36}
    out |= {s * x for s in (1, -1) for x in (165.5, 172.5, 180, 187, 192.7)}      # finer where it folds
    for w in (WHEEL_X, -WHEEL_X):
        out |= {w + 37 * math.cos(math.radians(a)) for a in range(0, 181, 15)}
        out |= {w + 37.2, w - 37.2}
    return sorted(out)


def door_faces(outside):
    """The body skin, either without the two doors or only the doors (left first)."""
    rows = [body_row(x) for x in stations()]
    k = len(rows[0])
    out = []
    for s in (1, -1):
        faces, cols = [], []
        for r in range(len(rows) - 1):
            x0, x1 = rows[r][0].x, rows[r + 1][0].x
            for i in range(k - 1):
                if i >= SIDE - 1 + SHOULDER and x0 >= C0 and x1 <= 80:          # open under the glass house
                    continue
                if i >= SIDE - 1 + SHOULDER and x0 >= 80 and x1 <= 190:         # the bonnet lies here
                    continue
                is_door = x0 >= DOOR_X[0] and x1 <= DOOR_X[1] and i >= 1
                if is_door == outside:
                    continue
                faces.append([r * k + i, (r + 1) * k + i, (r + 1) * k + i + 1, r * k + i + 1])
                fender = s > 0 and x0 >= 80 and i < SIDE + 1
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


def gap(m, points, width, facing, color=GAP):
    """A thin dark line on the body where two panels meet. points lie on the surface; facing: out of it."""
    f = Vector(facing)
    grid = []
    for n, p in enumerate(points):
        d = (Vector(points[min(n + 1, len(points) - 1)]) - Vector(points[max(n - 1, 0)])).normalized()
        side = d.cross(f).normalized() * width / 2
        grid.append([Vector(p) + f * 0.12 - side, Vector(p) + f * 0.12 + side])
    m.patch(grid, color, facing)


def bumper(m, sign):
    """Bends around the corners of the car. sign: 1 = front, -1 = back."""
    rings = []
    for i in range(23):
        t = math.radians(-90 + 180 * i / 22)
        x = 165 + 42 * abs(math.cos(t)) ** 0.42
        y = 82.5 * math.copysign(abs(math.sin(t)) ** 0.62, math.sin(t))
        out = Vector((abs(math.cos(t)) ** 1.6, math.copysign(abs(math.sin(t)) ** 1.6, math.sin(t)), 0)).normalized()
        section = [(-6, 27), (1.5, 26.5), (3.6, 29), (4.2, 37), (3.4, 44.5), (1.2, 46.8), (-6, 47)]
        ring = [Vector((x, y, 0)) + out * a + Vector((0, 0, z)) for a, z in section]
        rings.append([Vector((p.x * sign, p.y, p.z)) for p in ring])
    m.loft(rings, PLASTIC, smooth=True)


def trim(m, x0, x1, low, s):
    """The inside of a door or side. Many small faces, so that it gives way together with the metal outside."""
    n = max(2, round((x1 - x0) / 11))
    m.patch([[(x0 + (x1 - x0) * i / n, 72 * s, low + (89 - low) * k / 6) for k in range(7)] for i in range(n + 1)], INSIDE, (0, -s, 0), smooth=False)


def number_plate(m, sign):
    x = 211.8 * sign
    m.rbox((x, 0, 37), (1.2, 50, 12), WHITE, 0.5)
    m.text("ZH HASAN", (x + sign * 1.3, 0, 37), 9.5, BLACK, yaw=0 if sign > 0 else 180)


def build_bumper(sign):
    m = Model("CarBumperFront" if sign > 0 else "CarBumperRear")
    bumper(m, sign)
    number_plate(m, sign)
    return m


def build_bonnet():
    """Made of many small faces, so that it can fold. The stripes are painted on the same faces."""
    m = Model("CarBonnet")
    x0, x1 = BONNET_X
    xs = [x0 + (x1 - x0) * i / 27 for i in range(28)]
    # go-faster stripes, only on one side (ran out of tape)
    stripes = ((-0.77, -0.57), (-0.465, -0.395))
    fs = sorted({f for s in stripes for f in s} | {-1, -0.96, -0.885, -0.67, -0.52, -0.43, 1, 0.96} | {i / 12 for i in range(-3, 12)} | {-0.33})

    def at(x, f, drop=0.0):
        edge = body_row(x)[SIDE - 1 + SHOULDER]
        return Vector((x, (edge.y - 0.5) * f, edge.z + 2.6 * min(1.0, max(0.0, (x - 60) / 30)) * (1 - f * f) - drop))

    def color(r, c):
        middle = (fs[c] + fs[c + 1]) / 2
        return WHITE if 1 <= r < 26 and any(a < middle < b for a, b in stripes) else PAINT
    m.patch([[at(x, f) for f in fs] for x in xs], color, (0, 0, 1))
    m.patch([[at(x, f, 1.2) for f in fs[::2]] for x in xs], PAINT_DARK, (0, 0, -1))
    for f in (1, -1):
        m.patch([[at(x, f), at(x, f, 1.2)] for x in xs], PAINT_DARK, (0, f, 0))
    m.patch([[at(x1, f), at(x1, f, 1.2)] for f in fs], PAINT_DARK, (1, 0, 0))
    return m


def engine_bay(m):
    """Only seen when the bonnet bends or is gone."""
    x0, x1 = 80, 190
    xs = [x0 + (x1 - x0) * i / 12 for i in range(13)]
    edges = [body_row(x)[SIDE - 1 + SHOULDER] for x in xs]
    for s in (1, -1):
        m.patch([[(p.x, p.y * s, p.z), (p.x, (p.y - 1.5) * s, p.z - 4), (p.x, (p.y - 9) * s, p.z - 5)] for p in edges], PAINT_DARK, (0, 0, 1))
        m.patch([[(p.x, (p.y - 9) * s, p.z - 5), (p.x, (p.y - 9) * s, 27)] for p in edges], BLACK, (0, -s, 0))
    front = [Vector((x1, y, body_row(x1)[SIDE - 1 + SHOULDER].z)) for y in (-60, -36, -12, 12, 36, 60)]
    m.patch([[(p.x, p.y, p.z), (p.x - 1.5, p.y, p.z - 4), (p.x - 8, p.y, p.z - 5)] for p in front], PAINT_DARK, (0, 0, 1))
    m.quad([(83.6, -70, 24), (83.6, 70, 24), (83.6, 70, 86), (83.6, -70, 86)], BLACK, (1, 0, 0))
    m.box((136, 0, 26), (108, 2 * WELL_IN - 2, 3), BLACK)
    m.rbox((126, 6, 50), (40, 50, 40), ENGINE, 4)
    m.rbox((126, 6, 73), (24, 46, 8), ALLOY, 3)
    m.rbox((126, 18, 77.6), (6, 6, 2), BLACK, 1)
    for y in (-10, 0, 10, 20):
        m.rbeam((146, y, 66), (152, y, 50), 5, 5, ALLOY, n=6)
    m.rbox((98, -27, 66), (18, 24, 18), BLACK, 2)              # battery
    m.rbox((98, -27, 76), (12, 20, 2), AMBER, 0.6)
    m.rbox((102, 28, 71), (24, 18, 9), PLASTIC, 4)             # air filter
    m.rbeam((112, 24, 72), (122, 12, 76), 7, 7, BLACK, n=8)
    m.rbox((176, 0, 50), (5, 92, 40), BLACK, 1)                # radiator
    for z in range(34, 68, 4):
        m.box((173.2, 0, z), (0.6, 86, 1), ENGINE)
    m.rbeam((174, 26, 66), (140, 18, 72), 5, 5, BLACK, n=8)
    # the steel beam behind each bumper
    for d in (1, -1):
        m.rbeam((201.5 * d, -60, 38), (201.5 * d, 60, 38), 5, 10, ENGINE, n=8)


def build_door(s):
    """One door: s = 1 left (driver), -1 right (passenger). Its origin is the front edge (the hinges) at road height."""
    m = Model("CarDoorLeft" if s > 0 else "CarDoorRight")
    shift = Vector((DOOR_X[1], DOOR_Y * s, 0))
    pts, faces, cols, _ = next(skin for skin in door_faces(outside=False)[1] if skin[3] == s)
    m.add(pts, faces, cols, smooth=True, closed=False)
    x0, x1 = DOOR_X
    # inner trim, edges, arm rest, window crank
    edge = [Vector((0, p.y, p.z)) for p in body_row(0)[1:SIDE + SHOULDER]]
    low = edge[0].z
    trim(m, x0, x1, low, s)
    for x, f in ((x0, -1), (x1, 1)):
        m.quad([(x, 72 * s, low)] + [(x, p.y * s, p.z) for p in edge], PAINT_DARK, (f, 0, 0))
    m.quad([(x0, 72 * s, low), (x1, 72 * s, low), (x1, edge[0].y * s, low), (x0, edge[0].y * s, low)], PAINT_DARK, (0, 0, -1))
    m.rbox(((x0 + x1) / 2, 74 * s, 88.6), (x1 - x0, 7, 3.4), PLASTIC, 1.4)
    m.rbox((-8, 69 * s, 62), (52, 7, 6), PLASTIC, 2.4)
    m.rbox((-4, 71.5 * s, 40), (74, 4, 13), PLASTIC, 1.6)
    m.rbeam((26, 71.5 * s, 62), (31, 69 * s, 54), 2, 2, CHROME, n=6)
    # handle, rub strip, mirror (the right one is from the scrapyard)
    m.rbox((-40, (side_y(-40, HANDLE_Z) + 0.9) * s, HANDLE_Z), (15, 3, 3.6), PLASTIC, 1.4)
    m.rbox((0, 85.0 * s, 52), (102.6, 2.6, 6.4), PLASTIC, 1.2)
    m.rbox((47, 87.5 * s, 96), (10, 17, 12), PLASTIC if s > 0 else "#2f5c86", 4.5)
    m.quad([(41.8, 81.5 * s, 92), (41.8, 93.5 * s, 92), (41.8, 93.5 * s, 100), (41.8, 81.5 * s, 100)], CHROME, (-1, 0, 0))
    m.rbeam((48, 76 * s, 89), (47, 83 * s, 94), 4.5, 3.2, PLASTIC, n=8)
    side_glass(m, s, -48, 50.5, DOOR_GLASS_LEFT if s > 0 else DOOR_GLASS_RIGHT)
    m.verts = [v - shift for v in m.verts]
    return m


def side_glass(m, s, x0, x1, color):
    """The pane beside the front seats from x0 to x1: up to the roof, and in front up to the sloping pillar."""
    grid = []
    for i in range(5):
        row = []
        for k in range(11):
            x = x0 + (x1 - x0) * k / 10
            top = min(ROOF - 1.5, BELT + (ROOF - BELT) * (A0 - 2 - x) / (A0 - A1))
            z = BELT + (top - BELT) * i / 4
            row.append(Vector((x, (BELT_Y + (ROOF_Y - BELT_Y) * (z - BELT) / (ROOF - BELT) + 0.6 * math.sin(math.pi * i / 4)) * s, z)))
        grid.append(row)
    m.patch(grid, color, (0, s, 0.2))
    m.patch([[p - Vector((0, 0.8 * s, 0)) for p in row] for row in grid], color, (0, -s, -0.2))


def window(m, corners, color, bow, facing, n=8):
    """A slightly curved pane, visible from both sides. corners: bottom right, bottom left, top left, top right."""
    a, b, c, d = (Vector(p) for p in corners)
    f = Vector(facing)
    grid = []
    for i in range(n // 2 + 1):
        v = i / (n // 2)
        left, right = a.lerp(d, v), b.lerp(c, v)
        grid.append([left.lerp(right, u / n) + f * (bow * (1 - (2 * u / n - 1) ** 2) * (1 - 0.35 * v)) for u in range(n + 1)])
    m.patch(grid, color, facing)
    m.patch([[p - f * 0.8 for p in row] for row in grid], color, -f)


def build():
    m = Model("CarBody")

    # ---- lower body without the doors ----
    rows, skins = door_faces(outside=True)
    for pts, faces, cols, _ in skins:
        m.add(pts, faces, cols, smooth=True, closed=False)
    for s in (1, -1):
        for r, f in ((0, -1), (len(rows) - 1, 1)):
            m.quad([Vector((p.x, p.y * s, p.z)) for p in rows[r]] + [Vector((rows[r][0].x, 0, rows[r][0].z))], PAINT, (f, 0, 0))
        # wheel wells
        for w in (WHEEL_X, -WHEEL_X):
            ring = well_ring(w)
            lip = [(w + 37 * math.cos(math.radians(a)), WHEEL_R + 37 * math.sin(math.radians(a))) for a in range(-18, 199, 12)]
            edge = [min(WELL_OUT, side_y(x, max(z, 24)) - 1.4) for x, z in ring]
            m.patch([[(x, y * s, z), (x, WELL_IN * s, z)] for (x, z), y in zip(ring, edge)], BLACK, (0, 0, -1))
            m.quad([(x, WELL_IN * s, z) for x, z in ring], BLACK, (0, s, 0))
            # back of the fender skin, and the edge of the opening
            m.patch([[(x, y * s, z), (u, WELL_OUT * s, v)] for (x, z), (u, v), y in zip(ring, lip, edge)], BLACK, (0, -s, 0))
            m.patch([[(u, WELL_OUT * s, v), (u, side_y(u, max(v, 24)) * s, v)] for u, v in lip[2:-2]], BLACK, (0, 0, -1))
            # the same hump seen from the cabin
            m.patch([[(x, (y - 1) * s, z + 0.6), (x, (WELL_IN - 0.6) * s, z + 0.6)] for (x, z), y in zip(ring, edge)], INSIDE, (0, 0, 1))
            m.quad([(x, (WELL_IN - 0.6) * s, z + 0.6) for x, z in ring], INSIDE, (0, -s, 0))
        # door frame
        frame = body_row(0)[1:SIDE + SHOULDER]
        for x, f in ((DOOR_X[0], 1), (DOOR_X[1], -1)):
            m.quad([(x, 64 * s, frame[0].z)] + [(x, (p.y - 0.4) * s, p.z) for p in frame] + [(x, 64 * s, 88)], PAINT_DARK, (f, 0, 0))
        m.quad([(DOOR_X[0], 64 * s, 26), (DOOR_X[1], 64 * s, 26), (DOOR_X[1], frame[0].y * s, frame[0].z), (DOOR_X[0], frame[0].y * s, frame[0].z)], PAINT_DARK, (0, 0, 1))

    # ---- panel gaps: the doors ----
    for s in (1, -1):
        for x in DOOR_X:
            x += 0.5 if x > 0 else -0.5
            gap(m, [(p.x, p.y * s, p.z) for p in body_row(x)[1:SIDE + SHOULDER]], 0.8, (0, s, 0))
    engine_bay(m)

    # ---- inside: floor, side trims, dashboard, seats, steering wheel (left-hand drive) ----
    m.box((0, 0, 21), (330, 2 * WELL_IN - 2, 4), PLASTIC)
    for s in (1, -1):
        m.box((0, (WELL_IN + 73) / 2 * s, 21), (170, 73 - WELL_IN, 4), PLASTIC)          # the wheels need the rest
    for x in (180, -180):
        m.box((x, 0, 26), (34, 118, 4), PLASTIC)
    for s in (1, -1):
        for xa, xb in ((-85, DOOR_X[0]), (DOOR_X[1], 78)):         # the doors have their own trim
            trim(m, xa, xb, 23, s)
            xa = -184 if xa == -85 else xa
            m.rbox(((xa + xb) / 2, 73.5 * s, 88.6), (xb - xa, 7, 3.4), PLASTIC, 1.4)
    m.rbox((68, 0, 64), (30, 142, 50), INSIDE, 7)
    m.rbox((58, 36, 86), (18, 40, 10), INSIDE, 4)
    m.box((-152, 0, 56), (6, 2 * WELL_IN - 3, 66), INSIDE)
    m.box((-163, 0, 79.5), (62, 138, 2), INSIDE)          # floor of the trunk: Hasan's long guns lie here
    for s in (1, -1):
        m.rbox((-20, 36 * s, 34), (50, 46, 15), SEAT, 5)
        m.rbox((-50, 36 * s, 66), (13, 46, 62), SEAT, 5, pitch=-12, taper=0.85)
        m.rbox((-59, 36 * s, 106), (9, 24, 16), SEAT, 4, pitch=-12)
    m.rbox((-118, 0, 52), (15, 2 * WELL_IN - 3, 62), SEAT, 5, pitch=-14)
    m.rbox((-124, 0, 84), (13, 126, 9), SEAT, 4, pitch=-14)
    hub, axis = Vector((31, 36, 78)), Vector((-1, 0, 0.45)).normalized()
    rim = tube_ring(hub, axis, 17, 17, 16, ref=(0, 1, 0))
    for a, b in zip(rim, rim[1:] + rim[:1]):
        m.rbeam(a, b, 2.6, 2.6, BLACK, up=axis, power=2, n=6)
    m.rbeam(rim[0], rim[8], 4, 2, PLASTIC, up=axis, n=6)
    m.rbeam(hub, hub - axis * 26, 4, 4, PLASTIC, up=(0, 1, 0), n=8)

    # ---- glass house: roof, pillars, windows. The front side windows are in the doors; Hasan's are open (broken since 2019, see AHasanCar) ----
    def roof(x, y, drop=0.0):
        u, v = (x - (A1 + C1) / 2) / ((A1 - C1) / 2 + 3), y / (ROOF_Y + 2.5)
        return Vector((x, y, ROOF + 6.5 - 3.6 * abs(u) ** 5 - 1.2 * u * u - 6.0 * abs(v) ** 6 - 1.6 * v * v - drop))
    xs = [A1 + 3, A1 + 1, A1 - 4] + [A1 - 16 - (A1 - C1 - 32) * i / 7 for i in range(8)] + [C1 + 4, C1 - 1, C1 - 3]
    ys = [(ROOF_Y + 2.5) * math.sin(math.radians(a)) for a in range(-90, 91, 12)]
    m.patch([[roof(x, y) for y in ys] for x in xs], PAINT, (0, 0, 1))
    m.patch([[roof(x, y * 0.96, 3) for y in ys] for x in xs], INSIDE, (0, 0, -1))
    window(m, [(A0, -BELT_Y, BELT), (A0, BELT_Y, BELT), (A1, ROOF_Y, ROOF), (A1, -ROOF_Y, ROOF)], GLASS_FRONT, 7, (0.94, 0, 0.34), 12)
    for s, glass in ((1, GLASS_LEFT), (-1, GLASS_RIGHT)):
        m.rbeam((A1 + 2, (ROOF_Y + .6) * s, ROOF - 0.5), (C1 - 1, (ROOF_Y + .4) * s, ROOF - 1), 5, 6, PAINT, end=(4, 4))
        m.rbeam((A0 + 1, BELT_Y * s, BELT - 2), (A1 + 1, (ROOF_Y + .2) * s, ROOF - 0.5), 6.5, 6.5, PAINT, end=(5, 5))
        m.rbeam((C0 - 1, BELT_Y * s, BELT - 2), (C1 + 2, (ROOF_Y + .2) * s, ROOF - 2), 8, 15, PAINT, end=(5, 10))
        m.rbeam((-50, BELT_Y * s, BELT - 2), (-53, (ROOF_Y + .4) * s, ROOF), 4.5, 9, PLASTIC, up=(1, 0, 0))
        window(m, [(-52, BELT_Y * s, BELT), (C0 + 6, BELT_Y * s, BELT), (C1 + 3, ROOF_Y * s, ROOF), (-54, ROOF_Y * s, ROOF)], glass, 1.2, (0, s, 0.2))
        side_glass(m, s, 52.5, A0 - 3, glass)                       # the small corner in front of the door
        # black rubber around the windscreen
        m.rbeam((A0 + 1, (BELT_Y - 4) * s, BELT + 1), (A1 + 2, (ROOF_Y - 3.5) * s, ROOF), 2.2, 2.2, BLACK, n=6)
        for xa, xb in ((-87, -53.4), (53.4, 87)):
            m.rbox(((xa + xb) / 2, 85.0 * s, 52), (xb - xa, 2.6, 6.4), PLASTIC, 1.2)
        m.patch([[(x, (side_y(x, z) + 0.15) * s, z) for z in (20.5, 23.5, 26.5, 30)] for x in (-84, -76, -68, -59)], RUST, (0, s, 0))
    # wipers
    for y in (30, -22):
        m.rbeam((A0 + 7, y, BELT + 3), (A0 - 14, y - 32, BELT + 21), 1.4, 1.4, BLACK, n=6)

    # ---- front ----
    m.rbox((202, 0, 56), (3, 96, 12), BLACK, 1.4)
    for z in (52.5, 59.5):
        m.rbox((203.6, 0, z), (1.2, 92, 1.2), PLASTIC, 0.5)
    m.rbox((204, 0, 56), (1.4, 92, 1.5), TAIL, 0.6)
    for s in (1, -1):
        c = 60 * s
        m.loft([tube_ring((x, c, 56.5), (1, 0, 0), r, r, 20, ref=(0, 1, 0)) for x, r in ((198, 8.4), (203.4, 8.4), (204.2, 7.9), (204.0, 7.1))], RING_LEFT if s > 0 else RING_RIGHT, smooth=True, cap1=False)
        # behind the glass, only to be seen once it is broken: the reflector, the bulb and splinters stuck in the ring
        m.patch([[p for p in tube_ring((x, c, 56.5), (1, 0, 0), r, r, 20, ref=(0, 1, 0))] + [tube_ring((x, c, 56.5), (1, 0, 0), r, r, 20, ref=(0, 1, 0))[0]] for x, r in ((203.3, 7.2), (202.9, 5.4), (202.6, 3.2), (202.4, 0.4))], "#7d8186", (1, 0, 0))
        m.rbox((203.2, c, 56.5), (1.6, 2.2, 2.2), LAMP, 0.7)
        for a0, a1, tip, depth in ((0.1, 0.8, 0.3, 3.1), (0.9, 1.3, 1.2, 5.2), (2.0, 2.9, 2.6, 2.4), (3.1, 3.5, 3.2, 4.6), (3.6, 4.5, 4.2, 3.4), (5.0, 5.4, 5.3, 5.0), (5.5, 6.1, 5.7, 3.8)):
            m.quad([(x, c + r * math.cos(a) * s, 56.5 + r * math.sin(a)) for x, r, a in ((203.35, 7.1, a0), (203.35, 7.1, a1), (204.0, depth, tip))], "#c3c8c2", (1, 0, 0))
        m.loft([tube_ring((x, c, 56.5), (1, 0, 0), r, r, 20, ref=(0, 1, 0)) for x, r in ((203.5, 7.1), (204.9, 5.6), (205.7, 3.0), (205.9, 0.6))], HEAD_LEFT if s > 0 else HEAD_RIGHT, smooth=True)
        m.rbox((195.5, 72.0 * s, 56.5), (10, 8, 12), SIGNAL_LEFT if s > 0 else SIGNAL_RIGHT, 3)
    m.text("G", (205.0, 0, 56.5), 13, CHROME)

    # ---- back: lamps, plates, badge, too much exhaust, too much spoiler ----
    for s in (1, -1):
        m.rbox((-198.5, 60 * s, 64), (8, 26, 18), TAIL_LEFT if s > 0 else TAIL_RIGHT, 3)
        m.rbox((-202.3, 56 * s, 59), (1.6, 14, 5), LAMP, 0.8)
    m.text("GÖPPEL GTI", (-202.4, -22, 73), 9, LETTERS, yaw=180)
    m.loft([tube_ring((x, -48, z), (-1, 0, 0), r, r, 16, ref=(0, 1, 0)) for x, z, r in ((-190, 23, 5.5), (-208, 23.5, 6), (-215, 23.8, 7), (-215.6, 23.8, 6.4), (-214, 23.8, 5.6))], CHROME, smooth=True, cap1=False)
    m.quad(tube_ring((-213, -48, 23.8), (-1, 0, 0), 5.7, 5.7, 16, ref=(0, 1, 0)), BLACK, (-1, 0, 0))
    return m


def build_hatch():
    """The tailgate: the rear window in its frame, with the spoiler on it. It swings up around the back edge of the roof (C1, ROOF)."""
    m = Model("CarHatch")
    window(m, [(C0, -BELT_Y, BELT), (C0, BELT_Y, BELT), (C1, ROOF_Y, ROOF), (C1, -ROOF_Y, ROOF)], GLASS_REAR, 5, (-0.94, 0, 0.34), 12)
    for s in (1, -1):
        m.rbeam((C0 - 2, (BELT_Y - 6) * s, BELT + 1), (C1 - 3, (ROOF_Y - 6) * s, ROOF), 2.2, 2.2, BLACK, n=6)
        # spoiler legs: from the back edge of the roof up into the wing
        m.rbeam((-133, 47 * s, 132), (-170, 47 * s, 157), 4, 13, PLASTIC, end=(4, 15))
        m.rbox((-174, 70.5 * s, 159), (36, 3, 13), PAINT, 1.4, pitch=-8)
    m.rbeam((C0 - 1.5, -(BELT_Y - 6), BELT + 1.2), (C0 - 1.5, BELT_Y - 6, BELT + 1.2), 2.4, 2.4, BLACK, n=6)
    m.rbox((C0 - 3.4, 0, BELT + 1.6), (3, 20, 2.6), PLASTIC, 1)      # handle
    m.rbox((-174, 0, 158), (32, 140, 4), PAINT, 1.9, pitch=-8)
    return m


def build_wheel():
    """One wheel around the origin, axle along Y. Looks the same from both sides."""
    m = Model("CarWheel")
    n = 28
    tyre, rim, dark = "#17171a", "#a9adb3", "#3a3b40"

    def turn(prof, color):
        m.loft([[(r * math.cos(2 * math.pi * i / n), y, r * math.sin(2 * math.pi * i / n)) for i in range(n)] for y, r in prof], color, smooth=True,
               cap0=False, cap1=False)
    turn([(-8.0, 19.5), (-9.6, 20.5), (-10.2, 24), (-9.6, 28), (-7.6, 30.4), (-4, 31), (4, 31), (7.6, 30.4), (9.6, 28), (10.2, 24), (9.6, 20.5), (8.0, 19.5)], tyre)
    for s in (1, -1):
        m.quad([(19.6 * math.cos(2 * math.pi * i / n), 6.0 * s, 19.6 * math.sin(2 * math.pi * i / n)) for i in range(n)], dark, (0, s, 0))
        ring = [(8.0, 19.8), (9.4, 19.6), (9.6, 18.8), (8.6, 17.8), (6.0, 17.6)]
        turn([(y * s, r) for y, r in ring], rim)
        for i in range(5):
            a = 2 * math.pi * i / 5
            c, sn = math.cos(a), math.sin(a)
            m.rbeam((3 * c, 8.6 * s, 3 * sn), (18.2 * c, 8.0 * s, 18.2 * sn), 8.0, 3.0, rim, up=(0, 1, 0), end=(5.4, 2.6), n=10)
        turn([(6.0 * s, 5.4), (9.8 * s, 5.2), (10.8 * s, 4.2), (11.2 * s, 2.4), (11.3 * s, 0.1)], "#d3a53a")
    return m
