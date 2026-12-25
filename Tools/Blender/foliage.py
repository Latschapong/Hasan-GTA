"""Renders the leaves of the island into one picture (Art/Textures/T_MapLeaves.png, see-through between the leaves).

    pip install bpy numpy pillow scipy
    python foliage.py

The picture is a grid of 4 x 4 fields, 512 pixels each; IslandMesher.cpp uses the same places:
row 0: two bunches of leaves, a closed wall of leaves, a tuft of grass
row 1: a fir branch from above, one from the side, a closed wall of needles, a bush
rows 2 and 3: whole trees for the distance: two leafy ones and two firs
"""
import math
import os
import sys
import tempfile

import bpy
import numpy as np
from PIL import Image
from scipy import ndimage

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art", "Textures", "T_MapLeaves.png")
FIELD = 512
SAMPLES = 48


class Shape:
    """Collects coloured triangles and quads."""
    def __init__(self):
        self.v, self.f, self.c, self.n = [], [], [], 0

    def add(self, corners, color):
        """corners: (faces, corners per face, 3), color: (faces, 3) as light values"""
        k, m = corners.shape[:2]
        self.v.append(corners.reshape(-1, 3))
        self.f.append((np.arange(k * m) + self.n, np.full(k, m)))
        self.c.append(np.repeat(color, m, 0))
        self.n += k * m

    def tube(self, a, b, ra, rb, color, sides=7):
        a, b = np.asarray(a, float), np.asarray(b, float)
        w = (b - a) / (np.linalg.norm(b - a) + 1e-9)
        u = np.cross(w, [0, 0, 1] if abs(w[2]) < .9 else [1, 0, 0])
        u /= np.linalg.norm(u)
        v = np.cross(w, u)
        t = np.arange(sides + 1) / sides * 2 * np.pi
        ring = np.cos(t)[:, None] * u + np.sin(t)[:, None] * v
        q = np.stack([a + ring[:-1] * ra, a + ring[1:] * ra, b + ring[1:] * rb, b + ring[:-1] * rb], 1)
        self.add(q, np.tile(np.asarray(color, float), (sides, 1)))

    def leaves(self, at, way, up, size, color, rng, slim=.55, bend=.25):
        """Pointed leaves of six corners. at: where the stalk is, way: where the tip points, up: which side faces the light"""
        way = way / (np.linalg.norm(way, axis=1, keepdims=True) + 1e-9)
        side = np.cross(way, up)
        side /= np.linalg.norm(side, axis=1, keepdims=True) + 1e-9
        top = np.cross(side, way)
        s = np.reshape(size, (-1, 1))
        parts = [(0, 0, 0), (.3, .5 * slim, .1), (.65, .42 * slim, .06), (1, 0, -bend), (.65, -.42 * slim, .06), (.3, -.5 * slim, .1)]
        q = np.stack([at + way * s * a + side * s * b + top * s * c for a, b, c in parts], 1)
        self.add(q, color)

    def build(self, name):
        v, c = np.vstack(self.v), np.vstack(self.c)
        m = bpy.data.meshes.new(name)
        m.vertices.add(len(v))
        m.vertices.foreach_set("co", v.astype("f4").ravel())
        idx, size = np.concatenate([f for f, _ in self.f]), np.concatenate([s for _, s in self.f])
        m.loops.add(len(idx))
        m.loops.foreach_set("vertex_index", idx.astype("i4"))
        m.polygons.add(len(size))
        m.polygons.foreach_set("loop_start", np.concatenate([[0], np.cumsum(size)[:-1]]).astype("i4"))
        col = m.color_attributes.new("col", "FLOAT_COLOR", "POINT")
        col.data.foreach_set("color", np.column_stack([c, np.ones(len(c))]).astype("f4").ravel())
        m.update()
        m.materials.append(leaf_material())
        o = bpy.data.objects.new(name, m)
        bpy.context.scene.collection.objects.link(o)
        return o


def leaf_material():
    if "leaf" in bpy.data.materials:
        return bpy.data.materials["leaf"]
    m = bpy.data.materials.new("leaf")
    m.use_nodes = True
    t = m.node_tree
    c = t.nodes.new("ShaderNodeVertexColor")
    c.layer_name = "col"
    a, b, mix = t.nodes.new("ShaderNodeBsdfDiffuse"), t.nodes.new("ShaderNodeBsdfTranslucent"), t.nodes.new("ShaderNodeMixShader")
    mix.inputs[0].default_value = .35
    for n in (a, b):
        t.links.new(c.outputs[0], n.inputs[0])
    t.links.new(a.outputs[0], mix.inputs[1])
    t.links.new(b.outputs[0], mix.inputs[2])
    t.links.new(mix.outputs[0], t.nodes["Material Output"].inputs[0])
    return m


def greens(rng, n, base, spread=.16):
    """Light values around a base colour; some leaves are yellower, some darker."""
    c = np.array(base) * (1 + rng.normal(size=(n, 1)) * spread)
    c = c * (1 + rng.normal(size=(n, 1)) * .10 * np.array([1.0, .25, -.6]))
    return np.clip(c, .004, .9)


LEAF = (.215, .320, .075)
NEEDLE = (.125, .205, .085)
BARK = (.115, .085, .060)


def shell(rng, n):
    d = rng.normal(size=(n, 3))
    return d / np.linalg.norm(d, axis=1, keepdims=True)


def bunch(rng, count=950):
    """Twigs with leaves that fill a field of 2 x 2, seen from the front (looking along +y)."""
    s = Shape()
    for k in range(24):
        a = k * 2.4 + rng.normal() * .2
        end = np.array([math.cos(a) * .88, rng.uniform(-.3, .3), math.sin(a) * .88]) * rng.uniform(.5, 1.0)
        start = -end * .15
        s.tube(start, end, .014, .005, BARK, 5)
        n = count // 24
        t = rng.uniform(.15, 1.0, n)
        at = start + (end - start) * t[:, None] + rng.normal(size=(n, 3)) * .05
        way = (end - start) * .7 + rng.normal(size=(n, 3)) * .5
        up = np.array([0, -1.0, .5]) + rng.normal(size=(n, 3)) * .5
        s.leaves(at, way, up, rng.uniform(.12, .20, n), greens(rng, n, LEAF), rng)
    return s


def wall(rng, needles=False):
    """Leaves everywhere, nothing shines through."""
    s = Shape()
    n = 9000 if needles else 3000
    at = np.column_stack([rng.uniform(-1.15, 1.15, n), rng.uniform(0, .5, n), rng.uniform(-1.15, 1.15, n)])
    way = rng.normal(size=(n, 3)) * [1, .4, 1] + [0, 0, -.35]
    up = np.array([0, -1.0, .6]) + rng.normal(size=(n, 3)) * .45
    if needles:
        s.leaves(at, way, up, rng.uniform(.10, .2, n), greens(rng, n, NEEDLE), rng, slim=.16, bend=.05)
    else:
        s.leaves(at, way, up, rng.uniform(.13, .22, n), greens(rng, n, LEAF), rng)
    s.add(np.array([[[-2, .55, -2], [2, .55, -2], [2, .55, 2], [-2, .55, 2.0]]]), np.array([[.02, .035, .012]]))
    return s


def grass(rng):
    """A tuft that stands on the lower edge of the field."""
    s = Shape()
    n = 230
    x = rng.uniform(-.8, .8, n)
    h = rng.uniform(.6, 1.75, n) * (1 - .45 * np.abs(x))
    lean = x * .35 + rng.normal(size=n) * .25
    y = rng.uniform(-.2, .2, n)
    wide = rng.uniform(.016, .034, n)
    color = greens(rng, n, (.16, .215, .055), .2)
    dry = rng.random(n) < .12
    color[dry] = greens(rng, dry.sum(), (.34, .29, .13), .15)
    last = np.column_stack([x, y, np.full(n, -1.02)])
    for k in range(1, 5):
        t = k / 4
        p = np.column_stack([x + lean * t * t, y, -1.02 + h * t * (1 - .12 * t)])
        w0, w1 = wide * (1 - ((k - 1) / 4) ** 2), wide * (1 - t ** 2)
        off = lambda w: np.column_stack([w, np.zeros(n), np.zeros(n)])
        s.add(np.stack([last - off(w0), last + off(w0), p + off(w1 + .001), p - off(w1 + .001)], 1), color * (.45 + .6 * t))
        last = p
    return s


def fir_branch(s, rng, start, way, length, up=(0, 0, 1.0), needle=.085, density=1.0, detail=True):
    """One branch: a stem with side twigs that get shorter towards the tip, all covered with needles."""
    way = np.asarray(way, float) / np.linalg.norm(way)
    up = np.asarray(up, float)
    side = np.cross(way, up)
    side /= np.linalg.norm(side)
    start = np.asarray(start, float)
    lines = [(start, start + way * length)]
    m = int(15 * density)
    for k in range(m):
        t = (k + .6) / m
        for sign in (-1, 1):
            l = length * (.50 * (1 - t) ** .8 + .06) * rng.uniform(.8, 1.12)
            a = start + way * length * (t * .93 + .03)
            d = way * .75 + side * sign + up * rng.normal() * .08
            d /= np.linalg.norm(d)
            lines.append((a, a + d * l))
            if detail and l > length * .2:
                for q in (.35, .6, .82):
                    b = a + d * l * q
                    for sg in (-1, 1):
                        e = d * .8 + np.cross(d, up) * sg * .8
                        lines.append((b, b + e / np.linalg.norm(e) * l * .32 * (1.1 - q)))
    for i, (a, b) in enumerate(lines):
        l = np.linalg.norm(b - a)
        s.tube(a, b, .016 * length if i == 0 else .006 * length, .003 * length, np.array(BARK) * .8, 4)
        n = max(4, int(l / length * 230 * density))
        t = rng.uniform(0, 1, n)
        d = (b - a) / max(l, 1e-6)
        out = np.cross(d, up) * np.where(rng.random(n) < .5, -1, 1)[:, None] + up * rng.normal(size=(n, 1)) * .55
        tone = greens(rng, n, NEEDLE, .2) * (.75 + .75 * t[:, None] ** 2)
        s.leaves(a + (b - a) * t[:, None], out + d * .75, np.tile(up, (n, 1)) + rng.normal(size=(n, 3)) * .3,
                 rng.uniform(.8, 1.2, n) * needle * length, tone, rng, slim=.17, bend=.05)


def spray(s, rng, a, b, up, needle, reach=1.0):
    """A thin twig from a to b with needles on both sides, open enough to see its neighbours."""
    a, b, up = np.asarray(a, float), np.asarray(b, float), np.asarray(up, float)
    long = np.linalg.norm(b - a)
    d = (b - a) / long
    s.tube(a, b, .011, .004, np.array(BARK), 4)
    n = int(long * 210)
    t = rng.uniform(0, 1, n) ** .9
    out = np.cross(d, up) * np.where(rng.random(n) < .5, -1, 1)[:, None] + up * rng.normal(size=(n, 1)) * .4
    tone = greens(rng, n, NEEDLE, .2) * (.7 + .85 * t[:, None] ** 2)  # young needles at the tips are lighter
    s.leaves(a + (b - a) * t[:, None], out * .8 + d, np.tile(up, (n, 1)) + rng.normal(size=(n, 3)) * .3,
             rng.uniform(.75, 1.25, n) * needle * (1.1 - .35 * t) * reach, tone, rng, slim=.15, bend=.05)


def fir_bough(rng):
    """A bough of a fir from above. It starts at the lower edge; between its side twigs you see through."""
    s = Shape()
    foot, tip = np.array([0, -1.0, 0]), np.array([.04, .93, 0])
    s.tube(foot, tip, .022, .006, np.array(BARK) * .8, 5)
    spray(s, rng, foot + (tip - foot) * .55, tip, (0, 0, 1), .10)
    for k in range(20):
        t = .08 + .86 * (k + .5) / 20
        sign = 1 if k % 2 else -1
        l = (.95 * (1 - t) ** .75 + .10) * rng.uniform(.62, 1.1) * min(1, .55 + t * 2.2)
        a = foot + (tip - foot) * t
        d = np.array([sign, rng.uniform(.55, .95), rng.normal() * .08])
        b = a + d / np.linalg.norm(d) * l
        b[0] = np.clip(b[0], -.93, .93)
        spray(s, rng, a, b, (0, 0, 1), .10)
        for q in (.45, .72):  # short twigs on the twig
            if l > .45:
                c = a + (b - a) * q
                spray(s, rng, c, c + np.array([sign * .25, 1.0, 0]) * l * .30 * rng.uniform(.7, 1.1), (0, 0, 1), .085)
    return s


def fir_curtain(rng):
    """The same bough from the side: twigs hang from it like a torn curtain. The trunk is on the left, the tip on the right."""
    s = Shape()
    s.tube([-.97, 0, .82], [.90, 0, .74], .022, .006, np.array(BARK) * .8, 5)
    for k in range(17):
        x = -.88 + 1.74 * (k + .5) / 17 + rng.normal() * .02
        l = (1.45 * (1 - ((x + .25) / 1.35) ** 2) + .12) * rng.uniform(.45, 1.0)
        a = np.array([x, rng.normal() * .05, .80 - .04 * x])
        spray(s, rng, a, a + np.array([.10 + rng.normal() * .06, 0, -1.0]) * l, (0, -1, 0), .10)
    return s


def leafy_tree(rng, wide):
    """A whole tree, 2 wide and 4 high in all, standing at z = -2."""
    s = Shape()
    foot, fork = np.array([0, 0, -2.0]), np.array([rng.normal() * .05, 0, -1.05])
    s.tube(foot, fork, .085, .06, BARK, 9)
    lobes = []
    for k in range(46):  # many small crowns of leaves on an egg shape
        z = -.95 + 2.55 * (k + .5) / 46 + rng.normal() * .08
        r = wide * max(1 - (abs(z - .1) / 1.75) ** 2.3, .02) ** .5 * rng.uniform(.55, .88)
        a = k * 2.4 + rng.normal() * .35
        size = rng.uniform(.17, .31) * wide / .8
        r = min(r, .90 - size * 1.05)  # the whole crown stays inside the picture
        lobes.append((np.array([math.cos(a) * r, math.sin(a) * r, z]), size))
    lobes.append((np.array([0, 0, 1.55]), .26))
    for c, r in lobes:
        s.tube(fork + [0, 0, rng.uniform(-.1, .5)], c, .032, .008, BARK, 5)
        n = int(4300 * r * r / .16) + 250
        d = shell(rng, n)
        at = c + d * r * rng.uniform(.55, 1.05, (n, 1)) * (1 + .12 * np.sin(d[:, :1] * 7 + d[:, 2:] * 5))
        way = d * .5 + rng.normal(size=(n, 3)) * .6 + [0, 0, -.25]
        s.leaves(at, way, d + [0, 0, .8] + rng.normal(size=(n, 3)) * .4, rng.uniform(.04, .07, n), greens(rng, n, LEAF, .22), rng)
    return s


def fir_tree(rng, wide):
    s = Shape()
    s.tube([0, 0, -2], [0, 0, 1.9], .055, .008, np.array(BARK) * .8, 8)
    z = -1.72
    while z < 1.86:
        t = (1.95 - z) / 3.7
        r = wide * t ** .72
        n = max(4, int(11 * t + 3))
        first = rng.uniform(0, 6.3)
        for k in range(n):
            a = first + (k + rng.normal() * .18) * 2 * np.pi / n
            l = r * rng.uniform(.78, 1.1)
            droop = -.32 * t + .25 * (1 - t) + rng.normal() * .06
            fir_branch(s, rng, [0, 0, z + rng.normal() * .03], [math.cos(a), math.sin(a), droop], l, needle=.10, density=.5, detail=False)
        z += .10 * (.42 + t * .9)
    s.leaves(np.zeros((40, 3)) + np.column_stack([np.zeros((40, 2)), rng.uniform(1.7, 1.93, 40)]), rng.normal(size=(40, 3)) + [0, 0, 1.2],
             rng.normal(size=(40, 3)), np.full(40, .06), greens(rng, 40, NEEDLE), rng, slim=.3)
    return s


def bush(rng):
    s = Shape()
    for _ in range(9):
        c = np.array([rng.uniform(-.55, .55), rng.uniform(-.2, .2), rng.uniform(-.85, -.05)])
        c[2] -= abs(c[0]) * .35
        n = 700
        d = shell(rng, n)
        at = c + d * rng.uniform(.6, 1.0, (n, 1)) * .36
        at[:, 2] = np.maximum(at[:, 2], -1.0)
        s.leaves(at, d * .6 + rng.normal(size=(n, 3)) * .6, d + [0, 0, .8], rng.uniform(.08, .13, n), greens(rng, n, LEAF, .2) * [.85, .85, 1], rng)
    return s


def picture(shape, wide, high, height=2.0, top=False):
    """Renders a shape without perspective. height: how much of the world the picture shows from bottom to top."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    shape.build("shape")
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = height * max(wide / high, 1)
    cam.data.clip_end = 50
    cam.location, cam.rotation_euler = ((0, 0, 10), (0, 0, 0)) if top else ((0, -10, 0), (math.pi / 2, 0, 0))
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy, sun.data.angle = 2.3, 1.2
    sun.rotation_euler = (math.radians(12), math.radians(8), 0) if not top else (math.radians(25), 0, 0)
    sc.collection.objects.link(sun)
    world = bpy.data.worlds.new("world")
    sc.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (1, 1, 1, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = .75
    sc.render.engine = "CYCLES"
    sc.cycles.samples, sc.cycles.use_denoising, sc.cycles.max_bounces = SAMPLES, False, 4
    sc.render.film_transparent = True
    sc.render.resolution_x, sc.render.resolution_y = wide, high
    sc.view_settings.view_transform = "Standard"
    sc.render.image_settings.color_mode = "RGBA"
    name = os.path.join(tempfile.mkdtemp(), "field.png")
    sc.render.filepath = name
    bpy.ops.render.render(write_still=True)
    return np.asarray(Image.open(name).convert("RGBA")).astype(np.uint8)


def bleed(img):
    """The colour of the leaves goes on into the see-through part, so that no dark rim appears in the distance."""
    bare = img[..., 3] < 100
    if bare.all() or not bare.any():
        return img
    near = ndimage.distance_transform_edt(bare, return_distances=False, return_indices=True)
    out = img.copy()
    out[..., :3] = img[near[0], near[1], :3]
    return out


def as_bright_as_meadow(img):
    """The blades shade each other down at the ground. In a meadow nobody should see where a tuft begins."""
    high = np.linspace(1.1, 1.62, len(img))[:, None]  # from the top of the field to its foot
    out = img.copy()
    out[..., :3] = np.clip(img[..., :3] * high[..., None] * (1.0, 1.06, 1.0), 0, 255)
    return out


def main():
    F = FIELD
    sheet = np.zeros((4 * F, 4 * F, 4), np.uint8)

    def put(column, row, img):
        h, w = img.shape[:2]
        img = bleed(img)
        if (row, column) not in ((0, 2), (1, 2)):  # no leaf touches the field next door
            rim = 4
            img[:rim, :, 3] = img[:, :rim, 3] = img[:, -rim:, 3] = 0
            if (row, column) == (1, 0):
                img[-rim:, :, 3] = 0
        sheet[row * F:row * F + h, column * F:column * F + w] = img
    put(0, 0, picture(bunch(np.random.default_rng(1)), F, F))
    put(1, 0, picture(bunch(np.random.default_rng(2), 1150), F, F))
    put(2, 0, picture(wall(np.random.default_rng(3)), F, F))
    put(3, 0, as_bright_as_meadow(picture(grass(np.random.default_rng(4)), F, F)))
    # the bough starts at the lower edge and points up
    put(0, 1, picture(fir_bough(np.random.default_rng(5)), F, F, top=True))
    put(1, 1, picture(fir_curtain(np.random.default_rng(15)), F, F))
    put(2, 1, picture(wall(np.random.default_rng(6), True), F, F))
    put(3, 1, picture(bush(np.random.default_rng(7)), F, F))
    put(0, 2, picture(leafy_tree(np.random.default_rng(8), .92), F, 2 * F, 4.0))
    put(1, 2, picture(leafy_tree(np.random.default_rng(9), .80), F, 2 * F, 4.0))
    put(2, 2, picture(fir_tree(np.random.default_rng(10), .86), F, 2 * F, 4.0))
    put(3, 2, picture(fir_tree(np.random.default_rng(11), .68), F, 2 * F, 4.0))
    Image.fromarray(sheet, "RGBA").save(OUT)


if __name__ == "__main__":
    main()
