"""Renders a meadow from straight above (Art/Textures/T_MapGround.jpg). It repeats in both directions.

The picture is grey-green around a brightness of 0.8, because the colour of the ground (meadow, field, garden) is multiplied on top.
    pip install bpy numpy pillow scipy
    python grass.py
"""
import math
import os
import tempfile

import bpy
import numpy as np
from PIL import Image

import foliage

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art", "Textures", "T_MapGround.jpg")
SIZE, SIDE = 1024, 3.4  # pixels, metres


def main():
    rng = np.random.default_rng(21)
    s = foliage.Shape()
    n = 42000
    at = np.column_stack([rng.uniform(0, SIDE, (n, 2)), np.zeros(n)])
    # the blades lean in tufts, all in about the same way
    wave = np.sin(at[:, 0] / SIDE * 2 * np.pi * 3 + 2 * np.sin(at[:, 1] / SIDE * 2 * np.pi * 2)) + np.cos(at[:, 1] / SIDE * 2 * np.pi * 4 + at[:, 0] / SIDE * 2 * np.pi)
    a = wave * 1.6 + rng.normal(size=n) * .9
    lean = rng.uniform(.4, 1.2, n)
    size = rng.uniform(.05, .13, n) * (1 + .3 * np.sin(wave * 2))
    way = np.column_stack([np.cos(a) * lean, np.sin(a) * lean, np.ones(n) * .8])
    color = foliage.greens(rng, n, (.30, .34, .22), .22)
    dry = rng.random(n) < .07
    color[dry] = foliage.greens(rng, int(dry.sum()), (.50, .44, .28), .15)
    clover = rng.random(n) < .05
    color[clover] = foliage.greens(rng, int(clover.sum()), (.20, .30, .17), .1)
    up = np.tile([0, 0, 1.0], (n, 1)) + rng.normal(size=(n, 3)) * .4
    slim = .09
    for dx in (-SIDE, 0, SIDE):
        for dy in (-SIDE, 0, SIDE):
            q = at + [dx, dy, 0]
            ok = (q[:, 0] > -.3) & (q[:, 0] < SIDE + .3) & (q[:, 1] > -.3) & (q[:, 1] < SIDE + .3)
            s.leaves(q[ok], way[ok], up[ok], size[ok], color[ok], rng, slim=slim, bend=.3)
    m = SIDE + 1
    s.add(np.array([[[-1, -1, -.002], [m, -1, -.002], [m, m, -.002], [-1, m, -.002]]]), np.array([[.15, .15, .10]]))

    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    s.build("meadow")
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.type, cam.data.ortho_scale, cam.location = "ORTHO", SIDE, (SIDE / 2, SIDE / 2, 5)
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy, sun.data.angle, sun.rotation_euler = 2.2, .7, (math.radians(30), math.radians(-20), 0)
    sc.collection.objects.link(sun)
    world = bpy.data.worlds.new("world")
    sc.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (1, 1, 1, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = .8
    sc.render.engine = "CYCLES"
    sc.cycles.samples, sc.cycles.use_denoising, sc.cycles.max_bounces = 24, True, 2
    sc.render.resolution_x = sc.render.resolution_y = SIZE
    sc.view_settings.view_transform = "Standard"
    name = os.path.join(tempfile.mkdtemp(), "meadow.png")
    sc.render.filepath = name
    bpy.ops.render.render(write_still=True)
    img = np.asarray(Image.open(name).convert("RGB")).astype(float) / 255
    grey = img.mean(2, keepdims=True)
    img = .80 + (img / img.mean((0, 1)) - 1) * .55 * (.35 + .65 * grey / grey.mean())
    Image.fromarray((img.clip(0, 1) * 255).astype(np.uint8)).save(OUT, quality=90)


if __name__ == "__main__":
    main()
