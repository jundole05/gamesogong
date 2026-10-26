"""Build world-display LODs (LODW) for a whole adult assembly.

Run headless on the source assembly (it is never saved):
  blender -b <assembly.blend> --python tools/blender/make_lodw_assembly.py -- <config.json>

For each part in the config:
  1. copy the LOD0 mesh, optionally drop tiny islands and the lining of thick cloth,
  2. decimate with every join_* seam vertex pinned (faces touching seams are kept),
     sized so the faces left visible by MASK modifiers hit the target,
  3. restore seam markers exactly and binarise visible_* coverage groups,
  4. transfer LOD0 custom normals onto seams (skin: every vertex), clean skin weights.
Then each texture set (shared skin atlas or per part) is baked from LOD0 with
MASK and ARMATURE modifiers off, so hidden-by-outfit skin is textured too.
Finally LOD0 meshes are removed and the assembly blend is saved; the game GLB
is exported from it by export_lodw_game_glb.py.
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


def count_tris(mesh, faces=None):
    polys = mesh.polygons if faces is None else [mesh.polygons[i] for i in faces]
    return sum(len(p.vertices) - 2 for p in polys)


def group_weights(obj, name):
    gi = obj.vertex_groups[name].index
    out = {}
    for v in obj.data.vertices:
        for g in v.groups:
            if g.group == gi:
                out[v.index] = g.weight
    return out


def visible_faces(obj):
    """Faces kept by the object's MASK modifiers (vertex-group mode)."""
    masks = [(m.vertex_group, m.threshold) for m in obj.modifiers if m.type == "MASK"]
    if not masks:
        return list(range(len(obj.data.polygons)))
    tables = [(group_weights(obj, name), thr) for name, thr in masks]
    keep = []
    for p in obj.data.polygons:
        if all(all(w.get(i, 0.0) >= thr for i in p.vertices) for w, thr in tables):
            keep.append(p.index)
    return keep


def seam_groups(obj):
    return [g.name for g in obj.vertex_groups if g.name.startswith("join_")]


def coverage_groups(obj):
    return [g.name for g in obj.vertex_groups if g.name.startswith("visible_")]


def remove_small_islands(lod, min_verts):
    activate(lod)
    bpy.ops.object.mode_set(mode="EDIT")
    bm = bmesh.from_edit_mesh(lod.data)
    bm.verts.ensure_lookup_table()
    seen = set()
    doomed = []
    removed = 0
    for v in bm.verts:
        if v.index in seen:
            continue
        stack = [v]
        comp = []
        seen.add(v.index)
        while stack:
            x = stack.pop()
            comp.append(x)
            for e in x.link_edges:
                y = e.other_vert(x)
                if y.index not in seen:
                    seen.add(y.index)
                    stack.append(y)
        if len(comp) < min_verts:
            doomed.extend(comp)
            removed += 1
    bmesh.ops.delete(bm, geom=doomed, context="VERTS")
    bmesh.update_edit_mesh(lod.data)
    bpy.ops.object.mode_set(mode="OBJECT")
    return removed


def mask_specs(obj):
    return [(obj.vertex_groups[m.vertex_group].index, m.threshold) for m in obj.modifiers if m.type == "MASK"]


def position_key(co):
    return (round(co.x, 6), round(co.y, 6), round(co.z, 6))


def select_faces(lod, pinned, specs, want_visible):
    """Select unpinned faces that are wholly visible, or wholly hidden, under the masks.

    Faces straddling the coverage border belong to neither pass and keep their
    density, so the visible edge of the skin never shifts.
    pinned holds position keys: decimation renumbers vertices, positions survive.
    """
    bm = bmesh.from_edit_mesh(lod.data)
    deform = bm.verts.layers.deform.active
    locked_tris = 0
    for f in bm.faces:
        locked = any(position_key(v.co) in pinned for v in f.verts)
        shown = [all(v[deform].get(gi, 0.0) >= thr for gi, thr in specs) for v in f.verts] if specs else [True]
        wanted = all(shown) if want_visible else not any(shown)
        f.select_set(not locked and wanted)
        if locked:
            locked_tris += len(f.verts) - 2
    bmesh.update_edit_mesh(lod.data)
    return locked_tris


def body_distance_fn(lod, rig, deform_names, reference_names):
    """Distance from a point (lod space) to the body under the garment.

    Uses the given LOD0 body meshes when there are any, else the bone axes.
    """
    to_local = lod.matrix_world.inverted()
    if reference_names:
        bm = bmesh.new()
        for name in reference_names:
            obj = bpy.data.objects[name]
            part = bmesh.new()
            part.from_mesh(obj.data)
            part.transform(to_local @ obj.matrix_world)
            temp = bpy.data.meshes.new("_ref")
            part.to_mesh(temp)
            bm.from_mesh(temp)
            bpy.data.meshes.remove(temp)
            part.free()
        tree = mathutils.bvhtree.BVHTree.FromBMesh(bm)
        return lambda p: tree.find_nearest(p)[3]
    to_rig = to_local @ rig.matrix_world
    segments = [
        (to_rig @ b.head_local, to_rig @ b.tail_local)
        for b in rig.data.bones
        if b.name in deform_names and b.length > 0.03
    ]

    def bone_distance(p):
        best = None
        for a, b in segments:
            q, t = mathutils.geometry.intersect_point_line(p, a, b)
            q = a if t < 0 else b if t > 1 else q
            d = (p - q).length
            best = d if best is None else min(best, d)
        return best

    return bone_distance


def remove_inner_shell(lod, distance_to_body, min_faces):
    """Delete the lining of thick cloth.

    Outer and inner shells sit a few millimetres apart; decimated separately the
    inner one pokes through. Faces whose normal points toward the body are
    grouped by edge connectivity: the lining forms large connected sheets,
    while the undersides of wrinkle folds are small patches. Only inward sheets
    of at least min_faces are deleted, so folds of the outer cloth stay intact.
    """
    activate(lod)
    bpy.ops.object.mode_set(mode="EDIT")
    bm = bmesh.from_edit_mesh(lod.data)
    bm.faces.ensure_lookup_table()
    inward = []
    for f in bm.faces:
        c = f.calc_center_median()
        inward.append(distance_to_body(c + f.normal * 0.003) < distance_to_body(c))
    seen = [False] * len(bm.faces)
    doomed = []
    for f in bm.faces:
        if not inward[f.index] or seen[f.index]:
            continue
        seen[f.index] = True
        stack = [f]
        sheet = []
        while stack:
            x = stack.pop()
            sheet.append(x)
            for e in x.edges:
                for y in e.link_faces:
                    if inward[y.index] and not seen[y.index]:
                        seen[y.index] = True
                        stack.append(y)
        if len(sheet) >= min_faces:
            doomed.extend(sheet)
    bmesh.ops.delete(bm, geom=doomed, context="FACES")
    bmesh.update_edit_mesh(lod.data)
    bpy.ops.object.mode_set(mode="OBJECT")
    return len(doomed)


def decimate(lod, pinned, ratio, hidden_ratio, symmetric):
    """Collapse-decimate faces that do not touch a pinned seam vertex.

    Masked parts are decimated in two passes so the skin under the clothes keeps
    a fixed share of its shape instead of collapsing until it pokes through.
    """
    specs = mask_specs(lod)
    activate(lod)
    bpy.ops.object.mode_set(mode="EDIT")
    # Mirror-aware collapse only for parts that straddle X = 0; one-sided parts
    # (an arm, a hand) collapse unevenly when symmetry is forced on them.
    locked_tris = select_faces(lod, pinned, specs, True)
    bpy.ops.mesh.decimate(ratio=ratio, use_symmetry=symmetric, symmetry_axis="X")
    if specs:
        select_faces(lod, pinned, specs, False)
        bpy.ops.mesh.decimate(ratio=hidden_ratio, use_symmetry=symmetric, symmetry_axis="X")
    bpy.ops.object.mode_set(mode="OBJECT")
    return locked_tris


def build_lod(src, part, seam_positions, rig, deform_names):
    """Decimate a fresh copy until the visible triangle count is near the target."""
    target = part["target_visible"]
    ratio = None
    best = None
    for attempt_no in range(6):
        lod = src.copy()
        lod.data = src.data.copy()
        bpy.context.scene.collection.objects.link(lod)
        removed = 0
        if part.get("remove_islands_below_verts"):
            removed = remove_small_islands(lod, part["remove_islands_below_verts"])
        inner = 0
        if part.get("drop_inner_shell"):
            distance = body_distance_fn(lod, rig, deform_names, part.get("inner_shell_reference", []))
            inner = remove_inner_shell(lod, distance, part.get("inner_shell_min_faces", 1000))
        if ratio is None:
            ratio = target / max(1, count_tris(lod.data, visible_faces(lod)))
        pinned = {position_key(p) for ps in seam_positions.values() for p in ps}
        locked = decimate(
            lod,
            pinned,
            min(1.0, max(0.002, ratio)),
            part.get("hidden_ratio", 0.03),
            part.get("symmetric", False),
        )
        seam_err = restore_markers(lod, seam_positions)
        visible = count_tris(lod.data, visible_faces(lod))
        attempt = (lod, removed, locked, ratio, seam_err, visible, attempt_no + 1, inner)
        if best is None or abs(visible - target) < abs(best[5] - target):
            if best is not None:
                bpy.data.objects.remove(best[0], do_unlink=True)
            best = attempt
        else:
            bpy.data.objects.remove(lod, do_unlink=True)
        if abs(best[5] - target) <= 0.1 * target:
            break
        ratio *= target / max(1, visible)
    return best


def nearest_indices(obj, positions):
    kd = mathutils.kdtree.KDTree(len(obj.data.vertices))
    for v in obj.data.vertices:
        kd.insert(v.co, v.index)
    kd.balance()
    found = []
    worst = 0.0
    for p in positions:
        _, index, dist = kd.find(p)
        found.append(index)
        worst = max(worst, dist)
    return found, worst


def restore_markers(lod, seam_positions):
    errors = {}
    for name, positions in seam_positions.items():
        found, worst = nearest_indices(lod, positions)
        lod.vertex_groups.remove(lod.vertex_groups[name])
        lod.vertex_groups.new(name=name).add(found, 1.0, "REPLACE")
        errors[name] = worst
    # Decimation blends coverage weights at the border; any share keeps the vertex
    # visible so the masked edge never retreats out from under the clothing.
    for name in coverage_groups(lod):
        weights = group_weights(lod, name)
        group = lod.vertex_groups[name]
        group.remove(list(weights))
        group.add([i for i, w in weights.items() if w > 0.0], 1.0, "REPLACE")
    return errors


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


def transfer_seam_normals(lod, src, seams, everywhere):
    """Smooth shading, with LOD0 normals copied onto seams (or every vertex).

    Copying only onto seam vertices leaves a sharp normal change across the thin
    pinned band next to the seam; skin parts take LOD0 normals everywhere so the
    shading matches on both sides of each join.
    """
    lod.data.shade_smooth()
    if "sharp_edge" in lod.data.attributes:
        lod.data.attributes.remove(lod.data.attributes["sharp_edge"])
    if lod.data.has_custom_normals:
        activate(lod)
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    if not seams and not everywhere:
        return
    union = lod.vertex_groups.new(name="_seam_all")
    if everywhere:
        union.add(list(range(len(lod.data.vertices))), 1.0, "REPLACE")
    for name in seams:
        union.add(list(group_weights(lod, name)), 1.0, "REPLACE")
    mod = lod.modifiers.new("seam_normals", "DATA_TRANSFER")
    mod.object = src
    mod.use_loop_data = True
    mod.data_types_loops = {"CUSTOM_NORMAL"}
    mod.loop_mapping = "NEAREST_POLYNOR"
    mod.vertex_group = union.name
    # The source must be read in its bind pose: a posed (skinned) or masked
    # source hands rotated normals to the rest-pose LOD and shades it black.
    set_skinning([src], False)
    activate(lod)
    bpy.ops.object.modifier_move_to_index(modifier=mod.name, index=0)
    bpy.ops.object.modifier_apply(modifier=mod.name)
    set_skinning([src], True)
    # The applied modifier rebuilds the group list, so look the temp group up again.
    lod.vertex_groups.remove(lod.vertex_groups["_seam_all"])


def set_skinning(objs, enabled):
    for obj in objs:
        for mod in obj.modifiers:
            if mod.type in ("ARMATURE", "MASK"):
                mod.show_render = mod.show_viewport = enabled


def build_atlas_uv(lods, uv_name, island_scale, margin):
    """One shared UV layout for several objects, with per-part texel emphasis."""
    for key, lod in lods.items():
        uv = lod.data.uv_layers.new(name=uv_name, do_init=True)
        lod.data.uv_layers.active = uv
        uv.active_render = True
    deselect_all()
    for lod in lods.values():
        lod.select_set(True)
    bpy.context.view_layer.objects.active = next(iter(lods.values()))
    bpy.context.scene.tool_settings.use_uv_select_sync = True
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    for key, lod in lods.items():
        factor = island_scale.get(key, 1.0)
        if factor == 1.0:
            continue
        bm = bmesh.from_edit_mesh(lod.data)
        layer = bm.loops.layers.uv[uv_name]
        for f in bm.faces:
            for loop in f.loops:
                loop[layer].uv *= factor
        bmesh.update_edit_mesh(lod.data)
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method="FRACTION", margin=margin)
    bpy.ops.object.mode_set(mode="OBJECT")
    for lod in lods.values():
        for uv in list(lod.data.uv_layers):
            if uv.name != uv_name:
                lod.data.uv_layers.remove(uv)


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


def pixels(image):
    return np.array(image.pixels[:], dtype=np.float32).reshape(image.size[1], image.size[0], 4)


def dilate(image):
    """Fill empty texels from baked ones (alpha 1) until none is left.

    Decimation leaves slivers whose UV area covers no texel centre, so they get
    no baked value; left black, a zero normal shades them as dark streaks.
    Growing until the whole image is filled gives them their neighbour's value.
    """
    px = pixels(image).copy()
    h, w = px.shape[:2]
    filled = px[..., 3] > 0.5
    while not filled.all() and filled.any():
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


def limit_normal_tilt(image, min_z):
    """Clamp tangent-space normals that lean further than acos(min_z).

    Bake rays that graze a deep wrinkle fold of the source record normals lying
    almost in the surface plane; they shade as black slashes. Real detail on a
    game-resolution mesh never tilts that far, so only those texels change.
    """
    px = pixels(image).copy()
    n = px[..., :3] * 2.0 - 1.0
    xy = np.linalg.norm(n[..., :2], axis=-1)
    bad = n[..., 2] < min_z
    scale = np.sqrt(1.0 - min_z * min_z) / np.maximum(xy, 1e-6)
    n[bad, 0] *= scale[bad]
    n[bad, 1] *= scale[bad]
    n[bad, 2] = min_z
    px[..., :3] = (n + 1.0) * 0.5
    image.pixels[:] = px.ravel()
    return int(bad.sum())


def bake_set(pairs, material, image, bake_type, cfg, pass_filter=None):
    """Bake island pairs (or whole objects) into one image without cross-hits."""
    image.pixels[:] = np.zeros(image.size[0] * image.size[1] * 4, dtype=np.float32)
    nodes = material.node_tree.nodes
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
    meshes = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    hidden = {o.name: o.hide_render for o in meshes}
    for src, lod in pairs:
        # Only the pair takes part in the bake; this keeps scene sync small.
        for o in meshes:
            o.hide_render = o not in (src, lod)
        deselect_all()
        src.select_set(True)
        lod.select_set(True)
        bpy.context.view_layer.objects.active = lod
        bpy.ops.object.bake(**kwargs)
    for o in meshes:
        o.hide_render = hidden[o.name]
    nodes.remove(node)
    dilate(image)


def new_image(name, size, colorspace):
    image = bpy.data.images.new(name, size, size, alpha=True)
    image.colorspace_settings.name = colorspace
    return image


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


def source_mr_constants(src):
    """R channel and metallic of the LOD0 material (uniform on these parts)."""
    mat = src.material_slots[0].material
    for node in mat.node_tree.nodes:
        if node.type == "TEX_IMAGE" and node.image and "metallic_roughness" in node.image.name:
            px = pixels(node.image)
            return float(np.median(px[..., 0])), float(np.median(px[..., 2])), float(px[..., 2].max())
    metallic = 0.0
    for node in mat.node_tree.nodes:
        if node.type == "BSDF_PRINCIPLED":
            metallic = float(node.inputs["Metallic"].default_value)
    return 1.0, metallic, metallic


def save_png(image, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    image.filepath_raw = path
    image.file_format = "PNG"
    image.save()
    image.pack()


def flipped_visible_faces(lod, src):
    """Visible LODW faces facing against the LOD0 surface they replace (folds)."""
    bm = bmesh.new()
    bm.from_mesh(src.data)
    tree = mathutils.bvhtree.BVHTree.FromBMesh(bm)
    bm.free()
    visible = set(visible_faces(lod))
    count = 0
    for p in lod.data.polygons:
        if p.index not in visible:
            continue
        _, normal, _, _ = tree.find_nearest(p.center)
        if normal is not None and p.normal.dot(normal) < 0.0:
            count += 1
    return count


def min_angles_deg(mesh):
    result = []
    for poly in mesh.polygons:
        pts = [mesh.vertices[i].co for i in poly.vertices]
        angles = []
        for k in range(3):
            a = pts[(k + 1) % 3] - pts[k]
            b = pts[(k + 2) % 3] - pts[k]
            angles.append(0.0 if a.length < 1e-12 or b.length < 1e-12 else np.degrees(a.angle(b)))
        result.append(min(angles))
    return np.array(result)


def main():
    cfg = load_config()
    out = cfg["output"]
    scene = bpy.context.scene
    rig = bpy.data.objects[cfg["rig_object"]]
    deform_names = {b.name for b in rig.data.bones if b.use_deform}

    lods = {}
    sources = {}
    stats = {"parts": {}, "texture_sets": {}}
    for part in cfg["parts"]:
        key = part["key"]
        src = bpy.data.objects[part["source"]]
        sources[key] = src
        full = count_tris(src.data)
        visible = count_tris(src.data, visible_faces(src))
        seams = seam_groups(src)
        seam_idx = set()
        seam_positions = {}
        for name in seams:
            idx = list(group_weights(src, name))
            seam_idx.update(idx)
            seam_positions[name] = [src.data.vertices[i].co.copy() for i in idx]

        lod, removed, locked, ratio, seam_err, _, attempts, inner = build_lod(src, part, seam_positions, rig, deform_names)
        lod.name = lod.data.name = part["lod"]
        transfer_seam_normals(lod, src, seams, part.get("transfer_all_normals", False))
        max_inf = clean_weights(lod, deform_names, 4)
        lods[key] = lod

        angles = min_angles_deg(lod.data)
        stats["parts"][key] = {
            "source": part["source"],
            "lod": part["lod"],
            "texture_set": part["set"],
            "source_triangles": full,
            "source_visible_triangles": visible,
            "removed_small_islands": removed,
            "removed_inner_shell_faces": inner,
            "pinned_seam_triangles": locked,
            "decimate_ratio_on_unpinned": ratio,
            "decimate_attempts": attempts,
            "symmetric_decimation": part.get("symmetric", False),
            "triangles": count_tris(lod.data),
            "visible_triangles": count_tris(lod.data, visible_faces(lod)),
            "target_visible_triangles": part["target_visible"],
            "vertices": len(lod.data.vertices),
            "seam_max_position_error_m": seam_err,
            "max_bone_influences": max_inf,
            "triangles_min_angle_below_5deg": int((angles < 5).sum()),
            "visible_faces_flipped_against_lod0": flipped_visible_faces(lod, src),
        }
        print("PART_DONE", key, stats["parts"][key]["visible_triangles"], flush=True)

    set_skinning(list(sources.values()) + list(lods.values()), False)
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = cfg["bake"]["samples"]

    for set_name, tex in cfg["texture_sets"].items():
        members = [p for p in cfg["parts"] if p["set"] == set_name]
        set_lods = {p["key"]: lods[p["key"]] for p in members}
        if tex.get("atlas_uv"):
            build_atlas_uv(set_lods, tex["atlas_uv"], tex.get("island_scale", {}), tex["pack_margin"])

        prefix = tex["prefix"]
        size = tex["size"]
        img_base = new_image(prefix + "_basecolor", size, "sRGB")
        img_normal = new_image(prefix + "_normal", size, "Non-Color")
        img_rough = new_image(prefix + "_rough_tmp", size, "Non-Color")
        img_mr = new_image(prefix + "_metallic_roughness", size, "Non-Color")
        material = build_material(tex["material"], img_base, img_normal, img_mr)
        for lod in set_lods.values():
            lod.data.materials.clear()
            lod.data.materials.append(material)

        pairs = []
        temp = []
        worst_match = 0.0
        for p in members:
            src, lod = sources[p["key"]], lods[p["key"]]
            if p.get("bake_mode", "islands") == "whole":
                pairs.append((src, lod))
                continue
            src_parts = split_islands(src)
            lod_parts = split_islands(lod)
            temp += src_parts + lod_parts
            for s, l, score in match_islands(src_parts, lod_parts):
                pairs.append((s, l))
                worst_match = max(worst_match, score)

        bake_set(pairs, material, img_base, "DIFFUSE", cfg["bake"], pass_filter={"COLOR"})
        bake_set(pairs, material, img_normal, "NORMAL", cfg["bake"])
        clamped = limit_normal_tilt(img_normal, cfg["bake"].get("normal_min_z", 0.4))
        bake_set(pairs, material, img_rough, "ROUGHNESS", cfg["bake"])
        for obj in temp:
            bpy.data.objects.remove(obj, do_unlink=True)

        constants = [source_mr_constants(sources[p["key"]]) for p in members]
        mr = pixels(img_rough).copy()
        mr[..., 1] = mr[..., 0]
        mr[..., 0] = float(np.median([c[0] for c in constants]))
        mr[..., 2] = float(np.median([c[1] for c in constants]))
        mr[..., 3] = 1.0
        img_mr.pixels[:] = mr.ravel()
        bpy.data.images.remove(img_rough)
        for img in (img_base, img_normal, img_mr):
            save_png(img, os.path.join(out["textures_dir"], img.name + ".png"))
        stats["texture_sets"][set_name] = {
            "size": size,
            "parts": list(set_lods),
            "bake_pairs": len(pairs),
            "normal_texels_tilt_clamped": clamped,
            "island_match_worst_mean_distance_m": worst_match,
            "mr_r_constant": float(mr[0, 0, 0]),
            "metallic_constant": float(mr[0, 0, 2]),
            "source_metallic_max": max(c[2] for c in constants),
        }
        print("SET_DONE", set_name, flush=True)

    set_skinning(list(lods.values()), True)
    for src in sources.values():
        bpy.data.objects.remove(src, do_unlink=True)
    bpy.ops.outliner.orphans_purge(do_recursive=True)

    total = sum(s["visible_triangles"] for s in stats["parts"].values())
    kept = [bpy.data.objects[n] for n in cfg.get("keep_objects", [])]
    stats["kept_objects"] = {o.name: count_tris(o.data) for o in kept}
    stats["assembly_visible_triangles"] = total + sum(stats["kept_objects"].values())

    bpy.context.preferences.filepaths.save_version = 0  # no .blend1 backup on rebuild
    os.makedirs(os.path.dirname(out["assembly_blend"]), exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=out["assembly_blend"], copy=True, compress=True)
    # The game GLB is written from this blend by export_lodw_game_glb.py.

    with open(out["stats"], "w", encoding="utf-8") as f:
        json.dump(stats, f, ensure_ascii=False, indent=2)
    print("ASSEMBLY_STATS", json.dumps(stats, ensure_ascii=False))


main()
