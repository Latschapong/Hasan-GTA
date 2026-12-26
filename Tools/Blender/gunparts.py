"""What Edi screws onto Hasan's guns, and the stand on which he shows them. All made up. Centimetres.

Silencer, torch and sights: origin = where they are fixed to the gun, +X = where it shoots (places: see GunParts.cpp).
The big magazines are in the space of their gun and cover the small one.
"""
from lowpoly import Model, tube_ring
from weapons import DARK, MAGAZINE, METAL, PLASTIC, RED, STEEL, barrel, turned

LENS, FELT, WOOD = "#fff3cf", "#2f5a3f", "#5a3a22"


def silencer():
    m = Model("PartSilencer")
    turned(m, "x", (0, 0, 0), [(-1.2, 1.25), (-.9, 1.55), (.4, 1.6), (.7, 1.95), (15.4, 1.95), (15.9, 1.6)], "#1d1e21", 18)
    for x in (1.6, 2.6, 3.6, 13.6):
        turned(m, "x", (0, 0, 0), [(x, 2.0), (x + .4, 2.0)], METAL, 18)
    m.quad(tube_ring((15.95, 0, 0), (1, 0, 0), 1.5, 1.5, 16, ref=(0, 1, 0)), METAL, (1, 0, 0))
    m.quad(tube_ring((16.0, 0, 0), (1, 0, 0), .6, .6, 12, ref=(0, 1, 0)), DARK, (1, 0, 0))
    return m


def torch():
    """Hangs below: the origin is on its upper side."""
    m = Model("PartTorch")
    m.rbox((0, 0, -.5), (3.4, 2.0, 1.0), DARK, .3)
    turned(m, "x", (0, 0, -2.0), [(-4.2, .9), (-3.9, 1.1), (2.2, 1.1), (2.9, 1.5), (5.0, 1.5)], PLASTIC, 16)
    turned(m, "x", (0, 0, -2.0), [(-2.6, 1.16), (-2.2, 1.16)], STEEL, 16)
    m.quad(tube_ring((5.02, 0, -2.0), (1, 0, 0), 1.25, 1.25, 16, ref=(0, 1, 0)), LENS, (1, 0, 0))
    return m


def sight():
    """A small red dot sight. Stands on the origin."""
    m = Model("PartSight")
    m.rbox((0, 0, .5), (4.6, 2.2, 1.0), DARK, .3)
    for s in (1, -1):
        m.rbox((1.2, 1.15 * s, 2.0), (.8, .35, 2.6), METAL, .1)
    m.rbox((1.2, 0, 3.3), (.8, 2.6, .4), METAL, .1)
    m.rbox((-1.4, 0, 1.2), (1.2, 1.5, .8), METAL, .2)
    m.box((1.2, 0, 2.05), (.12, .28, .28), "#ff3a22")
    return m


def scope():
    """For the rifle: four times as near. Stands on the origin."""
    m = Model("PartScope")
    for x in (-4, 4):
        m.rbox((x, 0, 1.0), (1.5, 2.2, 2.2), DARK, .3)
        turned(m, "x", (x - .75, 0, 3.4), [(0, 1.75), (1.5, 1.75)], DARK, 16)
    turned(m, "x", (0, 0, 3.4), [(-11.0, 1.9), (-10.6, 2.1), (-7.2, 2.1), (-5.6, 1.5), (5.6, 1.5), (8.0, 2.5), (12.2, 2.5), (12.6, 2.3)], "#1d1e21", 18)
    turned(m, "z", (0, 0, 4.7), [(0, 1.0), (1.3, 1.0), (1.4, .8)], METAL, 12)
    m.rbeam((0, -1.4, 3.4), (0, -2.8, 3.4), 1.8, 1.8, METAL, n=10)
    m.quad(tube_ring((-11.02, 0, 3.4), (-1, 0, 0), 1.6, 1.6, 16, ref=(0, 1, 0)), "#26384a", (-1, 0, 0))
    m.quad(tube_ring((12.62, 0, 3.4), (1, 0, 0), 2.1, 2.1, 16, ref=(0, 1, 0)), "#3a2c5a", (1, 0, 0))
    return m


def pistol_magazine():
    m = Model("PartPistolMagazine")
    m.rbeam((-2.1, 0, -5.5), (-3.4, 0, -11.4), 2.75, 5.0, MAGAZINE, up=(1, 0, 0), n=12)
    m.rbeam((-3.4, 0, -11.4), (-3.6, 0, -12.4), 3.1, 5.5, DARK, up=(1, 0, 0), n=12)
    return m


def smg_magazine():
    m = Model("PartSmgMagazine")
    m.rbeam((10.0, 0, 3.0), (12.6, 0, -23.5), 2.3, 3.9, MAGAZINE, up=(1, 0, 0), n=10)
    m.rbeam((12.55, 0, -23.2), (12.7, 0, -24.6), 2.8, 4.5, DARK, up=(1, 0, 0), n=10)
    return m


def shotgun_tube():
    """The tube below the barrel gets as long as the barrel."""
    m = Model("PartShotgunTube")
    barrel(m, 46.0, 60.5, 4.0, 1.42, METAL, hole=False)
    turned(m, "x", (0, 0, 4.0), [(59.6, 1.6), (61.2, 1.6), (61.6, 1.2)], STEEL)
    m.quad(tube_ring((61.62, 0, 4.0), (1, 0, 0), 1.2, 1.2, 14, ref=(0, 1, 0)), DARK, (1, 0, 0))
    m.rbox((58.4, 0, 5.4), (1.3, 2.3, 5.4), METAL, .5)
    return m


def rifle_drum():
    m = Model("PartRifleDrum")
    m.rbeam((9.4, 0, 3.6), (10.2, 0, -4.6), 2.6, 5.8, MAGAZINE, up=(1, 0, 0), n=10)
    for y0, y1, r in ((-3.4, 3.4, 6.6), (-3.8, 3.8, 5.0)):
        rings = [tube_ring((11.4, y, -10.2), (0, 1, 0), q, q, 24, ref=(1, 0, 0)) for y, q in ((y0, r * .92), (y0 + .5, r), (y1 - .5, r), (y1, r * .92))]
        m.loft(rings, MAGAZINE if r > 6 else METAL, smooth=False)
        m.quad(rings[0], MAGAZINE if r > 6 else METAL, (0, -1, 0))
        m.quad(rings[-1], MAGAZINE if r > 6 else METAL, (0, 1, 0))
    for s in (1, -1):
        m.box((11.4, 3.84 * s, -10.2), (7.0, .1, .8), RED)
    return m


def stand():
    """A block of wood with felt, tilted towards whoever buys (+Y in Blender, to the left). Origin = the table top below its middle."""
    m = Model("GunStand")
    lo, hi, deep, half = 3.0, 17.0, 11.0, 33.0
    side = [(deep, 0), (deep, lo), (-deep, hi), (-deep, 0)]
    for a, b in zip(side, side[1:]):
        color = FELT if a == side[1] else WOOD
        n = (0, hi - lo, 2 * deep) if a == side[1] else (0, 1, 0) if a == side[0] else (0, -1, 0)
        m.quad([(-half, a[0], a[1]), (half, a[0], a[1]), (half, b[0], b[1]), (-half, b[0], b[1])], color, n)
    for s in (1, -1):
        m.quad([(half * s, y, z) for y, z in side], WOOD, (s, 0, 0))
    m.rbox((0, deep + .5, lo * .5 + 1.0), (2 * half, 1.4, lo + 2.6), WOOD, .4)
    return m


def build_all():
    return [silencer(), torch(), sight(), scope(), pistol_magazine(), smg_magazine(), shotgun_tube(), rifle_drum(), stand()]
