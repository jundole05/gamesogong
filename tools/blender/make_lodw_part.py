"""Build a world-display LOD (LODW) for one skinned part of the adult assembly.

Run headless:
  blender -b <assembly.blend> --python tools/blender/make_lodw_part.py -- <config.json>

The source assembly is never saved. Outputs go to the paths in the config.
"""

import json
import os
import sys

import bmesh
import bpy
import mathutils
import numpy as np


def load_config():
    path = sys.argv[sys.argv.index("--") + 1]
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def deselect_all():
    for o in bpy.context.selected_objects:
        o.select_set(False)


def activate(obj):
    deselect_all()
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def group_members(obj, name):
    gi = obj.vertex_groups[name].index
    return [v.index for v in obj.data.vertices if any(g.group == gi and g.weight > 0 for g in v.groups)]


def decimate(lod, pinned, target_tris):
    mesh = lod.data
    current = sum(len(p.vertices) - 2 for p in mesh.polygons)
    activate(lod)
    bpy.ops.object.mode_set(mode="EDIT")
    bm = bmesh.from_edit_mesh(mesh)
    pinned_set = set(pinned)
    locked_tris = 0
    for f in bm.faces:
        locked = any(v.index in pinned_set for v in f.verts)
        f.select_set(not locked)
        if locked:
            locked_tris += len(f.verts) - 2
    bmesh.update_edit_mesh(mesh)
    ratio = (target_tris - locked_tris) / max(1, current - locked_tris)
    bpy.ops.mesh.decimate(ratio=ratio, use_symmetry=True, symmetry_axis="X")
    bpy.ops.object.mode_set(mode="OBJECT")
    return ratio


def restore_marker_group(lod, name, positions):
    kd = mathutils.kdtree.KDTree(len(lod.data.vertices))
    for v in lod.data.vertices:
        kd.insert(v.co, v.index)
    kd.balance()
    found = []
    worst = 0.0
    for p in positions:
        _, index, dist = kd.find(p)
        found.append(index)
        worst = max(worst, dist)
    lod.vertex_groups.remove(lod.vertex_groups[name])
    group = lod.vertex_groups.new(name=name)
    group.add(found, 1.0, "REPLACE")
    return found, worst


def clean_weights(lod, deform_names, limit):
    names = {g.index: g.name for g in lod.vertex_groups}
    max_influences = 0
    for v in lod.data.vertices:
        deform = [g for g in v.groups if names[g.group] in deform_names and g.weight > 1e-6]
        deform.sort(key=lambda g: g.weight, reverse=True)
        for g in deform[limit:]:
            lod.vertex_groups[g.group].remove([v.index])
        kept = [g for g in v.groups if names[g.group] in deform_names and g.weight > 1e-6]
        total = sum(g.weight for g in kept)
        for g in kept:
            g.weight = g.weight / total
        max_influences = max(max_influences, len(kept))
    return max_influences


def transfer_seam_normals(lod, src, group_name):
    lod.data.shade_smooth()
    if lod.data.has_custom_normals:
        activate(lod)
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    mod = lod.modifiers.new("seam_normals", "DATA_TRANSFER")
    mod.object = src
    mod.use_loop_data = True
    mod.data_types_loops = {"CUSTOM_NORMAL"}
    mod.loop_mapping = "NEAREST_POLYNOR"
    mod.vertex_group = group_name
    activate(lod)
    bpy.ops.object.modifier_move_to_index(modifier=mod.name, index=0)
    bpy.ops.object.modifier_apply(modifier=mod.name)


def new_image(name, size, colorspace):
    image = bpy.data.images.new(name, size, size, alpha=True)
    image.colorspace_settings.name = colorspace
    return image


def split_islands(obj):
    copy = obj.copy()
    copy.data = obj.data.copy()
    bpy.context.scene.collection.objects.link(copy)
    activate(copy)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.separate(type="LOOSE")
    bpy.ops.object.mode_set(mode="OBJECT")
    return list(bpy.context.selected_objects)


def match_islands(src_parts, lod_parts):
    """Pair each LODW island with the source island its surface lies on."""
    trees = []
    for part in src_parts:
        kd = mathutils.kdtree.KDTree(len(part.data.vertices))
        for v in part.data.vertices:
            kd.insert(v.co, v.index)
        kd.balance()
        trees.append(kd)
    pairs = []
    for part in lod_parts:
        verts = part.data.vertices
        step = max(1, len(verts) // 64)
        samples = [verts[i].co for i in range(0, len(verts), step)]
        scores = [sum(kd.find(p)[2] for p in samples) / len(samples) for kd in trees]
        best = int(np.argmin(scores))
        pairs.append((src_parts[best], part, scores[best]))
    return pairs


def bake(pairs, lod_material, image, bake_type, cfg, pass_filter=None):
    """Bake island by island so close layers (eyelids, ears) never cross-hit."""
    image.pixels[:] = np.zeros(image.size[0] * image.size[1] * 4, dtype=np.float32)
    nodes = lod_material.node_tree.nodes
    node = nodes.new("ShaderNodeTexImage")
    node.image = image
    nodes.active = node
    kwargs = dict(
        type=bake_type,
        use_selected_to_active=True,
        use_clear=False,
        cage_extrusion=cfg["cage_extrusion"],
        max_ray_distance=cfg["max_ray_distance"],
        margin=0,
    )
    if bake_type == "NORMAL":
        kwargs.update(normal_space="TANGENT", normal_r="POS_X", normal_g="POS_Y", normal_b="POS_Z")
    if pass_filter:
        kwargs["pass_filter"] = pass_filter
    for src_part, lod_part, _ in pairs:
        deselect_all()
        src_part.select_set(True)
        lod_part.select_set(True)
        bpy.context.view_layer.objects.active = lod_part
        bpy.ops.object.bake(**kwargs)
    nodes.remove(node)
    dilate(image, cfg["margin"])


def dilate(image, steps):
    """Fill empty texels next to baked ones; baked texels have alpha 1."""
    px = pixels(image).copy()
    h, w = px.shape[:2]
    filled = px[..., 3] > 0.5
    for _ in range(steps):
        acc = np.zeros_like(px[..., :3])
        cnt = np.zeros(filled.shape, dtype=np.float32)
        # Edge padding instead of np.roll so texels never wrap to the opposite side.
        rgb = np.pad(px[..., :3], ((1, 1), (1, 1), (0, 0)))
        has = np.pad(filled, 1)
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            shifted = rgb[1 - dy : 1 - dy + h, 1 - dx : 1 - dx + w]
            mask = has[1 - dy : 1 - dy + h, 1 - dx : 1 - dx + w]
            acc += shifted * mask[..., None]
            cnt += mask
        grow = (~filled) & (cnt > 0)
        px[grow, :3] = acc[grow] / cnt[grow, None]
        filled = filled | grow
    px[..., 3] = 1.0
    image.pixels[:] = px.ravel()


def pixels(image):
    return np.array(image.pixels[:], dtype=np.float32).reshape(image.size[1], image.size[0], 4)


def build_material(name, base, normal, mr):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    tb = nt.nodes.new("ShaderNodeTexImage")
    tn = nt.nodes.new("ShaderNodeTexImage")
    tm = nt.nodes.new("ShaderNodeTexImage")
    nm = nt.nodes.new("ShaderNodeNormalMap")
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    tb.image, tn.image, tm.image = base, normal, mr
    tb.name, tn.name, tm.name = "baked_basecolor", "baked_normal", "baked_metallic_roughness"
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    nt.links.new(tb.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(tn.outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
    nt.links.new(tm.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
    nt.links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])
    return mat


def save_png(image, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    image.filepath_raw = path
    image.file_format = "PNG"
    image.save()
    image.pack()


def count_tris(obj):
    return sum(len(p.vertices) - 2 for p in obj.data.polygons)


def min_angles_deg(obj):
    """Smallest interior angle per triangle, to spot slivers left by decimation."""
    mesh = obj.data
    result = []
    for poly in mesh.polygons:
        pts = [mesh.vertices[i].co for i in poly.vertices]
        angles = []
        for k in range(3):
            a = pts[(k + 1) % 3] - pts[k]
            b = pts[(k + 2) % 3] - pts[k]
            if a.length < 1e-12 or b.length < 1e-12:
                angles.append(0.0)
            else:
                angles.append(np.degrees(a.angle(b)))
        result.append(min(angles))
    return np.array(result)


def main():
    cfg = load_config()
    scene = bpy.context.scene
    src = bpy.data.objects[cfg["source_object"]]
    rig = bpy.data.objects[cfg["rig_object"]]
    deform_names = {b.name for b in rig.data.bones if b.use_deform}

    seam_group = cfg["seam_group"]
    seam_idx = group_members(src, seam_group)
    seam_pos = [src.data.vertices[i].co.copy() for i in seam_idx]

    lod = src.copy()
    lod.data = src.data.copy()
    lod.name = cfg["lod_name"]
    lod.data.name = cfg["lod_name"]
    scene.collection.objects.link(lod)

    ratio = decimate(lod, seam_idx, cfg["target_tris"])
    _, seam_err = restore_marker_group(lod, seam_group, seam_pos)
    transfer_seam_normals(lod, src, seam_group)
    max_inf = clean_weights(lod, deform_names, 4)

    # Bake in the bind pose without skinning so both meshes overlap exactly.
    for obj in (src, lod):
        for mod in obj.modifiers:
            if mod.type == "ARMATURE":
                mod.show_render = mod.show_viewport = False
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = cfg["bake_samples"]
    scene.render.bake.use_clear = True

    size = cfg["texture_size"]
    prefix = cfg["texture_prefix"]
    img_base = new_image(prefix + "_basecolor", size, "sRGB")
    img_normal = new_image(prefix + "_normal", size, "Non-Color")
    img_rough = new_image(prefix + "_rough_tmp", size, "Non-Color")
    img_mr = new_image(prefix + "_metallic_roughness", size, "Non-Color")

    lod_material = build_material(cfg["material_name"], img_base, img_normal, img_mr)
    lod.data.materials.clear()
    lod.data.materials.append(lod_material)
    src_parts = split_islands(src)
    lod_parts = split_islands(lod)
    pairs = match_islands(src_parts, lod_parts)
    bake(pairs, lod_material, img_base, "DIFFUSE", cfg, pass_filter={"COLOR"})
    bake(pairs, lod_material, img_normal, "NORMAL", cfg)
    bake(pairs, lod_material, img_rough, "ROUGHNESS", cfg)
    worst_match = max(score for _, _, score in pairs)
    for part in src_parts + lod_parts:
        bpy.data.objects.remove(part, do_unlink=True)

    # glTF MR packing: G roughness, B metallic. R and B are uniform on skin parts.
    src_mr = pixels(bpy.data.images[cfg["source_mr_image"]])
    mr = pixels(img_rough).copy()
    mr[..., 1] = mr[..., 0]
    mr[..., 0] = float(np.median(src_mr[..., 0]))
    mr[..., 2] = float(np.median(src_mr[..., 2]))
    mr[..., 3] = 1.0
    img_mr.pixels[:] = mr.ravel()
    bpy.data.images.remove(img_rough)

    for obj in (src, lod):
        for mod in obj.modifiers:
            if mod.type == "ARMATURE":
                mod.show_render = mod.show_viewport = True

    tex_dir = cfg["texture_dir"]
    for img in (img_base, img_normal, img_mr):
        save_png(img, os.path.join(tex_dir, img.name + ".png"))

    angles = min_angles_deg(lod)
    stats = {
        "lod_object": lod.name,
        "min_angle_deg_lowest": float(angles.min()),
        "triangles_min_angle_below_5deg": int((angles < 5).sum()),
        "triangles_min_angle_below_10deg": int((angles < 10).sum()),
        "source_object": cfg["source_object"],
        "source_triangles": count_tris(src),
        "decimate_ratio_on_unpinned": ratio,
        "triangles": count_tris(lod),
        "vertices": len(lod.data.vertices),
        "seam_group": seam_group,
        "seam_vertices": len(seam_idx),
        "seam_max_position_error_m": seam_err,
        "max_bone_influences": max_inf,
        "islands_baked": len(pairs),
        "island_match_worst_mean_distance_m": worst_match,
        "texture_size": size,
        "mr_constant_r": float(np.median(src_mr[..., 0])),
        "mr_constant_metallic_b": float(np.median(src_mr[..., 2])),
        "source_metallic_b_range": [float(src_mr[..., 2].min()), float(src_mr[..., 2].max())],
    }

    # Part file: rig + LODW only.
    keep = {lod.name, rig.name}
    for obj in list(bpy.data.objects):
        if obj.name not in keep:
            bpy.data.objects.remove(obj, do_unlink=True)
    bpy.ops.outliner.orphans_purge(do_recursive=True)
    os.makedirs(os.path.dirname(cfg["blend_out"]), exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0  # no .blend1 backup on rebuild
    bpy.ops.wm.save_as_mainfile(filepath=cfg["blend_out"], copy=True, compress=True)

    activate(lod)
    rig.select_set(True)
    os.makedirs(os.path.dirname(cfg["glb_out"]), exist_ok=True)
    bpy.ops.export_scene.gltf(
        filepath=cfg["glb_out"],
        export_format="GLB",
        use_selection=True,
        export_animations=False,
        export_skins=True,
        export_tangents=True,
        export_apply=False,
        export_yup=True,
    )

    os.makedirs(os.path.dirname(cfg["stats_out"]), exist_ok=True)
    with open(cfg["stats_out"], "w", encoding="utf-8") as f:
        json.dump(stats, f, ensure_ascii=False, indent=2)
    print("LODW_STATS", json.dumps(stats, ensure_ascii=False))


main()
