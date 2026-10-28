"""Close-ups of the game props and a game-camera mockup that uses them.

Run headless:
  blender -b --factory-startup --python tools/blender/render_props_preview.py -- <props_dir> <docs_images_dir>

Close-up sheet: each prop GLB from the game angle (yaw 45, pitch 30), framed
to its size. Mockup: grass ground tiles, a soil path, water crossed by a
bridge built from deck/rail modules, the camp (tent + campfire), loot drops,
the player and wolves, trees, rocks, grass clumps and a cottage - all at game
scale (55.15 px/m at 1280x720, zoom 1.0 and 1.5). No shadow maps, blob shadows.
"""

import glob
import math
import os
import random
import sys

import bpy
import mathutils
import numpy as np

ROOT = "C:/GitGit/gamesogong/Resources/"
PX_PER_M = 55.15


def import_glb(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]
    shapes = {pb.custom_shape for o in new if o.type == "ARMATURE" for pb in o.pose.bones} - {None}
    keep = [o for o in new if o not in shapes]  # before removal: removed objects cannot be compared
    for s in shapes:
        bpy.data.objects.remove(s, do_unlink=True)
    return keep


def collection_of(path, name):
    objs = import_glb(path)
    coll = bpy.data.collections.new(name)
    for o in objs:
        for c in list(o.users_collection):
            c.objects.unlink(o)
        coll.objects.link(o)
    return coll


def place(coll, loc, rot_deg=0.0, scale=1.0):
    inst = bpy.data.objects.new(coll.name, None)
    inst.instance_type = "COLLECTION"
    inst.instance_collection = coll
    inst.location = loc
    inst.rotation_euler = (0, 0, math.radians(rot_deg))
    inst.scale = (scale,) * 3
    bpy.context.scene.collection.objects.link(inst)
    return inst


def lights(scene, shadows):
    world = bpy.data.worlds.new("sky")
    world.use_nodes = True
    bg = world.node_tree.nodes.new("ShaderNodeBackground")
    bg.inputs["Color"].default_value = (0.55, 0.62, 0.7, 1)
    bg.inputs["Strength"].default_value = 0.9
    world.node_tree.links.new(bg.outputs[0], world.node_tree.nodes.new("ShaderNodeOutputWorld").inputs[0])
    scene.world = world
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 3.0
    sun.data.color = (1.0, 0.95, 0.86)
    sun.data.use_shadow = shadows
    sun.rotation_euler = (math.radians(45), 0, math.radians(160))
    scene.collection.objects.link(sun)
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.use_denoising = True
    scene.view_settings.view_transform = "AgX"


def camera(scene, target, ortho, pitch=30):
    data = bpy.data.cameras.new("cam")
    data.type = "ORTHO"
    data.ortho_scale = ortho
    data.clip_start = 0.05
    data.clip_end = 200
    cam = bpy.data.objects.new("cam", data)
    scene.collection.objects.link(cam)
    cam.rotation_euler = (math.radians(90 - pitch), 0, math.radians(135))
    view = cam.rotation_euler.to_matrix() @ mathutils.Vector((0, 0, -1))
    cam.location = mathutils.Vector(target) - view * 40
    scene.camera = cam
    return cam


def render(scene, path, w, h):
    scene.render.resolution_x, scene.render.resolution_y = w, h
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    img = bpy.data.images.load(path)
    px = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4)
    bpy.data.images.remove(img)
    return px


def save(px, path):
    img = bpy.data.images.new("sheet", px.shape[1], px.shape[0], alpha=True)
    img.pixels[:] = px.ravel()
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()


def closeups(props_dir, sheet="game_props_closeups_v001.png", floor_below=False):
    tiles = []
    tmp = os.path.join(props_dir, "Previews", "_tile.png")
    os.makedirs(os.path.dirname(tmp), exist_ok=True)
    for glb in sorted(glob.glob(os.path.join(props_dir, "Exports", "*.glb"))):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        scene = bpy.context.scene
        lights(scene, shadows=True)
        scene.cycles.samples = 48
        objs = import_glb(glb)
        mesh = next(o for o in objs if o.type == "MESH")
        lo = mathutils.Vector([min((mesh.matrix_world @ mathutils.Vector(c))[i] for c in mesh.bound_box) for i in range(3)])
        # floor_below: props that sink under the ground (shore pieces) get the floor under them.
        bpy.ops.mesh.primitive_plane_add(size=8, location=(0, 0, (min(lo.z, 0) if floor_below else 0) - 0.001))
        floor = bpy.context.active_object
        mat = bpy.data.materials.new("floor")
        mat.diffuse_color = (0.35, 0.36, 0.33, 1)
        floor.data.materials.append(mat)
        hi = mathutils.Vector([max((mesh.matrix_world @ mathutils.Vector(c))[i] for c in mesh.bound_box) for i in range(3)])
        centre = (lo + hi) / 2
        size = max((hi - lo).length, 0.3)
        camera(scene, centre, size * 1.25)
        tiles.append(render(scene, tmp, 420, 420))
    os.remove(tmp)
    while len(tiles) % 4:
        tiles.append(np.full_like(tiles[0], 0.12))
    rows = [np.concatenate(tiles[i : i + 4], axis=1) for i in range(0, len(tiles), 4)]
    save(np.concatenate(rows[::-1], axis=0), os.path.join(props_dir, "Previews", sheet))


def mockup(props_dir, images_dir):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    lights(scene, shadows=False)
    scene.cycles.samples = 64
    random.seed(9)
    P = os.path.join(props_dir, "Exports")

    # Ground: grass tiles everywhere (one big plane carrying the 2 m tile material).
    grass_tile = import_glb(os.path.join(P, "ground_grass_tile_2m_v001.glb"))[0]
    grass_mat = grass_tile.data.materials[0]
    bpy.data.objects.remove(grass_tile, do_unlink=True)
    soil_tile = import_glb(ROOT + "Environment/Nature/RockSoil_v001/Exports/nat_soil_tile_2m_v001.glb")[0]
    soil_mat = soil_tile.data.materials[0]
    bpy.data.objects.remove(soil_tile, do_unlink=True)

    def ground_rect(mat, x0, y0, x1, y1, z):
        bpy.ops.mesh.primitive_plane_add(size=1, location=((x0 + x1) / 2, (y0 + y1) / 2, z))
        plane = bpy.context.active_object
        plane.scale = (x1 - x0, y1 - y0, 1)
        bpy.ops.object.transform_apply(scale=True)
        for poly in plane.data.polygons:
            for li in poly.loop_indices:
                co = plane.matrix_world @ plane.data.vertices[plane.data.loops[li].vertex_index].co
                plane.data.uv_layers.active.data[li].uv = (co.x / 2, co.y / 2)
        plane.data.materials.append(mat)
        return plane

    ground_rect(grass_mat, -30, -30, 30, 30, 0.0)
    ground_rect(soil_mat, -30, -1.5, 30, 1.5, 0.002)  # 3 m road along X

    # A stream across the road, crossed by a 3-wide bridge.
    water = bpy.data.materials.new("water")
    water.use_nodes = True
    bsdf = water.node_tree.nodes["Principled BSDF"] if "Principled BSDF" in water.node_tree.nodes else None
    water.node_tree.nodes.clear()
    bsdf = water.node_tree.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (0.08, 0.2, 0.26, 1)
    bsdf.inputs["Roughness"].default_value = 0.08
    water.node_tree.links.new(bsdf.outputs[0], water.node_tree.nodes.new("ShaderNodeOutputMaterial").inputs[0])
    bpy.ops.mesh.primitive_plane_add(size=1, location=(-5.5, 0, 0.004))
    stream = bpy.context.active_object
    stream.scale = (4, 60, 1)
    stream.data.materials.append(water)

    deck = collection_of(os.path.join(P, "bridge_deck_1m_v001.glb"), "deck")
    rail = collection_of(os.path.join(P, "bridge_rail_1m_v001.glb"), "rail")
    # Travel along X here: rotate the deck (its travel axis is local Y) by 90 degrees.
    for x in (-7.0, -6.0, -5.0, -4.0):
        for y in (-1.0, 0.0, 1.0):
            place(deck, (x + 0.5, y, 0), 90)
        place(rail, (x + 0.5, -1.45, 0), 90)
        place(rail, (x + 0.5, 1.45, 0), 90)

    tent = collection_of(os.path.join(P, "camp_tent_v001.glb"), "tent")
    fire = collection_of(os.path.join(P, "campfire_v001.glb"), "fire")
    place(tent, (3.5, -5.5, 0), 20)
    place(fire, (5.6, -3.2, 0))
    coin = collection_of(os.path.join(P, "loot_coin_pile_v001.glb"), "coin")
    potion = collection_of(os.path.join(P, "loot_potion_v001.glb"), "potion")
    armour = collection_of(os.path.join(P, "loot_armour_leather_v001.glb"), "armour")
    sword = collection_of(ROOT + "Characters/Human/Combat/SwordBasic_v001/Exports/prop_sword_common_v001.glb", "sword")
    place(coin, (1.6, 3.4, 0), 0, 1.4)
    place(potion, (2.4, 3.9, 0), 0, 1.4)
    place(armour, (0.9, 4.3, 0), -45, 1.2)
    s = place(sword, (2.6, 2.6, 0.03), 40, 1.0)
    s.rotation_euler = (math.radians(90), 0, math.radians(40))

    tree = collection_of(ROOT + "Environment/Nature/StarterVegetation_v001/Exports/veg_tree_broadleaf_medium_v001.glb", "tree")
    rock = collection_of(ROOT + "Environment/Nature/RockSoil_v001/Exports/nat_rock_fieldstone_medium_v001.glb", "rock")
    grass = collection_of(ROOT + "Environment/Nature/StarterVegetation_v001/Exports/veg_grass_clump_v001.glb", "grass")
    house = collection_of(ROOT + "Game/WorldSet_v001/Exports/cottage_4x4m_game_v001.glb", "house")
    place(house, (-2.0, -7.5, 0), 0)
    for x, y in ((-12, -6), (-11, 6), (8, 8), (10, -9), (-1, 11), (12, 1)):
        place(tree, (x, y, 0), random.uniform(0, 360), random.uniform(0.65, 0.9))
    for x, y in ((6.5, 3.5), (-9.5, -2.5), (9, -4)):
        place(rock, (x, y, 0), random.uniform(0, 360), random.uniform(0.8, 1.2))
    for _ in range(220):
        x, y = random.uniform(-15, 15), random.uniform(-12, 12)
        if abs(y) < 2.0 or -8 < x < -3 or (1.5 < x < 6 and -8 < y < -2) or (-4.5 < x < 0.5 and -10 < y < -5):
            continue
        place(grass, (x, y, 0), random.uniform(0, 360), random.uniform(0.8, 1.4))

    for path, hint, frame, loc, facing in (
        (ROOT + "Characters/Human/GameLODW_v010/Exports/hum_adult_lodw_worn_sword_v010.glb", "hum_run_fwd", 5, (0.5, 0.5, 0), -60),
        (ROOT + "Creatures/Canine/WolfCombat_v001/Exports/canine_wolf_combat_v001.glb", "canine_run", 10, (-1.5, 5.0, 0), 200),
    ):
        objs = import_glb(path)
        rig = next(o for o in objs if o.type == "ARMATURE")
        rig.animation_data_create()
        rig.animation_data.action = next(a for a in bpy.data.actions if hint in a.name)
        scene.frame_set(frame)
        rig.animation_data.action = None
        for o in objs:
            if o.parent is None:
                o.location = loc
                o.rotation_euler = (0, 0, math.radians(facing))

    for zoom, name in ((1.0, "world_pass_mockup_v2_zoom100.png"), (1.5, "world_pass_mockup_v2_zoom150.png")):
        camera(scene, (0.5, -0.5, 0.5), 1280 / (PX_PER_M * zoom))
        render(scene, os.path.join(images_dir, name), 1280, 720)


def main():
    props_dir, images_dir = sys.argv[sys.argv.index("--") + 1 :][:2]
    closeups(props_dir)
    print("CLOSEUPS_DONE", flush=True)
    mockup(props_dir, images_dir)
    print("PREVIEW_DONE")


if __name__ == "__main__":
    main()
