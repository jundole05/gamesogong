"""Re-import a part GLB into an empty scene and report what the game loader will see.

Run headless:
  blender -b --factory-startup --python tools/blender/check_glb_part.py -- <part.glb> <report.json>
"""

import json
import struct
import sys

import bpy

args = sys.argv[sys.argv.index("--") + 1 :]
glb_path, report_path = args[0], args[1]

# Mesh names as written in the file; the importer adds an Icosphere bone shape.
with open(glb_path, "rb") as f:
    data = f.read()
chunk = struct.unpack("<I", data[12:16])[0]
gltf = json.loads(data[20 : 20 + chunk])
file_meshes = {m["name"] for m in gltf["meshes"]}
primitives = sum(len(m["primitives"]) for m in gltf["meshes"])

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=glb_path)

report = {"file": glb_path, "primitives": primitives, "meshes": [], "armatures": [], "images": []}
for obj in bpy.context.scene.objects:
    if obj.type == "ARMATURE":
        report["armatures"].append({"name": obj.name, "bones": len(obj.data.bones)})
    if obj.type != "MESH" or obj.data.name not in file_meshes:
        continue
    mesh = obj.data
    names = {g.index: g.name for g in obj.vertex_groups}
    max_inf = 0
    worst_sum = 0.0
    for v in mesh.vertices:
        groups = [g for g in v.groups if g.weight > 1e-6]
        max_inf = max(max_inf, len(groups))
        if groups:
            worst_sum = max(worst_sum, abs(sum(g.weight for g in groups) - 1.0))
    report["meshes"].append(
        {
            "name": obj.name,
            "triangles": sum(len(p.vertices) - 2 for p in mesh.polygons),
            "vertices": len(mesh.vertices),
            "materials": [s.material.name for s in obj.material_slots if s.material],
            "uv_layers": [uv.name for uv in mesh.uv_layers],
            "max_influences": max_inf,
            "max_weight_sum_error": worst_sum,
            "skin_groups": len(names),
            "armature_modifier": any(m.type == "ARMATURE" for m in obj.modifiers),
        }
    )
fps = bpy.context.scene.render.fps
report["actions"] = sorted(
    [a.name, round((a.frame_range[1] - a.frame_range[0]) / fps, 4)] for a in bpy.data.actions
)
report["total_triangles"] = sum(m["triangles"] for m in report["meshes"])
for img in bpy.data.images:
    if img.size[0]:
        report["images"].append({"name": img.name, "size": list(img.size), "colorspace": img.colorspace_settings.name})

with open(report_path, "w", encoding="utf-8") as f:
    json.dump(report, f, ensure_ascii=False, indent=2)
print("GLB_REPORT", json.dumps(report, ensure_ascii=False))
