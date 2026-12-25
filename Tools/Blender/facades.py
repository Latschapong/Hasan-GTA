"""Renders the walls of the island's houses out of real shapes: window frames, sills, shutters, balconies, awnings.

    pip install bpy numpy pillow
    python facades.py            all of them
    python facades.py House      just one

Each picture (Art/Textures/T_Map*.png) shows 4 x 4 fields of 3.2 x 3.1 m and repeats in both directions; the ground floor has one row.
White plaster takes the colour of the house. The alpha channel says how matt a place is: 0 is glass, 1 is wall.
"""
import math
import os
import sys
import tempfile

import bpy
import numpy as np
from PIL import Image

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art", "Textures")
W, H = 3.2, 3.1
SIZE = 2048

PLASTER, STONE, FRAME, DARK = (.80, .80, .79), (.62, .59, .53), (.82, .82, .80), (.055, .06, .065)
METAL, WOOD, CONCRETE = (.33, .35, .37), (.20, .11, .055), (.52, .51, .48)


class Wall:
    def __init__(self, seed):
        self.solid, self.glass, self.rng = [], [], np.random.default_rng(seed)

    def box(self, x0, x1, y0, y1, z0, z1, color, glass=False):
        """y points away from the street"""
        (self.glass if glass else self.solid).append((x0, x1, y0, y1, z0, z1, *color))

    def frame(self, x0, x1, z0, z1, wide, y0, y1, color):
        self.box(x0, x1, y0, y1, z0, z0 + wide, color)
        self.box(x0, x1, y0, y1, z1 - wide, z1, color)
        self.box(x0, x0 + wide, y0, y1, z0 + wide, z1 - wide, color)
        self.box(x1 - wide, x1, y0, y1, z0 + wide, z1 - wide, color)

    def around(self, x0, x1, z0, z1, field, color=PLASTER):
        """The wall of one field with a hole for the window."""
        a, b, c, d = field
        self.box(a, x0, 0, .3, c, d, color)
        self.box(x1, b, 0, .3, c, d, color)
        self.box(x0, x1, 0, .3, c, z0, color)
        self.box(x0, x1, 0, .3, z1, d, color)

    def window(self, x0, x1, z0, z1, pick, sashes=2, bars=0, color=FRAME, deep=.16, blind=False, wide=.065):
        """Frame, glass, and what hangs behind it."""
        self.frame(x0, x1, z0, z1, wide, deep - .05, deep + .06, color)
        for k in range(1, sashes):
            x = x0 + (x1 - x0) * k / sashes
            self.box(x - wide * .75, x + wide * .75, deep - .05, deep + .06, z0 + wide, z1 - wide, color)
        for k in range(1, bars + 1):
            z = z0 + (z1 - z0) * k / (bars + 1)
            self.box(x0 + wide, x1 - wide, deep - .02, deep + .05, z - .016, z + .016, color)
        shade = .55 + .9 * pick(0)
        steps = 10  # the upper part shows more of the sky
        for k in range(steps):
            a, b = z0 + (z1 - z0) * k / steps, z0 + (z1 - z0) * (k + 1) / steps
            t = (k + .5) / steps
            self.box(x0, x1, deep + .03, deep + .04, a, b, np.array([.020, .030, .038]) * shade * (.7 + 1.3 * t * t) + np.array([.0, .004, .01]) * t, glass=True)
        inside = pick(1)
        if inside < .42:  # curtains
            c = np.array([[.40, .39, .36], [.34, .33, .28], [.42, .40, .33]][int(pick(2) * 3)]) * (.55 + .3 * pick(3))
            part = .16 + .16 * pick(4)
            for a, b in ((x0, x0 + (x1 - x0) * part), (x1 - (x1 - x0) * part, x1)) if inside < .3 else ((x0, x0 + (x1 - x0) * .5),):
                n = max(3, int((b - a) / .07))
                for k in range(n):
                    f = .75 + .35 * abs(math.sin(k * 1.9))
                    self.box(a + (b - a) * k / n, a + (b - a) * (k + 1) / n, deep + .02, deep + .029, z0 + wide, z1 - wide, c * f, glass=True)
        if blind and pick(5) < .5:  # slats, let down part of the way
            low = z1 - (z1 - z0) * (.18 + .7 * pick(6))
            z = z1
            while z > low:
                self.box(x0 + .02, x1 - .02, deep - .09, deep - .06, z - .062, z - .004, np.array([.55, .55, .53]) * (1 if pick(7) < .7 else .55))
                z -= .07

    def sill(self, x0, x1, z, color=STONE):
        self.box(x0 - .08, x1 + .08, -.10, .16, z - .09, z, color)

    def shutters(self, x0, x1, z0, z1, color):
        w = (x1 - x0) / 2 + .02
        for a, b in ((x0 - w - .04, x0 - .04), (x1 + .04, x1 + w + .04)):
            self.box(a, b, -.05, -.012, z0, z1, np.array(color) * .62)
            self.frame(a, b, z0, z1, .07, -.075, -.02, color)
            self.box(a + .07, b - .07, -.075, -.02, (z0 + z1) / 2 - .035, (z0 + z1) / 2 + .035, color)
            for z in np.arange(z0 + .1, z1 - .08, .062):
                self.box(a + .07, b - .07, -.07, -.045, z, z + .034, color)

    def flowers(self, x0, x1, z):
        self.box(x0, x1, -.30, -.10, z, z + .16, (.25, .12, .07))
        n = 70
        for x, y, k in zip(self.rng.uniform(x0, x1, n), self.rng.uniform(-.33, -.09, n), self.rng.random(n)):
            r = self.rng.uniform(.025, .05)
            z1 = z + .14 + self.rng.uniform(0, .16) - (.2 if y < -.3 else 0)
            self.box(x - r, x + r, y - r, y + r, z1 - r, z1 + r, (.55, .03, .05) if k < .45 else (.09, .20, .04))


def pick_for(seed, w, f):
    """The same field is the same everywhere, so that the picture repeats."""
    v = np.random.default_rng(seed * 1000 + (w % 4) * 10 + f % 4).random(12)
    return lambda k: v[k]


def old_town(m, w, f, field, pick):
    a, b, c, d = field
    x = (a + b) / 2
    x0, x1, z0, z1 = x - .55, x + .55, c + .75, c + 2.5
    m.around(x0, x1, z0, z1, field)
    m.window(x0, x1, z0, z1, pick, 2, 2)
    m.frame(x0 - .13, x1 + .13, z0 - .02, z1 + .15, .13, -.035, .1, STONE)
    m.sill(x0, x1, z0, STONE)
    m.box(x0 - .2, x1 + .2, -.12, .05, z1 + .14, z1 + .22, STONE)
    m.shutters(x0 - .1, x1 + .1, z0, z1, [(.045, .12, .075), (.045, .12, .075), (.05, .10, .08)][int(pick(8) * 3)])
    if pick(9) < .3:
        m.flowers(x0, x1, z0 - .02)


def city_block(m, w, f, field, pick):
    a, b, c, d = field
    x = (a + b) / 2
    x0, x1, z0, z1 = x - .72, x + .72, c + .62, c + 2.62
    m.around(x0, x1, z0, z1, field)
    m.window(x0, x1, z0, z1, pick, 2, 0, blind=True, color=(.75, .75, .73))
    m.frame(x0 - .09, x1 + .09, z0 - .02, z1 + .09, .09, -.02, .12, (.70, .69, .66))
    m.sill(x0, x1, z0, (.6, .6, .58))
    m.box(a, b, -.05, .02, c - .06, c + .08, (.72, .71, .68))


def apartments(m, w, f, field, pick):
    a, b, c, d = field
    if w % 2 == 0:  # a balcony with its door
        x0, x1, z0, z1 = a + .45, b - .45, c + .08, c + 2.35
        m.around(x0, x1, z0, z1, field)
        m.window(x0, x1, z0, z1, pick, 3, 0, color=(.70, .70, .68), blind=True)
        m.box(a + .12, b - .12, -1.15, 0, c - .14, c + .05, CONCRETE)
        if pick(8) < .5:
            m.box(a + .12, b - .12, -1.15, -1.09, c + .12, c + 1.02, (.55, .56, .55))
            m.box(a + .10, b - .10, -1.18, -1.06, c + 1.02, c + 1.07, METAL)
        else:
            for x in np.arange(a + .14, b - .12, .105):
                m.box(x, x + .018, -1.13, -1.11, c + .05, c + 1.04, METAL)
            m.box(a + .10, b - .10, -1.15, -1.09, c + 1.03, c + 1.08, METAL)
        if pick(9) < .45:  # the awning
            tone = [(.50, .16, .05), (.52, .36, .10), (.12, .20, .16)][int(pick(10) * 3)]
            n = 14
            for k in range(n):
                p, q = a + .2 + (b - a - .4) * k / n, a + .2 + (b - a - .4) * (k + 1) / n
                col = tone if k % 2 else (.62, .60, .54)
                for s in range(6):
                    m.box(p, q, -.18 * (s + 1), -.18 * s, d - .62 - .075 * s, d - .58 - .075 * s, col)
                m.box(p, q, -1.10, -1.08, d - 1.17, d - .98, col)
        if pick(11) < .5:
            m.flowers(a + .5, b - .6, c + 1.02) if pick(8) < .5 else None
    else:
        x = (a + b) / 2
        x0, x1, z0, z1 = x - .85, x + .85, c + .9, c + 2.35
        m.around(x0, x1, z0, z1, field)
        m.window(x0, x1, z0, z1, pick, 2, 0, color=(.70, .70, .68), blind=True)
        m.sill(x0, x1, z0, CONCRETE)


def house(m, w, f, field, pick):
    a, b, c, d = field
    x = (a + b) / 2
    x0, x1, z0, z1 = x - .56, x + .56, c + .88, c + 2.3
    m.around(x0, x1, z0, z1, field)
    m.window(x0, x1, z0, z1, pick, 2, 1)
    m.frame(x0 - .08, x1 + .08, z0 - .02, z1 + .08, .08, -.02, .12, (.76, .75, .72))
    m.sill(x0, x1, z0, (.58, .56, .52))
    m.shutters(x0 - .06, x1 + .06, z0, z1, (.17, .075, .035))
    if pick(9) < .4:
        m.flowers(x0, x1, z0 - .02)


def hall(m, w, f, field, pick):
    a, b, c, d = field
    z0, z1 = c + 1.25, c + 2.2
    metal = np.array((.60, .61, .61))
    for x in np.arange(a, b - .01, .2):  # corrugated metal
        for p, q in ((c, z0), (z1, d)):
            m.box(x, x + .1, 0, .3, p, q, metal)
            m.box(x + .1, x + .2, .045, .3, p, q, metal * .9)
    m.window(a, b, z0, z1, pick, 2, 0, color=(.20, .21, .22), deep=.1, wide=.05)
    m.box(a, b, -.05, .1, z0 - .07, z0, metal * .7)
    m.box(a, b, -.05, .1, z1, z1 + .07, metal * .7)
    if w % 4 == 0:
        m.box(a - .06, a + .06, -.08, .1, c, d, metal * .55)


def glass(m, w, f, field, pick):
    a, b, c, d = field
    for k in range(2):
        x0, x1 = a + (b - a) * k / 2, a + (b - a) * (k + 1) / 2
        tone = np.array([.040, .075, .085]) * (.7 + .8 * pick(k))
        for s in range(8):
            z0, z1 = c + .72 + (d - c - .72) * s / 8, c + .72 + (d - c - .72) * (s + 1) / 8
            m.box(x0, x1, .05, .06, z0, z1, tone * (.8 + .06 * s), glass=True)
        m.box(x0, x1, .04, .06, c, c + .72, np.array([.03, .055, .062]), glass=True)
        m.box(x0 - .03, x0 + .03, -.06, .06, c, d, (.24, .26, .27))
        if pick(4 + k) < .35:
            m.box(x0 + .03, x1 - .03, .044, .049, d - (d - c) * (.2 + .4 * pick(6)), d, (.20, .22, .22), glass=True)
    m.box(a, b, -.03, .06, c + .69, c + .75, (.24, .26, .27))
    m.box(a, b, -.03, .06, c - .03, c + .03, (.24, .26, .27))


def ground_floor(m, w, f, field, pick):
    a, b, c, d = field
    base = (.46, .44, .40)
    if w % 4 == 3:  # the front door
        x0, x1, z0, z1 = a + .9, b - .9, c, c + 2.25
        m.around(x0, x1, z0, z1, field, PLASTER)
        m.frame(x0 - .1, x1 + .1, z0 - .1, z1 + .1, .1, -.03, .1, STONE)
        m.box(x0, x1, .12, .2, z0, z1, WOOD)
        for k in range(2):
            p = x0 + (x1 - x0) * k / 2
            m.frame(p + .05, p + (x1 - x0) / 2 - .05, z0 + .15, z0 + .95, .05, .09, .13, np.array(WOOD) * 1.4)
            m.box(p + .1, p + (x1 - x0) / 2 - .1, .10, .115, z0 + 1.1, z1 - .2, (.03, .04, .045), glass=True)
        m.box((x0 + x1) / 2 + .04, (x0 + x1) / 2 + .07, .04, .07, z0 + .9, z0 + 1.2, METAL)
        m.box(x1 + .25, x1 + .5, -.04, .02, z0 + 1.2, z0 + 1.75, (.45, .46, .47))
    else:
        x0, x1, z0, z1 = a + .16, b - .16, c + .38, c + 2.42
        m.around(x0, x1, z0, z1, field, PLASTER)
        m.frame(x0, x1, z0, z1, .07, .08, .2, DARK)
        m.box((x0 + x1) / 2 - .025, (x0 + x1) / 2 + .025, .1, .2, z0, z1, DARK)
        for s in range(8):  # a lit shop: things on shelves behind the glass
            t = s / 8
            m.box(x0, x1, .19, .2, z0 + (z1 - z0) * t, z0 + (z1 - z0) * (t + .125), np.array([.050, .046, .040]) * (1 + .9 * t), glass=True)
        r = np.random.default_rng(w % 4)
        for shelf in (z0 + .1, z0 + .62, z0 + 1.1):
            m.box(x0 + .1, x1 - .1, .178, .188, shelf - .03, shelf, (.12, .10, .08), glass=True)
            x = x0 + .14
            while x < x1 - .3:
                s = r.uniform(.08, .22)
                m.box(x, x + s, .17, .186, shelf, shelf + r.uniform(.1, .34), np.array([[.20, .05, .04], [.05, .09, .16], [.22, .17, .06], [.07, .14, .08], [.20, .20, .18]][r.integers(5)]) * r.uniform(.5, 1), glass=True)
                x += s + r.uniform(.03, .16)
    m.box(a, b, -.03, .02, c, c + .3 if w % 4 != 3 else c + .02, base)
    m.box(a, b, -.07, .02, d - .52, d - .06, [(.10, .13, .17), (.10, .13, .17), (.10, .13, .17), (.42, .40, .36)][w % 4])
    m.box(a, b, -.14, .02, d - .06, d + .04, STONE)


STYLES = {"OldTown": (old_town, 1), "CityBlock": (city_block, 2), "Apartments": (apartments, 3), "House": (house, 4), "Hall": (hall, 5), "Glass": (glass, 6),
          "GroundFloor": (ground_floor, 7)}


def mesh_of(boxes, name, color=None):
    b = np.array(boxes, float)
    x0, x1, y0, y1, z0, z1 = b[:, :6].T
    v = np.stack([np.column_stack(c) for c in ((x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1))], 1)
    faces = np.array([[0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6], [3, 0, 4, 7], [4, 5, 6, 7], [3, 2, 1, 0]])
    idx = (np.arange(len(b))[:, None, None] * 8 + faces).ravel()
    m = bpy.data.meshes.new(name)
    m.vertices.add(len(b) * 8)
    m.vertices.foreach_set("co", v.astype("f4").ravel())
    m.loops.add(len(idx))
    m.loops.foreach_set("vertex_index", idx.astype("i4"))
    m.polygons.add(len(idx) // 4)
    m.polygons.foreach_set("loop_start", np.arange(0, len(idx), 4, dtype="i4"))
    m.polygons.foreach_set("use_smooth", np.zeros(len(idx) // 4, bool))
    c = m.color_attributes.new("col", "FLOAT_COLOR", "POINT")
    rgb = np.repeat(b[:, 6:9], 8, 0)
    c.data.foreach_set("color", np.column_stack([rgb, np.ones(len(rgb))]).astype("f4").ravel())
    m.update()
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    t = mat.node_tree
    vc = t.nodes.new("ShaderNodeVertexColor")
    vc.layer_name = "col"
    if color is None:
        d = t.nodes.new("ShaderNodeBsdfDiffuse")
        # a little dirt and grain on everything
        geo, n1, n2 = t.nodes.new("ShaderNodeNewGeometry"), t.nodes.new("ShaderNodeTexNoise"), t.nodes.new("ShaderNodeTexNoise")
        n1.inputs["Scale"].default_value, n2.inputs["Scale"].default_value = 60, 9
        ramp = t.nodes.new("ShaderNodeMath")
        ramp.operation = "MULTIPLY_ADD"
        ramp.inputs[1].default_value, ramp.inputs[2].default_value = .16, .92
        t.links.new(geo.outputs["Position"], n1.inputs["Vector"])
        t.links.new(n1.outputs[0], ramp.inputs[0])
        scale = t.nodes.new("ShaderNodeVectorMath")
        scale.operation = "SCALE"
        t.links.new(vc.outputs[0], scale.inputs[0])
        t.links.new(ramp.outputs[0], scale.inputs["Scale"])
        t.links.new(scale.outputs[0], d.inputs[0])
        t.links.new(d.outputs[0], t.nodes["Material Output"].inputs[0])
    else:
        e = t.nodes.new("ShaderNodeEmission")
        if color == "own":
            t.links.new(vc.outputs[0], e.inputs[0])
        else:
            e.inputs[0].default_value = (*color, 1)
        t.links.new(e.outputs[0], t.nodes["Material Output"].inputs[0])
    m.materials.append(mat)
    o = bpy.data.objects.new(name, m)
    bpy.context.scene.collection.objects.link(o)


def render(wall, rows, size, mask):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    if mask:
        mesh_of(wall.solid, "solid", (1, 1, 1))
        mesh_of(wall.glass, "glass", (0, 0, 0))
    else:
        mesh_of(wall.solid, "solid")
        mesh_of(wall.glass, "glass", "own")
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.type = "ORTHO"
    wide, high = 4 * W, rows * H
    cam.data.ortho_scale = max(wide, high)
    cam.location, cam.rotation_euler = (wide / 2, -20, high / 2), (math.pi / 2, 0, 0)
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy, sun.data.angle = 1.1, .9  # soft light from above; the real sun comes from the game
    sun.rotation_euler = (math.radians(48), 0, math.radians(8))
    sc.collection.objects.link(sun)
    world = bpy.data.worlds.new("world")
    sc.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (1, 1, 1, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = .85
    sc.render.engine = "CYCLES"
    sc.cycles.samples, sc.cycles.use_denoising, sc.cycles.max_bounces = (8, False, 0) if mask else (20, True, 3)
    # square points: the picture is squeezed to a square afterwards
    sc.render.resolution_x, sc.render.resolution_y = size, max(1, round(size * high / wide))
    sc.view_settings.view_transform = "Standard"
    name = os.path.join(tempfile.mkdtemp(), "wall.png")
    sc.render.filepath = name
    bpy.ops.render.render(write_still=True)
    return Image.open(name).convert("RGB")


def main(names):
    for name in names:
        build, seed = STYLES[name]
        rows = 1 if name == "GroundFloor" else 4
        wall = Wall(seed)
        for f in range(-1, rows + 1) if rows > 1 else (0,):
            for w in range(-1, 5):
                wall.rng = np.random.default_rng(seed * 77 + (w % 4) * 10 + f % 4)
                build(wall, w, f, (w * W, (w + 1) * W, f * H, (f + 1) * H), pick_for(seed, w, f))
        size = SIZE if name not in ("Hall", "Glass") else SIZE // 2
        color, matt = render(wall, rows, size, False), render(wall, rows, size, True)
        color, matt = color.resize((size, size), Image.LANCZOS), matt.convert("L").resize((size, size), Image.LANCZOS)
        color.putalpha(matt)
        color.save(os.path.join(OUT, f"T_Map{name}.png"))
        print(name, flush=True)


if __name__ == "__main__":
    main(sys.argv[1:] or list(STYLES))
