"""Small worn gear for game NPCs: ribbons that hug a surface (straps, bands) and
rounded boxes (bags, pouches), plus body-following skin weights.

Used inside Blender by the NPC build scripts:
    import npc_gear
    strap, path = npc_gear.surface_ribbon("strap", bvh, centre, normal, 0.035, 0.005, leather)
"""

import math

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.kdtree import KDTree


def surface_ribbon(name, bvh, centre, normal, width, offset, material, samples=64, smooth_passes=2):
    """Closed ribbon where the plane through `centre` with `normal` meets the
    outside of `bvh`, lifted `offset` off the surface. Returns (object, path):
    path is a list of (point, surface normal) round the loop."""
    normal = Vector(normal).normalized()
    e1 = normal.orthogonal().normalized()
    e2 = normal.cross(e1).normalized()
    path = []
    for i in range(samples):
        a = i / samples * math.tau
        d = e1 * math.cos(a) + e2 * math.sin(a)
        hit, n, _, _ = bvh.ray_cast(centre + d * 0.8, -d)
        if hit is not None:
            path.append((hit + n * offset, n))
    for _ in range(smooth_passes):
        k = len(path)
        path = [((path[i - 1][0] + path[i][0] * 2 + path[(i + 1) % k][0]) / 4, path[i][1]) for i in range(k)]
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    rows = []
    for p, n in path:
        side = (normal - n * normal.dot(n)).normalized()
        rows.append((bm.verts.new(p - side * width / 2), bm.verts.new(p + side * width / 2)))
    k = len(rows)
    for i in range(k):
        a, b = rows[i]
        c, d = rows[(i + 1) % k]
        f = bm.faces.new([a, c, d, b])
        f.normal_update()
        if f.normal.dot(path[i][1]) < 0:
            f.normal_flip()
        for loop, (u, v) in zip(f.loops, ((0, i), (0, i + 1), (1, i + 1), (1, i))):
            loop[uv].uv = (u, v / k * 8)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.data.materials.append(material)
    return obj, path


def rounded_box(name, material, centre, right, up, size, bevel):
    """Box of size (width along `right`, height along `up`, depth along right x up)
    with rounded edges."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=Vector(size), verts=bm.verts)
    bmesh.ops.bevel(bm, geom=list(bm.edges), offset=bevel, segments=2, affect="EDGES", profile=0.5)
    right = Vector(right).normalized()
    up = Vector(up).normalized()
    out = right.cross(up).normalized()
    basis = Matrix((right, up, out)).transposed().to_4x4()
    bmesh.ops.transform(bm, matrix=Matrix.Translation(centre) @ basis, verts=bm.verts)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.data.materials.append(material)
    return obj


def follow_weights(obj, source, deform, allowed, n=6):
    """Per-vertex {bone: w} for `obj` from the nearest vertices of `source`,
    restricted to `allowed` bones (falls back to chest)."""
    names = {g.index: g.name for g in source.vertex_groups}
    tree = KDTree(len(source.data.vertices))
    for i, v in enumerate(source.data.vertices):
        tree.insert(v.co, i)
    tree.balance()
    weights = []
    for v in obj.data.vertices:
        wmap = {}
        for co, idx, dist in tree.find_n(obj.matrix_world @ v.co, n):
            for g in source.data.vertices[idx].groups:
                bone = names.get(g.group)
                if bone in deform and bone in allowed and g.weight > 0:
                    wmap[bone] = wmap.get(bone, 0) + g.weight / (dist + 0.01)
        weights.append(wmap or {"chest": 1.0})
    return weights


def neck_collar(name, robe, torso, material, z0, z1):
    """Collar narrowing from a garment's neckline (over the shoulder slope, z0) up to
    the neck (z1), so it hides the cut border without standing out like a ring."""
    import make_npc_mira as base  # profile and loft helpers only
    robe_pts = [v.co.copy() for v in robe.data.vertices]
    neck_pts = [v.co.copy() for v in torso.data.vertices]
    low = base.horizontal_profile(robe_pts, z0 + 0.012, 0.018, floor=0.06)
    high = base.horizontal_profile(neck_pts, z1 - 0.008, 0.006, floor=0.04)
    levels = np.linspace(z0, z1, 8)
    under = [base.horizontal_profile(robe_pts + neck_pts, z, 0.008, floor=0.04) for z in levels]

    def point(a, t):
        z = z0 + (z1 - z0) * t
        r = (base.sample(low, a) + 0.008) * (1 - t) + (base.sample(high, a) + 0.011) * t
        k = min(int(t * (len(levels) - 1) + 0.5), len(levels) - 1)
        r = max(r, base.sample(under[k], a) + 0.008)  # stay over the garment's shoulder slope
        return Vector((math.cos(a) * r, math.sin(a) * r, z))

    collar = base.lofted_tube(name, 24, 6, lambda a, t: point(a, 1 - t))
    collar.data.materials.append(material)
    return collar
