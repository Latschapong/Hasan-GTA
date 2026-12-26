"""Joins sculpted parts into one model, unwraps it and paints its texture."""
import math

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from scipy import ndimage

import sdf


def hemisphere(count):
    """Even directions, upper half, more towards the pole."""
    i = np.arange(count) + 0.5
    r, a = np.sqrt(i / count), i * 2.39996
    return np.stack([r * np.cos(a), r * np.sin(a), np.sqrt(1 - r * r)], -1)


def occlusion(points, normals, verts, faces, reach, rays=40, floor=True):
    """How much sky every point sees: 0 (dark corner) .. 1 (open)."""
    tree = BVHTree.FromPolygons([tuple(v) for v in verts], [tuple(int(i) for i in f) for f in faces])
    dirs = hemisphere(rays)
    out = np.ones(len(points))
    for k, (p, n) in enumerate(zip(points, normals)):
        n = Vector(n)
        if n.length < 0.5:
            continue
        rot = Vector((0, 0, 1)).rotation_difference(n).to_matrix()
        base = Vector(p) + n * reach * 0.004
        free = 0.0
        for d in dirs:
            w = rot @ Vector(d)
            hit = tree.ray_cast(base, w, reach)[3]
            free += 1.0 if hit is None else min(1.0, (hit / reach) ** 1.0)
            if floor and hit is None and w.z < 0:
                free -= 0.35 * -w.z                      # less light from below
        out[k] = free / rays
    return np.clip(out, 0, 1)


def smooth_normals(v, f):
    n = np.zeros_like(v)
    a, b, c = v[f[:, 0]], v[f[:, 1]], v[f[:, 2]]
    fn = np.cross(b - a, c - a)
    for i in range(3):
        np.add.at(n, f[:, i], fn)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


def unwrap(parts):
    """UVs for every triangle corner. Parts with a higher density get more texture space."""
    verts, faces = [], []
    base = 0
    for v, f, density in parts:
        verts += (v * density).tolist()
        faces += (f + base).tolist()
        base += len(v)
    me = bpy.data.meshes.new("uv")
    me.from_pydata(verts, [], faces)
    ob = bpy.data.objects.new("uv", me)
    bpy.context.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.004, area_weight=0.3)
    bpy.ops.object.mode_set(mode='OBJECT')
    uv = np.array([d.uv[:] for d in me.uv_layers[0].data]).reshape(-1, 3, 2)
    bpy.data.objects.remove(ob)
    return uv


def raster(uv, size):
    """For every texel: which triangle, and where inside it (barycentric)."""
    tri = np.full((size, size), -1, int)
    bary = np.zeros((size, size, 3))
    q = uv * size - 0.5
    for t, (a, b, c) in enumerate(q):
        lo = np.maximum(np.floor(np.minimum(np.minimum(a, b), c)).astype(int), 0)
        hi = np.minimum(np.ceil(np.maximum(np.maximum(a, b), c)).astype(int), size - 1)
        area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        if abs(area) < 1e-9 or np.any(hi < lo):
            continue
        X, Y = np.meshgrid(np.arange(lo[0], hi[0] + 1), np.arange(lo[1], hi[1] + 1))
        w1 = ((X - a[0]) * (c[1] - a[1]) - (Y - a[1]) * (c[0] - a[0])) / area
        w2 = ((b[0] - a[0]) * (Y - a[1]) - (b[1] - a[1]) * (X - a[0])) / area
        w0 = 1 - w1 - w2
        inside = (w0 > -0.02) & (w1 > -0.02) & (w2 > -0.02)
        tri[Y[inside], X[inside]] = t
        bary[Y[inside], X[inside]] = np.stack([w0, w1, w2], -1)[inside]
    return tri, bary


def spread(img, mask):
    """Fills the gaps between islands with the nearest colour, so edges do not bleed."""
    idx = ndimage.distance_transform_edt(~mask, return_distances=False, return_indices=True)
    return img[tuple(idx)]


def sculpture(module, size, others=()):
    """Builds all parts of a character. Returns arrays ready for export and the texture (top row first).
    others: characters with the same shape and other PAINTERS. Their textures come after the first one in "looks"."""
    parts = []
    for name, shape, lo, hi, step, count, skin, density in module.PARTS:
        v, f = sdf.mesh(shape, lo, hi, step, count)
        parts.append(dict(name=name, shape=shape, v=v, f=f, n=smooth_normals(v, f), skin=skin(v), density=density))
    for name, build, skin, density in module.MESHES:
        v, f = build()
        parts.append(dict(name=name, shape=None, v=v, f=f, n=smooth_normals(v, f), skin=skin(v), density=density))
    uv = unwrap([(p["v"], p["f"], p["density"]) for p in parts])
    counts = np.cumsum([0] + [len(p["v"]) for p in parts])
    V, N = np.concatenate([p["v"] for p in parts]), np.concatenate([p["n"] for p in parts])
    F = np.concatenate([p["f"] + c for p, c in zip(parts, counts)])
    S = np.concatenate([p["skin"] for p in parts])
    owner = np.concatenate([np.full(len(p["f"]), i) for i, p in enumerate(parts)])
    ao = occlusion(V, N, V, F, 28.0)
    tri, bary = raster(uv, size)
    mask = tri >= 0
    t, w = tri[mask], bary[mask]
    P = np.einsum('ij,ijk->ik', w, V[F[t]])
    NN = np.einsum('ij,ijk->ik', w, N[F[t]])
    A = np.einsum('ij,ij->i', w, ao[F[t]])
    painters = [module.PAINTERS] + [other.PAINTERS for other in others]
    cols = [np.zeros((len(t), 3)) for _ in painters]
    regions = np.zeros((size, size), np.uint8)
    regions[mask] = owner[t]
    regions = spread(regions, mask)[::-1]
    for i, part in enumerate(parts):
        k = owner[t] == i
        p = P[k]
        g = sdf.gradient(part["shape"], p, 0.16) if part["shape"] else NN[k]
        # painted light, PS2 style: soft light from above, darker in the folds of the fine sculpture
        light = 0.86 + 0.16 * g[:, 2] + 0.10 * g[:, 0]
        detail = 1 + 0.55 * np.clip(np.einsum('ij,ij->i', g - NN[k], np.array([0.35, 0, 0.94])[None].repeat(len(p), 0)), -.6, .6)
        shade = light * detail * (0.42 + 0.58 * A[k] ** 0.9)
        for col, painter in zip(cols, painters):
            col[k] = np.clip(np.clip(painter[part["name"]](p, NN[k]), 0, 1) * shade[:, None], 0, 1)
    looks = []
    for col in cols:
        img = np.zeros((size, size, 3))
        img[mask] = np.nan_to_num(col, nan=0.5)
        looks.append((spread(img, mask)[::-1] * 255 + 0.5).astype(np.uint8))    # v = 0 is the bottom row in Blender
    return dict(V=V, N=N, F=F, S=S, uv=uv, img=looks[0], looks=looks, regions=regions, parts=[p["name"] for p in parts], counts=counts)
