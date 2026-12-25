"""Paints Art/Textures/T_Planks.jpg: eight rough boards above each other, each repeats along its length.

Run:  python planks.py     (needs pillow, numpy and scipy)
"""
import os

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

WIDE, HIGH, BOARDS = 1024, 1024, 8
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art", "Textures", "T_Planks.jpg")


def board(rng, high):
    def noise(up, along):
        a = gaussian_filter(rng.standard_normal((high, WIDE)), (up, along), mode=("nearest", "wrap"))
        return a / a.std()

    y, x = np.mgrid[0:high, 0:WIDE].astype(float)
    # growth rings cut lengthwise: lines that bend slowly and flow around the knots
    bend = 7 * noise(30, 120) + 1.5 * noise(8, 50)
    knots = np.zeros((high, WIDE))
    for _ in range(rng.integers(1, 4)):
        kx, ky, size = rng.uniform(0, WIDE), rng.uniform(.2, .8) * high, rng.uniform(5, 10)
        dx = (x - kx + WIDE / 2) % WIDE - WIDE / 2
        far = np.hypot(dx / 2.1, y - ky)
        bend += np.sign(y - ky) * -size * 1.5 * np.exp(-(far / (size * 2.4)) ** 2)
        knots = np.maximum(knots, np.clip(1.25 - far / size, 0, 1))
    rings = np.sin((y + bend) * rng.uniform(.42, .6)) * .5 + .5
    fine = noise(.7, 26)
    tone = .5 + .20 * (rings ** 2 - .4) + .055 * fine + .07 * noise(14, 160)
    light = np.array([0.70, 0.52, 0.33]) * rng.uniform(.86, 1.08) * np.array([1, rng.uniform(.95, 1.03), rng.uniform(.9, 1.05)])
    dark = light * np.array([.50, .43, .38])
    col = dark + (light - dark) * np.clip(tone * 1.25, 0, 1.2)[..., None]
    col = col * (1 - .72 * knots[..., None] ** .7)
    # grey weather, dirt and cracks
    grey = np.clip(.22 + .16 * noise(10, 70), 0, .6)[..., None]
    col = col * (1 - grey) + np.array([.42, .39, .35]) * grey * (.6 + .8 * tone[..., None])
    crack = np.clip(noise(.8, 45) - 2.3, 0, 1)
    col *= 1 - .75 * crack[..., None]
    edge = np.minimum(y, high - 1 - y)
    col *= (.55 + .45 * np.clip(edge / 5, 0, 1))[..., None]
    return col


def main():
    rng = np.random.default_rng(42)
    high = HIGH // BOARDS
    col = np.concatenate([board(rng, high) for _ in range(BOARDS)])
    Image.fromarray((np.clip(col, 0, 1) * 255).round().astype(np.uint8)).save(OUT, quality=88, subsampling=0)


if __name__ == "__main__":
    main()
