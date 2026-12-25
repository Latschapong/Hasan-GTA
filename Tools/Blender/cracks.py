"""Paints Art/Textures/T_Cracks.jpg: a car window right after something hit it. The hit is in the middle of the picture.

Run:  python cracks.py     (needs pillow and numpy)
"""
import math
import os
import random

from PIL import Image, ImageDraw, ImageFilter

SIZE, OVER = 1024, 2
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art", "Textures", "T_Cracks.jpg")


def main():
    random.seed(4)
    n = SIZE * OVER
    glass = Image.new("RGB", (n, n), "#26343c")
    lines = Image.new("L", (n, n), 0)
    pen = ImageDraw.Draw(lines)
    middle = n / 2

    # long cracks run outwards in a crooked line and split now and then
    rays = []
    count = 23
    for i in range(count):
        rays.append((middle, middle, 2 * math.pi * (i + random.uniform(-.35, .35)) / count, random.uniform(.6, 1.05) * n * .5, 7))
    while rays:
        x, y, a, length, width = rays.pop()
        gone, path = 0.0, [(x, y)]
        while gone < length:
            step = random.uniform(18, 46) * OVER
            a += random.uniform(-.16, .16)
            x, y, gone = x + step * math.cos(a), y + step * math.sin(a), gone + step
            path.append((x, y))
            if random.random() < .10 and width > 2:
                rays.append((x, y, a + random.choice((-1, 1)) * random.uniform(.35, .8), (length - gone) * .6, width * .6))
        for k, (p, q) in enumerate(zip(path, path[1:])):
            w = max(1.2, width * (1 - k / len(path)))
            pen.line([p, q], fill=int(235 - 90 * k / len(path)), width=max(1, round(w * OVER / 2)))

    # rings between the long cracks, dense near the hit
    for ring in range(1, 10):
        r = (13 * ring ** 1.42) * OVER
        a = random.uniform(0, 1)
        end = a + 2 * math.pi
        while a < end:
            b = a + random.uniform(.14, .38)
            if random.random() < .95 - .05 * ring:
                j, k = random.uniform(.93, 1.07), random.uniform(.93, 1.07)
                pen.line([(middle + r * j * math.cos(a), middle + r * j * math.sin(a)), (middle + r * k * math.cos(b), middle + r * k * math.sin(b))],
                         fill=random.randint(120, 215), width=2 * OVER)
            a = b

    # crushed, milky glass in the middle
    dust = Image.new("L", (n, n), 0)
    d = ImageDraw.Draw(dust)
    for _ in range(420):
        r, a, s = abs(random.gauss(0, 42)) * OVER, random.uniform(0, 7), random.uniform(2, 9) * OVER
        x, y = middle + r * math.cos(a), middle + r * math.sin(a)
        d.polygon([(x + s * math.cos(a + t + random.uniform(-.4, .4)), y + s * math.sin(a + t)) for t in (0, 2.1, 4.2)], fill=random.randint(90, 230))
    glow = lines.filter(ImageFilter.GaussianBlur(7 * OVER)).point(lambda v: min(70, v))
    for mask, color in ((glow, "#8fa5ad"), (lines, "#e4eef0"), (dust, "#d3dfe2")):
        glass.paste(Image.new("RGB", (n, n), color), (0, 0), mask)
    glass.resize((SIZE, SIZE), Image.LANCZOS).save(OUT, quality=92, subsampling=0)


if __name__ == "__main__":
    main()
