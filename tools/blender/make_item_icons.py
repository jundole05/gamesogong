"""Item models, inventory icons and ground-loot GLBs.

Run headless:
  blender -b --factory-startup --python tools/blender/make_item_icons.py -- <out_dir>

Items follow RpgProgress.h: EquipmentItem kind (Weapon / Armor) x variant
(0 guardian 수호자 = vitality, 1 tracker 추적자 = agility, 2 vanguard 선봉 = strength)
x tier (1 common 일반, 2 fine 고급, 3 rare 희귀, 4 heroic 영웅), plus coin, potion,
herb and the seraph relic.
  - weapons: guardian broadsword (wide straight blade, round-ended guard, disc
    pommel), tracker saber (slim curved blade, knuckle bow, wrapped grip), vanguard
    greatsword (long broad blade with a fuller, spiked guard, two-hand grip)
  - armour: guardian plate cuirass (round pauldrons, centre ridge, plated tassets),
    tracker leather jerkin (hooded collar, crossing straps, buckles), vanguard mail
    shirt (spiked shoulder plates, fur collar, tabard)
  - tiers: iron -> bright steel + green gem -> blue steel, gold trim, blue gem ->
    dark steel, gold filigree, violet gem and inlay; the gem colours are the game's
    tier border colours
Every icon is rendered with the same orthographic camera and three lights on a
transparent background (256 px, also 128 px), and packed into a sheet with a JSON
index. Weapons and armour are also exported as small static GLBs for ground loot.
"""

import json
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_game_props as v1  # noqa: E402
import npc_archery  # noqa: E402
import npc_gear  # noqa: E402

VERSION = "v001"
ROOT = "C:/GitGit/gamesogong/"
VARIANTS = ("guardian", "tracker", "vanguard")
TIERS = (1, 2, 3, 4)
GEM = {2: "#65bf82", 3: "#679fe7", 4: "#b47be2"}
METAL = {1: ("#7d8288", 0.55, 0.7), 2: ("#c4ccd4", 0.28, 0.95), 3: ("#9db8de", 0.25, 0.95), 4: ("#8a7cb0", 0.22, 0.95)}
LEATHER = {1: "#5a4030", 2: "#6a4a32", 3: "#3e3a4e", 4: "#2a2232"}
MATS = {}
PARTS = []


def m(name, colour, rough=0.5, metal=0.0):
    key = (name, colour, rough, metal)
    if key not in MATS:
        MATS[key] = v1.constant_material("item_" + name + "_" + VERSION, colour, rough, metal)
    return MATS[key]


def metal(t):
    c, r, mt = METAL[t]
    return m("metal%d" % t, c, r, mt)


def gold():
    return m("gold", "#d6ad52", 0.3, 1.0)


def keep(o):
    PARTS.append(o)
    return o


def tube(mat, pts, radii, seg=10):
    return keep(npc_archery.tube("t", mat, [Vector(p) for p in pts], radii, segments=seg))


def rbox(mat, centre, size, bevel=0.004, right=(1, 0, 0), up=(0, 0, 1)):
    return keep(npc_gear.rounded_box("b", mat, Vector(centre), right, up, size, bevel))


def sphere(mat, centre, size, sub=2):
    o = bpy.data.objects.new("s", bpy.data.meshes.new("s"))
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=1.0)
    bmesh.ops.scale(bm, vec=Vector(size), verts=bm.verts)
    bmesh.ops.translate(bm, vec=Vector(centre), verts=bm.verts)
    bm.to_mesh(o.data)
    bm.free()
    bpy.context.scene.collection.objects.link(o)
    o.data.materials.append(mat)
    for p in o.data.polygons:
        p.use_smooth = True
    return keep(o)


def blade(mat, length, half, tip, thick, curve=0.0, start=0.0, stations=14):
    """Blade along +Z from z=start: diamond cross-section, `half` width(z) function,
    curve offsets x by curve*(t^2)."""
    bm = bmesh.new()
    rows = []
    for i in range(stations + 1):
        t = i / stations
        z = start + length * t
        w = half(t)
        if t > 1 - tip:
            w *= max(0.0, (1 - t) / tip) ** 0.8
        x = curve * t * t
        th = thick * (0.4 + 0.6 * (w / max(half(0), 1e-6)))
        rows.append([bm.verts.new((x - w, 0, z)), bm.verts.new((x, th, z)), bm.verts.new((x + w, 0, z)),
                     bm.verts.new((x, -th, z))])
    for a, b in zip(rows, rows[1:]):
        for k in range(4):
            bm.faces.new([a[k], a[(k + 1) % 4], b[(k + 1) % 4], b[k]])
    bm.faces.new(list(reversed(rows[0])))
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = bpy.data.objects.new("blade", bpy.data.meshes.new("blade"))
    bm.to_mesh(o.data)
    bm.free()
    bpy.context.scene.collection.objects.link(o)
    o.data.materials.append(mat)
    return keep(o)


def gem(t, centre, r=0.022, facing=(0, -1, 0)):
    if t >= 2:
        sphere(m("gem%d" % t, GEM[t], 0.08, 0.2), centre, (r, r * 0.6, r), 1)
        if t >= 3:
            tube(gold(), [Vector(centre) + Vector((math.cos(a) * r * 1.25, 0, math.sin(a) * r * 1.25))
                          for a in np.linspace(0, math.tau, 13)], [r * 0.18] * 13, 5)


# ---------------------------------------------------------------- weapons (blade up, guard at z 0)

def guardian_sword(t):
    blade(metal(t), 0.78, lambda s: 0.045 - 0.008 * s, 0.14, 0.008, start=0.02)
    guard = gold() if t >= 3 else metal(t)
    for sd in (-1, 1):
        tube(guard, [(0, 0, 0.0), (sd * 0.09, 0, -0.005), (sd * 0.15, 0, -0.05)], [0.018, 0.016, 0.012], 8)
        sphere(guard, (sd * 0.155, 0, -0.055), (0.026, 0.026, 0.026))
    rbox(guard, (0, 0, 0.0), (0.06, 0.04, 0.05), 0.01)
    tube(m("grip", LEATHER[t], 0.8), [(0, 0, -0.02), (0, 0, -0.19)], [0.017, 0.016], 8)
    keep(v1.cylinder("pommel", guard, 0.055, 0.026, 18, Vector((0, -0.013, -0.235)), Vector((0, 0.013, -0.235))))
    gem(t, (0, -0.016, -0.235), 0.024)
    if t >= 4:
        blade(m("inlay", GEM[4], 0.2, 0.3), 0.5, lambda s: 0.007, 0.0, 0.0095, start=0.06, stations=4)
    if t >= 2:
        gem(t, (0, -0.02, 0.0), 0.018)


def tracker_saber(t):
    blade(metal(t), 0.74, lambda s: 0.026 - 0.006 * s, 0.22, 0.006, curve=0.09, start=0.02)
    guard = gold() if t >= 3 else metal(t)
    tube(guard, [(-0.06, 0, 0.0), (0.06, 0, 0.0)], [0.012, 0.012], 8)
    tube(guard, [(0.06, 0, 0.0), (0.085, 0, -0.08), (0.06, 0, -0.17), (0.0, 0, -0.2)], [0.008] * 4, 6)  # knuckle bow
    tube(m("grip", LEATHER[t], 0.8), [(0, 0, -0.02), (0, 0, -0.18)], [0.014, 0.013], 8)
    for z in np.linspace(-0.03, -0.17, 6):
        tube(m("wrap", "#d8c8a0" if t < 3 else "#e0c060", 0.7), [(-0.016, 0, z), (0.016, 0, z - 0.012)], [0.004] * 2, 4)
    sphere(guard, (0, 0, -0.2), (0.022, 0.022, 0.026))
    if t >= 2:
        gem(t, (0, -0.016, 0.0), 0.014)
    if t >= 4:
        for k in range(3):
            sphere(m("inlay", GEM[4], 0.2, 0.3), (0.02 * (k + 1) ** 0.5, -0.006, 0.18 + k * 0.14), (0.008, 0.004, 0.02), 1)


def vanguard_greatsword(t):
    blade(metal(t), 1.0, lambda s: 0.095 - 0.02 * s, 0.1, 0.014, start=0.03)
    blade(m("fuller", "#2a2c30", 0.6, 0.6), 0.72, lambda s: 0.016, 0.0, 0.016, start=0.06, stations=4)
    guard = gold() if t >= 3 else metal(t)
    rbox(guard, (0, 0, 0.0), (0.42, 0.05, 0.06), 0.01)
    for sd in (-1, 1):
        tube(guard, [(sd * 0.2, 0, 0), (sd * 0.26, 0, 0.08)], [0.022, 0.004], 6)  # spiked ends
        tube(guard, [(sd * 0.1, 0, 0.02), (sd * 0.12, 0, 0.09)], [0.014, 0.003], 6)
    tube(m("grip", LEATHER[t], 0.8), [(0, 0, -0.03), (0, 0, -0.36)], [0.022, 0.021], 8)
    rbox(guard, (0, 0, -0.2), (0.06, 0.05, 0.03), 0.008)  # grip ring
    sphere(guard, (0, 0, -0.39), (0.04, 0.04, 0.048))
    if t >= 2:
        gem(t, (0, -0.024, 0.0), 0.022)
    if t >= 4:
        blade(m("inlay", GEM[4], 0.2, 0.3), 0.66, lambda s: 0.004, 0.0, 0.0135, start=0.08, stations=4)
        for sd in (-1, 1):
            tube(gold(), [(sd * 0.05, 0, 0.02), (sd * 0.09, 0, 0.09), (sd * 0.07, 0, 0.14)], [0.006] * 3, 5)  # wings


# ---------------------------------------------------------------- armour (cuirass, waist at z 0, front -Y)

def torso(mat, rx, ry, z0, z1, thick=0.0, rows=8, cols=24, open_front=0.0):
    """Shell: ellipse sections from waist to shoulders, chest bulging forward."""
    bm = bmesh.new()
    grid = []
    for r in range(rows + 1):
        t = r / rows
        z = z0 + (z1 - z0) * t
        sx = rx * (0.86 + 0.24 * math.sin(math.pi * min(1.0, t * 1.2)) ** 0.7) * (1 - 0.25 * max(0, t - 0.85) / 0.15)
        sy = ry * (0.9 + 0.2 * math.sin(math.pi * t))
        row = []
        for c in range(cols):
            a = c / cols * math.tau
            y = math.sin(a) * sy
            if y < 0:
                y *= 1 + 0.12 * math.sin(math.pi * t)  # chest forward (-Y)
            row.append(bm.verts.new((math.cos(a) * sx, y, z)))
        grid.append(row)
    for a, b in zip(grid, grid[1:]):
        for k in range(cols):
            bm.faces.new([a[k], a[(k + 1) % cols], b[(k + 1) % cols], b[k]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = bpy.data.objects.new("torso", bpy.data.meshes.new("torso"))
    bm.to_mesh(o.data)
    bm.free()
    bpy.context.scene.collection.objects.link(o)
    o.data.materials.append(mat)
    for p in o.data.polygons:
        p.use_smooth = True
    sol = o.modifiers.new("s", "SOLIDIFY")
    sol.thickness = 0.012
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.modifier_apply(modifier=sol.name)
    return keep(o)


def guardian_plate(t):
    plate = metal(t)
    torso(plate, 0.2, 0.13, 0.0, 0.5)
    tube(plate if t < 3 else gold(), [(0, -0.155, 0.04), (0, -0.172, 0.25), (0, -0.155, 0.46)], [0.012] * 3, 6)  # ridge
    for sd in (-1, 1):
        sphere(plate, (sd * 0.24, 0, 0.46), (0.1, 0.11, 0.07))
        sphere(plate, (sd * 0.26, 0, 0.42), (0.09, 0.1, 0.05))
        if t >= 3:
            tube(gold(), [(sd * 0.24 + math.cos(a) * 0.1, math.sin(a) * 0.11, 0.455) for a in np.linspace(0, math.tau, 17)],
                 [0.007] * 17, 5)
    keep(v1.cylinder("belt", m("belt", LEATHER[t], 0.7), 0.205, 0.05, 24, Vector((0, 0, -0.02)), Vector((0, 0, 0.03))))
    rbox(gold() if t >= 2 else plate, (0, -0.2, 0.005), (0.06, 0.05, 0.015), 0.005)
    for x in (-0.13, -0.045, 0.045, 0.13):
        rbox(plate, (x, -0.15, -0.09), (0.08, 0.12, 0.012), 0.004, up=(0, 0.2, 1))
    gem(t, (0, -0.19, 0.3), 0.022)


def tracker_leather(t):
    leather = m("leather%d" % t, LEATHER[t] if t < 3 else ("#2f4a3a" if t == 3 else "#3a2a44"), 0.75)
    torso(leather, 0.18, 0.12, 0.0, 0.48)
    tube(leather, [(math.cos(a) * 0.12, math.sin(a) * 0.1 + 0.02, 0.5 + 0.06 * max(0.0, math.sin(a)))
                   for a in np.linspace(0, math.tau, 17)], [0.035] * 17, 8)  # hood roll
    strap = m("strap", "#2a1e16", 0.7)
    for sd in (-1, 1):
        tube(strap, [(sd * -0.16, -0.14, 0.05), (0, -0.165, 0.25), (sd * 0.15, -0.135, 0.45)], [0.012] * 3, 5)
    buckle = gold() if t >= 2 else m("iron", "#55585c", 0.4, 0.8)
    rbox(buckle, (0, -0.172, 0.25), (0.04, 0.012, 0.04), 0.004)
    for z in (0.12, 0.36):
        rbox(buckle, (0.12, -0.13, z), (0.025, 0.01, 0.025), 0.003)
    keep(v1.cylinder("belt", strap, 0.19, 0.04, 24, Vector((0, 0, -0.01)), Vector((0, 0, 0.03))))
    for x in (-0.09, 0.11):
        rbox(m("pouch", LEATHER[min(t, 2)], 0.8), (x, -0.17, -0.03), (0.07, 0.04, 0.07), 0.01)
    if t >= 2:
        stitch = m("stitch", GEM[t], 0.5)
        for sd in (-1, 1):
            tube(stitch, [(sd * 0.17, -0.06, 0.02), (sd * 0.185, -0.07, 0.3), (sd * 0.15, -0.06, 0.46)], [0.004] * 3, 4)
    gem(t, (0, -0.18, 0.25), 0.016)


def vanguard_mail(t):
    mail = m("mail%d" % t, {1: "#5c6066", 2: "#8a9098", 3: "#7a8aa4", 4: "#4a4458"}[t], 0.45, 0.85)
    torso(mail, 0.21, 0.14, -0.06, 0.5)
    tabard = m("tabard%d" % t, {1: "#7a3324", 2: "#2e6a46", 3: "#2a4a7a", 4: "#4a2a62"}[t], 0.8)
    rbox(tabard, (0, -0.19, 0.14), (0.17, 0.014, 0.42), 0.006)
    rbox(tabard, (0, -0.17, -0.17), (0.15, 0.014, 0.2), 0.006)
    if t >= 3:
        for sd in (-1, 1):
            tube(gold(), [(sd * 0.075, -0.2, -0.05), (sd * 0.075, -0.2, 0.34)], [0.006] * 2, 4)
    plate = metal(t)
    for sd in (-1, 1):
        sphere(plate, (sd * 0.25, 0, 0.45), (0.11, 0.12, 0.06))
        for k in range(3):
            tube(plate, [(sd * (0.2 + k * 0.05), 0, 0.5), (sd * (0.22 + k * 0.05), 0, 0.6 - k * 0.02)], [0.014, 0.002], 6)
    fur = m("fur", "#6a5440" if t < 4 else "#3a3038", 0.95)
    tube(fur, [(math.cos(a) * 0.16, math.sin(a) * 0.12, 0.5) for a in np.linspace(0, math.tau, 17)], [0.05] * 17, 8)
    keep(v1.cylinder("belt", m("belt", "#2a1e16", 0.7), 0.215, 0.05, 24, Vector((0, 0, -0.02)), Vector((0, 0, 0.03))))
    gem(t, (0, -0.2, 0.28), 0.024)


BUILD = {("weapon", 0): guardian_sword, ("weapon", 1): tracker_saber, ("weapon", 2): vanguard_greatsword,
         ("armor", 0): guardian_plate, ("armor", 1): tracker_leather, ("armor", 2): vanguard_mail}


# ---------------------------------------------------------------- misc items

def herb():
    leaf = m("leaf", "#4f8a3a", 0.6)
    leaf2 = m("leaf2", "#7ab04a", 0.6)
    for i, a in enumerate(np.linspace(-0.6, 0.6, 7)):
        tube(m("stem", "#4a6a2a", 0.7), [(0, 0, -0.12), (math.sin(a) * 0.05, 0, 0.0), (math.sin(a) * 0.12, 0, 0.12)],
             [0.005] * 3, 4)
        sphere(leaf if i % 2 else leaf2, (math.sin(a) * 0.13, 0.0, 0.15 + 0.02 * (i % 3)), (0.03, 0.008, 0.06), 1)
    tube(m("string", "#c8a870", 0.8), [(math.cos(a) * 0.022, math.sin(a) * 0.022, -0.06)
                                        for a in np.linspace(0, math.tau, 11)], [0.006] * 11, 4)
    sphere(m("flower", "#e8d870", 0.5), (0.0, -0.01, 0.2), (0.02, 0.02, 0.02), 1)


def import_glb(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=ROOT + path)
    new = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
    for o in new:
        o.select_set(False)
    return new


# ---------------------------------------------------------------- rendering

def setup_scene():
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 48
    scene.cycles.use_denoising = True
    scene.view_settings.view_transform = "AgX"
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    world = bpy.data.worlds.new("w")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.5, 0.52, 0.56, 1)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.55
    for name, energy, rot in (("key", 3.4, (50, 0, 200)), ("fill", 1.0, (60, 0, 110)), ("rim", 2.4, (120, 0, 20))):
        d = bpy.data.lights.new(name, "SUN")
        d.energy = energy
        d.angle = math.radians(6)
        o = bpy.data.objects.new(name, d)
        o.rotation_euler = tuple(math.radians(v) for v in rot)
        scene.collection.objects.link(o)
    cam_d = bpy.data.cameras.new("cam")
    cam_d.type = "ORTHO"
    cam = bpy.data.objects.new("cam", cam_d)
    scene.collection.objects.link(cam)
    scene.camera = cam
    return scene, cam


def frame(objects, cam, yaw, pitch, margin=1.1):
    """Aim the orthographic camera at the objects' bounds from yaw/pitch, filling the square."""
    pts = [o.matrix_world @ Vector(c) for o in objects for c in o.bound_box]
    cam.rotation_euler = (math.radians(90 - pitch), 0, math.radians(yaw))
    rot = cam.rotation_euler.to_matrix()
    right, up, view = rot @ Vector((1, 0, 0)), rot @ Vector((0, 1, 0)), rot @ Vector((0, 0, -1))
    xs = [p.dot(right) for p in pts]
    ys = [p.dot(up) for p in pts]
    centre = right * (min(xs) + max(xs)) / 2 + up * (min(ys) + max(ys)) / 2
    depth = sum((p.dot(view) for p in pts)) / len(pts)
    cam.location = centre + view * depth - view * 10
    cam.data.ortho_scale = max(max(xs) - min(xs), max(ys) - min(ys)) * margin
    cam.data.clip_end = 40


def render_icon(scene, path, size=256):
    scene.render.resolution_x = scene.render.resolution_y = size
    scene.render.resolution_percentage = 100
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def clear_parts():
    for o in PARTS:
        bpy.data.objects.remove(o, do_unlink=True)
    PARTS.clear()


def join_parts(name):
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for o in PARTS:
        o.select_set(True)
    bpy.context.view_layer.objects.active = PARTS[0]
    bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = obj.data.name = name
    PARTS[:] = [obj]
    return obj


def main():
    out = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene, cam = setup_scene()
    icon_dir = os.path.join(out, "Icons")
    os.makedirs(icon_dir, exist_ok=True)
    index = {}

    for kind in ("weapon", "armor"):
        for v, vname in enumerate(VARIANTS):
            for t in TIERS:
                BUILD[(kind, v)](t)
                key = "%s_%s_t%d" % (kind, vname, t)
                obj = join_parts("item_" + key + "_" + VERSION)
                if kind == "weapon":
                    obj.rotation_euler = (0, math.radians(45), 0)  # blade to the upper right seen from the front
                    yaw, pitch = 0, 6
                else:
                    yaw, pitch = 20, 12
                bpy.context.view_layer.update()
                frame([obj], cam, yaw, pitch)
                render_icon(scene, os.path.join(icon_dir, "icon_" + key + ".png"))
                # Ground loot: lying flat, front up, origin on the ground.
                obj.rotation_euler = (0, 0, 0)
                if kind == "weapon":
                    obj.rotation_euler = (math.radians(90), 0, math.radians(30))
                else:
                    obj.rotation_euler = (math.radians(80), 0, 0)
                bpy.context.view_layer.update()
                bpy.ops.object.transform_apply(location=False, rotation=True, scale=False)
                zmin = min(v_.co.z for v_ in obj.data.vertices)
                for v_ in obj.data.vertices:
                    v_.co.z -= zmin
                for o in bpy.context.selected_objects:
                    o.select_set(False)
                obj.select_set(True)
                glb = os.path.join(out, "Exports", "loot_" + key + "_" + VERSION + ".glb")
                os.makedirs(os.path.dirname(glb), exist_ok=True)
                bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_yup=True)
                index[key] = {"kind": kind, "variant": v, "tier": t, "icon": "Icons/icon_" + key + ".png",
                              "ground_glb": "Exports/loot_" + key + "_" + VERSION + ".glb",
                              "triangles": sum(len(p.vertices) - 2 for p in obj.data.polygons)}
                clear_parts()
                print("ITEM_DONE", key, flush=True)

    herb()
    obj = join_parts("item_herb_" + VERSION)
    frame([obj], cam, 0, 8)
    render_icon(scene, os.path.join(icon_dir, "icon_herb.png"))
    clear_parts()
    index["herb"] = {"kind": "herb", "icon": "Icons/icon_herb.png"}
    for key, path, yaw, pitch in (("coin", "Resources/Environment/GameProps_v001/Exports/loot_coin_pile_v001.glb", 200, 40),
                                  ("potion", "Resources/Environment/GameProps_v001/Exports/loot_potion_v001.glb", 200, 12),
                                  ("relic", "Resources/Environment/GameProps_v002/Exports/seraph_relic_v001.glb", 200, 10)):
        objs = import_glb(path)
        bpy.context.view_layer.update()
        frame(objs, cam, yaw, pitch)
        render_icon(scene, os.path.join(icon_dir, "icon_" + key + ".png"))
        for o in objs:
            bpy.data.objects.remove(o, do_unlink=True)
        index[key] = {"kind": key, "icon": "Icons/icon_" + key + ".png", "model": path}
        print("ITEM_DONE", key, flush=True)
    os.makedirs(os.path.join(out, "Specifications"), exist_ok=True)
    with open(os.path.join(out, "Specifications", "item_icons_" + VERSION + ".json"), "w", encoding="utf-8") as f:
        json.dump(index, f, ensure_ascii=False, indent=2)


if __name__ == "__main__":
    main()
