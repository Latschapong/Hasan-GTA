"""Reads the downloaded real-world data and turns it into game coordinates."""
import numpy as np
import pyarrow.parquet as pq
import shapely
from scipy import ndimage

from regions import DATA, TO_REAL, TO_WGS, Region


def table(region: Region, kind):
    return pq.read_table(f"{DATA}/{region.files}_{kind}.parquet")


def shapes(region: Region, column):
    """Well-known-binary shapes (longitude, latitude) as game shapes."""
    geoms = shapely.from_wkb(np.array(column.to_pylist(), dtype=object))

    def convert(points):
        return np.column_stack(region.to_game(*TO_REAL.transform(points[:, 0], points[:, 1])))
    return shapely.transform(geoms, convert)


def heights(region: Region, x, y):
    """Real height above sea at game points."""
    data = np.load(f"{DATA}/{region.files}_dem.npz")
    size = 2 ** 14 * 256
    lon, lat = TO_WGS.transform(*region.to_real(x, y))
    px = (lon + 180) / 360 * size - int(data["X0"]) * 256 - 0.5
    py = (1 - np.arcsinh(np.tan(np.radians(lat))) / np.pi) / 2 * size - int(data["Y0"]) * 256 - 0.5
    # one game cell is wider than one pixel: smooth first, or the ground gets noisy
    field = ndimage.gaussian_filter(data["H"], 0.45)
    return ndimage.map_coordinates(field, [py, px], order=1, mode="nearest").astype(np.float32)
