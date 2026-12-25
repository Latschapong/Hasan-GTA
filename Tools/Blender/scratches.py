"""Paints Art/Textures/T_Scratches.jpg: where car paint comes off first (bright = first). Repeats without a seam.

Run:  python scratches.py     (needs pillow, numpy and scipy)
"""
import os

import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter

SIZE = 512
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art", "Textures", "T_Scratches.jpg")


def level(a):
    """Spreads the values evenly from 0 to 1, so that half worn paint is half gone."""
    order = np.empty(a.size)
    order[np.argsort(a, axis=None)] = np.linspace(0, 1, a.size)
    return order.reshape(a.shape)


def main():
    rng = np.random.default_rng(7)

    def noise(high, wide):
        a = gaussian_filter(rng.standard_normal((SIZE, SIZE)), (high, wide), mode="wrap")
        return a / a.std()

    # long marks from sliding along something, and patches where the paint has flaked off
    field = 0.9 * noise(1.1, 34) + 0.7 * noise(3, 60) + 0.8 * noise(9, 12) + 0.25 * noise(1.2, 1.2)

    lines = Image.new("L", (SIZE, SIZE), 0)
    pen = ImageDraw.Draw(lines)
    for _ in range(46):
        x, y, long, slope = rng.uniform(0, SIZE), rng.uniform(0, SIZE), rng.uniform(40, 230), rng.normal(0, .13)
        for dx in (-SIZE, 0, SIZE):
            for dy in (-SIZE, 0, SIZE):
                pen.line([(x + dx, y + dy), (x + dx + long, y + dy + long * slope)], fill=int(rng.uniform(120, 255)), width=int(rng.integers(1, 3)))
    field += 2.0 * np.asarray(lines) / 255
    linear = level(field)
    screen = np.where(linear <= .0031308, linear * 12.92, 1.055 * np.maximum(linear, 1e-6) ** (1 / 2.4) - .055)
    Image.fromarray((screen * 255).round().astype(np.uint8)).convert("RGB").save(OUT, quality=90, subsampling=0)


if __name__ == "__main__":
    main()
