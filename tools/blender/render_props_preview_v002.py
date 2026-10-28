"""Close-ups of GameProps v002 and a game-camera mockup that uses them.

Run headless:
  blender -b --factory-startup --python tools/blender/render_props_preview_v002.py -- <props_dir> <docs_images_dir>

The mockup lays out a tile map in game coordinates (X = tile x, Z = tile y;
Blender = (X, -Z)) and builds the shore with the same quarter-piece rule the
game is asked to use (CODE-004), so it doubles as a check of that rule:
a wavy stream with a pond, reeds on some straight banks, a cottage with the
festival lantern poles in front of its door, the herb marker, the Seraph relic
and conifers mixed with the broadleaf tree.
"""

import math
import os
import random
import sys

import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import render_props_preview as rp  # noqa: E402

ROOT = rp.ROOT

# yaw (degrees, glTF Y = Blender Z) -> (quarter direction, local -X side, local -Z side) in game (X, Z)
QUARTERS = {
    0: ((-1, -1), (-1, 0), (0, -1)),
    90: ((-1, 1), (0, 1), (-1, 0)),
    180: ((1, 1), (1, 0), (0, 1)),
    270: ((1, -1), (0, -1), (1, 0)),
}


def shore_pieces(is_water):
    """Yield (piece, tile_x, tile_z, yaw) for every water tile quarter that needs a bank."""
    for (x, z) in sorted(is_water.cells):
        for yaw, (diag, side_x, side_z) in QUARTERS.items():
            land_x = not is_water(x + side_x[0], z + side_x[1])
            land_z = not is_water(x + side_z[0], z + side_z[1])
            land_d = not is_water(x + diag[0], z + diag[1])
            if land_x and land_z:
                piece = "corner_out"
            elif land_z:
                piece = "edge_a"
            elif land_x:
                piece = "edge_b"
            elif land_d:
                piece = "corner_in"
            else:
                continue
            yield piece, x, z, yaw


class Water:
    def __init__(self, cells):
        self.cells = set(cells)

    def __call__(self, x, z):
        return (x, z) in self.cells


def to_blender(x, z, h=0.0):
    return (x, -z, h)


def mockup(props_dir, images_dir):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    rp.lights(scene, shadows=False)
    scene.cycles.samples = 64
    random.seed(12)
    P = os.path.join(props_dir, "Exports")
    V1 = ROOT + "Environment/GameProps_v001/Exports/"

    cells = []
    for z in range(-12, 13):
        centre = 3 + round(1.6 * math.sin(z * 0.42))
        for x in range(centre - 1, centre + 2):
            cells.append((x, z))
    cells += [(5, -3), (6, -3), (6, -2), (5, -2), (7, -2), (6, -1), (2, 5)]  # pond bulge and a notch
    water = Water(cells)

    grass_tile = rp.import_glb(V1 + "ground_grass_tile_2m_v001.glb")[0]
    grass_mat = grass_tile.data.materials[0]
    bpy.data.objects.remove(grass_tile, do_unlink=True)
    bm_verts, bm_faces = [], []
    for x in range(-16, 17):
        for z in range(-13, 14):
            if water(x, z):
                continue
            # Tile (x, z) spans [x - 0.5, x + 0.5] around its centre.
            base = len(bm_verts)
            for dx, dz in ((-0.5, -0.5), (0.5, -0.5), (0.5, 0.5), (-0.5, 0.5)):
                bm_verts.append(to_blender(x + dx, z + dz))
            bm_faces.append((base, base + 3, base + 2, base + 1))
    mesh = bpy.data.meshes.new("land")
    mesh.from_pydata(bm_verts, [], bm_faces)
    uv = mesh.uv_layers.new()
    for li, loop in enumerate(mesh.loops):
        co = mesh.vertices[loop.vertex_index].co
        uv.data[li].uv = (co.x / 2, co.y / 2)
    land = bpy.data.objects.new("land", mesh)
    scene.collection.objects.link(land)
    mesh.materials.append(grass_mat)

    wmat = bpy.data.materials.new("water")
    wmat.use_nodes = True
    wmat.node_tree.nodes.clear()
    bsdf = wmat.node_tree.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = (0.07, 0.19, 0.24, 1)
    bsdf.inputs["Roughness"].default_value = 0.1
    wmat.node_tree.links.new(bsdf.outputs[0], wmat.node_tree.nodes.new("ShaderNodeOutputMaterial").inputs[0])
    bpy.ops.mesh.primitive_plane_add(size=1, location=(0, 0, -0.05))
    surface = bpy.context.active_object
    surface.scale = (40, 40, 1)
    surface.data.materials.append(wmat)

    pieces = {k: rp.collection_of(os.path.join(P, "shore_" + k + "_v001.glb"), k)
              for k in ("edge_a", "edge_b", "corner_out", "corner_in")}
    reed = rp.collection_of(os.path.join(P, "reed_clump_v001.glb"), "reed")
    counts = {}
    for piece, x, z, yaw in shore_pieces(water):
        rp.place(pieces[piece], to_blender(x, z), yaw)
        counts[piece] = counts.get(piece, 0) + 1
        if piece in ("edge_a", "edge_b") and random.random() < 0.3:
            # Reeds 0.25 m from the land side = the quarter centre (local glTF coords).
            lx, lz = -0.25, -0.25
            a = math.radians(yaw)
            wx = lx * math.cos(a) + lz * math.sin(a)
            wz = -lx * math.sin(a) + lz * math.cos(a)
            rp.place(reed, to_blender(x + wx, z + wz), random.uniform(0, 360), random.uniform(0.8, 1.1))
    print("SHORE_PIECES", counts, flush=True)

    house = rp.collection_of(ROOT + "Game/WorldSet_v001/Exports/cottage_4x4m_game_v001.glb", "house")
    lanterns = rp.collection_of(os.path.join(P, "festival_lantern_poles_v001.glb"), "lanterns")
    rp.place(house, (-6.5, 2.5, 0), 0)
    rp.place(lanterns, (-6.5, 2.5 + 2.0 + 1.1, 0), 0)  # 1.1 m in front of the door side (+Y)
    herb = rp.collection_of(os.path.join(P, "herb_marker_v001.glb"), "herb")
    relic = rp.collection_of(os.path.join(P, "seraph_relic_v001.glb"), "relic")
    rp.place(herb, to_blender(0.5, 3.5), 0)
    rp.place(relic, to_blender(-4.0, 7.0), 0)

    tree = rp.collection_of(ROOT + "Environment/Nature/StarterVegetation_v001/Exports/veg_tree_broadleaf_medium_v001.glb", "tree")
    pine = rp.collection_of(os.path.join(P, "tree_conifer_v001.glb"), "pine")
    rock = rp.collection_of(ROOT + "Environment/Nature/RockSoil_v001/Exports/nat_rock_fieldstone_medium_v001.glb", "rock")
    grass = rp.collection_of(ROOT + "Environment/Nature/StarterVegetation_v001/Exports/veg_grass_clump_v001.glb", "grass")
    for x, z in ((9, -6), (11, -2), (10, 3), (12, 7), (8, 9), (13, -8)):
        rp.place(pine, to_blender(x, z), random.uniform(0, 360), random.uniform(0.75, 1.05))
    rp.place(tree, to_blender(-11, -6), 40, 0.8)
    rp.place(tree, to_blender(9, 0), 200, 0.7)
    rp.place(rock, to_blender(-2, -4), 30, 1.0)
    for _ in range(200):
        x, z = random.uniform(-15, 15), random.uniform(-12, 12)
        if water(round(x), round(z)) or water(round(x) + 1, round(z)) or water(round(x) - 1, round(z)):
            continue
        if -9 < x < -4 and -6 < z < 1:
            continue
        rp.place(grass, to_blender(x, z), random.uniform(0, 360), random.uniform(0.8, 1.3))

    objs = rp.import_glb(ROOT + "Characters/Human/GameLODW_v010/Exports/hum_adult_lodw_worn_sword_v010.glb")
    rig = next(o for o in objs if o.type == "ARMATURE")
    rig.animation_data_create()
    rig.animation_data.action = next(a for a in bpy.data.actions if "hum_idle" in a.name or "idle" in a.name)
    scene.frame_set(1)
    rig.animation_data.action = None
    for o in objs:
        if o.parent is None:
            o.location = to_blender(-0.5, 1.0)
            o.rotation_euler = (0, 0, math.radians(-30))

    for zoom, name in ((1.0, "world_props_v002_mockup_zoom100.png"), (1.5, "world_props_v002_mockup_zoom150.png")):
        rp.camera(scene, (0.0, -1.0, 0.5), 1280 / (rp.PX_PER_M * zoom))
        rp.render(scene, os.path.join(images_dir, name), 1280, 720)


def main():
    props_dir, images_dir = sys.argv[sys.argv.index("--") + 1 :][:2]
    rp.closeups(props_dir, "game_props_closeups_v002.png", floor_below=True)
    print("CLOSEUPS_DONE", flush=True)
    mockup(props_dir, images_dir)
    print("PREVIEW_DONE")


if __name__ == "__main__":
    main()
