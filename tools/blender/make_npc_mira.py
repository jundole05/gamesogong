"""Build the game NPC Mira (village chief of Yeoulmok) on the adult LODW v010 kit.

Run headless (the source assembly is opened, never saved over):
  blender -b --factory-startup --python tools/blender/make_npc_mira.py -- <out_dir>

Reused from GameLODW_v010: rig and clips, calm resident head, hands, shoes,
the base trousers (only below the robe hem) and the exposed body skin.
New parts, all skinned to the common rig:
  - robe: a fitted bodice and long sleeves grown from the body surface
    (offset along the normals, flared cuffs), plus a skirt lofted from the
    hip outline down to mid-calf, weighted from the pelvis into the thighs;
    gold hem band and two front trim lines.
  - cloak: shoulder mantle all round, long at the back, clasped by a gold
    brooch on the chest.
  - hair: the low tied hair with its tail removed and a bun on top, recoloured
    silver.
Body skin hidden by the robe is deleted (not masked) so the game mesh only
carries what can be seen. Character front is +Y, left is +X (rig rest A-pose).
"""

import json
import math
import os
import random
import sys

import bmesh
import bpy
import mathutils
import numpy as np
from mathutils import Vector
from mathutils.kdtree import KDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game_materials as gm  # noqa: E402
import make_game_props as v1  # noqa: E402

ROOT = "C:/GitGit/gamesogong/"
SRC = ROOT + "Resources/Characters/Human/GameLODW_v010/Examples/hum_adult_lodw_worn_sword_v010.blend"
RIG = "rig_hum_adult_common_v001"
P = "hum_adult_{}_lodw_v010"
NAME = "hum_npc_mira_{}_v001"
VERSION = "v001"

# Colours from the 2D appearance (TutorialVisuals.h): cloth 0x675981, hair 0xb5aaa0, accent 0xe8c585.
ROBE = ("#4e4363", "#76688f")
CLOAK = ("#3a2f4d", "#5a4a73")
HAIR_TINT = (0xB5 / 255, 0xAA / 255, 0xA0 / 255)
WAIST_Z, COLLAR_Z, HEM_Z = 0.90, 1.455, 0.33
SKIRT_TOP = 1.0
DEFORM = None  # filled with the rig's deform bone names


# ---------------------------------------------------------------- materials

def cloth_material(key, dark, light, out_dir, seed, world_size=0.5, px=512):
    base, normal, mr = gm.wool(px, np.random.default_rng(seed), dark, light)
    prefix = "npc_mira_" + key + "_" + VERSION
    imgs = (
        v1.image_from_array(prefix + "_basecolor", base, "sRGB", out_dir),
        v1.image_from_array(prefix + "_normal", normal, "Non-Color", out_dir),
        v1.image_from_array(prefix + "_metallic_roughness", mr, "Non-Color", out_dir),
    )
    mat = bpy.data.materials.new("npc_mira_" + key + "_" + VERSION)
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
    mat["world_size_m"] = world_size
    return mat


def silver_hair(hair_obj, out_dir):
    """Copy the hair material with its base colour recoloured silver-grey."""
    mat = hair_obj.data.materials[0].copy()
    mat.name = "npc_mira_hair_silver_" + VERSION
    node = next(n for n in mat.node_tree.nodes if n.type == "TEX_IMAGE"
                and any(l.to_socket.name == "Base Color" for l in n.outputs["Color"].links))
    src = node.image
    w, h = src.size
    px = np.array(src.pixels[:], dtype=np.float32).reshape(h, w, 4)
    lum = px[..., :3] @ np.array([0.299, 0.587, 0.114], dtype=np.float32)
    lo, hi = np.percentile(lum, 5), np.percentile(lum, 95)
    t = np.clip((lum - lo) / max(hi - lo, 1e-4), 0, 1)
    tint = np.array(HAIR_TINT, dtype=np.float32)
    rgb = tint[None, None, :] * (0.55 + 0.6 * t[..., None])
    px[..., :3] = np.clip(rgb, 0, 1)
    img = bpy.data.images.new("npc_mira_hair_silver_" + VERSION + "_basecolor", w, h, alpha=True)
    img.colorspace_settings.name = "sRGB"
    img.pixels[:] = px.ravel()
    img.filepath_raw = os.path.join(out_dir, "Textures", img.name + ".png")
    img.file_format = "PNG"
    img.save()
    img.pack()
    node.image = img
    hair_obj.data.materials[0] = mat


# ---------------------------------------------------------------- mesh helpers

def copy_object(src, name):
    obj = src.copy()
    obj.data = src.data.copy()
    obj.name = obj.data.name = name
    bpy.context.scene.collection.objects.link(obj)
    return obj


def delete_faces(obj, drop):
    """drop(list of vertex coordinates) -> True to delete that face."""
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    faces = [f for f in bm.faces if drop([v.co for v in f.verts])]
    bmesh.ops.delete(bm, geom=faces, context="FACES")
    loose = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=loose, context="VERTS")
    bm.to_mesh(obj.data)
    bm.free()


def keep_bone_groups(obj):
    for g in list(obj.vertex_groups):
        if g.name not in DEFORM:
            obj.vertex_groups.remove(g)


def rig_mesh(obj, rig, weights):
    """weights: list per vertex of {bone: w}."""
    for g in list(obj.vertex_groups):
        obj.vertex_groups.remove(g)
    groups = {}
    for i, wmap in enumerate(weights):
        total = sum(wmap.values()) or 1.0
        for bone, w in wmap.items():
            if w <= 1e-4:
                continue
            if bone not in groups:
                groups[bone] = obj.vertex_groups.new(name=bone)
            groups[bone].add([i], w / total, "REPLACE")
    obj.parent = rig
    mod = obj.modifiers.new("armature", "ARMATURE")
    mod.object = rig


def vertex_weights(obj, v):
    names = {g.index: g.name for g in obj.vertex_groups}
    return {names[g.group]: g.weight for g in v.groups if names.get(g.group) in DEFORM and g.weight > 0}


def smooth(t):
    t = min(max(t, 0.0), 1.0)
    return t * t * (3 - 2 * t)


def finish(obj, material, smooth_angle=60):
    obj.data.materials.clear()
    obj.data.materials.append(material)
    for layer in list(obj.data.uv_layers):
        obj.data.uv_layers.remove(layer)
    obj["grain"] = ""
    v1.world_uv(obj)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()
    for p in obj.data.polygons:
        p.use_smooth = True


def horizontal_profile(points, z, band, sectors=32, centre=(0.0, 0.0), floor=0.05):
    """Max horizontal radius of `points` per angle sector within z +/- band, smoothed."""
    radii = np.zeros(sectors)
    cx, cy = centre
    for p in points:
        if abs(p.z - z) > band:
            continue
        a = math.atan2(p.y - cy, p.x - cx) % math.tau
        s = int(a / math.tau * sectors) % sectors
        radii[s] = max(radii[s], math.hypot(p.x - cx, p.y - cy))
    for _ in range(64):  # fill empty sectors from neighbours
        empty = radii < 1e-6
        if not empty.any():
            break
        radii[empty] = np.maximum(np.roll(radii, 1), np.roll(radii, -1))[empty]
    radii = np.maximum(radii, floor)
    for _ in range(2):
        radii = (np.roll(radii, 1) + radii * 2 + np.roll(radii, -1)) / 4
    return radii


def sample(radii, angle):
    n = len(radii)
    f = (angle % math.tau) / math.tau * n - 0.5
    i = math.floor(f)
    t = f - i
    return radii[i % n] * (1 - t) + radii[(i + 1) % n] * t


def lofted_tube(name, columns, rows, point):
    """Open tube; point(column_angle, row_t) -> Vector. Row 0 is the top."""
    bm = bmesh.new()
    grid = []
    for r in range(rows + 1):
        t = r / rows
        grid.append([bm.verts.new(point(c / columns * math.tau, t)) for c in range(columns)])
    for r in range(rows):
        for c in range(columns):
            d = (c + 1) % columns
            bm.faces.new([grid[r][c], grid[r + 1][c], grid[r + 1][d], grid[r][d]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    return obj


# ---------------------------------------------------------------- parts

def wrist_axis(rig, side):
    bones = rig.data.bones
    wrist = bones["hand." + side].head_local
    shoulder = bones["upperarm." + side].head_local
    return wrist, (shoulder - wrist).normalized()


def build_robe_top(rig, torso, arm_l, arm_r, material):
    parts = []
    t = copy_object(torso, NAME.format("robe_top"))
    delete_faces(t, lambda vs: any(v.z > COLLAR_Z or v.z < WAIST_Z for v in vs))
    parts.append(t)
    cuff = {}
    for side, src in (("L", arm_l), ("R", arm_r)):
        wrist, axis = wrist_axis(rig, side)
        cuff[side] = (wrist, axis)
        a = copy_object(src, NAME.format("robe_sleeve_" + side))
        delete_faces(a, lambda vs, w=wrist, ax=axis: any((v - w).dot(ax) < 0.035 for v in vs))
        parts.append(a)
    for p in parts:
        for mod in list(p.modifiers):
            p.modifiers.remove(mod)
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for p in parts:
        p.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    robe = bpy.context.view_layer.objects.active
    keep_bone_groups(robe)
    bm = bmesh.new()
    bm.from_mesh(robe.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0015)
    bm.normal_update()
    for v in bm.verts:
        offset = 0.016
        for side in ("L", "R"):
            wrist, axis = cuff[side]
            along = (v.co - wrist).dot(axis)
            radial = (v.co - wrist - axis * along).length
            if along < 0.35 and radial < 0.09:  # on this arm: looser sleeve, flared cuff
                offset = 0.02 + 0.025 * smooth((0.14 - along) / 0.1)
        v.co += v.normal * offset
    bm.to_mesh(robe.data)
    bm.free()
    dec = robe.modifiers.new("decimate", "DECIMATE")
    dec.ratio = min(1.0, 3000 / max(1, sum(len(p.vertices) - 2 for p in robe.data.polygons)))
    bpy.context.view_layer.objects.active = robe
    bpy.ops.object.modifier_apply(modifier=dec.name)
    finish(robe, material)
    robe.parent = rig
    robe.modifiers.new("armature", "ARMATURE").object = rig
    return robe


def ring_band(name, centre, axis, radius, start, end, segments=14):
    """Short tube around `axis` through `centre`, from start to end along the axis."""
    u = axis.orthogonal().normalized()
    w = axis.cross(u).normalized()
    return lofted_tube(name, segments, 1, lambda a, t: centre + axis * (start + (end - start) * t)
                       + (u * math.cos(a) + w * math.sin(a)) * radius)


def add_bands(rig, robe, trim, torso):
    """Gold cuffs over the cut sleeve ends and a standing collar: they hide the
    uneven decimated borders and match the 2D accent at the wrists."""
    robe.data.materials.append(trim)
    bands = []
    for side in ("L", "R"):
        wrist, axis = wrist_axis(rig, side)
        # Sleeve ends land about 9 cm above the wrist (whole faces are cut); the cuff covers 6.5-11.5 cm.
        radial = [((v.co - wrist) - axis * (v.co - wrist).dot(axis)).length
                  for v in robe.data.vertices if 0.07 < (v.co - wrist).dot(axis) < 0.14
                  and ((v.co - wrist) - axis * (v.co - wrist).dot(axis)).length < 0.12]
        band = ring_band("cuff_" + side, wrist, axis, max(radial) + 0.004, 0.065, 0.115)
        band.data.materials.append(trim)
        band.data.materials.append(trim)
        rig_mesh(band, rig, [{"forearm." + side: 1.0}] * len(band.data.vertices))
        bands.append(band)
    # Collar from the neck skin, not the robe (the robe at this height includes the shoulder tops).
    neck = [v.co for v in torso.data.vertices if 1.44 < v.co.z < 1.475]
    cy = sum(v.y for v in neck) / len(neck)
    radial = [math.hypot(v.x, v.y - cy) for v in neck]
    collar = ring_band("collar", Vector((0, cy, 0)), Vector((0, 0, 1)), max(radial) + 0.016, 1.43, 1.48, 16)
    collar.data.materials.append(robe.data.materials[0])
    rig_mesh(collar, rig, [{"neck": 0.5, "chest": 0.5}] * len(collar.data.vertices))
    bands.append(collar)
    for b in bands:
        b["grain"] = ""
        v1.world_uv(b)
    for b in bands[:2]:
        for p in b.data.polygons:
            p.material_index = 1  # trim slot once joined (robe, trim)
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for o in [robe] + bands:
        o.select_set(True)
    bpy.context.view_layer.objects.active = robe
    bpy.ops.object.join()
    for p in robe.data.polygons:
        p.use_smooth = True
    return robe


def build_skirt(rig, torso, material, trim):
    pts = [v.co.copy() for v in torso.data.vertices]
    hip = horizontal_profile(pts, 0.96, 0.04)
    span = SKIRT_TOP - HEM_Z

    def point(angle, t):
        z = SKIRT_TOP - span * t
        r = sample(hip, angle) + 0.022 + 0.13 * t ** 1.25 + 0.008 * math.sin(angle * 7) * t
        return Vector((math.cos(angle) * r, math.sin(angle) * r, z))

    skirt = lofted_tube(NAME.format("robe_skirt"), 32, 9, point)
    parts = [skirt]
    # Hem band and two front trim lines (front is +Y, angle 90 degrees).
    band = lofted_tube("hem", 32, 1, lambda a, t: point(a, 1.0 - 0.07 * (1 - t)) * 1.0
                       + Vector((math.cos(a), math.sin(a), 0)) * 0.004)
    parts.append(band)
    for x_angle in (math.radians(78), math.radians(102)):
        bm = bmesh.new()
        rows = 9
        verts = []
        for r in range(rows + 1):
            t = r / rows
            for da in (-0.035, 0.035):
                a = x_angle + da
                p = point(a, t) + Vector((math.cos(a), math.sin(a), 0)) * 0.004
                verts.append(bm.verts.new(p))
        for r in range(rows):
            a0, b0, a1, b1 = verts[2 * r], verts[2 * r + 1], verts[2 * r + 2], verts[2 * r + 3]
            bm.faces.new([a0, a1, b1, b0])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        mesh = bpy.data.meshes.new("trim")
        bm.to_mesh(mesh)
        bm.free()
        line = bpy.data.objects.new("trim", mesh)
        bpy.context.scene.collection.objects.link(line)
        parts.append(line)
    for p in parts[1:]:
        p.data.materials.append(trim)
        p["grain"] = ""
        v1.world_uv(p)
    skirt.data.materials.append(material)
    skirt["grain"] = ""
    v1.world_uv(skirt)
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for p in parts:
        p.select_set(True)
    bpy.context.view_layer.objects.active = skirt
    bpy.ops.object.join()
    skirt = bpy.context.view_layer.objects.active
    weights = []
    for v in skirt.data.vertices:
        t = (SKIRT_TOP - v.co.z) / span
        pelvis = 1.0 - smooth(t * 1.6)
        left = smooth((v.co.x + 0.07) / 0.14)  # +X is the character's left
        rest = 1.0 - pelvis
        weights.append({"pelvis": pelvis, "thigh.L": rest * left, "thigh.R": rest * (1 - left)})
    rig_mesh(skirt, rig, weights)
    bm = bmesh.new()
    bm.from_mesh(skirt.data)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.to_mesh(skirt.data)
    bm.free()
    for p in skirt.data.polygons:
        p.use_smooth = True
    return skirt


def build_cloak(rig, torso, material, gold, gem):
    pts = [v.co.copy() for v in torso.data.vertices]
    top_z = 1.47
    levels = np.linspace(0.9, top_z, 24)
    profiles = [horizontal_profile(pts, z, 0.03, floor=0.06) for z in levels]

    def body_radius(angle, z):
        i = np.clip((z - levels[0]) / (levels[-1] - levels[0]) * (len(levels) - 1), 0, len(levels) - 1.001)
        k = int(i)
        f = i - k
        return sample(profiles[k], angle) * (1 - f) + sample(profiles[k + 1], angle) * f

    def hem(angle):
        back = max(0.0, -math.sin(angle)) ** 1.4  # -Y is the back
        return 1.30 - 0.40 * back

    def point(angle, t):
        z = top_z + (hem(angle) - top_z) * t
        back = max(0.0, -math.sin(angle))
        r = body_radius(angle, z) + 0.014 + 0.024 * smooth(t * 4) + 0.012 * t + 0.05 * t * t * back
        return Vector((math.cos(angle) * r, math.sin(angle) * r, z))

    cloak = lofted_tube(NAME.format("cloak"), 32, 8, point)
    parts = [cloak]
    band = lofted_tube("cloak_hem", 32, 1, lambda a, t: point(a, 1.0 - 0.05 * (1 - t))
                       + Vector((math.cos(a), math.sin(a), 0)) * 0.003)
    band.data.materials.append(gold)
    parts.append(band)
    # Brooch on the chest, a little to the character's left (+X).
    angle = math.atan2(1.0, 0.45)
    anchor = point(angle, 0.55)
    outward = Vector((math.cos(angle), math.sin(angle), 0))
    disc = v1.cylinder("brooch", gold, 0.026, 0.012, 10, anchor, anchor + outward * 0.012)
    stone = bpy.data.objects.new("gem", bpy.data.meshes.new("gem"))
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=1, radius=0.012)
    bmesh.ops.translate(bm, vec=anchor + outward * 0.016, verts=bm.verts)
    bm.to_mesh(stone.data)
    bm.free()
    bpy.context.scene.collection.objects.link(stone)
    stone.data.materials.append(gem)
    parts += [disc, stone]
    cloak.data.materials.append(material)
    for p in parts:
        p["grain"] = ""
        v1.world_uv(p)
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for p in parts:
        p.select_set(True)
    bpy.context.view_layer.objects.active = cloak
    bpy.ops.object.join()
    cloak = bpy.context.view_layer.objects.active
    # Weights from the nearest torso vertex, kept to the spine chain and clavicles.
    allowed = {"pelvis", "spine_01", "spine_02", "chest", "neck", "clavicle.L", "clavicle.R"}
    tree = KDTree(len(torso.data.vertices))
    for i, v in enumerate(torso.data.vertices):
        tree.insert(v.co, i)
    tree.balance()
    weights = []
    for v in cloak.data.vertices:
        found = tree.find_n(v.co, 6)
        wmap = {}
        for co, idx, dist in found:
            for bone, w in vertex_weights(torso, torso.data.vertices[idx]).items():
                if bone in allowed:
                    wmap[bone] = wmap.get(bone, 0) + w / (dist + 0.01)
        weights.append(wmap or {"chest": 1.0})
    rig_mesh(cloak, rig, weights)
    bm = bmesh.new()
    bm.from_mesh(cloak.data)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.to_mesh(cloak.data)
    bm.free()
    for p in cloak.data.polygons:
        p.use_smooth = True
    return cloak


def build_hair(rig, hair):
    obj = copy_object(hair, NAME.format("hair_updo"))
    # Drop the low tie and tail at the back (front is +Y).
    delete_faces(obj, lambda vs: any(v.y < -0.085 and v.z < 1.69 for v in vs))
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    uv = bm.loops.layers.uv.active
    tree = KDTree(len(bm.verts))
    vert_uv = {}
    for v in bm.verts:
        tree.insert(v.co, v.index)
        if v.link_loops:
            vert_uv[v.index] = v.link_loops[0][uv].uv.copy()
    tree.balance()
    group = obj.vertex_groups["head"].index
    deform = bm.verts.layers.deform.verify()
    centre = Vector((0.0, -0.075, 1.715))
    sphere = bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0)["verts"]
    rnd = random.Random(3)
    for v in sphere:
        v.co = Vector((v.co.x * 0.062, v.co.y * 0.05, v.co.z * 0.048)) * (1 + rnd.uniform(-0.05, 0.05))
        v.co.rotate(mathutils.Euler((math.radians(-25), 0, 0)))
        v.co += centre
        v[deform].clear()
        v[deform][group] = 1.0
    new_faces = {f for v in sphere for f in v.link_faces}
    for f in new_faces:
        for loop in f.loops:
            # Sample the hair texture from the nearest strand surface, shifted along the bun.
            _, idx, _ = tree.find(loop.vert.co)
            loop[uv].uv = vert_uv.get(idx, loop[uv].uv)
    bm.to_mesh(obj.data)
    bm.free()
    keep_bone_groups(obj)
    for p in obj.data.polygons:
        p.use_smooth = True
    return obj


# ---------------------------------------------------------------- main

def main():
    global DEFORM
    out_dir = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
    bpy.ops.wm.open_mainfile(filepath=SRC)
    rig = bpy.data.objects[RIG]
    DEFORM = {b.name for b in rig.data.bones if b.use_deform}
    rig.animation_data.action = None
    for pb in rig.pose.bones:
        pb.matrix_basis.identity()
    obj = {k: bpy.data.objects[P.format(k)] for k in (
        "head_resident_calm", "hair_low_tied", "torso", "arm_L", "arm_R", "leg_L", "leg_R",
        "hand_L", "hand_R", "shoe_L", "shoe_R", "bottom", "top_work")}

    robe_mat = cloth_material("robe", *ROBE, out_dir, 1)
    cloak_mat = cloth_material("cloak", *CLOAK, out_dir, 2)
    trim = v1.constant_material("npc_mira_trim_" + VERSION, "#d9b46e", 0.7)
    gold = v1.constant_material("npc_mira_gold_" + VERSION, "#e8c585", 0.35, 1.0)
    gem = v1.constant_material("npc_mira_gem_" + VERSION, "#7a3a6a", 0.15)

    robe_top = build_robe_top(rig, obj["torso"], obj["arm_L"], obj["arm_R"], robe_mat)
    robe_top = add_bands(rig, robe_top, trim, obj["torso"])
    skirt = build_skirt(rig, obj["torso"], robe_mat, trim)
    cloak = build_cloak(rig, obj["torso"], cloak_mat, gold, gem)
    hair = build_hair(rig, obj["hair_low_tied"])
    silver_hair(hair, out_dir)

    # Hide body under the robe: keep the neck, the skin just above the wrists and the trousers below the hem.
    for side in ("L", "R"):
        wrist, axis = wrist_axis(rig, side)
        delete_faces(obj["arm_" + side], lambda vs, w=wrist, ax=axis: all((v - w).dot(ax) > 0.08 for v in vs))
    # Neck only: the shoulder tops at this height sit under the collar and cloak.
    delete_faces(obj["torso"], lambda vs: all(v.z < 1.44 for v in vs) or all(math.hypot(v.x, v.y) > 0.1 for v in vs))
    delete_faces(obj["bottom"], lambda vs: all(v.z > HEM_Z + 0.07 for v in vs))
    for key in ("torso", "arm_L", "arm_R"):
        for mod in list(obj[key].modifiers):
            if mod.type == "MASK":
                obj[key].modifiers.remove(mod)

    for key in ("hair_low_tied", "top_work"):
        bpy.data.objects.remove(obj.pop(key), do_unlink=True)
    for o in list(bpy.data.objects):
        if o.name.startswith("prop_sword"):
            bpy.data.objects.remove(o, do_unlink=True)
    renames = {"head_resident_calm": "head", "torso": "neck", "arm_L": "wrist_L", "arm_R": "wrist_R",
               "leg_L": "leg_L", "leg_R": "leg_R", "hand_L": "hand_L", "hand_R": "hand_R",
               "shoe_L": "shoe_L", "shoe_R": "shoe_R", "bottom": "trousers"}
    for key, new in renames.items():
        obj[key].name = obj[key].data.name = NAME.format(new)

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
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "Parts", "hum_npc_mira_v001.blend"), compress=True)

    # Game GLB: masks applied, one mesh per texture set.
    sets = {
        "skin": ["head", "neck", "wrist_L", "wrist_R", "leg_L", "leg_R", "hand_L", "hand_R"],
        "hair": ["hair_updo"], "robe": ["robe_top", "robe_skirt"], "cloak": ["cloak"],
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
        for o in bpy.context.selected_objects:
            o.select_set(False)
        for c in copies:
            c.select_set(True)
        bpy.context.view_layer.objects.active = copies[0]
        if len(copies) > 1:
            bpy.ops.object.join()
        merged = bpy.context.view_layer.objects.active
        merged.name = merged.data.name = "hum_npc_mira_" + set_name + "_game_v001"
        exported.append(merged)
    if "qc_idle_free_arm_relaxed_v004" in bpy.data.actions:
        bpy.data.actions.remove(bpy.data.actions["qc_idle_free_arm_relaxed_v004"])
    for o in bpy.context.selected_objects:
        o.select_set(False)
    rig.select_set(True)
    for o in exported:
        o.select_set(True)
    glb = os.path.join(out_dir, "Exports", "hum_npc_mira_v001.glb")
    os.makedirs(os.path.dirname(glb), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=False,
                              export_skins=True, export_tangents=True, export_animations=True,
                              export_animation_mode="ACTIONS", export_yup=True)
    total = sum(s["triangles"] for s in stats.values())
    os.makedirs(os.path.join(out_dir, "Specifications"), exist_ok=True)
    with open(os.path.join(out_dir, "Specifications", "mira_parts_v001.json"), "w", encoding="utf-8") as f:
        json.dump({"total_triangles": total, "parts": stats, "texture_sets": sets,
                   "clips": sorted(a.name for a in bpy.data.actions)}, f, ensure_ascii=False, indent=2)
    print("MIRA_DONE", total, flush=True)


if __name__ == "__main__":
    main()
