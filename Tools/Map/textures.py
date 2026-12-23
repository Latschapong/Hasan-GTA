"""Paints the map's small tiling textures (Art/Textures/T_Map*.jpg). Bright = the vertex colour shows unchanged."""
import os

import numpy as np
from PIL import Image
from scipy import ndimage

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art", "Textures")
S = 512
rng = np.random.default_rng(7)


def noise(sigma, amount):
    n = ndimage.gaussian_filter(rng.normal(size=(S, S)), sigma, mode="wrap")
    return n / n.std() * amount


def save(name, img, quality=88):
    if img.ndim == 2:
        img = np.repeat(img[..., None], 3, 2)
    Image.fromarray((img.clip(0, 1) * 255).astype(np.uint8)).save(os.path.join(OUT, f"T_Map{name}.jpg"), quality=quality)


def ground():
    blades = np.abs(ndimage.gaussian_filter(rng.normal(size=(S, S)), (2.6, .6), mode="wrap"))
    blades /= blades.max()
    save("Ground", 0.80 + noise(18, .045) + noise(4, .05) + noise(.8, .05) - blades * .22)


def asphalt():
    img = 0.86 + noise(26, .035) + noise(1.0, .05) + noise(.5, .05)
    crack = np.abs(noise(16, 1.0)) < 0.018
    save("Asphalt", img - ndimage.gaussian_filter(crack.astype(float), .7) * .28)


def pavement():
    # fine asphalt, lighter than the road, with a joint every 3 m and a few mended places
    y, x = np.mgrid[0:S, 0:S]
    img = 0.93 + noise(30, .02) + noise(.7, .035) - (((x % 256) < 2) | ((y % 256) < 2)) * .16
    img[90:150, 300:400] -= .05
    save("Pavement", img)


def roof():
    y, x = np.mgrid[0:S, 0:S]
    row = y // 32
    dark = ((y % 32) < 5) * .28 + ((x + (row % 2) * 16) % 32 < 3) * .16
    tile = rng.random((16, 17))[row, ((x + (row % 2) * 16) // 32)] * .14
    save("Roof", 0.98 - dark - tile + noise(1, .03))


def facade(name, glass, frame, win_w, win_h, plaster, balcony=False, shutters=None, shop=False):
    """4 windows wide, 4 floors high; one window field is 128 x 128 pixels = 3.2 x 3.1 m."""
    img = np.repeat((plaster + noise(20, .025) + noise(1, .02))[..., None], 3, 2)
    for f in range(1 if shop else 4):
        for w in range(4):
            x0, y0, k = w * 128, f * 128, 512 // S
            a, b = int(x0 + 64 - win_w / 2), int(x0 + 64 + win_w / 2)
            t, u = int(y0 + 66 - win_h / 2), int(y0 + 66 + win_h / 2)
            if shop and w == 3:  # the front door
                a, b, t, u = x0 + 36, x0 + 92, 26, 128
            img[max(t - 5, 0):u + 5, a - 5:b + 5] = frame
            lit = rng.uniform(.75, 1.25)
            pane = np.linspace(1.35, .75, u - t)[:, None, None] * np.array(glass) * lit
            img[t:u, a:b] = pane
            if rng.random() < .4 and not shop:  # curtain
                img[t:u, a:a + (b - a) // 3] = np.array([.62, .6, .55])
            if not shop:
                img[t:u, (a + b) // 2 - 2:(a + b) // 2 + 2] = frame
            if shutters is not None:
                for s0, s1 in ((a - 30, a - 7), (b + 7, b + 30)):
                    img[t - 3:u + 3, s0:s1] = np.array(shutters) * (0.85 + .15 * ((np.arange(t - 3, u + 3) // 4) % 2))[:, None, None]
            if balcony:
                img[y0 + 88:y0 + 122, x0 + 8:x0 + 120] = np.array([.72, .71, .68])
                img[y0 + 119:y0 + 126, x0 + 4:x0 + 124] = .42
            else:
                img[u + 5:u + 9, a - 9:b + 9] *= .72
    if shop:
        img = np.concatenate([img[:128]] * 4, 0)
        img = img[:128]
        img[:18] = np.array([.5, .47, .43])
        Image.fromarray((img.clip(0, 1) * 255).astype(np.uint8)).resize((S, S), Image.BICUBIC).save(os.path.join(OUT, f"T_Map{name}.jpg"), quality=88)
        return
    save(name, img)


if __name__ == "__main__":
    ground()
    asphalt()
    pavement()
    roof()
    GLASS = (.16, .21, .26)
    facade("OldTown", GLASS, .93, 44, 70, .93, shutters=(.30, .42, .36))
    facade("CityBlock", GLASS, .96, 54, 78, .90)
    facade("Apartments", GLASS, .88, 76, 58, .90, balcony=True)
    facade("House", GLASS, .95, 50, 56, .95, shutters=(.46, .30, .22))
    facade("Hall", (.24, .30, .34), .62, 108, 34, .86)
    facade("Glass", (.42, .60, .66), .30, 118, 108, .35)
    facade("GroundFloor", (.22, .27, .30), .32, 104, 92, .84, shop=True)
