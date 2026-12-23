"""Step 4: writes Art/Map/Island.bin, the one file the game reads (see Source/Automechatroniker/Map/IslandData.cpp).

Little-endian, packed with zlib after a 16 byte header. Metres, x east, y north, z up.
"""
import os
import pickle
import struct
import zlib

import numpy as np
from scipy import ndimage

import roads
from regions import BORDER, CELL, DATA, N, PAD, PLACES, SEA
from terrain import PARK, TOWN

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art", "Map")
VERSION = 4
LOWEST = -60.0  # heights are stored as centimetres above this
KIND = {"motorway": 0, "trunk": 1, "primary": 2, "secondary": 3, "tertiary": 4, "street": 5, "link": 6, "rail": 7, "ring": 4}


def text(s):
    b = s.encode("utf-8")
    return struct.pack("<H", len(b)) + b


def squeeze(field):
    """Height differences along each row pack much better than heights."""
    f = field.astype(np.int32)
    d = np.diff(f, axis=1, prepend=0) & 0xFFFF
    return d.astype("<u2").tobytes()


def centimetres(z):
    return np.clip(np.round((z - LOWEST) * 100), 1, 65535)


def build():
    t = dict(np.load(f"{DATA}/terrain.npz"))
    ground = np.load(f"{DATA}/ground2.npy")
    with open(f"{DATA}/roads.pkl", "rb") as f:
        g = pickle.load(f)
    with open(f"{DATA}/surfaces.pkl", "rb") as f:
        made = pickle.load(f)
    g.edges = made["edges"]
    water, lake = np.load(f"{DATA}/water2.npy"), np.load(f"{DATA}/level2.npy")
    road = np.load(f"{DATA}/roadcells.npy")
    b = np.load(f"{DATA}/buildings.npz", allow_pickle=True)

    # inland water only: the sea is one big plane. Two cells wider than the water, so it runs in under the banks
    inland = water & (lake > SEA + 0.02)
    far, near = ndimage.distance_transform_edt(~inland, return_indices=True)
    level = lake[near[0], near[1]]
    # ... but not up through a road that lies lower
    level = np.where((far <= 2.9) & (inland | ~road | (ground > level)), centimetres(level), 0)

    cover = np.where((t["cover"] == TOWN) & b["gardens"], PARK, t["cover"])
    raw = [struct.pack("<iffffff", N, CELL, BORDER, SEA, *PAD), squeeze(centimetres(ground)), squeeze(level), cover.astype(np.uint8).tobytes()]

    # roads
    widest = np.zeros(len(g.nodes))
    height = np.zeros(len(g.nodes))
    for e in g.edges:
        for n, z in ((e["a"], e["z"][0]), (e["b"], e["z"][-1])):
            if e["kind"] != "rail":
                widest[n] = max(widest[n], roads.KINDS[e["kind"]][1])
    degree = np.zeros(len(g.nodes), int)
    for e in g.edges:
        if e["kind"] != "rail":
            degree[e["a"]] += 1
            degree[e["b"]] += 1
    other_kind = np.zeros(len(g.nodes), bool)
    for e in g.edges:
        if e["kind"] not in ("rail", "motorway"):
            other_kind[[e["a"], e["b"]]] = True
    raw.append(struct.pack("<i", len(g.edges)))
    for e, urban in zip(g.edges, made["urban"]):
        # no lines here: how far the junction reaches along this road
        trim = [widest[n] / 2 + 4.6 if degree[n] > 2 else 0 for n in (e["a"], e["b"])]
        if e["kind"] == "motorway":
            trim = [q or (30.0 if other_kind[n] else 0.0) for q, n in zip(trim, (e["a"], e["b"]))]
        if e["kind"] == "ring":
            trim = [1000.0, 1000.0]
        raw.append(struct.pack("<BBfffi", KIND[e["kind"]], int(urban), roads.KINDS[e["kind"]][1], *trim, len(e["p"])))
        raw.append(np.column_stack([e["p"], e["z"]]).astype("<f4").tobytes() + e["deck"].astype(np.uint8).tobytes() + text(e["name"]))

    # road surfaces per tile: corners in centimetres (x and y from the corner of the tile), triangles,
    # then the soft edges and the railings as four points each
    def corners(v, origin):
        q = np.column_stack([np.round((v[:, :2] - origin) * 100) + 1000, centimetres(v[:, 2])])
        return q.clip(0, 65535).astype("<u2").tobytes()
    raw.append(struct.pack("<i", len(made["tiles"])))
    for tile, (origin, layers) in sorted(made["tiles"].items()):
        raw.append(struct.pack("<i", tile))
        for v, tri in layers[:6]:
            assert len(v) < 65536
            raw.append(struct.pack("<ii", len(v), len(tri)) + corners(v, origin) + tri.astype("<u2").tobytes())
        for edge in layers[6:]:
            raw.append(struct.pack("<i", len(edge)) + corners(edge.reshape(-1, 3), origin))

    # buildings: 9 numbers, style, roof, wall and roof colour
    q = b["buildings"]
    raw.append(struct.pack("<i", len(q)))
    rec = np.zeros(len(q), dtype=[("v", "<f4", 9), ("style", "u1"), ("roof", "u1"), ("pad", "<u2"), ("wall", "<u4"), ("top", "<u4")])
    rec["v"], rec["style"], rec["roof"], rec["wall"], rec["top"] = q[:, :9], q[:, 9], q[:, 10], q[:, 11], q[:, 12]
    raw.append(rec.tobytes())

    w = b["trees"]
    rec = np.zeros(len(w), dtype=[("x", "<f4"), ("y", "<f4"), ("h", "<f4"), ("leafy", "<u4")])
    rec["x"], rec["y"], rec["h"], rec["leafy"] = w.T
    raw.append(struct.pack("<i", len(w)) + rec.tobytes())

    things = np.load(f"{DATA}/street.npz")["things"]
    rec = np.zeros(len(things), dtype=[("v", "<f4", 5), ("kind", "u1"), ("variant", "u1"), ("pad", "<u2"), ("color", "<u4")])
    rec["v"], rec["kind"], rec["variant"], rec["color"] = things[:, :5], things[:, 5], things[:, 6], things[:, 7]
    raw.append(struct.pack("<i", len(things)) + rec.tobytes())

    names = [(n, x, y, r) for n, x, y, r in PLACES]
    raw.append(struct.pack("<i", len(names)))
    for n, x, y, r in names:
        raw.append(struct.pack("<fff", x, y, r) + text(n))

    raw = b"".join(raw)
    packed = zlib.compress(raw, 9)
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, "Island.bin"), "wb") as f:
        f.write(b"ISLE" + struct.pack("<iii", VERSION, len(raw), len(packed)) + packed)
    print(f"Island.bin: {len(packed) / 1e6:.1f} MB packed, {len(raw) / 1e6:.1f} MB in memory; {len(g.edges)} roads, {len(q)} buildings, {len(w)} trees")


if __name__ == "__main__":
    build()
