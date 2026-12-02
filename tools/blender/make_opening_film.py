"""Opening film v001: a 30 s wordless 3D cinematic shown when the game starts.

  blender -b --factory-startup --python tools/blender/make_opening_film.py -- <out_dir> [preview]

Built only from the game's own 3D assets (hero, wolf, shadow beast, seraph relic, village houses,
trees, lanterns, bridge, campfire) placed in a sculpted valley, rendered with EEVEE (ray tracing,
volumetrics, motion blur, depth of field). No text anywhere.

Story beats (30 fps, 900 frames):
  1   - 150  blue hour: the camera sinks through mist toward the giant seraph wreck glowing on a ridge
  151 - 330  sunrise: a long crane over the river valley down to the lantern-lit village
  331 - 510  morning: the hero runs the road through the grass, camera tracking low beside him
  511 - 690  forest edge: a wolf and a shadow beast charge; the hero's sword cuts a trail of light
  691 - 900  the hero stands before the wreck; the camera rises and the glow swells to white

'preview' renders five stills (one per beat) at low samples into <out_dir>/preview instead of the film.
Output: <out_dir>/opening_v001.mp4 (H.264, 1280x720, silent; the game plays the title music under it).
"""

import math
import os
import random
import sys

import bpy
from mathutils import Euler, Vector, noise

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
FPS, FRAMES = 30, 900
rng = random.Random(27)


def res(path):
    return os.path.join(ROOT, path)


ASSETS = {
    "hero": "Resources/Characters/Human/GameLODW_v010/Exports/hum_adult_lodw_worn_sword_v010.glb",
    "wolf": "Resources/Creatures/Canine/WolfCombat_v001/Exports/canine_wolf_combat_v001.glb",
    "shadow": "Resources/Creatures/Shadow/ShadowBeast_v001/Exports/enemy_shadow_v001.glb",
    "relic": "Resources/Environment/GameProps_v002/Exports/seraph_relic_v001.glb",
    "lanterns": "Resources/Environment/GameProps_v002/Exports/festival_lantern_poles_v001.glb",
    "conifer": "Resources/Environment/GameProps_v002/Exports/tree_conifer_v001.glb",
    "broadleaf": "Resources/Environment/Nature/StarterVegetation_v001/Exports/veg_tree_broadleaf_medium_v001.glb",
    "grass": "Resources/Environment/Nature/StarterVegetation_v001/Exports/veg_grass_clump_v001.glb",
    "rock": "Resources/Environment/Nature/RockSoil_v001/Exports/nat_rock_fieldstone_medium_v001.glb",
    "bridge": "Resources/Environment/GameProps_v001/Exports/bridge_deck_1m_v001.glb",
    "campfire": "Resources/Environment/GameProps_v001/Exports/campfire_v001.glb",
    "tent": "Resources/Environment/GameProps_v001/Exports/camp_tent_v001.glb",
}
HOUSES = ["bld_mist_house_a", "bld_mist_house_b", "bld_pine_house_a", "bld_amber_house_a", "bld_amber_house_b",
          "bld_ember_house_a", "bld_mist_house_a", "bld_amber_house_b"]


# ------------------------------------------------------------------ helpers
def collection(name, hidden=False):
    c = bpy.data.collections.new(name)
    bpy.context.scene.collection.children.link(c)
    if hidden:
        c.hide_render = True
        c.hide_viewport = True
    return c


def import_glb(path, into):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=res(path))
    objs = [o for o in bpy.data.objects if o not in before]
    # The importer adds an icosphere used only as a bone display shape; it must not render.
    shapes = {pb.custom_shape for o in objs if o.type == "ARMATURE" for pb in o.pose.bones if pb.custom_shape}
    for o in list(objs):
        if o in shapes or o.name.startswith("Icosphere"):
            objs.remove(o)
            bpy.data.objects.remove(o, do_unlink=True)
    for o in objs:
        for c in list(o.users_collection):
            c.objects.unlink(o)
        into.objects.link(o)
    return objs


def root_of(objs):
    tops = [o for o in objs if o.parent is None]
    if len(tops) == 1:
        return tops[0]
    holder = bpy.data.objects.new("group", None)
    objs[0].users_collection[0].objects.link(holder)
    for o in tops:
        o.parent = holder
    objs.append(holder)
    return holder


def emission_material(name, colour, strength):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Color"].default_value = (*colour, 1)
    em.inputs["Strength"].default_value = strength
    nt.links.new(em.outputs[0], out.inputs[0])
    return m


def key(obj, path, frame, value, interp="BEZIER"):
    setattr(obj, path, value) if not isinstance(value, (list, tuple)) else None
    if isinstance(value, (list, tuple)):
        getattr(obj, path)[:] = value
    obj.keyframe_insert(path, frame=frame)


SHOTS = [(44, 58, 16), (52, 74, 10), (58, 88, 16)]


def clear_of_shots(x, y):
    return all(math.hypot(x - sx, y - sy) > r for sx, sy, r in SHOTS)


def ground_height(x, y):
    """Valley: river along y, village shelf near the origin, ridges and a mountain ring."""
    river_x = 22 * math.sin(y / 38.0) - 14
    d = abs(x - river_x)
    h = 3.0 * noise.noise(Vector((x / 40, y / 40, 0.3))) + 1.2 * noise.noise(Vector((x / 12, y / 12, 1.7)))
    h += 0.004 * (x * x + y * y) ** 1.0 / 30
    h -= 4.2 * math.exp(-(d / 9.0) ** 2)  # river bed
    r = math.hypot(x, y)
    ridge = 1 - abs(noise.noise(Vector((x / 60, y / 60, 4.1))))
    h += max(0, r - 90) ** 1.35 * 0.09 * (0.6 + ridge)  # mountains around the valley
    village = math.exp(-((x - 12) ** 2 + (y - 4) ** 2) / 520)
    h = h * (1 - village) + 0.6 * village  # flat shelf for the village
    # the relic ridge
    h += 16 * math.exp(-((x - 58) ** 2 + (y - 88) ** 2) / 900)
    return h


def road_distance(x, y):
    # A road that leaves the village, crosses the river and climbs toward the relic.
    pts = [(-70, -60), (-40, -30), (-14, -6), (12, 4), (30, 30), (48, 66), (56, 84)]
    best = 1e9
    for (ax, ay), (bx, by) in zip(pts, pts[1:]):
        vx, vy = bx - ax, by - ay
        t = max(0, min(1, ((x - ax) * vx + (y - ay) * vy) / (vx * vx + vy * vy)))
        best = min(best, math.hypot(x - ax - vx * t, y - ay - vy * t))
    return best


ROAD = [(-70, -60), (-40, -30), (-14, -6), (12, 4), (30, 30), (48, 66), (56, 84)]


def on_ground(x, y, lift=0.0):
    return Vector((x, y, ground_height(x, y) + lift))


# ------------------------------------------------------------------ world building
def build_terrain():
    size, n = 420.0, 260
    mesh = bpy.data.meshes.new("valley")
    verts, faces = [], []
    for j in range(n + 1):
        for i in range(n + 1):
            x, y = -size / 2 + size * i / n, -size / 2 + size * j / n
            verts.append((x, y, ground_height(x, y)))
    for j in range(n):
        for i in range(n):
            a = j * (n + 1) + i
            faces.append((a, a + 1, a + n + 2, a + n + 1))
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    for p in mesh.polygons:
        p.use_smooth = True
    road = mesh.color_attributes.new("road", "FLOAT_COLOR", "POINT")
    for k, v in enumerate(mesh.vertices):
        d = road_distance(v.co.x, v.co.y)
        t = max(0.0, min(1.0, 1.0 - (d - 1.6) / 1.4))
        road.data[k].color = (t, t, t, 1)
    obj = bpy.data.objects.new("valley", mesh)
    bpy.context.scene.collection.objects.link(obj)

    m = bpy.data.materials.new("valley_ground")
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    bsdf.inputs["Roughness"].default_value = 0.92
    tex = nt.nodes.new("ShaderNodeTexNoise")
    tex.inputs["Scale"].default_value = 0.08
    tex.inputs["Detail"].default_value = 8
    coord = nt.nodes.new("ShaderNodeTexCoord")
    nt.links.new(coord.outputs["Object"], tex.inputs["Vector"])
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].color = (0.13, 0.20, 0.07, 1)
    ramp.color_ramp.elements[1].color = (0.32, 0.36, 0.12, 1)
    nt.links.new(tex.outputs["Fac"], ramp.inputs["Fac"])
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(geo.outputs["Normal"], sep.inputs[0])
    slope = nt.nodes.new("ShaderNodeMapRange")
    slope.inputs["From Min"].default_value = 0.82
    slope.inputs["From Max"].default_value = 0.62
    nt.links.new(sep.outputs["Z"], slope.inputs["Value"])
    rock = nt.nodes.new("ShaderNodeMix")
    rock.data_type = "RGBA"
    rock.inputs["B"].default_value = (0.22, 0.24, 0.20, 1)
    nt.links.new(slope.outputs["Result"], rock.inputs["Factor"])
    nt.links.new(ramp.outputs["Color"], rock.inputs["A"])
    attr = nt.nodes.new("ShaderNodeAttribute")
    attr.attribute_name = "road"
    dirt = nt.nodes.new("ShaderNodeMix")
    dirt.data_type = "RGBA"
    dirt.inputs["B"].default_value = (0.36, 0.27, 0.17, 1)
    nt.links.new(attr.outputs["Fac"], dirt.inputs["Factor"])
    nt.links.new(rock.outputs["Result"], dirt.inputs["A"])
    nt.links.new(dirt.outputs["Result"], bsdf.inputs["Base Color"])
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.35
    detail = nt.nodes.new("ShaderNodeTexNoise")
    detail.inputs["Scale"].default_value = 3.0
    nt.links.new(coord.outputs["Object"], detail.inputs["Vector"])
    nt.links.new(detail.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    obj.data.materials.append(m)
    return obj


def build_water():
    bpy.ops.mesh.primitive_plane_add(size=420, location=(0, 0, -1.9))
    w = bpy.context.active_object
    w.name = "river"
    m = bpy.data.materials.new("river_water")
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (0.02, 0.07, 0.09, 1)
    b.inputs["Roughness"].default_value = 0.04
    b.inputs["Specular IOR Level"].default_value = 0.8
    wave = nt.nodes.new("ShaderNodeTexWave")
    wave.inputs["Scale"].default_value = 0.6
    wave.inputs["Distortion"].default_value = 6
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.08
    nt.links.new(wave.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], b.inputs["Normal"])
    w.data.materials.append(m)
    # slow flow
    mapping = nt.nodes.new("ShaderNodeMapping")
    coord = nt.nodes.new("ShaderNodeTexCoord")
    nt.links.new(coord.outputs["Object"], mapping.inputs["Vector"])
    nt.links.new(mapping.outputs["Vector"], wave.inputs["Vector"])
    mapping.inputs["Location"].default_value[1] = 0
    mapping.inputs["Location"].keyframe_insert("default_value", frame=1)
    mapping.inputs["Location"].default_value[1] = 6
    mapping.inputs["Location"].keyframe_insert("default_value", frame=FRAMES)


def scatter(objs_by_kind, count, test, scale=(0.8, 1.3), into=None, seed=1):
    """Linked duplicates of the root objects at random spots that pass `test(x, y)`."""
    r = random.Random(seed)
    placed = 0
    tries = 0
    while placed < count and tries < count * 30:
        tries += 1
        x, y = r.uniform(-200, 200), r.uniform(-200, 200)
        if not test(x, y):
            continue
        kind = r.choice(objs_by_kind)
        s = r.uniform(*scale)
        for src in kind:
            dup = src.copy()
            into.objects.link(dup)
            if src.parent is None:
                dup.location = on_ground(x, y, -0.05)
                dup.rotation_euler = Euler((0, 0, r.uniform(0, 6.283)))
                dup.scale = (s, s, s)
        placed += 1


def mesh_roots(objs):
    # Only meshes that are not parented to something else get duplicated as a unit.
    return [o for o in objs if o.type == "MESH" and o.parent is None] or [root_of(objs)]


def boost_emission(objs, colour, strength):
    for o in objs:
        if o.type != "MESH":
            continue
        for slot in o.material_slots:
            m = slot.material
            if not m or not m.use_nodes:
                continue
            b = m.node_tree.nodes.get("Principled BSDF")
            if b and "Emission Strength" in b.inputs:
                b.inputs["Emission Color"].default_value = (*colour, 1)
                b.inputs["Emission Strength"].default_value = strength


def play(arm, action_hint, start, end, offset=0.0):
    """Lay an imported clip on the armature's NLA, repeated to cover [start, end]."""
    act = next((a for a in bpy.data.actions if action_hint in a.name and arm.name.split(".")[0] in a.name),
               None) or next((a for a in bpy.data.actions if action_hint in a.name), None)
    if not act:
        return
    ad = arm.animation_data or arm.animation_data_create()
    ad.action = None
    track = ad.nla_tracks.new()
    track.name = action_hint
    length = max(1.0, act.frame_range[1] - act.frame_range[0])
    strip = track.strips.new(action_hint, int(start), act)
    strip.repeat = max(1.0, (end - start) / length)
    strip.blend_type = "REPLACE"
    try:
        if act.slots:
            strip.action_slot = act.slots[0]
    except AttributeError:
        pass


def armature_of(objs):
    return next((o for o in objs if o.type == "ARMATURE"), None)


def clear_nla(arm):
    if arm.animation_data:
        for t in list(arm.animation_data.nla_tracks):
            arm.animation_data.nla_tracks.remove(t)
        arm.animation_data.action = None


# ------------------------------------------------------------------ main
def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    out_dir = os.path.abspath(args[0])
    preview = len(args) > 1 and args[1] == "preview"
    os.makedirs(out_dir, exist_ok=True)

    scene = bpy.context.scene
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x, scene.render.resolution_y = 1280, 720
    scene.render.fps = FPS
    scene.frame_start, scene.frame_end = 1, FRAMES
    ee = scene.eevee
    ee.taa_render_samples = 16 if preview else 48
    ee.use_raytracing = True
    ee.use_shadows = True
    ee.volumetric_tile_size = "4"
    ee.volumetric_samples = 64
    ee.use_volumetric_shadows = True
    ee.volumetric_end = 400
    scene.render.use_motion_blur = not preview
    scene.render.motion_blur_shutter = 0.4
    try:
        scene.view_settings.view_transform = "AgX"
        scene.view_settings.look = "AgX - Medium High Contrast"
    except TypeError:
        pass

    lib = collection("assets_src", hidden=True)
    props = collection("props")
    actors = collection("actors")
    src = {k: import_glb(p, lib) for k, p in ASSETS.items()}
    houses = [import_glb("Resources/Environment/Villages/VillageBuildings_v002/Exports/%s_v002.glb" % h, lib)
              for h in sorted(set(HOUSES))]

    build_terrain()
    build_water()

    # ---- sky: a painted gradient (deep blue zenith, warm horizon) that brightens as the sun rises
    world = bpy.data.worlds.new("dawn")
    scene.world = world
    world.use_nodes = True
    wn = world.node_tree
    bg = wn.nodes["Background"]
    tc = wn.nodes.new("ShaderNodeTexCoord")
    sepz = wn.nodes.new("ShaderNodeSeparateXYZ")
    wn.links.new(tc.outputs["Generated"], sepz.inputs[0])
    ramp = wn.nodes.new("ShaderNodeValToRGB")
    els = ramp.color_ramp.elements
    els[0].position, els[0].color = 0.48, (0.95, 0.55, 0.30, 1)
    els[1].position, els[1].color = 0.75, (0.10, 0.18, 0.42, 1)
    mid = els.new(0.54)
    mid.color = (0.98, 0.78, 0.55, 1)
    wn.links.new(sepz.outputs["Z"], ramp.inputs["Fac"])
    wn.links.new(ramp.outputs["Color"], bg.inputs["Color"])
    for f, strength in ((1, 0.18), (170, 0.55), (330, 0.9), (900, 1.1)):
        bg.inputs["Strength"].default_value = strength
        bg.inputs["Strength"].keyframe_insert("default_value", frame=f)

    sun_data = bpy.data.lights.new("sun", "SUN")
    sun_data.color = (1.0, 0.78, 0.55)
    sun_data.angle = math.radians(1.2)
    sun = bpy.data.objects.new("sun", sun_data)
    scene.collection.objects.link(sun)
    for f, elev, energy in ((1, 4.0, 0.4), (170, 9.0, 2.2), (330, 16.0, 3.6), (900, 22.0, 4.2)):
        sun.rotation_euler = Euler((math.radians(90 - elev), 0, math.radians(48 + 180)))
        sun.keyframe_insert("rotation_euler", frame=f)
        sun_data.energy = energy
        sun_data.keyframe_insert("energy", frame=f)
    moon = bpy.data.lights.new("moonfill", "SUN")
    moon.color = (0.45, 0.6, 1.0)
    moon.energy = 0.35
    mo = bpy.data.objects.new("moonfill", moon)
    mo.rotation_euler = Euler((math.radians(40), 0, math.radians(-30)))
    scene.collection.objects.link(mo)

    # ---- the seraph wreck on its ridge: giant, glowing, with light shafts and rising motes
    relic_pos = on_ground(58, 88, -1.2)
    relic_root = root_of(src["relic"])
    relic = relic_root.copy()
    props.objects.link(relic)
    for child in [o for o in src["relic"] if o.parent == relic_root]:
        c = child.copy()
        c.parent = relic
        props.objects.link(c)
    relic.location = relic_pos
    relic.scale = (11, 11, 11)
    relic.rotation_euler = Euler((math.radians(-8), math.radians(12), math.radians(30)))
    boost_emission([relic] + list(relic.children), (0.45, 0.95, 1.0), 0.7)
    glow_data = bpy.data.lights.new("relic_glow", "POINT")
    glow_data.color = (0.45, 0.9, 1.0)
    glow_data.shadow_soft_size = 4
    glow = bpy.data.objects.new("relic_glow", glow_data)
    glow.location = relic_pos + Vector((0, 0, 12))
    scene.collection.objects.link(glow)
    for f, e in ((1, 9000), (60, 14000), (120, 9000), (300, 10000), (700, 10000), (840, 80000), (900, 600000)):
        glow_data.energy = e
        glow_data.keyframe_insert("energy", frame=f)
    shaft_data = bpy.data.lights.new("relic_shaft", "SPOT")
    shaft_data.color = (0.55, 0.95, 1.0)
    shaft_data.energy = 400000
    shaft_data.spot_size = math.radians(22)
    shaft = bpy.data.objects.new("relic_shaft", shaft_data)
    shaft.location = relic_pos + Vector((0, 0, 2))
    shaft.rotation_euler = Euler((0, math.radians(180), 0))  # points up into the mist
    scene.collection.objects.link(shaft)
    mote_mat = emission_material("mote", (0.55, 0.95, 1.0), 40)
    for k in range(160):
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=rng.uniform(0.05, 0.14))
        m = bpy.context.active_object
        m.data.materials.append(mote_mat)
        props.objects.unlink(m) if m.name in props.objects else None
        start = relic_pos + Vector((rng.uniform(-18, 18), rng.uniform(-18, 18), rng.uniform(0, 4)))
        m.location = start
        m.keyframe_insert("location", frame=1)
        m.location = start + Vector((rng.uniform(-3, 3), rng.uniform(-3, 3), rng.uniform(20, 40)))
        m.keyframe_insert("location", frame=FRAMES)

    # ---- village on its shelf: houses round a square, lanterns, campfire, tent, bridge over the river
    village = Vector((12, 4))
    for k, objs in enumerate(houses * 2):
        a = k / 16 * 6.283 + rng.uniform(-0.12, 0.12)
        r = rng.uniform(13, 22)
        x, y = village.x + math.cos(a) * r, village.y + math.sin(a) * r
        if road_distance(x, y) < 4.5:
            continue
        root = root_of(objs)
        dup = root.copy()
        props.objects.link(dup)
        for child in [o for o in objs if o.parent == root]:
            c = child.copy()
            c.parent = dup
            props.objects.link(c)
        dup.location = on_ground(x, y, -0.2)
        dup.rotation_euler = Euler((0, 0, a + math.pi / 2))
        dup.scale = (1.4, 1.4, 1.4)
    lantern_mat_boost = (1.0, 0.62, 0.28)
    for k in range(10):
        t = k / 9
        (ax, ay), (bx, by) = ROAD[2], ROAD[4]
        x, y = ax + (bx - ax) * t + 3.2, ay + (by - ay) * t - 1.0
        root = root_of(src["lanterns"])
        dup = root.copy()
        props.objects.link(dup)
        dup.location = on_ground(x, y)
        dup.rotation_euler = Euler((0, 0, math.atan2(by - ay, bx - ax)))
        dup.scale = (1.3, 1.3, 1.3)
        lamp = bpy.data.lights.new("lantern%d" % k, "POINT")
        lamp.color = lantern_mat_boost
        lamp.energy = 600
        lamp.shadow_soft_size = 0.4
        lo = bpy.data.objects.new(lamp.name, lamp)
        lo.location = on_ground(x, y, 2.6)
        scene.collection.objects.link(lo)
    boost_emission(src["lanterns"], lantern_mat_boost, 8.0)
    for name, pos, s in (("campfire", (4, -4), 1.6), ("tent", (-2, -9), 1.5)):
        root = root_of(src[name])
        dup = root.copy()
        props.objects.link(dup)
        dup.location = on_ground(*pos)
        dup.scale = (s, s, s)
    fire = bpy.data.lights.new("fire", "POINT")
    fire.color = (1.0, 0.5, 0.2)
    fire.shadow_soft_size = 0.3
    fo = bpy.data.objects.new("fire", fire)
    fo.location = on_ground(4, -4, 1.0)
    scene.collection.objects.link(fo)
    for f in range(1, FRAMES + 1, 4):
        fire.energy = 900 + 500 * math.sin(f * 1.7) * math.sin(f * 0.37)
        fire.keyframe_insert("energy", frame=f)
    bridge_root = root_of(src["bridge"])
    bx, by = 22 * math.sin(-8 / 38.0) - 14, -8.0
    for k in range(-9, 10):
        dup = bridge_root.copy()
        props.objects.link(dup)
        dup.location = Vector((bx + k * 1.0, by + k * 0.4, -0.6))
        dup.rotation_euler = Euler((0, 0, math.atan2(0.4, 1.0)))
        dup.scale = (1.0, 3.0, 1.0)

    # ---- forests, grass and rocks
    def forest_ok(x, y):
        h = ground_height(x, y)
        return (road_distance(x, y) > 5 and h > -0.8 and math.hypot(x - 12, y - 4) > 26 and
                clear_of_shots(x, y) and math.hypot(x, y) < 185)
    scatter([mesh_roots(src["conifer"])] * 2 + [mesh_roots(src["broadleaf"])], 1400, forest_ok, (1.1, 1.9),
            props, 3)

    def grass_ok(x, y):
        return abs(x) < 120 and abs(y) < 120 and road_distance(x, y) > 1.8 and ground_height(x, y) > -0.9
    scatter([mesh_roots(src["grass"])], 9000, grass_ok, (1.6, 3.2), props, 5)


    # ---- low mist banks over the river and around the wreck
    bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, 2.5))
    mist = bpy.context.active_object
    mist.scale = (420, 420, 7)
    mm = bpy.data.materials.new("mist")
    mm.use_nodes = True
    nt = mm.node_tree
    nt.nodes.remove(nt.nodes["Principled BSDF"])
    pv = nt.nodes.new("ShaderNodeVolumePrincipled")
    pv.inputs["Color"].default_value = (0.86, 0.9, 1.0, 1)
    pv.inputs["Anisotropy"].default_value = 0.4
    nz = nt.nodes.new("ShaderNodeTexNoise")
    nz.inputs["Scale"].default_value = 0.025
    nz.inputs["Detail"].default_value = 4
    mr = nt.nodes.new("ShaderNodeMapRange")
    mr.inputs["From Min"].default_value = 0.45
    mr.inputs["From Max"].default_value = 0.75
    mr.inputs["To Max"].default_value = 0.012
    nt.links.new(nz.outputs["Fac"], mr.inputs["Value"])
    nt.links.new(mr.outputs["Result"], pv.inputs["Density"])
    nt.links.new(pv.outputs[0], nt.nodes["Material Output"].inputs["Volume"])
    mist.data.materials.append(mm)

    # ---- actors
    def spawn(kind, name):
        objs = import_glb(ASSETS[kind], actors)
        arm = armature_of(objs)
        clear_nla(arm)
        root = root_of(objs)
        root.name = name
        return root, arm

    hero, hero_arm = spawn("hero", "hero")
    wolf, wolf_arm = spawn("wolf", "wolf_actor")
    beast, beast_arm = spawn("shadow", "shadow_actor")
    sword_light = bpy.data.lights.new("sword", "POINT")
    sword_light.color = (1.0, 0.86, 0.6)
    sl = bpy.data.objects.new("sword_light", sword_light)
    scene.collection.objects.link(sl)

    # Hero: runs the road (331-510), fights at the forest edge (511-690), stands before the wreck (691-900).
    prefs = bpy.context.preferences.edit
    prefs.keyframe_new_interpolation_type = "LINEAR"  # actors move at constant speed
    run_from, run_to = Vector(ROAD[4]), Vector(ROAD[5])
    run_dir = (run_to - run_from).normalized()
    face_run = math.atan2(run_dir.y, run_dir.x) - math.pi / 2  # model front is +Y
    for f, t in ((331, 0.0), (510, 1.0)):
        p = run_from + (run_to - run_from) * (0.05 + 0.5 * t)
        hero.location = on_ground(p.x, p.y)
        hero.rotation_euler = Euler((0, 0, face_run))
        hero.keyframe_insert("location", frame=f)
        hero.keyframe_insert("rotation_euler", frame=f)
    fight = on_ground(44, 58)
    hero.location = fight
    hero.rotation_euler = Euler((0, 0, math.radians(200)))
    hero.keyframe_insert("location", frame=511)
    hero.keyframe_insert("rotation_euler", frame=511)
    hero.keyframe_insert("location", frame=690)
    stand = on_ground(52, 74)
    face_relic = math.atan2(relic_pos.y - stand.y, relic_pos.x - stand.x) - math.pi / 2
    hero.location = stand
    hero.rotation_euler = Euler((0, 0, face_relic))
    hero.keyframe_insert("location", frame=691)
    hero.keyframe_insert("rotation_euler", frame=691)
    for fc in hero.animation_data.action.fcurves if hero.animation_data and hero.animation_data.action and \
            hasattr(hero.animation_data.action, "fcurves") else []:
        for kp in fc.keyframe_points:
            kp.interpolation = "LINEAR"
    prefs.keyframe_new_interpolation_type = "BEZIER"
    play(hero_arm, "hum_idle_relaxed", 1, 330)
    play(hero_arm, "hum_run_fwd", 331, 510)
    play(hero_arm, "hum_attack_sword", 560, 690)
    play(hero_arm, "hum_idle_relaxed", 691, 900)

    # Wolf and shadow beast charge at the hero in the fight beat.
    for actor, arm, side in ((wolf, wolf_arm, 1), (beast, beast_arm, -1)):
        start = fight + Vector((side * 9, -14, 0))
        actor.location = on_ground(start.x, start.y)
        face = math.atan2(fight.y - start.y, fight.x - start.x) - math.pi / 2
        actor.rotation_euler = Euler((0, 0, face))
        actor.keyframe_insert("location", frame=1)
        actor.keyframe_insert("location", frame=520)
        actor.keyframe_insert("rotation_euler", frame=520)
        end = fight + (start - fight).normalized() * 2.0
        actor.location = on_ground(end.x, end.y)
        actor.keyframe_insert("location", frame=585)
        actor.scale = (0, 0, 0)  # hidden until the fight beat
        actor.keyframe_insert("scale", frame=510)
        actor.scale = (1.3, 1.3, 1.3)
        actor.keyframe_insert("scale", frame=511)
        play(arm, "canine_run", 511, 585)
        play(arm, "canine_attack_bite", 586, 690)

    # Sword light trail: an emissive crescent that sweeps on the strike frames.
    bpy.ops.mesh.primitive_torus_add(major_radius=1.4, minor_radius=0.05, major_segments=48, minor_segments=8)
    arc = bpy.context.active_object
    arc.name = "slash"
    arc.data.materials.append(emission_material("slash", (1.0, 0.86, 0.55), 60))
    arc.location = fight + Vector((0, 0, 1.2))
    arc.scale = (0.01, 0.01, 0.01)
    for f in (585, 600, 612, 640, 652, 664):
        arc.scale = (0.01, 0.01, 0.01)
        arc.keyframe_insert("scale", frame=f)
        arc.scale = (1, 1, 0.25) if f in (600, 652) else (0.01, 0.01, 0.01)
        arc.rotation_euler = Euler((math.radians(70), 0, math.radians(rng.uniform(0, 360))))
        arc.keyframe_insert("rotation_euler", frame=f)
        arc.keyframe_insert("scale", frame=f + 1)
    sl.location = fight + Vector((0, 0, 1.5))
    for f, e in ((580, 0), (600, 4000), (612, 0), (650, 0), (652, 4000), (664, 0)):
        sword_light.energy = e
        sword_light.keyframe_insert("energy", frame=f)

    # ---- cameras: one per beat, bound with timeline markers
    def camera(name, lens, keys, focus=None, fstop=4.0):
        data = bpy.data.cameras.new(name)
        data.lens = lens
        data.clip_end = 2000
        cam = bpy.data.objects.new(name, data)
        scene.collection.objects.link(cam)
        if focus is not None:
            data.dof.use_dof = True
            data.dof.focus_object = focus
            data.dof.aperture_fstop = fstop
        target = bpy.data.objects.new(name + "_target", None)
        scene.collection.objects.link(target)
        con = cam.constraints.new("TRACK_TO")
        con.target = target
        con.track_axis = "TRACK_NEGATIVE_Z"
        con.up_axis = "UP_Y"
        for f, pos, look in keys:
            cam.location = pos
            cam.keyframe_insert("location", frame=f)
            target.location = look
            target.keyframe_insert("location", frame=f)
        return cam

    r = relic_pos
    c1 = camera("cam_wreck", 32, [
        (1, r + Vector((-90, -110, 70)), r + Vector((0, 0, 14))),
        (150, r + Vector((-38, -52, 24)), r + Vector((0, 0, 9))),
    ])
    v3 = on_ground(12, 4)
    c2 = camera("cam_valley", 24, [
        (151, Vector((-120, -150, 95)), Vector((10, 20, 0))),
        (250, Vector((-60, -70, 40)), v3 + Vector((0, 0, 2))),
        (330, Vector((-12, -30, 12)), v3 + Vector((4, 4, 3))),
    ])
    # Tracking shot: the camera rides along with the hero (parented), low and to his side.
    c3 = camera("cam_run", 40, [
        (331, Vector((3.2, -2.8, 0.9)), Vector((0, 0.6, 1.15))),
        (510, Vector((2.6, 1.8, 1.5)), Vector((0, 0.2, 1.25))),
    ], focus=hero, fstop=2.8)
    c3.parent = hero
    c3.constraints[0].target.parent = hero
    c4 = camera("cam_fight", 30, [
        (511, fight + Vector((-6, 7, 2.2)), fight + Vector((0, -6, 1.0))),
        (600, fight + Vector((-3.5, 4.5, 1.4)), fight + Vector((0, 0, 1.1))),
        (690, fight + Vector((3.5, 5.5, 1.8)), fight + Vector((0, 0, 1.2))),
    ], focus=hero, fstop=2.2)
    c5 = camera("cam_rise", 28, [
        (691, stand + Vector((-4, -6, 1.7)), stand + Vector((0, 0, 1.6))),
        (780, stand + Vector((-10, -14, 6)), r + Vector((0, 0, 8))),
        (900, stand + Vector((-40, -60, 45)), r + Vector((0, 0, 14))),
    ])
    for f, cam in ((1, c1), (151, c2), (331, c3), (511, c4), (691, c5)):
        m = scene.timeline_markers.new("cut%d" % f, frame=f)
        m.camera = cam
    scene.camera = c1

    # ---- render
    if preview:
        pdir = os.path.join(out_dir, "preview")
        os.makedirs(pdir, exist_ok=True)
        scene.render.image_settings.file_format = "JPEG"
        for f in (100, 290, 430, 600, 880):
            scene.frame_set(f)
            for mk in sorted(scene.timeline_markers, key=lambda m: m.frame):
                if mk.frame <= f:
                    scene.camera = mk.camera
            scene.render.filepath = os.path.join(pdir, "f%03d.jpg" % f)
            bpy.ops.render.render(write_still=True)
        print("PREVIEW_DONE", scene.view_settings.view_transform, scene.view_settings.look, flush=True)
        return
    if hasattr(scene.render.image_settings, "media_type"):  # Blender 5: video is its own media type
        scene.render.image_settings.media_type = "VIDEO"
    scene.render.image_settings.file_format = "FFMPEG"
    scene.render.ffmpeg.format = "MPEG4"
    scene.render.ffmpeg.codec = "H264"
    scene.render.ffmpeg.constant_rate_factor = "HIGH"
    scene.render.ffmpeg.gop_size = 15
    scene.render.ffmpeg.audio_codec = "NONE"
    scene.render.filepath = os.path.join(out_dir, "opening_v001.mp4")
    bpy.ops.render.render(animation=True)
    print("FILM_DONE", flush=True)


if __name__ == "__main__":
    main()
