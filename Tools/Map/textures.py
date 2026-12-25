"""Paints the map's small tiling textures (Art/Textures/T_Map*.jpg). Bright = the vertex colour shows unchanged.
Grass, leaves and the walls of the houses come from Tools/Blender."""
import os

import numpy as np
from PIL import Image
from scipy import ndimage
from scipy.spatial import cKDTree

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art", "Textures")
S = 1024
rng = np.random.default_rng(7)


def noise(sigma, amount):
    n = ndimage.gaussian_filter(rng.normal(size=(S, S)), sigma, mode="wrap")
    return n / n.std() * amount


def save(name, img, quality=88):
    if img.ndim == 2:
        img = np.repeat(img[..., None], 3, 2)
    Image.fromarray((img.clip(0, 1) * 255).astype(np.uint8)).save(os.path.join(OUT, f"T_Map{name}.jpg"), quality=quality)


def cells(count, size=S, jitter=.38, seed=3):
    """Stones: for every pixel the distance to the edge of its stone (0 at the joint) and the number of the stone."""
    r = np.random.default_rng(seed)
    n = int(np.sqrt(count))
    g = (np.stack(np.meshgrid(np.arange(n), np.arange(n)), -1).reshape(-1, 2) + .5 + r.uniform(-jitter, jitter, (n * n, 2))) * size / n
    around = np.vstack([g + [dx * size, dy * size] for dx in (-1, 0, 1) for dy in (-1, 0, 1)])
    y, x = np.mgrid[0:size, 0:size]
    d, i = cKDTree(around).query(np.column_stack([x.ravel(), y.ravel()]), k=2)
    return (d[:, 1] - d[:, 0]).reshape(size, size) * n / size, (i[:, 0] % (n * n)).reshape(size, size)


def lit(height, strength):
    """Light from above left on a bumpy surface."""
    gx, gy = (np.roll(height, -1, k) - np.roll(height, 1, k) for k in (1, 0))
    return 1 + np.clip((gx + gy) * strength, -.45, .45)


def asphalt():
    """6 x 6 m of road: small stones in tar, darker patches, a few cracks."""
    edge, stone = cells(52000, jitter=.5)
    tone = np.random.default_rng(5).random(stone.max() + 1)[stone]
    stones = .84 + .17 * (tone - .5) - .09 * (edge < .22) + .10 * (tone > .985)
    img = stones + noise(60, .030) + noise(9, .018) + noise(.6, .03)
    crack = np.abs(noise(34, 1.0)) < .010
    crack &= noise(60, 1.0) > .4
    save("Asphalt", img - ndimage.gaussian_filter(crack.astype(float), .9) * .30, 90)


def pavement():
    """Fine asphalt, lighter than the road, with a joint every 3 m and a few mended places."""
    y, x = np.mgrid[0:S, 0:S]
    edge, stone = cells(60000, seed=8, jitter=.5)
    img = .90 + .12 * (np.random.default_rng(6).random(stone.max() + 1)[stone] - .5) - .06 * (edge < .2) + noise(50, .02) + noise(.7, .02)
    img -= (((x % (S // 2)) < 3) | ((y % (S // 2)) < 3)) * .22
    img[180:300, 600:800] -= .05
    save("Pavement", img, 90)


def yard():
    """6 x 6 m of paving stones, 24 x 12 cm, worn and with some moss in the joints."""
    y, x = np.mgrid[0:S, 0:S] * (6.0 / S)
    row = (y / .12).astype(int)
    u = (x + (row % 2) * .12) % 6.0
    col = (u / .24).astype(int)
    joint = np.minimum(np.minimum(u % .24, .24 - u % .24), np.minimum(y % .12, .12 - y % .12))
    tone = np.random.default_rng(9).normal(size=(60, 30))[row % 50, col % 25]
    img = np.repeat((.80 + tone * .045 + noise(70, .035) + noise(1.2, .03))[..., None], 3, 2)
    img *= np.array([1.02, 1.0, .97])
    bump = np.clip(joint / .012, 0, 1)
    img *= (lit(ndimage.gaussian_filter(bump, .8), .30) * (.55 + .45 * bump))[..., None]
    moss = (joint < .009) & (noise(24, 1.0) > .5)
    img[moss] = img[moss] * [.86, .95, .66]
    save("Yard", img, 90)


def rock():
    """12 x 12 m of grey limestone in slanting layers."""
    y, x = np.mgrid[0:S, 0:S] / S * 2 * np.pi
    bend = noise(110, .55) + noise(36, .22) + noise(12, .06)
    layers = np.abs(np.sin(3 * y + x + bend * 3)) * 1.0 + np.abs(np.sin(9 * y + 2 * x + bend * 7)) * .5 + np.abs(np.sin(25 * y + 4 * x + bend * 12)) * .22
    ridges = sum(np.abs(noise(k, 1.0)) * w for k, w in ((40, .9), (18, .55), (8, .32), (3.5, .18), (1.5, .10)))
    height = ndimage.gaussian_filter((layers + ridges) * 5, .7)
    img = (.60 + .05 * (layers + ridges - 1.6) + noise(80, .05) + noise(1, .025)) * lit(height, .30) * (1 - .35 * (ridges < .28))
    save("Rock", np.repeat(img[..., None], 3, 2) * [1.0, .985, .95], 90)


def roof():
    """4 x 4 m of clay tiles: 16 rows, each tile round at its lower end and lying on the row below."""
    y, x = np.mgrid[0:S, 0:S]
    row = y * 16 // S
    v, u = (y * 16 / S) % 1, (x * 16 / S + (row % 2) * .5) % 16
    tile, across = u.astype(int) % 16, (u % 1) * 2 - 1
    end = .10 * across ** 2  # the rounded end
    height = np.sqrt(np.clip(1 - (across * .92) ** 2, 0, 1)) * .55 + v * .5
    tone = np.random.default_rng(13).normal(size=(16, 16))[row, tile]
    img = (.80 + tone * .055 + noise(40, .04) + noise(1.2, .03)) * (.72 + .36 * height)
    img *= 1 - .55 * np.exp(-((1 - v - end) / .05) ** 2) - .30 * np.exp(-(v / .07) ** 2) - .35 * (np.abs(across) > .95)
    old = np.clip(noise(26, .5) - .35, 0, 1)[..., None]
    img = np.repeat(img[..., None], 3, 2) * (1 - old * [.30, .20, .26])
    save("Roof", img, 90)


def clouds():
    """Soft light and dark patches that lie over roads and meadows, 48 x 48 m, so that nobody sees how the small pictures repeat."""
    save("Clouds", .80 + noise(90, .055) + noise(32, .04) + noise(11, .025) + noise(4, .012), 85)


def waves():
    """The slopes of small waves in the wind, as directions. Many sine waves that all fit into the picture, so it repeats without a seam."""
    r = np.random.default_rng(21)
    n = np.fft.fftfreq(S, 1 / S)
    kx, ky = np.meshgrid(n, n)
    k, along = np.hypot(kx, ky) + 1e-9, np.abs(np.cos(np.arctan2(ky, kx) - .5))
    size = np.where((k > 3) & (k < 90), k ** -2.1 * (.15 + along ** 4), 0)
    h = size * np.exp(2j * np.pi * r.random((S, S)))
    gx, gy = (np.real(np.fft.ifft2(1j * q * h)) for q in (kx, ky))
    much = .16 / np.hypot(gx.std(), gy.std())
    d = np.dstack([-gx * much, -gy * much, np.ones((S, S))])
    d = d / np.linalg.norm(d, axis=-1, keepdims=True) * .5 + .5
    save("Waves", np.where(d < .0031308, d * 12.92, 1.055 * d ** (1 / 2.4) - .055), 95)  # the game reads all pictures as colours


if __name__ == "__main__":
    waves()
    clouds()
    asphalt()
    pavement()
    yard()
    rock()
    roof()
