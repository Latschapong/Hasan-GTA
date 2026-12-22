"""Step 1: heights, water and what grows where, blended from the four real places."""
import numpy as np
import shapely
from PIL import Image, ImageDraw
from scipy import ndimage
from scipy.spatial import cKDTree

from regions import AIRPORT_Z, BORDER, CELL, DATA, N, PAD, PAD_RECT, REGIONS, SEA, coast, airport_way, grid, in_airport, in_pad, weights
from sources import heights, shapes, table

GRASS, FIELD, FOREST, ROCK, SNOW, TOWN, GRAVEL, PARK, VINEYARD, WORKS, SAND = range(11)


def paint(mask_image, geoms, value=1, grow=0.0):
    draw = ImageDraw.Draw(mask_image)
    for g in geoms:
        if g is None or g.is_empty:
            continue
        if grow:
            g = g.buffer(grow)
        for p in getattr(g, "geoms", [g]):
            if p.geom_type != "Polygon":
                continue
            ring = (np.asarray(p.exterior.coords) + BORDER) / CELL
            if len(ring) < 3 or ring.max() < 0 or ring.min(axis=0).max() > N:
                continue
            if p.interiors:  # holes need their own layer
                x0, y0 = np.floor(ring.min(axis=0)).astype(int).clip(0, N - 1)
                x1, y1 = np.ceil(ring.max(axis=0)).astype(int).clip(0, N - 1) + 1
                layer = Image.new("1", (int(x1 - x0), int(y1 - y0)))
                d = ImageDraw.Draw(layer)
                d.polygon([tuple(q) for q in ring - (x0, y0)], fill=1)
                for hole in p.interiors:
                    h = (np.asarray(hole.coords) + BORDER) / CELL - (x0, y0)
                    d.polygon([tuple(q) for q in h], fill=0)
                mask_image.paste(value, (int(x0), int(y0)), layer)
            else:
                draw.polygon([tuple(q) for q in ring], fill=value)


def smooth_inside(values, mask, sigma):
    m = mask.astype(np.float32)
    return ndimage.gaussian_filter(values * m, sigma) / np.maximum(ndimage.gaussian_filter(m, sigma), 1e-4)


def build():
    gx, gy = grid()
    share = weights()
    ground = np.zeros((N, N), np.float32)
    cover = np.zeros((N, N), np.uint8)
    water = np.zeros((N, N), bool)
    lake = np.zeros((N, N), bool)
    level = np.zeros((N, N), np.float32)
    alps = share["gh"]
    shore_way = coast()

    for r in REGIONS:
        w = share[r.key]
        mine = w > 0.5
        real = heights(r, gx, gy)
        z = r.height(real)
        ground += w * z

        # --- water ---
        t = table(r, "water")
        geoms, sub, cls = shapes(r, t["geometry"]), np.array(t["subtype"].to_pylist()), np.array(t["class"].to_pylist())
        area = shapely.get_dimensions(geoms) == 2
        size = shapely.area(geoms)
        flowing = np.isin(sub, ["river", "canal"]) | ((sub == "water") & (size < 60000))
        image = Image.new("L", (N, N))
        rivers = area & flowing & ~np.isin(cls, ["ditch", "drain", "wastewater", "sewage"]) & (size > 250)
        paint(image, geoms[rivers], 1, grow=2.5)
        lines = (shapely.get_dimensions(geoms) == 1) & (sub == "river")
        paint(image, [g.buffer(3.5) for g in geoms[lines]], 1)
        big = area & ~flowing & (size > 1500) & ~np.isin(sub, ["human_made", "wastewater"])
        paint(image, geoms[big], 2)
        kind = np.asarray(image)
        open_water = (kind > 0) & (w > 0.8)
        still = (kind == 2) & (w > 0.8)
        smooth = smooth_inside(z, kind > 0, 6) - 0.8
        parts, count = ndimage.label(still)
        if count:
            flat = ndimage.median(z, parts, np.arange(1, count + 1))
            smooth = np.where(still, np.concatenate([[0], flat])[parts], smooth)
        away = still & (shore_way < 170)  # lakes end before the coast
        open_water, still = open_water & ~away, still & ~away
        water |= open_water
        lake |= still
        level = np.where(open_water, smooth, level)

        # --- what grows there ---
        image = Image.new("L", (N, N), GRASS)
        u, l = table(r, "use"), table(r, "land")
        ug, uc, us = shapes(r, u["geometry"]), np.array(u["class"].to_pylist()), np.array(u["subtype"].to_pylist())
        lg, ls = shapes(r, l["geometry"]), np.array(l["subtype"].to_pylist())
        paint(image, ug[np.isin(uc, ["farmland"])], FIELD)
        paint(image, ug[np.isin(uc, ["vineyard", "orchard"])], VINEYARD)
        paint(image, ug[np.isin(us, ["residential"])], TOWN)
        paint(image, ug[np.isin(us, ["developed", "transportation"])], WORKS)
        paint(image, ug[np.isin(us, ["park", "golf", "horticulture"]) & ~np.isin(uc, ["vineyard", "orchard"])], PARK)
        paint(image, ug[np.isin(us, ["pedestrian"])], TOWN)
        paint(image, lg[np.isin(ls, ["forest"])], FOREST)
        paint(image, lg[np.isin(ls, ["rock", "glacier"])], ROCK)
        cover = np.where(mine, np.asarray(image), cover)

    # Swiss fields: a patchwork of meadows and crops where the real data only says "green"
    rng = np.random.default_rng(3)
    seeds = rng.uniform(0, N, (2600, 2))
    warp = [ndimage.zoom(rng.normal(size=(60, 60)), N / 60, order=1)[:N, :N] * 5 for _ in (0, 1)]
    rows, cols = np.nonzero((cover == GRASS) & (alps < 0.4))
    which = cKDTree(seeds).query(np.column_stack([rows + warp[0][rows, cols], cols + warp[1][rows, cols]]), workers=-1)[1]
    crop = rng.random(len(seeds)) < 0.42
    cover[rows[crop[which]], cols[crop[which]]] = FIELD

    # Little bumps, so fields are not perfectly smooth; more of them in the mountains
    rng = np.random.default_rng(1)
    bumps = sum(ndimage.zoom(rng.normal(size=(N // s + 2,) * 2), s, order=1)[:N, :N] * a for s, a in ((48, .5), (16, .22)))
    ground += bumps.astype(np.float32) * (0.35 + 2.0 * alps)

    # The island: towards the coast everything sinks to the sea, here gently, there as a cliff
    wide = 230 + ndimage.zoom(rng.normal(size=(12, 12)), N / 12, order=1)[:N, :N] * 110
    t = np.clip(shore_way / np.clip(wide, 70, 480), 0, 1)
    fall = t * (2 - t)
    ground = SEA + (np.maximum(ground, SEA + 1.5) - SEA) * fall
    level = np.where(water & ~lake, SEA + np.maximum(level - SEA, 0) * fall, level)
    sea = shore_way <= 0
    water, lake, level = water | sea, lake | sea, np.where(sea, SEA, level)

    # The flat ground for the demo street
    pad = in_pad(gx, gy, 4)
    water, lake = water & ~pad, lake & ~pad
    x0, y0, x1, y1 = PAD_RECT
    off = np.hypot(np.maximum(np.maximum(PAD[0] + x0 - gx, gx - PAD[0] - x1), 0), np.maximum(np.maximum(PAD[1] + y0 - gy, gy - PAD[1] - y1), 0))
    t = np.clip((off - 6) / 45, 0, 1)
    ground = PAD[2] * (1 - t) + ground * t

    # ... and for the airport
    port = in_airport(gx, gy, 70) & ~sea  # no rivers
    water, lake = water & ~port, lake & ~port
    t = np.clip((airport_way(gx, gy) - 6) / 34, 0, 1)
    t = t * t * (3 - 2 * t)
    ground = AIRPORT_Z * (1 - t) + ground * t
    cover = np.where(in_airport(gx, gy, 14), GRASS, cover)

    # Lake and river beds: the further from the shore, the deeper. Next to the water the ground meets it gently
    inside = ndimage.distance_transform_edt(water) * CELL
    outside, near = ndimage.distance_transform_edt(~water, return_indices=True)
    outside *= CELL
    shore = level[near[0], near[1]]
    bank = shore + 0.7 + outside * 0.04
    t = np.clip(outside / 24, 0, 1)
    ground = np.where(water, level - np.minimum(1.2 + inside * 0.22, np.where(lake, 26, 3.5)), np.where(pad, ground, ground * t + bank * (1 - t)))
    ground = np.where(~water & (outside < 60), np.maximum(ground, shore + 0.5), ground)
    ground = np.where(in_pad(gx, gy, 2), PAD[2] - 0.35, ground)

    ground = np.where(in_airport(gx, gy, 2), AIRPORT_Z - 0.2, ground)

    # Steep = rock, high = snow
    sy, sx = np.gradient(ndimage.gaussian_filter(ground, 1), CELL)
    steep = np.hypot(sx, sy)
    ragged = ndimage.gaussian_filter(rng.normal(size=(N, N)), 6) * 260
    cover = np.where((steep > 0.85) & (cover != FOREST) & (alps > 0.3), ROCK, cover)
    cover = np.where((ground + ragged > 400) & (alps > 0.5), np.where(steep > 1.15, ROCK, SNOW), cover)
    cover = np.where((ground > 290) & (alps > 0.5) & (cover == FOREST), GRASS, cover)
    beach = (shore_way > -30) & (shore_way < 26 + ragged * 0.2) & (steep < 0.45)
    cover = np.where(beach, SAND, np.where((shore_way < 60) & (steep > 0.7), ROCK, cover))
    cover = np.where(water, SAND, cover)
    return dict(coast=shore_way, ground=ground.astype(np.float32), water=water, lake=lake, level=level.astype(np.float32), cover=cover.astype(np.uint8),
                **{"w_" + k: v for k, v in share.items()})


if __name__ == "__main__":
    np.savez(f"{DATA}/terrain.npz", **build())
