"""Renders a model to a PNG (Cycles on the CPU). Used to look at the art without opening Unreal."""
import math
import bpy
from mathutils import Vector


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def show(model, loc=(0, 0, 0), yaw=0.0):
    mesh, _ = model.to_mesh()
    obj = bpy.data.objects.new(model.name, mesh)
    obj.location, obj.rotation_euler = loc, (0, 0, math.radians(yaw))
    bpy.context.collection.objects.link(obj)
    return obj


def render(path, eye, target, size=(960, 720), lens=40, samples=24, ground=True, sky=(0.55, 0.68, 0.85), sun=(50, 8, 35)):
    scene = bpy.context.scene
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    cam.data.lens, cam.data.clip_end, cam.data.clip_start = lens, 500000, 1
    cam.location = eye
    cam.rotation_euler = (Vector(target) - Vector(eye)).to_track_quat('-Z', 'Y').to_euler()
    scene.collection.objects.link(cam)
    scene.camera = cam
    if not bpy.data.objects.get("sun"):
        light = bpy.data.objects.new("sun", bpy.data.lights.new("sun", 'SUN'))
        light.data.energy, light.data.angle = 3.2, 0.02
        light.data.color = (1, .93, .8)
        light.rotation_euler = [math.radians(a) for a in sun]
        scene.collection.objects.link(light)
        world = bpy.data.worlds.new("w")
        world.use_nodes = True
        world.node_tree.nodes["Background"].inputs[0].default_value = (*sky, 1)
        world.node_tree.nodes["Background"].inputs[1].default_value = 0.8
        scene.world = world
        if ground:
            mesh = bpy.data.meshes.new("g")
            k = 3000
            mesh.from_pydata([(-k, -k, 0), (k, -k, 0), (k, k, 0), (-k, k, 0)], [], [[0, 1, 2, 3]])
            scene.collection.objects.link(bpy.data.objects.new("g", mesh))
    scene.render.engine = 'CYCLES'
    scene.cycles.samples, scene.cycles.use_denoising = samples, True
    scene.cycles.max_bounces = 3
    scene.view_settings.view_transform = 'Standard'
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
