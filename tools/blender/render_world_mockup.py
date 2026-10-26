"""Mock up a game frame of the 3D world pass from the existing game resources.

Run headless:
  blender -b --factory-startup --python tools/blender/render_world_mockup.py -- <out_dir>

Camera = the game camera: orthographic, yaw 45° (Blender yaw 135° here),
pitch 30°, 55.15 px/m at 1280x720. Sun shadows are off and soft blob shadows
sit under characters, as in the first in-game implementation (no shadow maps).
"""

import math
import os
import random
import sys

import bpy
import mathutils

ROOT = "C:/GitGit/gamesogong/Resources"
GLB = {
    "soil": ROOT + "/Environment/Nature/RockSoil_v001/Exports/nat_soil_tile_2m_v001.glb",
    "rock": ROOT + "/Environment/Nature/RockSoil_v001/Exports/nat_rock_fieldstone_medium_v001.glb",
    "tree": ROOT + "/Environment/Nature/StarterVegetation_v001/Exports/veg_tree_broadleaf_medium_v001.glb",
    "grass": ROOT + "/Environment/Nature/StarterVegetation_v001/Exports/veg_grass_clump_v001.glb",
    "house_small": ROOT + "/Environment/Architecture/CottageKit_v001/Exports/cottage_4x4m_v001.glb",
    "house_long": ROOT + "/Environment/Architecture/CottageKit_v001/Exports/cottage_4x6m_v001.glb",
    "wolf": ROOT + "/Creatures/Canine/WolfCombat_v001/Exports/canine_wolf_combat_v001.glb",
    "player": ROOT + "/Characters/Human/GameLODW_v010/Exports/hum_adult_lodw_worn_sword_v010.glb",
}
PX_PER_M = 55.15


def import_glb(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]
    roots = [o for o in new if o.parent is None]
    return new, roots


def as_collection(name, path):
    """Import a static GLB into a hidden collection for instancing."""
    objs, _ = import_glb(path)
    coll = bpy.data.collections.new(name)
    for o in objs:
        for c in o.users_collection:
            c.objects.unlink(o)
        coll.objects.link(o)
    return coll


def place(coll, x, y, rot_deg=0.0, scale=1.0):
    inst = bpy.data.objects.new(coll.name + "_inst", None)
    inst.instance_type = "COLLECTION"
    inst.instance_collection = coll
    inst.location = (x, y, 0)
    inst.rotation_euler = (0, 0, math.radians(rot_deg))
    inst.scale = (scale, scale, scale)
    bpy.context.scene.collection.objects.link(inst)
    return inst


def character(path, action_hint, frame, x, y, facing_deg):
    """Import a skinned GLB, pose it and stand it at (x, y)."""
    objs, roots = import_glb(path)
    rig = next(o for o in objs if o.type == "ARMATURE")
    action = next(a for a in bpy.data.actions if action_hint in a.name)
    rig.animation_data_create()
    rig.animation_data.action = action
    for root in roots:
        root.location = (x, y, 0)
        root.rotation_euler = (0, 0, math.radians(facing_deg))
    return rig, action, frame


def blob_shadow(x, y, rx, ry):
    bpy.ops.mesh.primitive_circle_add(vertices=32, radius=1, fill_type="NGON", location=(x, y, 0.004))
    disc = bpy.context.active_object
    disc.scale = (rx, ry, 1)
    mat = bpy.data.materials.new("blob")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    bsdf = nt.nodes.new("ShaderNodeBsdfTransparent")
    dark = nt.nodes.new("ShaderNodeBsdfDiffuse")
    dark.inputs["Color"].default_value = (0.02, 0.025, 0.03, 1)
    mix = nt.nodes.new("ShaderNodeMixShader")
    tex = nt.nodes.new("ShaderNodeTexCoord")
    grad = nt.nodes.new("ShaderNodeTexGradient")
    grad.gradient_type = "SPHERICAL"
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].color = (0, 0, 0, 1)
    ramp.color_ramp.elements[1].position = 0.6
    ramp.color_ramp.elements[1].color = (0.45, 0.45, 0.45, 1)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(tex.outputs["Object"], grad.inputs["Vector"])
    nt.links.new(grad.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], mix.inputs["Fac"])
    nt.links.new(bsdf.outputs[0], mix.inputs[1])
    nt.links.new(dark.outputs[0], mix.inputs[2])
    nt.links.new(mix.outputs[0], out.inputs[0])
    disc.data.materials.append(mat)


def ground(size):
    objs, _ = import_glb(GLB["soil"])
    tile = next(o for o in objs if o.type == "MESH")
    mat = tile.data.materials[0]
    bpy.ops.mesh.primitive_plane_add(size=size, location=(0, 0, 0))
    plane = bpy.context.active_object
    plane.data.materials.append(mat)
    uv = plane.data.uv_layers.active.data
    for loop in uv:
        loop.uv = loop.uv * (size / 2.0)  # the soil texture repeats every 2 m
    for o in objs:
        bpy.data.objects.remove(o, do_unlink=True)


def main():
    out_dir = sys.argv[sys.argv.index("--") + 1]
    os.makedirs(out_dir, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    random.seed(7)

    ground(60)
    tree = as_collection("tree", GLB["tree"])
    rock = as_collection("rock", GLB["rock"])
    grass = as_collection("grass", GLB["grass"])
    small = as_collection("house_small", GLB["house_small"])
    long_house = as_collection("house_long", GLB["house_long"])

    # The camera looks toward -X -Y: negative coordinates are farther up the screen.
    place(small, -7.0, -3.5, 90)
    place(long_house, -3.0, -9.0, 0)
    for x, y, s in ((-11, 2, 1.0), (-9.5, 6, 0.9), (2.5, -9.5, 1.1), (6.5, -6.5, 0.95), (9.5, -2.0, 1.0),
                    (7.5, 4.5, 0.85), (-12, -8, 1.05), (11, 7.5, 0.9), (-5, 9, 1.0), (1, 9.5, 0.9)):
        place(tree, x, y, random.uniform(0, 360), s)
    for x, y in ((-1.5, -4.0), (3.5, 5.5), (5.5, -1.0), (-6.5, 4.0), (8.5, 1.5), (-9.0, -1.0)):
        place(rock, x, y, random.uniform(0, 360), random.uniform(0.7, 1.3))
    for _ in range(170):
        x, y = random.uniform(-14, 14), random.uniform(-12, 12)
        if (-9.5 < x < -4.5 and -6 < y < -1) or (-6 < x < 0 and -12 < y < -6):
            continue  # keep house plots clear
        place(grass, x, y, random.uniform(0, 360), random.uniform(0.8, 1.4))

    posed = []
    posed.append(character(GLB["player"], "hum_sprint_fwd", 4, 0.0, 0.0, -35))
    posed.append(character(GLB["wolf"], "canine_attack_bite", 24, 2.6, 2.2, 145))
    posed.append(character(GLB["wolf"], "canine_run", 10, -2.8, 3.6, 205))
    posed.append(character(GLB["wolf"], "canine_idle_relaxed", 1, 4.6, -1.8, 120))
    for x, y, rx, ry in ((0, 0, 0.42, 0.3), (2.6, 2.2, 0.55, 0.3), (-2.8, 3.6, 0.55, 0.3), (4.6, -1.8, 0.55, 0.3)):
        blob_shadow(x, y, rx, ry)

    world = bpy.data.worlds.new("sky")
    world.use_nodes = True
    bg = world.node_tree.nodes.new("ShaderNodeBackground")
    bg.inputs["Color"].default_value = (0.55, 0.62, 0.7, 1)
    bg.inputs["Strength"].default_value = 0.9
    world.node_tree.links.new(bg.outputs[0], world.node_tree.nodes.new("ShaderNodeOutputWorld").inputs[0])
    scene.world = world
    sun_data = bpy.data.lights.new("sun", "SUN")
    sun_data.energy = 3.0
    sun_data.color = (1.0, 0.95, 0.86)
    sun_data.use_shadow = False  # no shadow maps in the first in-game version
    sun = bpy.data.objects.new("sun", sun_data)
    sun.rotation_euler = (math.radians(45), 0, math.radians(160))
    scene.collection.objects.link(sun)

    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 64
    scene.cycles.use_denoising = True
    scene.view_settings.view_transform = "AgX"
    scene.render.resolution_x = 1280
    scene.render.resolution_y = 720

    # Each character shows a different frame: evaluate it, then detach the action
    # so the pose stays while the next character is evaluated.
    for rig, action, frame in posed:
        rig.animation_data.action = action
        scene.frame_set(frame)
        rig.animation_data.action = None
    for zoom, name in ((1.0, "world_pass_mockup_zoom100.png"), (1.5, "world_pass_mockup_zoom150.png")):
        cam_data = bpy.data.cameras.new("game_cam")
        cam_data.type = "ORTHO"
        cam_data.ortho_scale = 1280 / (PX_PER_M * zoom)
        cam_data.clip_start = 0.1
        cam_data.clip_end = 200
        cam = bpy.data.objects.new("game_cam", cam_data)
        scene.collection.objects.link(cam)
        cam.rotation_euler = (math.radians(60), 0, math.radians(135))
        view = cam.rotation_euler.to_matrix() @ mathutils.Vector((0, 0, -1))
        cam.location = mathutils.Vector((0.6, 0.6, 0.6)) - view * 40
        scene.camera = cam
        scene.render.filepath = os.path.join(out_dir, name)
        bpy.ops.render.render(write_still=True)
    print("MOCKUP_DONE")


main()
