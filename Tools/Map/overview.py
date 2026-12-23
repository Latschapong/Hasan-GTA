"""Step 6: paints Art/Textures/T_MapOverview.jpg, the paper map for the minimap and the map screen.

It shows 7424 x 7424 m; the south-west corner is at (-640, -640). HudMap.cpp counts on that.
"""
import os
import pickle

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

import airport
import roads
from regions import BORDER, CELL, DATA, N, PAD
from surfaces import polygons
from terrain import FIELD, FOREST, GRASS, GRAVEL, PARK, ROCK, SAND, SNOW, TOWN, VINEYARD, WORKS

FROM, SIZE, PIXELS = -640.0, 7424.0, 4096
OVER = 2  # drawn twice as big, then shrunk: smooth lines
SEA_COLOR = (88, 132, 160)
COLORS = {GRASS: (176, 190, 140), FIELD: (196, 194, 146), FOREST: (126, 152, 104), ROCK: (166, 160, 150), SNOW: (236, 240, 242), TOWN: (200, 194, 180),
          GRAVEL: (186, 180, 168), PARK: (166, 190, 130), VINEYARD: (184, 184, 128), WORKS: (190, 184, 180), SAND: (226, 212, 168)}
ROADS = {"motorway": (232, 132, 66), "link": (236, 160, 104), "trunk": (240, 176, 80), "primary": (250, 208, 96), "secondary": (252, 232, 158)}


def build():
    t = dict(np.load(f"{DATA}/terrain.npz"))
    ground, water = np.load(f"{DATA}/ground2.npy"), np.load(f"{DATA}/water2.npy")
    table = np.array([COLORS[k] for k in range(11)], np.float32)
    big = PIXELS * OVER
    # the ground at 1 pixel per cell, then enlarged softly
    dy, dx = np.gradient(ndimage.gaussian_filter(ground, 1.2), CELL)
    light = np.clip(1 + (0.55 * dx - 0.55 * dy) / np.sqrt(dx ** 2 + dy ** 2 + 1), .72, 1.2)
    base = ndimage.gaussian_filter(table[t["cover"]], (1.6, 1.6, 0)) * light[..., None]  # soft borders between field and forest
    a, b = int((FROM + BORDER) / CELL), int(round((FROM + SIZE + BORDER) / CELL))
    base = base[::-1][N - b:N - a, a:b]
    wet = ndimage.gaussian_filter(water.astype(np.float32), .8)[::-1][N - b:N - a, a:b]
    image = Image.fromarray(base.clip(0, 255).astype(np.uint8)).resize((big, big), Image.BICUBIC)
    mask = Image.fromarray((wet * 255).astype(np.uint8)).resize((big, big), Image.BICUBIC).point(lambda v: 255 if v > 127 else 0)
    image.paste(SEA_COLOR, (0, 0), mask)
    draw = ImageDraw.Draw(image)
    k = big / SIZE

    def spot(p):
        return [((x - FROM) * k, big - (y - FROM) * k) for x, y in p]
    for x, y, _, yaw, w, d in np.load(f"{DATA}/buildings.npz", allow_pickle=True)["buildings"][:, :6]:
        c, s = np.cos(yaw), np.sin(yaw)
        draw.polygon(spot([(x + u * c - v * s, y + u * s + v * c) for u, v in ((-w / 2, -d / 2), (w / 2, -d / 2), (w / 2, d / 2), (-w / 2, d / 2))]), fill=(158, 146, 134))
    for p in polygons(airport.asphalt()):
        draw.polygon(spot(np.asarray(p.exterior.coords)), fill=(128, 126, 128))
        for hole in p.interiors:
            draw.polygon(spot(np.asarray(hole.coords)), fill=COLORS[GRASS])
    for p in airport.paint()[0]:
        draw.polygon(spot(np.asarray(p.exterior.coords)), fill=(236, 236, 232))
    with open(f"{DATA}/surfaces.pkl", "rb") as f:
        edges = pickle.load(f)["edges"]
    order = sorted((e for e in edges if e["kind"] != "rail"), key=lambda e: -roads.KINDS[e["kind"]][0])
    for e in edges:
        if e["kind"] == "rail":
            draw.line(spot(e["p"]), fill=(92, 84, 84), width=int(4 * k), joint="curve")
    # the demo street, which is no road of the island (see Tools/Blender/world.py)
    def yard(points):
        return dict(kind="street", p=np.array(points, float) + PAD[:2])
    order += [yard([(21, -60), (99, -60), (99, 60), (21, 60), (21, -62)]), yard([(20.6, 60), (20.6, 100)]), yard([(20.6, -60), (20.6, -100)]), yard([(99, 0), (142, 0)])]
    draw.polygon(spot([(PAD[0] + x, PAD[1] + y) for x, y in ((-7, 11), (14, 11), (14, 24), (-7, 24))]), fill=(214, 160, 60))
    for outline in (True, False):
        for e in order:
            wide = roads.KINDS[e["kind"]][1] + (3 if e["kind"] in ROADS else 1) + (4.5 if outline else 0)  # a little wider than real: easier to read
            q = spot(e["p"])
            color = (96, 90, 84) if outline else ROADS.get(e["kind"], (255, 255, 252))
            draw.line(q, fill=color, width=int(wide * k), joint="curve")
            for x, y in (q[0], q[-1]):
                r = wide * k / 2
                draw.ellipse((x - r, y - r, x + r, y + r), fill=color)
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art", "Textures", "T_MapOverview.jpg")
    image.resize((PIXELS, PIXELS), Image.LANCZOS).save(out, quality=86, subsampling=0)
    print("overview", round(os.path.getsize(out) / 1e6, 1), "MB")


if __name__ == "__main__":
    build()
