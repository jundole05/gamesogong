"""Package the existing world resources for the game.

Run headless:
  blender -b --factory-startup --python tools/blender/make_world_set.py -- <config.json>

* Cottages: the kit GLBs place each part as its own node (23 primitives a
  house). They are joined into one mesh per house, giving one primitive per
  material (5), with geometry, UVs, materials and textures unchanged.
* Every listed resource (new or original) is re-imported and measured into a
  manifest: footprint, height, origin, primitives, triangles, materials,
  images, clips. The game reads that manifest instead of the asset READMEs.
  Skinned meshes are measured in their bind pose.
"""

import json
import os
import struct
import sys

import bpy
import mathutils

GITROOT = "C:/GitGit/gamesogong/"


def clear():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def import_glb(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    return [o for o in bpy.data.objects if o not in before]


def glb_json(path):
    with open(path, "rb") as f:
        data = f.read()
    n = struct.unpack("<I", data[12:16])[0]
    return json.loads(data[20 : 20 + n]), len(data)


def merge_house(src, dst):
    clear()
    objs = [o for o in import_glb(src) if o.type == "MESH"]
    # Linked duplicates share mesh data; make them single-user before joining.
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.make_single_user(object=True, obdata=True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    bpy.ops.object.join()
    house = bpy.context.view_layer.objects.active
    house.name = house.data.name = os.path.splitext(os.path.basename(dst))[0]
    for o in list(bpy.data.objects):
        if o != house:
            bpy.data.objects.remove(o, do_unlink=True)
    house.parent = None
    # The kit origin is a corner of the plot; the game places buildings by their
    # centre, so move the footprint centre to the origin (height unchanged).
    xs = [v.co.x for v in house.data.vertices]
    ys = [v.co.y for v in house.data.vertices]
    shift = mathutils.Vector((-(min(xs) + max(xs)) / 2, -(min(ys) + max(ys)) / 2, 0))
    house.data.transform(mathutils.Matrix.Translation(shift))
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    bpy.ops.export_scene.gltf(
        filepath=dst,
        export_format="GLB",
        use_selection=False,
        export_apply=True,
        export_tangents=True,
        export_animations=False,
        export_yup=True,
    )


def measure(entry):
    path = GITROOT + entry["glb"]
    clear()
    objs = import_glb(path)
    # Skip the Icosphere the importer creates as a bone display shape.
    shapes = {pb.custom_shape for o in objs if o.type == "ARMATURE" for pb in o.pose.bones}
    meshes = [o for o in objs if o.type == "MESH" and o not in shapes]
    lo = mathutils.Vector((1e9, 1e9, 1e9))
    hi = -lo
    for o in meshes:
        for corner in o.bound_box:
            w = o.matrix_world @ mathutils.Vector(corner)
            lo = mathutils.Vector(map(min, lo, w))
            hi = mathutils.Vector(map(max, hi, w))
    j, size = glb_json(path)
    tris = 0

    def walk(i):
        nonlocal tris
        node = j["nodes"][i]
        if "mesh" in node:
            for p in j["meshes"][node["mesh"]]["primitives"]:
                tris += j["accessors"][p["indices"]]["count"] // 3
        for c in node.get("children", []):
            walk(c)

    for s in j["scenes"]:
        for r in s["nodes"]:
            walk(r)
    clips = []
    for a in j.get("animations", []):
        end = max(j["accessors"][s["input"]]["max"][0] for s in a["samplers"])
        clips.append({"name": a["name"], "seconds": round(end, 4)})
    # Blender is Z-up with the model front on +Y; glTF/game is Y-up with front -Z.
    return {
        "glb": entry["glb"],
        "file_mb": round(size / 1e6, 2),
        "primitives": sum(len(m["primitives"]) for m in j.get("meshes", [])),
        "triangles": tris,
        "skinned": bool(j.get("skins")),
        "joints": len(j["skins"][0]["joints"]) if j.get("skins") else 0,
        "materials": [
            {"name": m["name"], "alpha": m.get("alphaMode", "OPAQUE"), "double_sided": m.get("doubleSided", False)}
            for m in j.get("materials", [])
        ],
        "images": len(j.get("images", [])),
        "bounds_m": {
            "width_x": round(hi.x - lo.x, 3),
            "depth_front_back": round(hi.y - lo.y, 3),
            "height": round(hi.z - lo.z, 3),
            "min_xyz_blender": [round(v, 3) for v in lo],
            "max_xyz_blender": [round(v, 3) for v in hi],
        },
        "clips": clips,
    }


def main():
    cfg = json.load(open(sys.argv[sys.argv.index("--") + 1], encoding="utf-8"))
    for house in cfg["merge_houses"]:
        merge_house(GITROOT + house["src"], GITROOT + house["dst"])
        print("MERGED", house["dst"], flush=True)
    manifest = {"version": cfg["version"], "units": "1 m = 1 tile", "axes": cfg["axes"], "resources": {}}
    for key, entry in cfg["resources"].items():
        info = measure(entry)
        info.update({k: v for k, v in entry.items() if k != "glb"})
        manifest["resources"][key] = info
        print("MEASURED", key, info["triangles"], info["primitives"], flush=True)
    with open(GITROOT + cfg["manifest"], "w", encoding="utf-8") as f:
        json.dump(manifest, f, ensure_ascii=False, indent=2)
    print("WORLD_SET_DONE")


main()
