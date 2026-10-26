"""Export the game GLB of a LODW assembly.

Run headless on the assembly blend (it is not saved):
  blender -b <lodw_assembly.blend> --python tools/blender/export_lodw_game_glb.py -- <config.json>

The source keeps one mesh per swappable part. For the game file the masks are
applied and every part of a shared texture set (the skin) is joined into one
mesh, so a finished outfit costs one primitive per material.
"""

import json
import sys

import bpy


def main():
    path = sys.argv[sys.argv.index("--") + 1]
    with open(path, encoding="utf-8") as f:
        cfg = json.load(f)
    rig = bpy.data.objects[cfg["rig_object"]]
    parts = {p["key"]: bpy.data.objects[p["lod"]] for p in cfg["parts"]}
    # Free the part names so the exported meshes keep them without a .001 suffix.
    for obj in parts.values():
        obj.name += "_part"
        obj.data.name += "_part"

    exported = []
    for set_name in cfg["texture_sets"]:
        members = [parts[p["key"]] for p in cfg["parts"] if p["set"] == set_name]
        copies = []
        for obj in members:
            copy = obj.copy()
            copy.data = obj.data.copy()
            bpy.context.scene.collection.objects.link(copy)
            bpy.context.view_layer.objects.active = copy
            for mod in list(copy.modifiers):
                if mod.type == "MASK":
                    bpy.ops.object.modifier_apply(modifier=mod.name)
            copies.append(copy)
        for obj in bpy.context.selected_objects:
            obj.select_set(False)
        for copy in copies:
            copy.select_set(True)
        bpy.context.view_layer.objects.active = copies[0]
        if len(copies) > 1:
            bpy.ops.object.join()
        merged = bpy.context.view_layer.objects.active
        merged.name = merged.data.name = cfg["game_glb"]["mesh_names"][set_name]
        exported.append(merged)

    for name in cfg.get("exclude_actions", []):
        if name in bpy.data.actions:
            bpy.data.actions.remove(bpy.data.actions[name])
    rig.animation_data.action = None
    for obj in bpy.context.selected_objects:
        obj.select_set(False)
    rig.select_set(True)
    for obj in exported + [bpy.data.objects[n] for n in cfg.get("keep_objects", [])]:
        obj.select_set(True)
    bpy.ops.export_scene.gltf(
        filepath=cfg["output"]["assembly_glb"],
        export_format="GLB",
        use_selection=True,
        export_apply=False,
        export_skins=True,
        export_tangents=True,
        export_animations=True,
        export_animation_mode="ACTIONS",
        export_yup=True,
    )
    print("GAME_GLB", [o.name for o in exported], sorted(a.name for a in bpy.data.actions))


main()
