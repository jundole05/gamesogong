"""Build the game NPC Doran (baker of Yeoulmok) on the adult male LODW v010 kit.

Run headless (the source assembly is opened, never saved over):
  blender -b --factory-startup --python tools/blender/make_npc_doran.py -- <out_dir>

Reused from LODW v010: rig and clips, hands, shoes, trousers, the exposed skin and
the work shirt (its texture recoloured to a warm russet, the front given a small
round belly). The head is reshaped with male_face toward a round, kind face (full
jaw kept, fuller cheeks, broad soft nose) and repainted with face_paint (ruddy
cheeks, soft arched brows, light age lines); the hair is grown with
hair_gen.make_short. New parts, all skinned to the common rig:
  - bib apron in light linen from mid-chest to below the knee, wrapping the hips,
    with a neck strap, a waist tie and bow at the back and a two-part front pocket
  - puffy pleated baker's cap tilted a little back
  - full drooping moustache in the hair material
Character front is +Y, left is +X (rig rest A-pose).
"""

import json
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import face_paint  # noqa: E402
import hair_gen  # noqa: E402
import make_game_props as v1  # noqa: E402
import make_npc_mira as base  # noqa: E402
import male_face  # noqa: E402
import npc_gear  # noqa: E402

VERSION = "v001"
ROOT = base.ROOT
base.SRC = ROOT + "Resources/Characters/Human/GameLODW_v010/Examples/hum_adult_lodw_worn_sword_v010.blend"
base.RIG = "rig_hum_adult_common_v001"
base.P = "hum_adult_{}_lodw_v010"
base.KS = 1.0
base.NAME = NAME = "hum_npc_doran_{}_" + VERSION
base.VERSION = VERSION
base.PREFIX = PREFIX = "npc_doran"
face_paint.IRIS_BY_SIZE = True

# Colours from the 2D appearance (TutorialVisuals.h): cloth 0x965e46, hair 0x614739, accent 0xe3cda0.
SHIRT = "#9a5c42"
LINEN = ("#cdbf9f", "#ece2c8")
CAP = ("#ddd5c4", "#f6f1e6")
TIE = "#7a5436"
SHAPE = dict(lower=0.02, chin=0.0, taper=0.0, cheek=0.07, face=-0.025, eyes=0.12, nose_x=-0.2,
             nose_y=-0.1, crown=0.22, brow=0.0, size=0.0, tuck=0.0)
FACE = dict(skin="#e2b294", blush="#d77a66", blush_amount=0.38, lips="#b0665a", brow="#4e3526",
            iris="#7b5232", age=0.5, keep_shading=0.3, brow_weight=1.2, brow_arch=0.9,
            liner=0.3, lashes=False, lip_strength=0.65, stubble=0.25, stubble_colour="#5a4232")
HAIR = dict(dark="#3a281d", light="#7a5741", front=0.05, side=0.02, back=-0.08, crown=0.01,
            fringe=0.006, whorl=(0.0, -0.3, 1.0), volume=0.004, tufts=0.0)
BELLY = 0.03  # forward push of the shirt front at the belly (m)
APRON_TOP, APRON_WAIST, APRON_HEM = 1.33, 1.0, 0.5


def part_object(o, name):
    o.name = o.data.name = NAME.format(name)
    o["grain"] = ""
    v1.world_uv(o)
    return o


def join(objects):
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.object.join()
    return bpy.context.view_layer.objects.active


def triangulate(obj):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()
    for p in obj.data.polygons:
        p.use_smooth = True


def bump(x, centre, width):
    return math.exp(-((x - centre) / width) ** 2)


def recolour_shirt(top, out_dir):
    """Keep the shirt's painted folds and seams, move its colour to SHIRT."""
    mat = top.data.materials[0].copy()
    mat.name = PREFIX + "_shirt_" + VERSION
    node = next(n for n in mat.node_tree.nodes if n.type == "TEX_IMAGE" and "basecolor" in n.image.name)
    src = node.image
    w, h = src.size
    px = np.array(src.pixels[:], dtype=np.float32).reshape(h, w, 4)
    lum = px[..., :3] @ np.array([0.3, 0.55, 0.15], dtype=np.float32)
    lum = lum / max(float(np.median(lum)), 1e-3)
    target = np.array(face_paint.srgb(SHIRT), dtype=np.float32)
    px[..., :3] = np.clip(target * lum[..., None] ** 0.8, 0, 1)
    img = bpy.data.images.new(mat.name + "_basecolor", w, h, alpha=True)
    img.colorspace_settings.name = src.colorspace_settings.name
    img.pixels[:] = px.ravel()
    img.filepath_raw = os.path.join(out_dir, "Textures", img.name + ".png")
    os.makedirs(os.path.dirname(img.filepath_raw), exist_ok=True)
    img.file_format = "PNG"
    img.save()
    img.pack()
    node.image = img
    top.data.materials[0] = mat


def round_belly(top):
    """Push the shirt front out into a small round belly; the sides follow a little."""
    for v in top.data.vertices:
        p = v.co
        if abs(p.x) > 0.3:  # sleeves
            continue
        k = bump(p.z, 1.1, 0.1) * base.smooth((p.y + 0.02) / 0.1)
        k *= max(0.0, 1 - (p.x / 0.2) ** 2)
        p.y += BELLY * k
        p.x *= 1 + 0.06 * bump(p.z, 1.08, 0.1) * base.smooth((p.y + 0.06) / 0.12)
    top.data.update()


def apron_point_grid(pts, cols=16, rows=24):
    """Rows from the bib top down to the hem; each row an arc over the front.
    Above the waist the apron lies on the shirt; below, each column hangs straight
    down from the waist (it bridges the legs), widening a little toward the hem and
    only pushed out where the body would come through."""
    grid = []
    hang = None
    for r in range(rows + 1):
        t = r / rows
        z = APRON_TOP + (APRON_HEM - APRON_TOP) * t
        lower = base.smooth((APRON_WAIST + 0.1 - z) / 0.08)  # 0 on the bib, 1 below the waist
        half = 0.095 + 0.015 * base.smooth((APRON_TOP - z) / 0.3)
        half = half * (1 - lower) + 0.165 * lower
        prof = base.horizontal_profile(pts, z, 0.02, sectors=48)
        row = []
        for c in range(cols + 1):
            if hang is not None and z < APRON_WAIST:
                hx, hy, hz = hang[c]
                drop = hz - z
                p = Vector((hx * (1 + 0.1 * drop), hy - 0.01 * drop, z))
                a = math.atan2(p.y, p.x)
                need = base.sample(prof, a) + 0.022
                if p.xy.length < need:
                    p.xy = p.xy.normalized() * need
                row.append(p)
                continue
            u = c / cols * 2 - 1
            r0 = base.sample(prof, math.pi / 2) + 0.014
            a = math.pi / 2 - u * half / r0
            rad = base.sample(prof, a) + 0.014
            row.append(Vector((math.cos(a) * rad, math.sin(a) * rad, z)))
        if hang is None and z < APRON_WAIST + 0.02:
            hang = [p.copy() for p in row]
        grid.append(row)
    return grid


def build_apron(rig, top, bottom, linen):
    pts = [v.co.copy() for o in (top, bottom) for v in o.data.vertices if abs(v.co.x) < 0.3]
    grid = apron_point_grid(pts)
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    verts = [[bm.verts.new(p) for p in row] for row in grid]
    rows, cols = len(grid) - 1, len(grid[0]) - 1
    for r in range(rows):
        for c in range(cols):
            f = bm.faces.new([verts[r][c], verts[r + 1][c], verts[r + 1][c + 1], verts[r][c + 1]])
            for loop, (i, j) in zip(f.loops, ((c, r), (c, r + 1), (c + 1, r + 1), (c + 1, r))):
                loop[uv].uv = (i / cols, 1 - j / rows * 2)
    bm.normal_update()
    for f in bm.faces:
        n = f.calc_center_median()
        if f.normal.dot(Vector((n.x, n.y, 0))) < 0:
            f.normal_flip()
    mesh = bpy.data.meshes.new("apron")
    bm.to_mesh(mesh)
    bm.free()
    apron = bpy.data.objects.new("apron", mesh)
    bpy.context.scene.collection.objects.link(apron)
    apron.data.materials.append(linen)
    sol = apron.modifiers.new("solidify", "SOLIDIFY")
    sol.thickness = 0.004
    sol.offset = -1.0
    sol.use_rim = True
    bpy.context.view_layer.objects.active = apron
    bpy.ops.object.modifier_apply(modifier=sol.name)
    part_object(apron, "apron")
    upper = npc_gear.follow_weights(apron, top, base.DEFORM, {"spine_01", "spine_02", "chest", "pelvis"})
    weights = []
    for v, wu in zip(apron.data.vertices, upper):
        t = base.smooth((APRON_WAIST + 0.04 - v.co.z) / 0.12)  # 0 on the bib, 1 on the skirt part
        legs = base.smooth((0.97 - v.co.z) / 0.3)
        left = base.smooth((v.co.x + 0.035) / 0.07)
        w = {k: x * (1 - t) / (sum(wu.values()) or 1) for k, x in wu.items()}
        w["pelvis"] = w.get("pelvis", 0) + t * (1 - legs)
        w["thigh.L"] = t * legs * left
        w["thigh.R"] = t * legs * (1 - left)
        weights.append(w)
    base.rig_mesh(apron, rig, weights)
    return apron


def surface_patch(name, bvh, xs, zs, lift, material, cols=8, rows=5, depth=0.003):
    """Thin plate following a front-facing surface over x and z ranges."""
    bm = bmesh.new()
    grid = []
    for r in range(rows + 1):
        z = zs[1] + (zs[0] - zs[1]) * r / rows
        row = []
        for c in range(cols + 1):
            x = xs[0] + (xs[1] - xs[0]) * c / cols
            hit, n, _, _ = bvh.ray_cast(Vector((x, 1.0, z)), Vector((0, -1, 0)))
            row.append(bm.verts.new(hit + n * lift))
        grid.append(row)
    for r in range(rows):
        for c in range(cols):
            f = bm.faces.new([grid[r][c], grid[r + 1][c], grid[r + 1][c + 1], grid[r][c + 1]])
            f.normal_update()
            if f.normal.y < 0:
                f.normal_flip()
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.data.materials.append(material)
    sol = obj.modifiers.new("solidify", "SOLIDIFY")
    sol.thickness = depth
    sol.offset = -1.0
    sol.use_rim = True
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=sol.name)
    obj["grain"] = ""
    v1.world_uv(obj)
    return obj


def path_ribbon(name, bvh, route, width, offset, material, samples=48):
    """Open ribbon along a Catmull-Rom curve through `route`, pressed onto `bvh`."""
    pts = [route[0]] + list(route) + [route[-1]]
    curve = []
    for i in range(1, len(pts) - 2):
        p0, p1, p2, p3 = pts[i - 1:i + 3]
        steps = max(2, samples // (len(route) - 1))
        for k in range(steps):
            t = k / steps
            curve.append(0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t
                                + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3))
    curve.append(route[-1])
    on = []
    for p in curve:  # cast in from outside (round the vertical axis) so it lands on the outer layer
        out = Vector((p.x, p.y + 0.005, 0)).normalized()
        hit, n, _, _ = bvh.ray_cast(p + out * 0.3, -out)
        if hit is None:
            hit, n, _, _ = bvh.find_nearest(p)
        on.append((hit + n * offset, n))
    for _ in range(2):
        inner = [((on[i - 1][0] + on[i][0] * 2 + on[i + 1][0]) / 4, on[i][1]) for i in range(1, len(on) - 1)]
        on = [on[0]] + inner + [on[-1]]
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    rows = []
    for i, (p, n) in enumerate(on):
        tangent = (on[min(i + 1, len(on) - 1)][0] - on[max(i - 1, 0)][0]).normalized()
        side = tangent.cross(n).normalized()
        rows.append((bm.verts.new(p - side * width / 2), bm.verts.new(p + side * width / 2)))
    for i in range(len(rows) - 1):
        a, b = rows[i]
        c, d = rows[i + 1]
        f = bm.faces.new([a, c, d, b])
        f.normal_update()
        if f.normal.dot(on[i][1]) < 0:
            f.normal_flip()
        for loop, (u, v) in zip(f.loops, ((0, i), (0, i + 1), (1, i + 1), (1, i))):
            loop[uv].uv = (u, v / len(rows) * 8)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.data.materials.append(material)
    sol = obj.modifiers.new("solidify", "SOLIDIFY")
    sol.thickness = 0.003
    sol.offset = -1.0
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=sol.name)
    return obj


def build_apron_gear(rig, apron, top, bottom, torso, linen, tie):
    """Front pocket (two pockets split by a seam), neck strap, waist tie and bow."""
    bvh = hair_gen.bvh_of([apron])
    k = base.KS  # heights below are for the male body
    pocket = surface_patch("pocket", bvh, (-0.11, 0.11), (0.74 * k, 0.86 * k), 0.003, linen, cols=10)
    hem = surface_patch("pocket_hem", bvh, (-0.112, 0.112), (0.85 * k, 0.865 * k), 0.0065, tie, cols=10, rows=1)
    seam = surface_patch("pocket_seam", bvh, (-0.004, 0.004), (0.745 * k, 0.85 * k), 0.0065, tie, cols=1, rows=4,
                         depth=0.002)
    pocket = part_object(join([pocket, hem, seam]), "pocket")
    base.rig_mesh(pocket, rig, npc_gear.follow_weights(pocket, apron, base.DEFORM, base.DEFORM))

    # Neck strap: from both bib corners up the chest and round the back of the neck.
    neck_bvh = hair_gen.bvh_of([top, torso])
    corners = [bvh.ray_cast(Vector((sd * 0.08, 1.0, APRON_TOP - 0.01)), Vector((0, -1, 0)))[0] for sd in (1, -1)]
    route = [corners[0], Vector((0.075, 0.07, 1.42 * k)), Vector((0.066, 0.0, 1.475 * k)),
             Vector((0.0, -0.065, 1.47 * k)), Vector((-0.066, 0.0, 1.475 * k)), Vector((-0.075, 0.07, 1.42 * k)),
             corners[1]]
    strap = path_ribbon("strap", neck_bvh, route, 0.022, 0.005, tie)
    strap = part_object(strap, "apron_strap")
    base.rig_mesh(strap, rig, npc_gear.follow_weights(strap, top, base.DEFORM,
                                                      {"chest", "neck", "clavicle.L", "clavicle.R", "spine_02"}))

    # Waist tie round the apron and shirt, with a bow and two tails at the back.
    waist_bvh = hair_gen.bvh_of([apron, top, bottom])
    z = APRON_WAIST + 0.02
    band, path = npc_gear.surface_ribbon("tie", waist_bvh, Vector((0, 0, z)), Vector((0, 0, 1)), 0.028, 0.004, tie)
    back_pt = min(path, key=lambda q: q[0].y)[0]
    out = Vector((0, -1, 0))
    parts = [band]
    for sd in (1, -1):
        loop = npc_gear.rounded_box("bow", tie, back_pt + out * 0.012 + Vector((sd * 0.032, 0, 0.004)),
                                    (sd * 0.95, 0, 0.3), (0, 0, 1), (0.05, 0.026, 0.012), 0.005)
        tail = npc_gear.rounded_box("tail", tie, back_pt + out * 0.01 + Vector((sd * 0.016, 0, -0.07)),
                                    (1, 0, sd * 0.15), (sd * 0.15, 0, 1), (0.022, 0.12, 0.004), 0.0015)
        parts += [loop, tail]
    knot = npc_gear.rounded_box("knot", tie, back_pt + out * 0.014, (1, 0, 0), (0, 0, 1), (0.022, 0.026, 0.014),
                                0.005)
    parts.append(knot)
    for p in parts:
        p["grain"] = ""
        v1.world_uv(p)
    band = part_object(join(parts), "apron_tie")
    base.rig_mesh(band, rig, [{"pelvis": 0.55, "spine_01": 0.45}] * len(band.data.vertices))
    return pocket, strap, band


def build_cap(rig, head, hair, cap_mat, centre, eye_z):
    """Puffy pleated baker's cap: a straight band over the hair, then a crown that
    swells out and closes in a low dome, leaning a little back."""
    pts = [v.co.copy() for o in (head, hair) for v in o.data.vertices]
    z_band = eye_z + 0.05
    prof = base.horizontal_profile(pts, z_band + 0.012, 0.03, sectors=48, centre=(centre.x, centre.y), floor=0.06)
    # (radius scale, height above the band bottom, backward lean) from the band to the top.
    shape = [(1.0, 0.0), (1.0, 0.034), (1.06, 0.042), (1.17, 0.056), (1.24, 0.074), (1.24, 0.09),
             (1.16, 0.105), (0.98, 0.116), (0.7, 0.123), (0.36, 0.127), (0.12, 0.128)]

    def point(a, t):
        f = t * (len(shape) - 1)
        i = min(int(f), len(shape) - 2)
        k = f - i
        s = shape[i][0] * (1 - k) + shape[i + 1][0] * k
        dz = shape[i][1] * (1 - k) + shape[i + 1][1] * k
        puff = base.smooth((dz - 0.036) / 0.02)
        s *= 1 + 0.035 * math.cos(a * 12) * puff * base.smooth((0.125 - dz) / 0.03)
        rad = (base.sample(prof, a) + 0.007) * s
        tilt = 0.014 * math.sin(a)  # front higher: the cap sits back on the head
        lean = -0.016 * dz / 0.128
        return Vector((centre.x + math.cos(a) * rad, centre.y + lean + math.sin(a) * rad,
                       z_band + tilt + dz + 0.004 * math.cos(a)))

    cap = base.lofted_tube("cap", 36, 14, lambda a, t: point(a, 1 - t))
    bm = bmesh.new()
    bm.from_mesh(cap.data)
    top_edges = [e for e in bm.edges if e.is_boundary and min(v.co.z for v in e.verts) > z_band + 0.1]
    bmesh.ops.holes_fill(bm, edges=top_edges, sides=0)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(cap.data)
    bm.free()
    cap.data.materials.append(cap_mat)
    band = base.lofted_tube("cap_band", 36, 1, lambda a, t: point(a, 0.1 * (1 - t))
                            + Vector((math.cos(a), math.sin(a), 0)) * 0.0025)
    band.data.materials.append(cap_mat)
    for p in (cap, band):
        p["grain"] = ""
        v1.world_uv(p)
    cap = part_object(join([cap, band]), "cap")
    base.rig_mesh(cap, rig, [{"head": 1.0}] * len(cap.data.vertices))
    return cap


def build_moustache(rig, head, eye_z, hair_mat):
    """Full moustache that droops to the mouth corners, split a little at the philtrum."""
    bvh = hair_gen.bvh_of([head])
    zc = eye_z - 0.047
    span, rows, ring = 0.036, 24, 8
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    rings = []
    for r in range(rows + 1):
        s = r / rows * 2 - 1  # -1 right tip .. +1 left tip
        x = s * span
        z = zc - 0.008 * s * s + 0.007 * base.smooth((abs(s) - 0.6) / 0.4)
        hit, n, _, _ = bvh.ray_cast(Vector((x, 1.0, z)), Vector((0, -1, 0)))
        n = Vector((n.x * 0.7, n.y, 0)).normalized()
        body = math.sqrt(max(0.0, 1 - s * s)) ** 0.7
        thick = 0.0016 + 0.0052 * body
        tall = (0.0018 + 0.0058 * body) * (1 - 0.3 * bump(s, 0, 0.08))
        mid = hit + n * (thick * 0.85)
        side = Vector((0, 0, 1)).cross(n).normalized()
        up = n.cross(side).normalized()
        rings.append([bm.verts.new(mid + n * math.cos(k / ring * math.tau) * thick
                                   + up * math.sin(k / ring * math.tau) * tall) for k in range(ring)])
    for r in range(rows):
        for k in range(ring):
            f = bm.faces.new([rings[r][k], rings[r][(k + 1) % ring], rings[r + 1][(k + 1) % ring], rings[r + 1][k]])
            for loop, (i, j) in zip(f.loops, ((k, r), (k + 1, r), (k + 1, r + 1), (k, r + 1))):
                loop[uv].uv = (i / ring * 0.3, j / rows * 0.6)
    for rr in (rings[0], rings[-1]):
        bm.faces.new(rr if rr is rings[-1] else list(reversed(rr)))
    bm.normal_update()
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new("moustache")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("moustache", mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.data.materials.append(hair_mat)
    base.rig_mesh(obj, rig, [{"head": 1.0}] * len(obj.data.vertices))
    return obj


def main():
    out_dir = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
    bpy.ops.wm.open_mainfile(filepath=base.SRC)
    rig = bpy.data.objects[base.RIG]
    base.DEFORM = {b.name for b in rig.data.bones if b.use_deform}
    rig.animation_data.action = None
    for pb in rig.pose.bones:
        pb.matrix_basis.identity()
    obj = {k: bpy.data.objects[base.P.format(k)] for k in (
        "head_resident_calm", "hair_low_tied", "torso", "arm_L", "arm_R", "leg_L", "leg_R",
        "hand_L", "hand_R", "shoe_L", "shoe_R", "bottom", "top_work")}

    linen = base.cloth_material("linen", *LINEN, out_dir, 31)
    cap_mat = base.cloth_material("cap", *CAP, out_dir, 32, world_size=0.3)
    tie = v1.constant_material(PREFIX + "_tie_" + VERSION, TIE, 0.75)

    top = obj["top_work"]
    recolour_shirt(top, out_dir)
    round_belly(top)
    apron = build_apron(rig, top, obj["bottom"], linen)
    pocket, strap, waist_tie = build_apron_gear(rig, apron, top, obj["bottom"], obj["torso"], linen, tie)

    head = obj["head_resident_calm"]
    male_face.apply(head, SHAPE)
    centre, eye_z, _ = hair_gen.head_frame(head)
    hair = hair_gen.make_short(head, rig, out_dir, PREFIX + "_" + VERSION, HAIR)
    moustache = build_moustache(rig, head, eye_z, hair.data.materials[0])
    cap = build_cap(rig, head, hair, cap_mat, centre, eye_z)
    hair = join([hair, moustache])
    hair.name = hair.data.name = NAME.format("hair_short")
    face_paint.enlarge_iris(head, 1.45)
    face_paint.make_eye_material(head, out_dir, PREFIX + "_" + VERSION, FACE)
    skin_mat, face_info = face_paint.paint_head(head, out_dir, PREFIX + "_" + VERSION, FACE)
    for key in ("head_resident_calm", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R"):
        obj[key].data.materials[0] = skin_mat

    # Trousers above the shirt hem (0.943) never show: keep a 5 cm overlap for bending.
    base.delete_faces(obj["bottom"], lambda vs: all(v.z > 0.995 for v in vs))
    for key in ("hair_low_tied",):
        bpy.data.objects.remove(obj.pop(key), do_unlink=True)
    for o in list(bpy.data.objects):
        if o.name.startswith("prop_sword"):
            bpy.data.objects.remove(o, do_unlink=True)
    renames = {"head_resident_calm": "head", "torso": "torso", "arm_L": "arm_L", "arm_R": "arm_R",
               "leg_L": "leg_L", "leg_R": "leg_R", "hand_L": "hand_L", "hand_R": "hand_R",
               "shoe_L": "shoe_L", "shoe_R": "shoe_R", "bottom": "trousers", "top_work": "shirt"}
    for key, new in renames.items():
        obj[key].name = obj[key].data.name = NAME.format(new)
    for o in (apron, pocket, strap, waist_tie, cap, hair):
        triangulate(o)

    parts = {o.name: o for o in bpy.data.objects if o.type == "MESH"}
    stats = {}
    for name, o in sorted(parts.items()):
        deps = bpy.context.evaluated_depsgraph_get()
        ev = o.evaluated_get(deps)
        mesh = ev.to_mesh()
        mesh.calc_loop_triangles()
        stats[name] = {"triangles": len(mesh.loop_triangles), "materials": [m.name for m in o.data.materials]}
        ev.to_mesh_clear()
    os.makedirs(os.path.join(out_dir, "Parts"), exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", "hum_npc_doran_" + VERSION + ".blend"),
                                compress=True)

    # Game GLB: one mesh per texture set.
    sets = {
        "skin": ["head", "torso", "arm_L", "arm_R", "leg_L", "leg_R", "hand_L", "hand_R"],
        "hair": ["hair_short"],
        "shirt": ["shirt"],
        "apron": ["apron", "pocket", "apron_strap", "apron_tie", "cap"],
        "trousers": ["trousers"], "shoe_L": ["shoe_L"], "shoe_R": ["shoe_R"],
    }
    exported = []
    for set_name, keys in sets.items():
        copies = []
        for key in keys:
            src = bpy.data.objects[NAME.format(key)]
            c = src.copy()
            c.data = src.data.copy()
            bpy.context.scene.collection.objects.link(c)
            bpy.context.view_layer.objects.active = c
            for mod in list(c.modifiers):
                if mod.type == "MASK":
                    bpy.ops.object.modifier_apply(modifier=mod.name)
            copies.append(c)
        merged = join(copies) if len(copies) > 1 else copies[0]
        merged.name = merged.data.name = "hum_npc_doran_" + set_name + "_game_" + VERSION
        exported.append(merged)
    if "qc_idle_free_arm_relaxed_v004" in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions["qc_idle_free_arm_relaxed_v004"])
    for o in bpy.context.selected_objects:
        o.select_set(False)
    rig.select_set(True)
    for o in exported:
        o.select_set(True)
    glb = os.path.join(out_dir, "Exports", "hum_npc_doran_" + VERSION + ".glb")
    os.makedirs(os.path.dirname(glb), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=False,
                              export_skins=True, export_tangents=True, export_animations=True,
                              export_animation_mode="ACTIONS", export_yup=True)
    total = sum(s["triangles"] for s in stats.values())
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", "doran_parts_" + VERSION + ".json"), "w",
              encoding="utf-8") as f:
        json.dump({"total_triangles": total, "parts": stats, "texture_sets": sets, "face": face_info,
                   "clips": sorted(a.name for a in bpy.data.actions)}, f, ensure_ascii=False, indent=2)
    print("DORAN_DONE", total, flush=True)


if __name__ == "__main__":
    main()
