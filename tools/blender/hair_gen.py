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


def scalp_layer(head, params):
    """Head faces above the hairline, lifted off the scalp, smoothed, with the
    hairline laid back on the scalp. Returns (bm, centre, eye_z, top)."""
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
    return bm, centre, eye_z, top


def scalp_uv(bm, centre, axis, repeats=6):
    """UVs on the scalp layer: azimuth around `axis` (U) and angle from it (V),
    so the strand texture flows away from where the axis meets the head."""
    e1 = axis.orthogonal().normalized()
    e2 = axis.cross(e1).normalized()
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
    return uv, e1, e2


def finish_hair(bm, rig, out_dir, prefix, params, weights=None, recalc=True):
    """Mesh object from `bm`, hair material, skinned to the head (or to `weights`:
    one {bone: w} per vertex)."""
    if recalc:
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
    if weights is None:
        group = obj.vertex_groups.new(name="head")
        group.add(list(range(len(mesh.vertices))), 1.0, "REPLACE")
    else:
        groups = {}
        for i, wmap in enumerate(weights):
            total = sum(wmap.values()) or 1.0
            for bone, w in wmap.items():
                if w > 1e-4:
                    if bone not in groups:
                        groups[bone] = obj.vertex_groups.new(name=bone)
                    groups[bone].add([i], w / total, "REPLACE")
    obj.parent = rig
    obj.modifiers.new("armature", "ARMATURE").object = rig
    return obj


def make_updo(head, rig, out_dir, prefix, params):
    """params: dark, light (hex), front, side, back (hairline heights above the eyes, m),
    bun_dir (x, y, z), bun_size (m), crown (extra lift on the crown, m)."""
    bm, centre, eye_z, top = scalp_layer(head, params)
    # UVs: azimuth around the bun axis (U) and angle from the bun (V).
    axis = Vector(params["bun_dir"]).normalized()
    uv, e1, e2 = scalp_uv(bm, centre, axis)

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
    return finish_hair(bm, rig, out_dir, prefix, params)


def bvh_of(objects):
    """One BVH over the evaluated (rest pose) meshes of `objects`, in world space."""
    deps = bpy.context.evaluated_depsgraph_get()
    verts, polys = [], []
    for o in objects:
        ev = o.evaluated_get(deps)
        mesh = ev.to_mesh()
        base = len(verts)
        verts += [o.matrix_world @ v.co for v in mesh.vertices]
        polys += [[base + i for i in p.vertices] for p in mesh.polygons]
        ev.to_mesh_clear()
    return BVHTree.FromPolygons(verts, polys)


def layer_radius(bm, centre, z, angle, band=0.012):
    """Outer horizontal radius of the scalp layer near height z, toward `angle`."""
    best, best_d = 0.0, 1e9
    for v in bm.verts:
        if abs(v.co.z - z) > band:
            continue
        a = math.atan2(v.co.y - centre.y, v.co.x - centre.x)
        d = abs((a - angle + math.pi) % math.tau - math.pi)
        if d < 0.25:
            best = max(best, math.hypot(v.co.x - centre.x, v.co.y - centre.y))
        best_d = min(best_d, d)
    return best or 0.08


def hair_panel(layer, centre, z_top, angles, cols, rows, length, target, clumps, body_bvh, head_bvh):
    """A thick sheet of hair hanging from the scalp layer at height z_top.
    angles(s) -> azimuth of column s (0..1) on the head; target(s, z, top) -> where
    the strands of column s sit at height z once they have fallen (x, y);
    length(s) -> drop below z_top. Returns a mesh (UVs along the strands)."""
    tops = []
    for c in range(cols + 1):
        ang = angles(c / cols)
        r = layer_radius(layer, centre, z_top, ang) - 0.006
        tops.append(Vector((centre.x + math.cos(ang) * r, centre.y + math.sin(ang) * r, z_top)))

    grid = []
    for r_ in range(rows + 1):
        t = r_ / rows
        row = []
        for c in range(cols + 1):
            s = c / cols
            tip = 1 - abs((s * clumps) % 1 - 0.5) * 2  # each bundle of strands ends in a tip
            z = z_top - (length(s) + 0.045 * tip) * t
            top_ = tops[c]
            tx, ty = target(s, z, top_)
            w = smooth(t * 1.6)
            p = Vector((top_.x * (1 - w) + tx * w, top_.y * (1 - w) + ty * w, z))
            out = Vector((p.x - centre.x, p.y - centre.y, 0))
            if out.length > 1e-6:  # a little volume below the crown
                p += out.normalized() * 0.006 * math.sin(math.pi * min(t / 0.6, 1.0))
            row.append(p)
        grid.append(row)

    def push(p):
        hit, normal, _, _ = body_bvh.find_nearest(p)
        if hit is not None and (p - hit).dot(normal) < 0.016:
            p = hit + normal * 0.016
        hit, normal, _, _ = head_bvh.find_nearest(p)
        if hit is not None and (p - hit).dot(normal) < 0.007:
            p = hit + normal * 0.007
        return p

    for it in range(5):
        for r_ in range(1, rows + 1):
            for c in range(cols + 1):
                grid[r_][c] = push(grid[r_][c])
        if it == 4:
            break
        new = [row[:] for row in grid]
        for r_ in range(1, rows):
            for c in range(cols + 1):
                left, right = grid[r_][max(c - 1, 0)], grid[r_][min(c + 1, cols)]
                q = (grid[r_ - 1][c] + grid[r_ + 1][c] + left + right) / 4
                new[r_][c] = grid[r_][c] * 0.5 + q * 0.5
        grid = new

    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    verts = [[bm.verts.new(p) for p in row] for row in grid]
    where = {v: (r_, c) for r_, row in enumerate(verts) for c, v in enumerate(row)}
    for r_ in range(rows):
        for c in range(cols):
            f = bm.faces.new([verts[r_][c], verts[r_ + 1][c], verts[r_ + 1][c + 1], verts[r_][c + 1]])
            f.normal_update()
            mid = f.calc_center_median()
            if (mid - Vector((centre.x, centre.y, mid.z))).dot(f.normal) < 0:
                f.normal_flip()
            for loop in f.loops:
                vi, ci = where[loop.vert]
                loop[uv].uv = (ci / 6, 1.6 + vi / rows * length(0.5) / 0.12)
    mesh = bpy.data.meshes.new("panel")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("panel", mesh)
    bpy.context.scene.collection.objects.link(obj)
    sol = obj.modifiers.new("solidify", "SOLIDIFY")
    sol.thickness = 0.011
    sol.offset = -1.0
    sol.use_rim = True
    solid = bpy.data.meshes.new_from_object(obj.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(obj, do_unlink=True)
    return solid


def make_long(head, rig, out_dir, prefix, params, body):
    """Long straight hair: the scalp layer with strands falling from the crown, a
    thick back panel falling from behind the ears down the upper back, and a lock
    on each side of the face down to the collarbones. `body` objects (skin and
    clothing) are kept clear of the hair.
    params: dark, light, front, side, back, crown (as make_updo), length (back
    panel drop below its top, m), width (half width of the panel on the back, m),
    locks (drop of the face locks, m), part (x of the parting, m), top (panel top
    above the eyes, m; above the ears), clumps (strand bundles across the back)."""
    layer, centre, eye_z, top = scalp_layer(head, params)
    part = params.get("part", 0.0)
    scalp_uv(layer, centre, Vector((part * 6, 0.12, 1.0)).normalized())
    body_bvh = bvh_of(body)
    head_bvh = bvh_of([head])
    z_top = eye_z + params.get("top", 0.04)
    length = params["length"]
    width = params.get("width", 0.12)

    def back_y(x, z):
        hit = body_bvh.ray_cast(Vector((x, -1.0, z)), Vector((0, 1, 0)))[0]
        return hit.y if hit is not None else centre.y - 0.1

    a0, a1 = math.radians(10), math.radians(-190)  # just behind the left ear, round the back
    panels = [hair_panel(
        layer, centre, z_top, lambda s: a0 + (a1 - a0) * s, 20, 14,
        lambda s: length + 0.03 * math.sin(math.pi * s),
        lambda s, z, top_: (width - 2 * width * s, back_y(width - 2 * width * s, z) - 0.016),
        params.get("clumps", 6), body_bvh, head_bvh)]
    lock = params.get("locks", 0.0)
    for side in ((1, -1) if lock > 0 else ()):  # +X is the character's left
        mid = math.radians(90 - side * 52)
        panels.append(hair_panel(
            layer, centre, eye_z + 0.03, lambda s, m=mid, k=side: m - k * math.radians(16) * (s - 0.5) * 2, 3, 9,
            lambda s: lock, lambda s, z, top_, k=side: (top_.x + k * 0.01, top_.y - 0.012),
            1, body_bvh, head_bvh))

    n_scalp = len(layer.verts)
    for mesh in panels:
        layer.from_mesh(mesh)
    layer.verts.ensure_lookup_table()
    weights = []
    for i, v in enumerate(layer.verts):
        if i < n_scalp:
            weights.append({"head": 1.0})
            continue
        t = max(0.0, (z_top - v.co.z) / length)
        wh = 1.0 - smooth((t - 0.05) / 0.5)
        wc = smooth((t - 0.35) / 0.6)
        weights.append({"head": wh, "neck": max(0.0, 1.0 - wh - wc), "chest": wc})
    return finish_hair(layer, rig, out_dir, prefix, params, weights, recalc=False)


def make_short(head, rig, out_dir, prefix, params):
    """Short hair: the scalp layer with strands combed from the crown whorl, and a
    thick front edge (the hairline is extruded off the scalp) so it reads as hair,
    not paint. params: dark, light, front, side, back, crown (as make_updo),
    fringe (thickness of the front edge, m), whorl (x, y, z direction of the crown whorl),
    volume (extra lift on the top and front, m), tufts (spacing of the fringe points, m)."""
    layer, centre, eye_z, top = scalp_layer(head, params)
    volume = params.get("volume", 0.0)
    for v in layer.verts:
        if not v.is_boundary:
            fwd = min(max((v.co.y - centre.y) / 0.08, 0.0), 1.0)
            v.co += v.normal * volume * smooth((v.co.z - (eye_z + 0.035)) / 0.045) * (0.6 + 0.4 * fwd)
    uv, _, _ = scalp_uv(layer, centre, Vector(params.get("whorl", (0.0, -0.35, 1.0))).normalized())
    fringe = params.get("fringe", 0.008)
    front = [e for e in layer.edges if e.is_boundary
             and all(v.co.y - centre.y > 0.0 and v.co.z > eye_z for v in e.verts)]
    if front and fringe > 0:
        old = {v for e in front for v in e.verts}
        normals = {v: v.normal.copy() for v in old}
        geom = bmesh.ops.extrude_edge_only(layer, edges=front)["geom"]
        new = [g for g in geom if isinstance(g, bmesh.types.BMVert)]
        # The extruded copy stays on the scalp; the original hairline lifts and tips forward.
        spacing = params.get("tufts", 0.0)
        for v in old:
            v.co += normals[v] * fringe + Vector((0, 0.002, -0.002))
        if spacing > 0:  # the fringe ends in points; the wall below follows them
            pair = {}
            for e in layer.edges:
                a, b = e.verts
                if (a in old) != (b in old) and (a in new or b in new):
                    pair[a if a in old else b] = b if a in old else a
            for v in old:
                tip = max(0.0, math.cos(v.co.x / spacing * math.tau + 0.7)) ** 1.5
                drop = Vector((0, 0.002, -0.008)) * tip
                v.co += drop
                if v in pair:
                    pair[v].co += drop * 0.8
        for f in [g for g in geom if isinstance(g, bmesh.types.BMFace)]:
            for loop in f.loops:
                loop[uv].uv = (loop[uv].uv[0], loop[uv].uv[1] + 0.05)
        inner = [v for v in layer.verts if v not in old and v not in new and not v.is_boundary
                 and any(n in old for e in v.link_edges for n in e.verts)]
        for v in inner:  # blend the lift a row inward so the edge is a soft roll
            v.co += v.normal * fringe * 0.5
    return finish_hair(layer, rig, out_dir, prefix, params, recalc=False)
