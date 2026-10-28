"""Bow and quiver worn on the back, shared by archer NPCs (Saha, later Danwoo).

Used inside Blender by the NPC build scripts. Placement comes from points on the
outer back surface of the character (found by the caller with a ray cast), so the
same functions fit the female and the male body:
    import npc_archery
    quiver = npc_archery.quiver("quiver", top, bottom, out, leather, fletch, gold)
    bow = npc_archery.bow("bow", upper, lower, out, wood, string)
Both return one joined, unrigged object; the caller skins it (usually to the chest).
"""

import math

import bmesh
import bpy
from mathutils import Vector

import make_game_props as v1
import npc_gear


def _join(parts, name):
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for p in parts:
        p["grain"] = ""
        v1.world_uv(p)
        p.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = obj.data.name = name
    return obj


def tube(name, material, points, radii, segments=8):
    """Closed tube through `points` with a radius per point (caps at both ends)."""
    bm = bmesh.new()
    rings = []
    for i, (p, r) in enumerate(zip(points, radii)):
        t = (points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]).normalized()
        a = t.orthogonal().normalized()
        b = t.cross(a).normalized()
        ring = []
        for k in range(segments):
            ang = k / segments * math.tau
            ring.append(bm.verts.new(p + (a * math.cos(ang) + b * math.sin(ang)) * r))
        rings.append(ring)
    for i in range(len(rings) - 1):
        for k in range(segments):
            bm.faces.new([rings[i][k], rings[i][(k + 1) % segments], rings[i + 1][(k + 1) % segments], rings[i + 1][k]])
    bm.faces.new(list(reversed(rings[0])))
    bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.data.materials.append(material)
    return obj


def fletching(name, material, base, axis, side, length=0.05, width=0.014):
    """Three small vanes round an arrow shaft end."""
    bm = bmesh.new()
    other = axis.cross(side).normalized()
    for k in range(3):
        a = k / 3 * math.tau
        d = side * math.cos(a) + other * math.sin(a)
        v = [bm.verts.new(base), bm.verts.new(base + axis * length),
             bm.verts.new(base + axis * (length * 0.85) + d * width),
             bm.verts.new(base + axis * 0.012 + d * width * 0.8)]
        bm.faces.new(v)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.data.materials.append(material)
    return obj


def quiver(name, top, bottom, out, leather, fletch, trim, radius=0.042, arrows=6):
    """Leather quiver from `bottom` to `top` (both on the back surface), lifted along
    `out`, with a trim band at the mouth and arrows standing out of it."""
    axis = (top - bottom).normalized()
    lift = out * (radius + 0.006)
    a, b = bottom + lift, top + lift
    parts = [v1.cylinder(name + "_body", leather, radius, (b - a).length, 12, a, b)]
    parts.append(v1.cylinder(name + "_rim", trim, radius + 0.004, 0.024, 12, b - axis * 0.03, b - axis * 0.006))
    parts.append(v1.cylinder(name + "_foot", trim, radius + 0.003, 0.016, 12, a, a + axis * 0.016))
    side = axis.cross(out).normalized()
    for i in range(arrows):
        ang = i / arrows * math.tau + 0.3
        off = (side * math.cos(ang) + out * math.sin(ang)) * radius * 0.5
        tip = b + axis * (0.12 + 0.025 * ((i * 7) % 3)) + off
        shaft_start = b - axis * 0.05 + off
        parts.append(v1.cylinder(name + "_shaft", leather, 0.0035, (tip - shaft_start).length, 5, shaft_start, tip))
        parts.append(fletching(name + "_vane", fletch, tip - axis * 0.055, axis, side.copy()))
    return _join(parts, name)


def bow(name, upper, lower, out, wood, string, depth=0.11, grip=0.0125, tip=0.006):
    """Recurve bow lying on the back from `upper` to `lower`; the limbs bend away
    from the back along `out`, the tips curl back a little; string between the tips."""
    axis = lower - upper
    pts, radii = [], []
    n = 20
    for i in range(n + 1):
        s = i / n * 2 - 1
        bend = depth * (1 - s * s) - 0.022 * max(0.0, abs(s) - 0.8) / 0.2
        pts.append(upper + axis * (i / n) + out * bend)
        radii.append(tip + (grip - tip) * (1 - abs(s)) ** 0.6)
    limb = tube(name + "_limb", wood, pts, radii)
    wrap = tube(name + "_grip", string, pts[8:13], [r + 0.0025 for r in radii[8:13]])
    line = v1.cylinder(name + "_string", string, 0.0016, (pts[-1] - pts[0]).length, 4, pts[0], pts[-1])
    return _join([limb, wrap, line], name)
