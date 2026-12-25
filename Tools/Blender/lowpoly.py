"""Small low-poly modelling kit on top of Blender's Python module (bpy).

Everything is modelled in centimetres: +X forward, +Y LEFT, +Z up (Blender is right-handed).
The exporter flips Y, because in Unreal +Y is right.
"""
import math

import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree


def srgb(hex_color):
    return tuple(int(hex_color[i:i + 2], 16) for i in (1, 3, 5))


class Model:
    """A bag of triangles/quads. Every face has a colour, every vertex up to two bones."""

    def __init__(self, name, bones=None):
        self.name = name
        self.bones = bones or ["Root"]
        self.verts, self.skin = [], []
        self.faces, self.colors, self.smooth = [], [], []

    # ---- building blocks ----
    def add(self, points, faces, color, skin=None, smooth=False, closed=True):
        """Adds one piece. skin: one (boneA, boneB, weightB) for all points, or one per point.
        color: one for all faces or a list."""
        if closed:
            faces = self._outward(points, faces)
        base = len(self.verts)
        self.verts += [Vector(p) for p in points]
        skin = skin or (self.bones[0], self.bones[0], 0.0)
        self.skin += skin if isinstance(skin, list) else [skin] * len(points)
        for i, f in enumerate(faces):
            self.faces.append([base + k for k in f])
            self.colors.append(color[i] if isinstance(color, list) else color)
            self.smooth.append(smooth)

    @staticmethod
    def _outward(points, faces):
        """Consistent pieces only need one global check: is the signed volume positive?"""
        pts = [Vector(p) for p in points]
        mid = sum(pts, Vector()) / len(pts)
        volume = 0.0
        for f in faces:
            for k in range(1, len(f) - 1):
                volume += (pts[f[0]] - mid).dot((pts[f[k]] - mid).cross(pts[f[k + 1]] - mid))
        return faces if volume >= 0 else [list(reversed(f)) for f in faces]

    def loft(self, rings, color, skins=None, smooth=True, cap0=True, cap1=True, skip=None):
        """Joins rings of points (all the same length) into a tube.
        color: a colour, or fn(ring, segment). skip: fn(ring, segment) -> True leaves a hole."""
        n = len(rings[0])
        pts = [p for r in rings for p in r]
        faces, cols = [], []
        pick = color if callable(color) else (lambda r, s: color)
        for r in range(len(rings) - 1):
            for s in range(n):
                if skip and skip(r, s):
                    continue
                t = (s + 1) % n
                faces.append([r * n + s, r * n + t, (r + 1) * n + t, (r + 1) * n + s])
                cols.append(pick(r, s))
        if cap0:
            faces.append(list(reversed(range(n))))
            cols.append(pick(0, 0))
        if cap1:
            base = (len(rings) - 1) * n
            faces.append([base + s for s in range(n)])
            cols.append(pick(len(rings) - 2, 0))
        skin = [sk for sk in skins for _ in range(n)] if skins else None
        # keep only used points
        used = sorted({i for f in faces for i in f})
        remap = {u: i for i, u in enumerate(used)}
        self.add([pts[u] for u in used], [[remap[i] for i in f] for f in faces], cols,
                 [skin[u] for u in used] if skin else None, smooth)

    def box(self, center, size, color, yaw=0.0, pitch=0.0, skin=None, taper=1.0, faces=None):
        """yaw/pitch in degrees, pitch > 0 lifts the +X end. taper scales the top.
        faces: subset of 'xXyYzZ' to draw (small letter = negative side)."""
        sx, sy, sz = (s / 2 for s in size)
        rot = Matrix.Rotation(math.radians(yaw), 3, 'Z') @ Matrix.Rotation(math.radians(-pitch), 3, 'Y')
        pts = []
        for z in (-1, 1):
            k = taper if z > 0 else 1.0
            for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                pts.append(Vector(center) + rot @ Vector((x * sx * k, y * sy * k, z * sz)))
        all_faces = {'z': [3, 2, 1, 0], 'Z': [4, 5, 6, 7], 'y': [0, 1, 5, 4],
                     'X': [1, 2, 6, 5], 'Y': [2, 3, 7, 6], 'x': [3, 0, 4, 7]}
        self.add(pts, [all_faces[f] for f in (faces or 'xXyYzZ')], color, skin, closed=False)

    def beam(self, a, b, width, height, color, skin=None, up=(0, 0, 1)):
        """A square bar from a to b."""
        a, b = Vector(a), Vector(b)
        d = (b - a).normalized()
        side = d.cross(Vector(up))
        side = (side if side.length > 1e-4 else d.cross(Vector((0, 1, 0)))).normalized()
        top = side.cross(d).normalized()
        ring = [side * width / 2 * i + top * height / 2 * j for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        self.loft([[a + r for r in ring], [b + r for r in ring]], color, [skin, skin] if skin else None, smooth=False)

    def rbox(self, center, size, color, radius=2.0, yaw=0.0, pitch=0.0, taper=1.0, steps=2):
        """A box with round edges and soft shading. taper scales the top."""
        half = [max(v / 2, 0.05) for v in size]
        r = min(radius, *(h * 0.98 for h in half))
        rot = Matrix.Rotation(math.radians(yaw), 3, 'Z') @ Matrix.Rotation(math.radians(-pitch), 3, 'Y')
        angles = [math.pi / 2 * i / steps for i in range(steps + 1)]
        outline = []                                     # unit directions + corner, once around
        for q in range(4):
            sx, sy = ((1, 1), (-1, 1), (-1, -1), (1, -1))[q]
            outline += [(sx, sy, math.cos(a + q * math.pi / 2), math.sin(a + q * math.pi / 2)) for a in angles]
        rings = []
        for sz in (-1, 1):
            for a in (angles if sz > 0 else angles[::-1]):
                z, out = sz * (half[2] - r + r * math.sin(a)), r * math.cos(a)
                k = 1 + (taper - 1) * (z / half[2] + 1) / 2
                rings.append([Vector(center) + rot @ Vector((((half[0] - r) * sx + c * out) * k, ((half[1] - r) * sy + s * out) * k, z))
                              for sx, sy, c, s in outline])
        self.loft(rings, color, smooth=True)

    def rbeam(self, a, b, width, height, color, up=(0, 0, 1), end=None, power=3.0, n=10):
        """A bar with a rounded cross-section. end: (width, height) at b."""
        a, b = Vector(a), Vector(b)
        d = (b - a).normalized()
        side = d.cross(Vector(up))
        side = (side if side.length > 1e-4 else d.cross(Vector((0, 1, 0)))).normalized()
        top = side.cross(d).normalized()
        rings = []
        for p, (w, h) in ((a, (width, height)), (b, end or (width, height))):
            pts = []
            for i in range(n):
                t = 2 * math.pi * (i + 0.5) / n
                c, s = math.cos(t), math.sin(t)
                pts.append(p + side * math.copysign(abs(c) ** (2 / power), c) * w / 2 + top * math.copysign(abs(s) ** (2 / power), s) * h / 2)
            rings.append(pts)
        self.loft(rings, color, smooth=True)

    def patch(self, grid, color, facing, smooth=True):
        """A curved surface from rows of points, seen from the 'facing' side.
        color: a colour, or fn(row, column) which may return None for a hole."""
        rows, cols = len(grid), len(grid[0])
        pts = [Vector(p) for row in grid for p in row]
        pick = color if callable(color) else (lambda r, c: color)
        faces, cl = [], []
        for r in range(rows - 1):
            for c in range(cols - 1):
                col = pick(r, c)
                if col is None:
                    continue
                f = [r * cols + c, r * cols + c + 1, (r + 1) * cols + c + 1, (r + 1) * cols + c]
                faces.append(f)
                cl.append(col)
        total = Vector()
        for f in faces:
            total += (pts[f[2]] - pts[f[0]]).cross(pts[f[3]] - pts[f[1]])
        if total.dot(Vector(facing)) < 0:
            faces = [f[::-1] for f in faces]
        used = sorted({i for f in faces for i in f})
        back = {u: i for i, u in enumerate(used)}
        self.add([pts[u] for u in used], [[back[i] for i in f] for f in faces], cl, smooth=smooth, closed=False)

    def slab(self, corners, thickness, color, skin=None):
        """A flat polygon with some thickness (window, sheet metal), visible from both sides."""
        c = [Vector(p) for p in corners]
        n = (c[1] - c[0]).cross(c[2] - c[0]).normalized() * thickness / 2
        self.loft([[p - n for p in c], [p + n for p in c]], color, [skin, skin] if skin else None, smooth=False)

    def quad(self, corners, color, facing, skin=None):
        """One flat polygon seen from the 'facing' side only."""
        c = [Vector(p) for p in corners]
        order = list(range(len(c)))
        if (c[1] - c[0]).cross(c[2] - c[0]).dot(Vector(facing)) < 0:
            order.reverse()
        self.add(c, [order], color, skin, closed=False)

    def decal(self, bvh, shape, color, skin, lift=0.35, axis='x'):
        """Glues a flat shape onto a surface. shape: list of convex polygons of (y, z), seen from +X."""
        for poly in shape:
            pts = []
            for y, z in poly:
                hit = bvh.ray_cast(Vector((200, y, z)), Vector((-1, 0, 0)))[0]
                if hit is None:
                    raise ValueError(f"decal misses the surface at {y}, {z}")
                pts.append(hit + Vector((lift, 0, 0)))
            self.quad(pts, color, (1, 0, 0), skin)

    def text(self, string, center, size, color, yaw=0.0, skin=None, curves=1):
        """Flat lettering. yaw 0 = readable from +X."""
        curve = bpy.data.curves.new("t", 'FONT')
        curve.body, curve.size, curve.align_x, curve.align_y = string, size, 'CENTER', 'CENTER'
        curve.resolution_u = curves
        obj = bpy.data.objects.new("t", curve)
        bpy.context.collection.objects.link(obj)
        mesh = bpy.data.meshes.new_from_object(obj.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        rot = Matrix.Rotation(math.radians(yaw), 3, 'Z')
        # text is made in XY: its X becomes +Y (left to right when seen from +X), its Y becomes +Z
        pts = [Vector(center) + rot @ Vector((0, v.co.x, v.co.y)) for v in mesh.vertices]
        facing = rot @ Vector((1, 0, 0))
        faces = []
        for p in mesh.polygons:
            f = list(p.vertices)
            nrm = (pts[f[1]] - pts[f[0]]).cross(pts[f[2]] - pts[f[0]])
            faces.append(f if nrm.dot(facing) > 0 else f[::-1])
        self.add(pts, faces, color, skin, closed=False)
        bpy.data.objects.remove(obj)

    # ---- results ----
    def bvh(self):
        return BVHTree.FromPolygons(self.verts, self.faces)

    def to_mesh(self, smooth_angle=50):
        """A Blender mesh with one material per colour."""
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata(self.verts, [], self.faces)
        names = list(dict.fromkeys(self.colors))
        for c in names:
            mat = bpy.data.materials.get(c) or bpy.data.materials.new(c)
            lin = [((v / 255) / 12.92 if v <= 10 else ((v / 255 + .055) / 1.055) ** 2.4) for v in srgb(c)]
            mat.use_nodes = True
            bsdf = mat.node_tree.nodes["Principled BSDF"]
            bsdf.inputs["Base Color"].default_value = (*lin, 1)
            bsdf.inputs["Roughness"].default_value = 0.6
            mat.use_backface_culling = True
            mesh.materials.append(mat)
        mesh.polygons.foreach_set("material_index", [names.index(c) for c in self.colors])
        mesh.polygons.foreach_set("use_smooth", self.smooth)
        mesh.set_sharp_from_angle(angle=math.radians(smooth_angle))
        mesh.update()
        return mesh, names

    def tri_count(self):
        return sum(len(f) - 2 for f in self.faces)


def ring(z, cx, rx, ry, n, cy=0.0, front=None, power=2.0):
    """An oval at height z. front: other radius for the front half. power > 2 = boxier."""
    pts = []
    for i in range(n):
        a = 2 * math.pi * i / n
        c, s = math.cos(a), math.sin(a)
        x = math.copysign(abs(c) ** (2 / power), c)
        y = math.copysign(abs(s) ** (2 / power), s)
        pts.append((cx + x * (front if front and c > 0 else rx), cy + y * ry, z))
    return pts


def tube_ring(center, direction, r1, r2, n, ref=(1, 0, 0)):
    """An oval around a point, facing along 'direction'. r1 is along ref."""
    d = Vector(direction).normalized()
    u = (Vector(ref) - d * d.dot(Vector(ref))).normalized()
    v = d.cross(u)
    return [Vector(center) + u * math.cos(2 * math.pi * i / n) * r1 + v * math.sin(2 * math.pi * i / n) * r2
            for i in range(n)]
