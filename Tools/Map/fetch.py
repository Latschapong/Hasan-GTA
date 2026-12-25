"""Step 0: downloads the real-world data into Tools/Map/data (about 400 MB, skips what is there already).

    python fetch.py            everything
    python fetch.py wi         only one region

Streets, water, land and buildings: Overture Maps Foundation, (c) OpenStreetMap contributors (ODbL).
Heights: Terrain Tiles on AWS (Mapzen; Copernicus EU-DEM, SRTM courtesy of the U.S. Geological Survey and others).
"""
import concurrent.futures as futures
import io
import math
import os
import sys

import numpy as np
import pyarrow.compute as pc
import pyarrow.dataset as ds
import pyarrow.fs as fs
import pyarrow.parquet as pq
import requests
from PIL import Image

from regions import DATA, REGIONS, TO_WGS

RELEASE = "overturemaps-us-west-2/release/2026-12-16.0"
ZOOM = 14
KINDS = {
    "seg": ("transportation/type=segment", ["subtype", "class", "names", "connectors", "road_flags", "rail_flags", "geometry", "width_rules"]),
    "water": ("base/type=water", ["subtype", "class", "names", "geometry"]),
    "land": ("base/type=land", ["subtype", "class", "geometry"]),
    "use": ("base/type=land_use", ["subtype", "class", "names", "geometry"]),
    "bld": ("buildings/type=building", ["bbox", "height", "num_floors", "class"]),
}


def store():
    options = {}
    if os.environ.get("HTTPS_PROXY"):
        options["proxy_options"] = os.environ["HTTPS_PROXY"]
    if os.environ.get("SSL_CERT_FILE"):
        options["tls_ca_file_path"] = os.environ["SSL_CERT_FILE"]
    return fs.S3FileSystem(anonymous=True, region="us-west-2", **options)


def corners(window):
    west, south, east, north = (v * 1000 for v in window)
    return TO_WGS.transform([west, east, west, east], [south, south, north, north])


def overture(key, window, kind):
    path = f"{DATA}/{key}_{kind}.parquet"
    if os.path.exists(path):
        return
    lon, lat = corners(window)
    folder, columns = KINDS[kind]
    box = lambda name: pc.field("bbox", name)
    inside = (box("xmin") < max(lon)) & (box("xmax") > min(lon)) & (box("ymin") < max(lat)) & (box("ymax") > min(lat))
    data = ds.dataset(f"{RELEASE}/theme={folder}", filesystem=store(), format="parquet")
    # small batches: the buildings of the whole world pass by here
    found = data.scanner(columns=columns, filter=inside, batch_size=20000, batch_readahead=1, fragment_readahead=2).to_table()
    pq.write_table(found, path)
    print(path, found.num_rows, flush=True)


def terrain(key, window):
    path = f"{DATA}/{key}_dem.npz"
    if os.path.exists(path):
        return
    lon, lat = (np.array(v) for v in corners(window))
    n = 2 ** ZOOM
    column = ((lon + 180) / 360 * n).astype(int)
    row = ((1 - np.arcsinh(np.tan(np.radians(lat))) / math.pi) / 2 * n).astype(int)
    x0, x1, y0, y1 = column.min(), column.max(), row.min(), row.max()
    high = np.zeros(((y1 - y0 + 1) * 256, (x1 - x0 + 1) * 256), np.float32)
    session = requests.Session()

    def tile(at):
        x, y = at
        for attempt in range(4):
            answer = session.get(f"https://elevation-tiles-prod.s3.amazonaws.com/terrarium/{ZOOM}/{x}/{y}.png", timeout=30)
            if answer.ok:
                break
        answer.raise_for_status()
        rgb = np.asarray(Image.open(io.BytesIO(answer.content)).convert("RGB")).astype(np.float32)
        return x, y, rgb[..., 0] * 256 + rgb[..., 1] + rgb[..., 2] / 256 - 32768

    with futures.ThreadPoolExecutor(16) as pool:
        for x, y, values in pool.map(tile, [(x, y) for x in range(x0, x1 + 1) for y in range(y0, y1 + 1)]):
            high[(y - y0) * 256:(y - y0 + 1) * 256, (x - x0) * 256:(x - x0 + 1) * 256] = values
    np.savez(path, H=high, X0=x0, Y0=y0)
    print(path, high.shape, high.min(), high.max(), flush=True)


if __name__ == "__main__":
    os.makedirs(DATA, exist_ok=True)
    for region in REGIONS:
        if region.data or (sys.argv[1:] and region.key not in sys.argv[1:]):
            continue
        terrain(region.key, region.window)
        for name in KINDS:
            overture(region.key, region.window, name)
