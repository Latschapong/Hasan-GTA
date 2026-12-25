"""Signs with names: green boards before the exits of the motorway, and one where every town begins.

Everything here is one picture (Art/Textures/T_MapBoards.jpg) with 4 x 16 fields, and a list of boards that export.py puts between the
buildings as style 10. The wall colour of such a "building" is the number of its field.
"""
import pickle

import numpy as np
from PIL import Image, ImageDraw, ImageFont

import motorway
import roads
from regions import DATA, PLACES, in_airport, in_pad, sample

COLUMNS, ROWS, FIELD = 4, 16, (512, 128)
FONT = "/usr/share/fonts/opentype/inter/Inter-SemiBold.otf"
GREEN, BLUE, WHITE, BLACK = (0, 112, 66), (20, 78, 150), (240, 240, 236), (22, 22, 24)
EXITS = [n for n, _ in motorway.EXITS + motorway.BRANCH_EXITS]
NOT_TOWNS = ("TBZ Berufsschule", "Flughafen Züri", "Schöllenen")
TOWNS = [n for n, *_ in PLACES if n not in NOT_TOWNS]


def short(name):
    """What stands on the sign of a town."""
    name = name.split(": ")[-1]
    return "Zürich" if name in ("Zürich HB", "Paradeplatz", "Niederdorf", "Langstrasse", "Hardbrücke", "Seefeld", "Zürichberg", "Uetliberg") else name.replace(" HB", "")


NAMES = list(dict.fromkeys(short(n) for n in TOWNS))
# number of a field: two for each exit, then the towns
FIRST_TOWN = 2 * len(EXITS)
assert FIRST_TOWN + len(NAMES) <= COLUMNS * ROWS


def fit(d, text, wide, high):
    size = high
    while True:
        font = ImageFont.truetype(FONT, size)
        x0, y0, x1, y1 = d.textbbox((0, 0), text, font=font)
        if x1 - x0 <= wide or size < 12:
            return font
        size -= 1


def arrow(d, x, y, size, color):
    """Up and to the right, like at the beginning of an exit."""
    a, w = np.array([x - size * .42, y + size * .42]), size * .11
    b = a + size * .62
    b[1] = a[1] - size * .62
    n = np.array([w, w]) * .7071
    d.polygon([tuple(a - n), tuple(b - n), tuple(b + n), tuple(a + n)], fill=color)
    tip = np.array([x + size * .45, y - size * .45])
    d.polygon([tuple(tip), (tip[0] - size * .55, tip[1]), (tip[0], tip[1] + size * .55)], fill=color)


def picture():
    big = 2
    w, h = FIELD[0] * big, FIELD[1] * big
    img = Image.new("RGB", (COLUMNS * w, ROWS * h), (120, 124, 126))

    def field(k, ground, ink, lines, right=None):
        f = Image.new("RGB", (w, h), ground)
        d = ImageDraw.Draw(f)
        d.rounded_rectangle((7 * big, 7 * big, w - 7 * big, h - 7 * big), 12 * big, outline=ink, width=4 * big)
        room = w - 56 * big - (h * .95 if right else 0)
        font = min((fit(d, t, room, int((62 if len(lines) == 1 else 42) * big)) for t in lines), key=lambda q: q.size)
        for i, t in enumerate(lines):
            y = h / 2 + (i - (len(lines) - 1) / 2) * 46 * big
            if right:
                d.text((28 * big, y), t, ink, font=font, anchor="lm")
            else:
                d.text((w / 2, y), t, ink, font=font, anchor="mm")
        if right == "arrow":
            arrow(d, w - h * .56, h / 2, h * .62, ink)
        elif right:
            d.text((w - 24 * big, h / 2), right, ink, font=ImageFont.truetype(FONT, 36 * big), anchor="rm")
        img.paste(f, (k % COLUMNS * w, k // COLUMNS * h))

    def lines(name):
        parts = name.split(" / ")
        return parts if len(parts) < 3 else [parts[0], " ".join(parts[1:])]
    for i, name in enumerate(EXITS):
        field(2 * i, GREEN, WHITE, lines(name), "250 m")
        field(2 * i + 1, GREEN, WHITE, lines(name), "arrow")
    for i, name in enumerate(NAMES):
        field(FIRST_TOWN + i, BLUE, WHITE, [name])
    img = img.resize((COLUMNS * FIELD[0], ROWS * FIELD[1]), Image.LANCZOS)
    img.save("../../Art/Textures/T_MapBoards.jpg", quality=92, subsampling=0)


def build():
    from street import Line, Surface
    with open(f"{DATA}/surfaces.pkl", "rb") as f:
        made = pickle.load(f)
    ground = np.load(f"{DATA}/ground2.npy")
    edges, urban = made["edges"], made["urban"]
    arms = {}
    for i, e in enumerate(edges):
        arms.setdefault(e["a"], []).append(i)
        arms.setdefault(e["b"], []).append(i)
    out = []   # x, y, z, yaw, width, height of the lower edge, field, group: the first one of a group that fits is taken

    def add(line, s, side, beside, way, field, wide, low, group):
        """way: +1 for those who drive along the line, -1 for those who come against it. side: 1 = left of the line"""
        if not 0 <= s <= line.length:
            return False
        p, z, u, _, bridge = line.at(s)
        if bridge:
            return False
        q = p + np.array([-u[1], u[0]]) * side * (beside + wide / 2)
        back = u * way                                    # its back points away from the drivers
        out.append((*q, z, np.arctan2(-back[0], back[1]), wide, low, field, group))
        return True

    # ---- Motorway ----
    half, groups = roads.KINDS["motorway"][1] / 2, 0
    for i, e in enumerate(edges):
        if e["kind"] != "link" or e["name"] not in EXITS:
            continue
        line, k = Line(e), EXITS.index(e["name"])
        # Which end lies on the motorway? There the slip road runs beside it
        for node, forward in ((e["a"], 1), (e["b"], -1)):
            before = [j for j in arms[node] if edges[j]["kind"] == "motorway"]
            if not before:
                continue
            start = line.at(0 if forward > 0 else line.length)[0]
            ahead = line.at(30 if forward > 0 else line.length - 30)[0] - start
            ahead /= np.hypot(*ahead)
            beside = line.at(70 if forward > 0 else line.length - 70)[0]
            for j in before:
                m = Line(edges[j])
                at_start = edges[j]["a"] == node
                to_node = m.at(0 if at_start else m.length)[2] * (-1 if at_start else 1)   # drives towards the node
                if to_node @ ahead < .5:
                    continue
                # Slip roads on the left lead on to the motorway
                on = Line(edges[next(o for o in before if o != j)])
                p = min((on.at(d) for d in np.arange(0, on.length, 4.0)), key=lambda q: np.hypot(*(q[0] - beside)))
                u, off = p[2] * np.sign(p[2] @ to_node), beside - p[0]
                if u[0] * off[1] - u[1] * off[0] > 0:
                    continue
                way = -1 if at_start else 1
                for field, places in ((2 * k + 1, (8, 2, 16, 26, 38, 52, 70)), (2 * k, (250, 262, 238, 275, 225, 290, 210))):
                    groups += 1
                    for far in places:
                        if far < m.length - 12:
                            add(m, far if at_start else m.length - far, -way, half + .9, way, field, 6.0, 2.4, groups)

    # ---- Towns: where a main road comes in from the country ----
    middle, radius = np.array([p[1:3] for p in PLACES if p[0] in TOWNS], float), [p[3] for p in PLACES if p[0] in TOWNS]
    order = {k: n for n, k in enumerate(("primary", "secondary", "tertiary", "street"))}
    for i, e in sorted(enumerate(edges), key=lambda q: order.get(q[1]["kind"], 9)):
        if urban[i] or e["kind"] not in order:
            continue
        line, h = Line(e), roads.KINDS[e["kind"]][1] / 2
        for node, way in ((e["a"], -1), (e["b"], 1)):
            others = [j for j in arms[node] if j != i]
            if line.length < 26 or not any(urban[j] for j in others):
                continue
            s = 14.0 if way < 0 else line.length - 14.0
            away = np.hypot(*(middle - line.at(s)[0]).T)
            near = int(away.argmin())
            if away[near] > radius[near] * 2.2 or away[near] < radius[near] * .5:
                continue
            groups += 1
            add(line, s, -way, h + .8, way, FIRST_TOWN + NAMES.index(short(TOWNS[near])), 2.6, 1.5, groups)

    q = np.array(out)
    surface = Surface(made["tiles"])
    kind, _ = surface.ask(q[:, :2], q[:, 2])
    z = sample(ground, q[:, 0], q[:, 1])
    ok = (kind < 0) & (np.abs(z - q[:, 2]) < np.where(q[:, 6] < FIRST_TOWN, 9, 3)) & ~in_pad(q[:, 0], q[:, 1], 6) & ~in_airport(q[:, 0], q[:, 1], 6)
    taken, count = [], {}
    for a in np.flatnonzero(ok):
        ok[a] = False
        # not many for the same town, and not right beside each other. The big roads come first
        if q[a, 6] >= FIRST_TOWN and (count.get(q[a, 6], 0) >= 7 or any(np.hypot(*(q[a, :2] - q[b, :2])) < 130 for b in taken if q[b, 6] >= FIRST_TOWN)):
            continue
        if any(q[b, 7] == q[a, 7] for b in taken):
            continue
        taken.append(a)
        count[q[a, 6]] = count.get(q[a, 6], 0) + 1
    ok[taken] = True
    print("boards:", int((q[ok, 6] < FIRST_TOWN).sum()), "of", len(set(q[q[:, 6] < FIRST_TOWN, 7])), "at the motorway,", int((q[ok, 6] >= FIRST_TOWN).sum()), "where towns begin")
    # as a building: x, y, z, yaw, width, depth, height, sink, roof height, style, roof, wall colour, roof colour
    q, z = q[ok], z[ok]
    n = len(q)
    rows = np.zeros((n, 13))
    rows[:, :3], rows[:, 3], rows[:, 4] = q[:, :3], q[:, 3], q[:, 4]
    rows[:, 5], rows[:, 6] = .12, q[:, 5]
    rows[:, 7] = np.maximum(q[:, 2] - z, 0) + .5
    rows[:, 9], rows[:, 11] = 10, q[:, 6]
    np.save(f"{DATA}/boards.npy", rows)


if __name__ == "__main__":
    picture()
    build()
