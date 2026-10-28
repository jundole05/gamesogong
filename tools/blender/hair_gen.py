"""Procedural game hair grown from a LODW head: a scalp layer and a coiled bun.

Used inside Blender by the NPC build scripts:
    import hair_gen
    hair = hair_gen.make_updo(head_obj, rig, out_dir, "npc_mira", HAIR)

The scalp layer copies the head faces above a hairline (front higher, back
lower), lifts them off the scalp (thin at the hairline, fuller on the crown)
and smooths them. Its UVs run from the hairline toward the bun, so the strand
texture (streaks along V) sweeps back into the bun. The bun is a tube coiled
in a tightening spiral, with UVs along the strand. Everything is weighted to
the head bone. Front is +Y.
"""

import math
import os

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import face_paint
import game_materials as gm


def smooth(t):
    t = min(max(t, 0.0), 1.0)
    return t * t * (3 - 2 * t)


def strand_texture(px, rng, dark, light):
    """Hair strands along V: fine streaks, broad clumps, darker roots of each clump."""
    fine = gm.periodic_noise(px, rng, beta=0.8, low=24, high=px / 3, aspect=(1.0, 0.03))
    clump = gm.periodic_noise(px, rng, beta=2.2, low=3, high=24, aspect=(1.0, 0.08))
    t = np.clip(fine * 0.55 + clump * 0.45, 0, 1)
    base = gm.lerp(gm.srgb(dark), gm.srgb(light), t)
    height = fine * 0.7 + clump * 0.3
    return base, gm.normal_from_height(height, 6.0), gm.mr(0.5 + (1 - fine) * 0.15)


def hair_material(out_dir, prefix, dark, light, seed=7, px=512):
    import make_game_props as v1
    base, normal, mr = strand_texture(px, np.random.default_rng(seed), dark, light)
    imgs = (v1.image_from_array(prefix + "_hair_basecolor", base, "sRGB", out_dir),
            v1.image_from_array(prefix + "_hair_normal", normal, "Non-Color", out_dir),
            v1.image_from_array(prefix + "_hair_metallic_roughness", mr, "Non-Color", out_dir))
    mat = bpy.data.materials.new(prefix + "_hair")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tb, tn, tm = (nt.nodes.new("ShaderNodeTexImage") for _ in range(3))
    tb.image, tn.image, tm.image = imgs
    nm = nt.nodes.new("ShaderNodeNormalMap")
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    nt.links.new(tb.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(tn.outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
    nt.links.new(tm.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
    nt.links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])
    return mat


def head_frame(head):
    """Head centre, eye height, main (skin) island faces and the crown height."""
    bm = bmesh.new()
    bm.from_mesh(head.data)
    parts, eyes = face_paint.eye_islands(bm)
    main = max(parts, key=len)
    eye_z = float(np.mean([e["iris"][2][2] for e in eyes.values()])) if eyes else None
    verts = {v for f in main for v in f.verts}
    pts = np.array([v.co[:] for v in verts])
    top = float(pts[:, 2].max())
    if eye_z is None:
        eye_z = top - 0.115
    upper = pts[pts[:, 2] > eye_z]
    centre = Vector((0.0, float(upper[:, 1].mean()), eye_z + 0.01))
    bm.free()
    return centre, eye_z, top


def make_updo(head, rig, out_dir, prefix, params):
    """params: dark, light (hex), front, side, back (hairline heights above the eyes, m),
    bun_dir (x, y, z), bun_size (m), crown (extra lift on the crown, m)."""
    centre, eye_z, top = head_frame(head)
    a = params["side"]
    b = (params["front"] - params["back"]) / 2
    c = params["front"] - a - b

    def hairline(p):
        th = math.atan2(p.y - centre.y, p.x - centre.x)
        s = math.sin(th)
        return eye_z + a + b * s + c * s * s

    bm = bmesh.new()
    bm.from_mesh(head.data)
    parts = face_paint.islands(bm)
    main = set(max(parts, key=len))
    drop = [f for f in bm.faces if f not in main or any(v.co.z < hairline(v.co) for v in f.verts)]
    bmesh.ops.delete(bm, geom=drop, context="FACES")
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    for layer in list(bm.loops.layers.uv.values()):
        bm.loops.layers.uv.remove(layer)
    bm.normal_update()
    crown = params.get("crown", 0.006)
    for v in bm.verts:
        d = v.co.z - hairline(v.co)
        lift = 0.0015 + 0.0075 * smooth(d / 0.018) + crown * smooth((v.co.z - (top - 0.05)) / 0.05)
        v.co += v.normal * lift
    inner = [v for v in bm.verts if not v.is_boundary]
    for _ in range(4):
        bmesh.ops.smooth_vert(bm, verts=inner, factor=0.5, use_axis_x=True, use_axis_y=True, use_axis_z=True)
    # Hairline: smooth the jagged boundary along itself, then lay it on the scalp so
    # the layer has no visible edge or gap.
    scalp = BVHTree.FromObject(head, bpy.context.evaluated_depsgraph_get())
    border = [v for v in bm.verts if v.is_boundary]
    for _ in range(8):
        moved = {}
        for v in border:
            ring = [e.other_vert(v) for e in v.link_edges if e.is_boundary]
            if len(ring) == 2:
                moved[v] = v.co * 0.4 + (ring[0].co + ring[1].co) * 0.3
        for v, co in moved.items():
            v.co = co
    for v in border:
        hit, normal, _, _ = scalp.find_nearest(v.co)
        if hit is not None:
            v.co = hit + normal * 0.0004
    for v in [v for v in bm.verts if not v.is_boundary and any(n.is_boundary for e in v.link_edges for n in e.verts)]:
        hit, normal, _, _ = scalp.find_nearest(v.co)
        if hit is not None:
            v.co = v.co * 0.5 + (hit + normal * 0.0025) * 0.5

    # UVs: azimuth around the bun axis (U) and angle from the bun (V).
    axis = Vector(params["bun_dir"]).normalized()
    e1 = axis.orthogonal().normalized()
    e2 = axis.cross(e1).normalized()
    repeats = 6
    uv = bm.loops.layers.uv.new("UVMap")
    for f in bm.faces:
        coords = []
        for loop in f.loops:
            d = (loop.vert.co - centre).normalized()
            u = math.atan2(d.dot(e2), d.dot(e1)) / math.tau * repeats
            v = math.acos(max(-1.0, min(1.0, d.dot(axis)))) / math.pi * 3
            coords.append([u, v])
        us = [c_[0] for c_ in coords]
        if max(us) - min(us) > repeats / 2:
            for c_ in coords:
                if c_[0] < 0:
                    c_[0] += repeats
        for loop, c_ in zip(f.loops, coords):
            loop[uv].uv = c_

    # Bun: a tube coiled in a tightening spiral on the scalp along the bun axis.
    reach = max((v.co - centre).dot(axis) for v in bm.verts)
    base = centre + axis * (reach - 0.004)
    size = params.get("bun_size", 0.042)
    turns, steps, ring = 3.0, 96, 10
    rings = []
    length = 0.0
    prev = None
    for i in range(steps + 1):
        t = i / steps
        s_ = t * turns * math.tau
        rc = size * (1 - 0.8 * t)
        tube = size * 0.55 * (1 - 0.4 * t)
        h = -size * 0.2 + size * 0.95 * t  # the first coil starts tucked under the scalp
        mid = base + axis * h
        p = mid + (e1 * math.cos(s_) + e2 * math.sin(s_)) * rc
        out = (p - mid).normalized() if rc > 1e-5 else e1
        if prev is not None:
            length += (p - prev).length
        prev = p
        tangent = (e1 * -math.sin(s_) + e2 * math.cos(s_)).normalized()
        binormal = tangent.cross(out).normalized()
        verts = []
        for k in range(ring):
            ang = k / ring * math.tau
            q = p + (out * math.cos(ang) + binormal * math.sin(ang)) * tube
            verts.append(bm.verts.new(q))
        rings.append((verts, length))
    for (r0, l0), (r1, l1) in zip(rings, rings[1:]):
        for k in range(ring):
            j = (k + 1) % ring
            f = bm.faces.new([r0[k], r0[j], r1[j], r1[k]])
            for loop, (uu, vv) in zip(f.loops, ((k, l0), (k + 1, l0), (k + 1, l1), (k, l1))):
                loop[uv].uv = (uu / ring, vv / 0.12)
    # Close both ends of the coil.
    for end_ring, l_ in (rings[-1], rings[0]):
        tip = bm.verts.new(sum((v.co for v in end_ring), Vector()) / ring)
        for k in range(ring):
            f = bm.faces.new([end_ring[k], end_ring[(k + 1) % ring], tip])
            for loop in f.loops:
                loop[uv].uv = (0.5, l_ / 0.12)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(prefix + "_hair")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(prefix + "_hair", mesh)
    bpy.context.scene.collection.objects.link(obj)
    for p_ in mesh.polygons:
        p_.use_smooth = True
    obj.data.materials.append(hair_material(out_dir, prefix, params["dark"], params["light"]))
    group = obj.vertex_groups.new(name="head")
    group.add(list(range(len(mesh.vertices))), 1.0, "REPLACE")
    obj.parent = rig
    obj.modifiers.new("armature", "ARMATURE").object = rig
    return obj
