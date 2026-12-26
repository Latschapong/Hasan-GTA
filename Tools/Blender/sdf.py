"""Sculpting with distance fields: every shape is a function "how far is this point from the surface".
Shapes melt together softly, which gives natural bodies. Works on numpy arrays of points (N, 3)."""
import bpy
import numpy as np
from skimage.measure import marching_cubes


def V(*p):
    return np.array(p, float)


def ellipsoid(p, c, r):
    q = p - V(*c)
    r = V(*r)
    k0 = np.linalg.norm(q / r, axis=-1)
    k1 = np.linalg.norm(q / (r * r), axis=-1)
    return k0 * (k0 - 1) / np.maximum(k1, 1e-6)


def cone(p, a, b, ra, rb=None):
    """A capsule from a to b whose radius goes from ra to rb."""
    rb = ra if rb is None else rb
    a, b = V(*a), V(*b)
    ab = b - a
    t = np.clip(((p - a) @ ab) / (ab @ ab), 0, 1)
    return np.linalg.norm(p - a - t[..., None] * ab, axis=-1) - (ra + (rb - ra) * t)


def chain(p, points, radii, k=0.0):
    d = None
    for i in range(len(points) - 1):
        d = join(d, cone(p, points[i], points[i + 1], radii[i], radii[i + 1]), k)
    return d


def join(a, b, k=0.0):
    if a is None:
        return b
    if k <= 0:
        return np.minimum(a, b)
    h = np.maximum(k - np.abs(a - b), 0) / k
    return np.minimum(a, b) - h * h * k / 4


def carve(a, b, k=0.0):
    """a without b"""
    return -join(-a, b, k)


def mirror(p):
    """Build one side only: folds the right half onto the left one."""
    q = p.copy()
    q[..., 1] = np.abs(q[..., 1])
    return q


def ramp(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise(p, scale, seed=0, octaves=3):
    """Soft random bumps, about -1..1."""
    out, amp, total = 0, 1.0, 0
    for o in range(octaves):
        q = np.asarray(p) / scale * 2 ** o + seed * 17.31 + o * 5.7
        i = np.floor(q).astype(np.int64)
        f = q - i
        f = f * f * (3 - 2 * f)
        v = 0
        for c in range(8):
            d = np.array([c & 1, c >> 1 & 1, c >> 2 & 1])
            j = i + d
            h = (j[..., 0] * 374761393 + j[..., 1] * 668265263 + j[..., 2] * 2147483647 + seed * 1274126177) & 0xFFFFFFFF
            h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
            v = v + (((h ^ (h >> 16)) & 0xFFFF) / 32767.5 - 1) * np.prod(np.where(d, f, 1 - f), axis=-1)
        out, total, amp = out + v * amp, total + amp, amp / 2
    return out / total * 1.6


def gradient(fn, p, e=0.25):
    g = np.stack([fn(p + V(*(e if i == j else 0 for j in range(3)))) - fn(p - V(*(e if i == j else 0 for j in range(3)))) for i in range(3)], -1)
    return g / np.maximum(np.linalg.norm(g, axis=-1, keepdims=True), 1e-9)


def mesh(fn, lo, hi, step, triangles):
    """Surface of fn inside a box, thinned out to about 'triangles' triangles. Returns verts, faces."""
    lo, hi = V(*lo), V(*hi)
    axes = [np.arange(lo[i], hi[i] + step, step) for i in range(3)]
    grid = np.stack(np.meshgrid(*axes, indexing='ij'), -1)
    vol = np.stack([fn(g) for g in grid])
    v, f, _, _ = marching_cubes(vol, 0.0, spacing=(step,) * 3)
    v += lo
    me = bpy.data.meshes.new("sdf")
    me.from_pydata(v.tolist(), [], f.tolist())
    ob = bpy.data.objects.new("sdf", me)
    bpy.context.collection.objects.link(ob)
    mod = ob.modifiers.new("d", 'DECIMATE')
    mod.ratio = min(1.0, triangles / len(f))
    ev = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    ev.calc_loop_triangles()
    verts = np.array([x.co[:] for x in ev.vertices])
    faces = np.array([t.vertices[:] for t in ev.loop_triangles])
    bpy.data.objects.remove(ob)
    # outward: the first direction that agrees with the gradient wins
    a, b, c = (verts[faces[:, i]] for i in range(3))
    n = np.cross(b - a, c - a)
    if np.sum(np.einsum('ij,ij->i', n, gradient(fn, (a + b + c) / 3))) < 0:
        faces = faces[:, ::-1]
    return verts, faces
