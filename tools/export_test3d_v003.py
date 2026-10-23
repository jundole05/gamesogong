"""Read the linked assembly and export a separate, non-destructive test GLB."""
import argparse
import json
import hashlib
import sys
from pathlib import Path

import bpy

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "Resources/Characters/Human/ProductionHigh_v003/Examples/hum_adult_production_assembled_v003.blend"
DESTINATION = ROOT / "Resources/Characters/Human/ProductionHigh_v003/TestExports/hum_adult_production_preview_test_v003.glb"
CLIPS = {"hum_idle_relaxed": 91, "hum_walk_fwd": 31, "hum_run_fwd": 21}


def sha256(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def export():
    # Source libraries and existing GLBs are only read. Never save a .blend file.
    protected = {p: sha256(p) for p in (ROOT / "Resources/Characters/Human").rglob("*")
                 if p.suffix in {".blend", ".glb"} and p != DESTINATION}
    scene = bpy.context.scene
    rig = scene.objects.get("rig_hum_adult_common_v001")
    assert rig and len(rig.data.bones) == 49
    selected = [o for o in scene.objects if o.type == "MESH" and o.visible_get() and not o.hide_render
                and any(m.type == "ARMATURE" and m.object == rig for m in o.modifiers)]
    assert len(selected) == 13  # 15 source meshes minus the two hidden bare feet.
    assert not any("foot_" in o.name or "reference" in o.name.lower() for o in selected)
    report = {"source": str(SOURCE.relative_to(ROOT)), "blender": bpy.app.version_string,
              "stored_new_parts_vertices": 4590753, "stored_new_parts_triangles": 9178254,
              "reused_shoes_vertices": 200210, "reused_shoes_triangles": 396852,
              "meshes": [], "materials": [], "clips": CLIPS,
              "processing": "rest-space coverage masks only; no decimation, baking or LOD"}
    material_cache = {}
    def material(original):
        key = original.as_pointer()
        if key in material_cache:
            return material_cache[key]
        pbr = next(n for n in original.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        # Linked procedural colors have no portable GLB equivalent. Use the authored fallback.
        color = list(original.diffuse_color if pbr.inputs["Base Color"].is_linked
                     else pbr.inputs["Base Color"].default_value)
        roughness = pbr.inputs["Roughness"].default_value
        metallic = pbr.inputs["Metallic"].default_value
        local = bpy.data.materials.new(original.name + "_testPBR")
        local.use_nodes = True
        local.diffuse_color = color
        shader = next(n for n in local.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        shader.inputs["Base Color"].default_value = color
        shader.inputs["Roughness"].default_value = roughness
        shader.inputs["Metallic"].default_value = metallic
        local.use_backface_culling = False
        material_cache[key] = local
        report["materials"].append({"source": original.name, "export": local.name,
                                    "base_color": color, "roughness": roughness, "metallic": metallic,
                                    "procedural_detail_omitted": any(n.type not in {"BSDF_PRINCIPLED", "OUTPUT_MATERIAL"}
                                                                   for n in original.node_tree.nodes)})
        return local

    rig.data.pose_position = "REST"
    bpy.ops.object.select_all(action="DESELECT")
    for obj in selected:
        source_count = len(obj.data.vertices)
        armatures = [m for m in obj.modifiers if m.type == "ARMATURE"]
        for modifier in armatures:
            modifier.show_viewport = False
        bpy.context.view_layer.update()
        depsgraph = bpy.context.evaluated_depsgraph_get()
        # Only coverage modifiers evaluate here. No posed vertex is ever rebound.
        mesh = bpy.data.meshes.new_from_object(obj.evaluated_get(depsgraph),
                                               preserve_all_data_layers=True, depsgraph=depsgraph)
        mesh.calc_loop_triangles()
        report["meshes"].append({"name": obj.name, "source_vertices": source_count,
                                 "masked_vertices": len(mesh.vertices), "masked_triangles": len(mesh.loop_triangles),
                                 "applied_masks": [m.name for m in obj.modifiers if m.type == "MASK" and m.show_viewport]})
        obj.data = mesh
        for modifier in list(obj.modifiers):
            if modifier.type != "ARMATURE":
                obj.modifiers.remove(modifier)
            else:
                modifier.show_viewport = True
        for i, original in enumerate(list(mesh.materials)):
            mesh.materials[i] = material(original)
        obj.select_set(True)
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    rig.data.pose_position = "POSE"
    for track in list(rig.animation_data.nla_tracks):
        rig.animation_data.nla_tracks.remove(track)
    for action in bpy.data.actions:
        assert action.name in CLIPS
        action.use_frame_range = True
        action.frame_start = 1
        action.frame_end = CLIPS[action.name]
    scene.render.fps = 30
    scene.render.fps_base = 1
    scene.frame_start, scene.frame_end = 1, 91
    scene.frame_set(1)
    DESTINATION.parent.mkdir(parents=True, exist_ok=True)
    print("TEST3D_EXPORT_BEGIN " + json.dumps(report["meshes"]), flush=True)
    bpy.ops.export_scene.gltf(filepath=str(DESTINATION), export_format="GLB", use_selection=True,
                              export_yup=True, export_apply=False, export_normals=True,
                              export_texcoords=False, export_tangents=False, export_materials="EXPORT",
                              export_skins=True, export_all_influences=False, export_def_bones=False,
                              export_rest_position_armature=True, export_animations=True,
                              export_animation_mode="ACTIONS", export_anim_single_armature=True,
                              export_force_sampling=True, export_frame_range=False, export_frame_step=1,
                              export_anim_slide_to_zero=True, export_optimize_animation_size=False,
                              export_cameras=False, export_lights=False)
    report["protected_source_hashes"] = {str(p.relative_to(ROOT)): digest for p, digest in protected.items()}
    assert all(sha256(p) == digest for p, digest in protected.items()), "Source file modified!"
    report["protected_sources_unchanged"] = True
    report["export_sha256"] = sha256(DESTINATION)
    report["export_bytes"] = DESTINATION.stat().st_size
    (DESTINATION.parent / "export_report_v003.json").write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print("TEST3D_EXPORT_DONE " + json.dumps({"sha256": report["export_sha256"], "bytes": report["export_bytes"]}), flush=True)


def inspect():
    result = {"blender": bpy.app.version_string, "fps": bpy.context.scene.render.fps,
              "objects": [], "actions": [], "materials": []}
    for obj in bpy.context.scene.objects:
        if obj.type in {"MESH", "ARMATURE"}:
            result["objects"].append({
                "name": obj.name, "type": obj.type, "visible": obj.visible_get(),
                "hide_render": obj.hide_render, "vertices": len(obj.data.vertices) if obj.type == "MESH" else 0,
                "modifiers": [{"type": m.type, "name": m.name, "viewport": m.show_viewport,
                               "render": m.show_render,
                               "target": getattr(getattr(m, "object", None), "name", None),
                               "group": getattr(m, "vertex_group", None),
                               "invert": getattr(m, "invert_vertex_group", None)} for m in obj.modifiers]})
    for action in bpy.data.actions:
        result["actions"].append({"name": action.name, "range": list(action.frame_range),
                                  "slots": [s.identifier for s in action.slots]})
    for mat in bpy.data.materials:
        nodes = mat.node_tree.nodes if mat.use_nodes else []
        result["materials"].append({"name": mat.name, "diffuse": list(mat.diffuse_color),
                                    "principled": [{"name": n.name,
                                                    "color": list(n.inputs["Base Color"].default_value),
                                                    "color_linked": n.inputs["Base Color"].is_linked,
                                                    "roughness": n.inputs["Roughness"].default_value,
                                                    "metallic": n.inputs["Metallic"].default_value}
                                                   for n in nodes if n.type == "BSDF_PRINCIPLED"]})
    print("TEST3D_INSPECT " + json.dumps(result, ensure_ascii=False), flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--inspect", action="store_true")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
    bpy.ops.wm.open_mainfile(filepath=str(SOURCE), load_ui=False, use_scripts=False)
    if args.inspect:
        inspect()
        return
    export()


if __name__ == "__main__":
    main()
