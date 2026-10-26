"""Save each LODW part of an assembly as its own Blender file and part GLB.

Run headless:
  blender -b --factory-startup --python tools/blender/split_lodw_parts.py -- <config.json>

Part files hold the common rig and one full (unmasked) part so other outfits can
reuse the hidden-by-default skin. Part GLBs carry no animation.
"""

import json
import os
import sys

import bpy


def main():
    path = sys.argv[sys.argv.index("--") + 1]
    with open(path, encoding="utf-8") as f:
        cfg = json.load(f)
    assembly = cfg["output"]["assembly_blend"]
    parts_dir = cfg["output"]["parts_dir"]
    exports_dir = cfg["output"]["part_exports_dir"]
    os.makedirs(parts_dir, exist_ok=True)
    os.makedirs(exports_dir, exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0

    for part in cfg["parts"]:
        name = part["lod"]
        bpy.ops.wm.open_mainfile(filepath=assembly)
        rig = bpy.data.objects[cfg["rig_object"]]
        for obj in list(bpy.data.objects):
            if obj.name not in (name, rig.name):
                bpy.data.objects.remove(obj, do_unlink=True)
        for action in list(bpy.data.actions):
            bpy.data.actions.remove(action)
        bpy.ops.outliner.orphans_purge(do_recursive=True)
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(parts_dir, name + ".blend"), copy=True, compress=True)

        for obj in bpy.context.selected_objects:
            obj.select_set(False)
        part_obj = bpy.data.objects[name]
        part_obj.select_set(True)
        rig.select_set(True)
        bpy.context.view_layer.objects.active = part_obj
        bpy.ops.export_scene.gltf(
            filepath=os.path.join(exports_dir, name + ".glb"),
            export_format="GLB",
            use_selection=True,
            export_apply=False,
            export_skins=True,
            export_tangents=True,
            export_animations=False,
            export_yup=True,
        )
        print("PART_SAVED", name, flush=True)


main()
