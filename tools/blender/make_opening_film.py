"""Opening film v002: a 30 s wordless cinematic shown when the game starts.

  blender -b --factory-startup --python tools/blender/make_opening_film.py -- <out_dir> [preview]

v001 used the game's low-poly assets and looked cheap. v002 builds every object from scratch for this
film (refractive seraph crystals, paper sky lanterns, a hand-made miniature of Riverford on a wooden
table, a sword in a mossy stone) and lights them with a real dusk sky photograph (HDRI) and
photographic textures, with shallow depth of field like a macro lens. No text anywhere.

Photographic sources are CC0 from Poly Haven (polyhaven.com) and are downloaded into _film_assets/
on first run (not committed): qwantani_dusk_2 (HDRI), rock_face, forest_ground_04, wood_table_001.

Beats (30 fps, 900 frames):
  1   - 180  a seraph crystal floats in the dark over a mossy stone, shards circling, dust in its light
  181 - 360  hundreds of paper lanterns lift off a dusk meadow into the sky
  361 - 540  a miniature Riverford on a wooden table: river, bridge, lit windows, string lights
  541 - 720  a sword stands in a mossy stone on a hill; crystal shards orbit it
  721 - 900  the shards converge on the blade, which flares until the frame burns white

'preview' renders five stills at low samples into <out_dir>/preview instead of the film.
Output: <out_dir>/opening_v001.mp4 (H.264, 1280x720, silent; the game plays the title music under it).
"""

import math
import os
import random
import sys
import urllib.request

import bpy
from mathutils import Euler, Vector

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
ASSETS = os.path.join(ROOT, "_film_assets")
FPS, FRAMES = 30, 900
rng = random.Random(27)

POLYHAVEN = "https://dl.polyhaven.org/file/ph-assets/"
SOURCES = ["HDRIs/hdr/2k/qwantani_dusk_2_2k.hdr"] + [
    "Textures/jpg/2k/%s/%s_%s_2k.jpg" % (t, t, m)
    for t in ("rock_face", "forest_ground_04", "wood_table_001") for m in ("diff", "nor_gl", "rough")]


def fetch_sources():
    os.makedirs(ASSETS, exist_ok=True)
    for s in SOURCES:
        path = os.path.join(ASSETS, os.path.basename(s))
        if not os.path.exists(path):
            urllib.request.urlretrieve(POLYHAVEN + s, path)


# ------------------------------------------------------------------ materials
def nodes_of(datablock):
    datablock.use_nodes = True
    return datablock.node_tree.nodes, datablock.node_tree.links


def pbr(name, tex, scale=1.0, tint=None):
    """Principled material from a Poly Haven texture set (diffuse, GL normal, roughness), box-projected."""
    m = bpy.data.materials.new(name)
    n, l = nodes_of(m)
    b = n["Principled BSDF"]
    coord = n.new("ShaderNodeTexCoord")
    mapping = n.new("ShaderNodeMapping")
    mapping.inputs["Scale"].default_value = (scale, scale, scale)
    l.new(coord.outputs["Object"], mapping.inputs["Vector"])

    def image(kind, colour):
        t = n.new("ShaderNodeTexImage")
        t.image = bpy.data.images.load(os.path.join(ASSETS, "%s_%s_2k.jpg" % (tex, kind)), check_existing=True)
        if not colour:
            t.image.colorspace_settings.name = "Non-Color"
        t.projection = "BOX"
        t.projection_blend = 0.25
        l.new(mapping.outputs["Vector"], t.inputs["Vector"])
        return t
    diff = image("diff", True)
    if tint:
        mix = n.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        mix.blend_type = "MULTIPLY"
        mix.inputs["Factor"].default_value = 1
        mix.inputs["B"].default_value = (*tint, 1)
        l.new(diff.outputs["Color"], mix.inputs["A"])
        l.new(mix.outputs["Result"], b.inputs["Base Color"])
    else:
        l.new(diff.outputs["Color"], b.inputs["Base Color"])
    l.new(image("rough", False).outputs["Color"], b.inputs["Roughness"])
    nm = n.new("ShaderNodeNormalMap")
    l.new(image("nor_gl", False).outputs["Color"], nm.inputs["Color"])
    l.new(nm.outputs["Normal"], b.inputs["Normal"])
    return m


def principled(name, colour, rough=0.5, metal=0.0, emit=None, strength=0.0, transmission=0.0, ior=1.45, sss=0.0):
    m = bpy.data.materials.new(name)
    n, _ = nodes_of(m)
    b = n["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*colour, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    b.inputs["IOR"].default_value = ior
    b.inputs["Transmission Weight"].default_value = transmission
    b.inputs["Subsurface Weight"].default_value = sss
    if emit:
        b.inputs["Emission Color"].default_value = (*emit, 1)
        b.inputs["Emission Strength"].default_value = strength
    return m


def glass(name):
    """Refracting pale-cyan crystal (EEVEE ray-traced refraction)."""
    m = principled(name, (0.78, 0.97, 1.0), rough=0.02, transmission=1.0, ior=1.5, emit=(0.4, 0.9, 1.0),
                   strength=0.15)
    for attr, value in (("surface_render_method", "DITHERED"), ("use_raytrace_refraction", True),
                        ("refraction_depth", 0.05), ("use_screen_refraction", True)):
        if hasattr(m, attr):
            setattr(m, attr, value)
    return m


# ------------------------------------------------------------------ objects
def link(obj):
    if obj.name not in bpy.context.scene.collection.objects:
        bpy.context.scene.collection.objects.link(obj)
    return obj


def add(op, **kw):
    getattr(bpy.ops.mesh, op)(**kw)
    return bpy.context.active_object


def smooth(obj, bevel=0.0, segments=2, subsurf=0, flat=False):
    for p in obj.data.polygons:
        p.use_smooth = not flat
    if bevel:
        mod = obj.modifiers.new("bevel", "BEVEL")
        mod.width = bevel
        mod.segments = segments
        mod.limit_method = "ANGLE"
    if subsurf:
        mod = obj.modifiers.new("subsurf", "SUBSURF")
        mod.levels = mod.render_levels = subsurf
    return obj


def crystal(location, length, radius, mat, rot=(0, 0, 0)):
    """Hexagonal crystal: a prism whose two ends rise to points."""
    mesh = bpy.data.meshes.new("crystal")
    body = length * 0.3
    verts = [(0, 0, -length / 2), (0, 0, length / 2)]
    for z in (-body, body):
        for k in range(6):
            a = k / 6 * 6.283 + 0.26
            jitter = rng.uniform(0.85, 1.12)
            verts.append((math.cos(a) * radius * jitter, math.sin(a) * radius * jitter, z))
    faces = []
    for k in range(6):
        a, b = 2 + k, 2 + (k + 1) % 6
        c, d = 8 + k, 8 + (k + 1) % 6
        faces += [(a, b, d, c), (0, b, a), (1, c, d)]
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = link(bpy.data.objects.new("crystal", mesh))
    obj.location = location
    obj.rotation_euler = Euler(rot)
    mesh.materials.append(mat)
    return smooth(obj, bevel=radius * 0.05, segments=1, flat=True)


def boulder(location, size, mat, seed):
    b = add("primitive_ico_sphere_add", subdivisions=5, radius=size, location=location)
    tex = bpy.data.textures.new("boulder%d" % seed, "VORONOI")
    tex.noise_scale = 0.55
    d = b.modifiers.new("shape", "DISPLACE")
    d.texture = tex
    d.strength = size * 0.3
    d.texture_coords = "OBJECT"
    b.scale = (1.0, 0.85, 0.62)
    b.data.materials.append(mat)
    return smooth(b)


def key_loc(obj, frame, value):
    obj.location = value
    obj.keyframe_insert("location", frame=frame)


def parent_keep(child, parent):
    child.parent = parent
    child.matrix_parent_inverse = parent.matrix_world.inverted()


def camera(name, lens, keys, focus=None, fstop=2.0):
    data = bpy.data.cameras.new(name)
    data.lens = lens
    data.clip_start = 0.01
    data.clip_end = 600
    cam = link(bpy.data.objects.new(name, data))
    target = link(bpy.data.objects.new(name + "_target", None))
    con = cam.constraints.new("TRACK_TO")
    con.target = target
    con.track_axis = "TRACK_NEGATIVE_Z"
    con.up_axis = "UP_Y"
    data.dof.use_dof = True
    data.dof.aperture_fstop = fstop
    data.dof.focus_object = focus or target
    for f, pos, look in keys:
        key_loc(cam, f, Vector(pos))
        key_loc(target, f, Vector(look))
    return cam


def point_light(name, location, colour, energy, radius=0.1):
    light = link(bpy.data.objects.new(name, bpy.data.lights.new(name, "POINT")))
    light.data.color = colour
    light.data.energy = energy
    light.data.shadow_soft_size = radius
    light.location = location
    return light


# ------------------------------------------------------------------ the sets
def set_crystal(origin, mats):
    """Beat 1: the seraph crystal over a mossy stone, shards circling, motes drifting."""
    boulder(origin + Vector((0, 0, -0.55)), 0.9, mats["moss_rock"], 1)
    centre = origin + Vector((0, 0, 0.78))
    core = crystal(centre, 1.1, 0.17, mats["crystal"], rot=(0.18, 0.1, 0))
    inner = crystal(centre, 0.8, 0.055, mats["core"], rot=(0.18, 0.1, 0))
    parent_keep(inner, core)
    core.keyframe_insert("rotation_euler", frame=1)
    core.rotation_euler = Euler((0.18, 0.1, 1.6))
    core.keyframe_insert("rotation_euler", frame=180)
    key_loc(core, 1, centre)
    key_loc(core, 90, centre + Vector((0, 0, 0.06)))
    key_loc(core, 180, centre)
    point_light("crystal_light", centre, (0.45, 0.9, 1.0), 150, 0.12)
    rim = point_light("rim_light", origin + Vector((1.6, 1.8, 1.6)), (1.0, 0.55, 0.3), 300, 0.4)
    pivot = link(bpy.data.objects.new("shard_ring", None))
    pivot.location = centre
    for k in range(16):
        a = k / 16 * 6.283
        r = rng.uniform(0.5, 0.95)
        s = crystal(centre + Vector((math.cos(a) * r, math.sin(a) * r, rng.uniform(-0.35, 0.35))),
                    rng.uniform(0.12, 0.28), rng.uniform(0.02, 0.045), mats["crystal"],
                    rot=(rng.uniform(0, 3), rng.uniform(0, 3), rng.uniform(0, 3)))
        parent_keep(s, pivot)
    pivot.keyframe_insert("rotation_euler", frame=1)
    pivot.rotation_euler = Euler((0, 0, 2.2))
    pivot.keyframe_insert("rotation_euler", frame=180)
    for k in range(80):  # dust caught in the light
        m = add("primitive_ico_sphere_add", subdivisions=1, radius=rng.uniform(0.003, 0.008))
        m.data.materials.append(mats["mote"])
        # keep the dust behind and around the crystal, not in front of the lens
        p = origin + Vector((rng.uniform(-1.3, 1.3), rng.uniform(-0.4, 1.6), rng.uniform(0.1, 1.7)))
        key_loc(m, 1, p)
        key_loc(m, 180, p + Vector((rng.uniform(-0.2, 0.2), rng.uniform(-0.2, 0.2), rng.uniform(0.15, 0.4))))
    return camera("cam_crystal", 85, [
        (1, origin + Vector((-3.6, -4.4, 1.3)), centre + Vector((0, 0, -0.05))),
        (180, origin + Vector((-1.2, -2.3, 0.95)), centre),
    ], focus=core, fstop=1.6)


def set_lanterns(origin, mats):
    """Beat 2: a dusk meadow; hundreds of lit paper lanterns lift off and drift up."""
    ground = add("primitive_plane_add", size=80, location=origin)
    ground.data.materials.append(mats["meadow"])
    ground.data.materials.append(mats["grass"])
    psys = ground.modifiers.new("grass", "PARTICLE_SYSTEM").particle_system.settings
    psys.type = "HAIR"
    psys.count = 40000
    psys.hair_length = 0.32
    psys.child_type = "INTERPOLATED"
    psys.child_percent = 8
    psys.rendered_child_count = 8
    psys.root_radius = 0.004
    psys.material_slot = "grass"
    bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=0.22, depth=0.5)
    template = bpy.context.active_object
    for v in template.data.vertices:  # soft bulge, narrower top
        t = (v.co.z + 0.25) / 0.5
        k = 1.0 + 0.12 * math.sin(t * math.pi) - 0.25 * t * t
        v.co.x *= k
        v.co.y *= k
    template.data.materials.append(mats["paper"])
    smooth(template, subsurf=1)
    template.hide_render = True
    for k in range(240):
        lan = link(template.copy())
        lan.hide_render = False
        start = origin + Vector((rng.uniform(-14, 14), rng.uniform(-4, 26), rng.uniform(0.25, 1.0)))
        launch = rng.randint(181, 300)
        drift = Vector((rng.uniform(-3, 3), rng.uniform(-1, 5), 0))
        key_loc(lan, 181, start)
        key_loc(lan, launch, start)
        key_loc(lan, 420, start + drift + Vector((0, 0, rng.uniform(2.5, 6.0) * (420 - launch) / 30)))
        lan.rotation_euler = Euler((rng.uniform(-0.1, 0.1), rng.uniform(-0.1, 0.1), rng.uniform(0, 6)))
        s = rng.uniform(0.8, 1.25)
        lan.scale = (s, s, s)
    return camera("cam_lanterns", 24, [
        (181, origin + Vector((0.6, -6.5, 0.45)), origin + Vector((0, 6, 2.0))),
        (360, origin + Vector((-0.4, -5.2, 0.8)), origin + Vector((0, 8, 8.0))),
    ], fstop=5.6)


def house(origin, w, d, h, mats, roof, rot):
    root = link(bpy.data.objects.new("house", None))
    root.location = origin
    root.rotation_euler = Euler((0, 0, rot))

    def part(op, loc, scale, mat, **kw):
        o = add(op, location=loc, **kw)
        o.scale = scale
        o.data.materials.append(mat)
        o.parent = root
        return o
    smooth(part("primitive_cube_add", (0, 0, h / 2), (w, d, h), mats["plaster"], size=1), bevel=0.002, flat=True)
    for x in (-w / 2, w / 2):
        for y in (-d / 2, d / 2):
            part("primitive_cube_add", (x, y, h / 2), (0.008, 0.008, h), mats["timber"], size=1)
    part("primitive_cube_add", (0, 0, h * 0.5), (w + 0.004, d + 0.004, 0.006), mats["timber"], size=1)
    r = part("primitive_cylinder_add", (0, 0, h + w * 0.18), (1, 0.6, 1), roof, vertices=3, radius=w * 0.62,
             depth=d * 1.15, rotation=(math.pi / 2, 0, math.pi / 2))
    smooth(r, flat=True)
    for k in range(2):
        for side in (-1, 1):
            part("primitive_cube_add", ((k - 0.5) * w * 0.45, side * (d / 2 + 0.0008), h * 0.6),
                 (w * 0.15, 0.002, h * 0.22), mats["window"], size=1)
    return root


def tree(origin, height, mats):
    t = add("primitive_cylinder_add", vertices=8, radius=height * 0.035, depth=height * 0.3,
            location=origin + Vector((0, 0, height * 0.15)))
    t.data.materials.append(mats["timber"])
    for k in range(3):
        c = add("primitive_cone_add", vertices=12, radius1=height * (0.3 - k * 0.07), depth=height * 0.42,
                location=origin + Vector((0, 0, height * (0.38 + k * 0.2))))
        c.data.materials.append(mats["pine"])
        smooth(c)


def set_diorama(origin, mats):
    """Beat 3: a hand-made miniature of Riverford on a wooden table, seen through a macro lens."""
    table = add("primitive_plane_add", size=6, location=origin)
    table.data.materials.append(mats["wood"])
    base = add("primitive_cylinder_add", vertices=96, radius=0.75, depth=0.08, location=origin + Vector((0, 0, 0.04)))
    base.scale = (1.0, 0.7, 1.0)
    base.data.materials.append(mats["moss_ground"])
    smooth(base, bevel=0.012, segments=3)
    water = add("primitive_plane_add", size=1, location=origin + Vector((0.08, 0, 0.0815)))
    water.scale = (0.12, 1.0, 1)
    water.rotation_euler = Euler((0, 0, 0.35))
    water.data.materials.append(mats["water"])
    deck = add("primitive_cube_add", size=1, location=origin + Vector((0.08, 0.02, 0.09)))
    deck.scale = (0.26, 0.05, 0.008)
    deck.rotation_euler = Euler((0, 0, 0.35 + math.pi / 2))
    deck.data.materials.append(mats["timber"])
    roofs = [principled("roof%d" % k, c, rough=0.75) for k, c in
             enumerate([(0.45, 0.12, 0.08), (0.18, 0.2, 0.25), (0.35, 0.22, 0.12), (0.22, 0.24, 0.3)])]
    spots = [(-0.35, -0.12), (-0.22, 0.14), (-0.5, 0.08), (-0.4, 0.3), (0.36, -0.2), (0.45, 0.08),
             (0.3, 0.26), (-0.12, -0.3), (0.55, -0.05), (-0.58, -0.18)]
    for k, (x, y) in enumerate(spots):
        house(origin + Vector((x, y, 0.08)), rng.uniform(0.07, 0.1), rng.uniform(0.05, 0.07), rng.uniform(0.05, 0.07),
              mats, roofs[k % 4], rng.uniform(-0.4, 0.4) + (0.35 if x > 0 else -0.2))
    for k in range(30):
        a = rng.uniform(0, 6.283)
        r = rng.uniform(0.5, 0.7)
        tree(origin + Vector((math.cos(a) * r, math.sin(a) * r * 0.68, 0.08)), rng.uniform(0.09, 0.16), mats)
    for k in range(24):  # string lights across the square
        t = k / 23
        p = origin + Vector((-0.45 + 0.42 * t, -0.05 + 0.25 * t, 0.2 - 0.04 * math.sin(t * math.pi)))
        bulb = add("primitive_ico_sphere_add", subdivisions=1, radius=0.004, location=p)
        bulb.data.materials.append(mats["bulb"])
    crystal(origin + Vector((0.5, 0.28, 0.15)), 0.09, 0.012, mats["core"], rot=(0.3, 0, 0))
    point_light("diorama_warm", origin + Vector((-0.25, 0.05, 0.3)), (1.0, 0.65, 0.35), 8, 0.05)
    point_light("diorama_key", origin + Vector((1.2, -1.0, 1.4)), (1.0, 0.8, 0.6), 120, 0.4)
    return camera("cam_diorama", 100, [
        (361, origin + Vector((-1.6, -1.2, 0.45)), origin + Vector((-0.35, -0.05, 0.12))),
        (540, origin + Vector((0.9, -1.5, 0.5)), origin + Vector((0.3, 0.05, 0.12))),
    ], fstop=2.0)


def sword(origin, mats, blade_mat):
    root = link(bpy.data.objects.new("sword", None))
    root.location = origin

    def part(op, loc, scale, mat, **kw):
        o = add(op, location=loc, **kw)
        o.scale = scale
        o.data.materials.append(mat)
        o.parent = root
        return o
    blade = part("primitive_cube_add", (0, 0, 0.55), (0.07, 0.012, 1.0), blade_mat, size=1)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    for v in blade.data.vertices:  # point at the tip
        t = (v.co.z + 0.5) / 1.0
        v.co.x *= max(0.03, 1 - max(0, t - 0.84) * 6.0)
    smooth(blade, bevel=0.003, flat=True)
    smooth(part("primitive_cube_add", (0, 0, 1.07), (0.24, 0.035, 0.03), mats["gold"], size=1), bevel=0.01,
           segments=3)
    part("primitive_cylinder_add", (0, 0, 1.19), (1, 1, 1), mats["leather"], vertices=16, radius=0.022, depth=0.2)
    smooth(part("primitive_uv_sphere_add", (0, 0, 1.31), (1, 1, 1), mats["gold"], radius=0.035))
    part("primitive_ico_sphere_add", (0, -0.02, 1.07), (1, 1, 1), mats["core"], subdivisions=1, radius=0.018)
    root.rotation_euler = Euler((0.06, -0.04, 0.3))
    return root


def set_sword(origin, mats):
    """Beats 4-5: a sword in a mossy stone on a hill; shards orbit, converge and the blade flares white."""
    hill = add("primitive_plane_add", size=60, location=origin + Vector((0, 0, -0.4)))
    hill.data.materials.append(mats["meadow"])
    boulder(origin + Vector((0, 0, -0.15)), 0.75, mats["moss_rock"], 2)
    flare = principled("blade", (0.8, 0.82, 0.86), rough=0.12, metal=1.0, emit=(0.6, 0.95, 1.0), strength=0)
    s = sword(origin + Vector((0, 0, -0.35)), mats, flare)
    em = flare.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"]
    for f, v in ((541, 0.0), (760, 0.3), (840, 6.0), (880, 60.0), (900, 400.0)):
        em.default_value = v
        em.keyframe_insert("default_value", frame=f)
    centre = origin + Vector((0, 0, 0.6))
    pivot = link(bpy.data.objects.new("sword_ring", None))
    pivot.location = centre
    for k in range(18):
        a = k / 18 * 6.283
        r = rng.uniform(0.9, 1.5)
        p = centre + Vector((math.cos(a) * r, math.sin(a) * r, rng.uniform(-0.4, 0.7)))
        sh = crystal(p, rng.uniform(0.12, 0.3), rng.uniform(0.02, 0.05), mats["crystal"],
                     rot=(rng.uniform(0, 3), rng.uniform(0, 3), rng.uniform(0, 3)))
        parent_keep(sh, pivot)
        local = sh.location.copy()
        key_loc(sh, 541, local)
        key_loc(sh, 780, local)
        key_loc(sh, 875, local * 0.06)  # converge on the blade
    pivot.keyframe_insert("rotation_euler", frame=541)
    pivot.rotation_euler = Euler((0, 0, 7.0))
    pivot.keyframe_insert("rotation_euler", frame=900)
    light = point_light("sword_light", origin + Vector((0, 0, 0.7)), (0.6, 0.95, 1.0), 20, 0.1)
    for f, e in ((541, 20), (780, 40), (860, 400), (900, 30000)):
        light.data.energy = e
        light.data.keyframe_insert("energy", frame=f)
    point_light("sword_rim", origin + Vector((1.5, 1.6, 1.4)), (1.0, 0.6, 0.35), 250, 0.4)
    cam4 = camera("cam_sword", 50, [
        (541, origin + Vector((-3.2, -3.8, 0.7)), origin + Vector((0, 0, 0.55))),
        (720, origin + Vector((2.6, -3.6, 1.1)), origin + Vector((0, 0, 0.6))),
    ], focus=s, fstop=2.2)
    cam5 = camera("cam_flare", 35, [
        (721, origin + Vector((-1.8, -2.4, 0.9)), origin + Vector((0, 0, 0.7))),
        (900, origin + Vector((-0.7, -1.0, 0.75)), origin + Vector((0, 0, 0.72))),
    ], focus=s, fstop=2.8)
    return cam4, cam5


# ------------------------------------------------------------------ main
def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    out_dir = os.path.abspath(args[0])
    preview = len(args) > 1 and args[1] == "preview"
    os.makedirs(out_dir, exist_ok=True)
    fetch_sources()

    scene = bpy.context.scene
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x, scene.render.resolution_y = 1280, 720
    scene.render.fps = FPS
    scene.frame_start, scene.frame_end = 1, FRAMES
    ee = scene.eevee
    ee.taa_render_samples = 24 if preview else 64
    ee.use_raytracing = True
    ee.use_shadows = True
    ee.volumetric_tile_size = "4"
    ee.use_volumetric_shadows = True
    scene.render.use_motion_blur = not preview
    scene.render.motion_blur_shutter = 0.35
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"

    # A real dusk sky photograph lights every set; each beat sets its own brightness.
    world = bpy.data.worlds.new("dusk")
    scene.world = world
    wn, wl = nodes_of(world)
    env = wn.new("ShaderNodeTexEnvironment")
    env.image = bpy.data.images.load(os.path.join(ASSETS, "qwantani_dusk_2_2k.hdr"))
    wl.new(env.outputs["Color"], wn["Background"].inputs["Color"])
    strength = wn["Background"].inputs["Strength"]
    for f, v in ((1, 0.05), (180, 0.07), (181, 1.0), (360, 0.85), (361, 0.4), (540, 0.4), (541, 0.9), (900, 0.9)):
        strength.default_value = v
        strength.keyframe_insert("default_value", frame=f)

    mats = {
        "moss_rock": pbr("moss_rock", "rock_face", 0.8, tint=(0.75, 0.85, 0.7)),
        "moss_ground": pbr("moss_ground", "forest_ground_04", 6.0),
        "meadow": pbr("meadow", "forest_ground_04", 0.4, tint=(0.8, 0.9, 0.65)),
        "wood": pbr("table_wood", "wood_table_001", 0.6),
        "crystal": glass("crystal"),
        "core": principled("crystal_core", (0.6, 0.95, 1.0), emit=(0.45, 0.92, 1.0), strength=6),
        "mote": principled("mote", (1, 1, 1), emit=(0.7, 0.95, 1.0), strength=8),
        "paper": principled("paper", (1.0, 0.72, 0.4), rough=0.7, sss=0.6, emit=(1.0, 0.5, 0.2), strength=2.2),
        "grass": principled("grass", (0.16, 0.24, 0.06), rough=0.6),
        "plaster": principled("plaster", (0.86, 0.8, 0.68), rough=0.85),
        "timber": principled("timber", (0.17, 0.1, 0.06), rough=0.7),
        "window": principled("window", (1.0, 0.7, 0.4), emit=(1.0, 0.62, 0.28), strength=12),
        "pine": principled("pine", (0.08, 0.17, 0.08), rough=0.8),
        "water": principled("water", (0.02, 0.06, 0.08), rough=0.02, ior=1.33),
        "bulb": principled("bulb", (1, 0.8, 0.5), emit=(1.0, 0.75, 0.4), strength=40),
        "gold": principled("gold", (0.95, 0.7, 0.32), rough=0.25, metal=1.0),
        "leather": principled("leather", (0.18, 0.09, 0.05), rough=0.6),
    }
    sets = {"crystal": Vector((0, 0, 0)), "lanterns": Vector((200, 0, 0)), "diorama": Vector((0, 200, 0)),
            "sword": Vector((200, 200, 0))}
    c1 = set_crystal(sets["crystal"], mats)
    c2 = set_lanterns(sets["lanterns"], mats)
    c3 = set_diorama(sets["diorama"], mats)
    c4, c5 = set_sword(sets["sword"], mats)
    for f, cam in ((1, c1), (181, c2), (361, c3), (541, c4), (721, c5)):
        scene.timeline_markers.new("cut%d" % f, frame=f).camera = cam
    scene.camera = c1

    if preview:
        pdir = os.path.join(out_dir, "preview")
        os.makedirs(pdir, exist_ok=True)
        scene.render.image_settings.file_format = "JPEG"
        for f in (120, 300, 460, 640, 860):
            scene.frame_set(f)
            for mk in sorted(scene.timeline_markers, key=lambda m: m.frame):
                if mk.frame <= f:
                    scene.camera = mk.camera
            scene.render.filepath = os.path.join(pdir, "f%03d.jpg" % f)
            bpy.ops.render.render(write_still=True)
        print("PREVIEW_DONE", flush=True)
        return
    if hasattr(scene.render.image_settings, "media_type"):  # Blender 5: video is its own media type
        scene.render.image_settings.media_type = "VIDEO"
    scene.render.image_settings.file_format = "FFMPEG"
    scene.render.ffmpeg.format = "MPEG4"
    scene.render.ffmpeg.codec = "H264"
    scene.render.ffmpeg.constant_rate_factor = "HIGH"
    scene.render.ffmpeg.gopsize = 15
    scene.render.ffmpeg.audio_codec = "NONE"
    scene.render.filepath = os.path.join(out_dir, "opening_v001.mp4")
    bpy.ops.render.render(animation=True)
    print("FILM_DONE", flush=True)


if __name__ == "__main__":
    main()
