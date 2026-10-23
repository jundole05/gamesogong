"""GLB structure, skin and clip audit; run with Blender's Python (NumPy).

This does not compile/run the game or claim visual/GPU validation.
"""
import hashlib
import json
import struct
from pathlib import Path

import numpy as np
import bpy

ROOT = Path(__file__).resolve().parents[1]
V002 = ROOT / "Resources/Characters/Human/Accessories/HighDetailHairShoes_v002/Exports/hum_adult_hd_accessories_test_v002.glb"
V003 = ROOT / "Resources/Characters/Human/ProductionHigh_v003/TestExports/hum_adult_production_preview_test_v003.glb"
DURATIONS = {"hum_idle_relaxed": 3, "hum_walk_fwd": 1, "hum_run_fwd": 2 / 3}


def trs(t, q, scale):
    x, y, z, w = q / np.linalg.norm(q)
    out = np.eye(4)
    out[:3, :3] = [[1-2*y*y-2*z*z, 2*x*y-2*z*w, 2*x*z+2*y*w],
                   [2*x*y+2*z*w, 1-2*x*x-2*z*z, 2*y*z-2*x*w],
                   [2*x*z-2*y*w, 2*y*z+2*x*w, 1-2*x*x-2*y*y]]
    out[:3, :3] *= scale
    out[:3, 3] = t
    return out


def slerp(a, b, t):
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    dot = a @ b
    if dot < 0:
        b, dot = -b, -dot
    if dot < .9995:
        angle = np.arccos(min(1, dot))
        q = (np.sin((1-t)*angle)*a + np.sin(t*angle)*b) / np.sin(angle)
    else:
        q = (1-t)*a + t*b
    return q / np.linalg.norm(q)


class GLB:
    def __init__(self, path):
        self.path = path
        self.data = path.read_bytes()
        magic, version, length = struct.unpack_from("<III", self.data)
        assert magic == 0x46546C67 and version == 2 and length == len(self.data)
        offset = 12
        while offset < length:
            size, kind = struct.unpack_from("<II", self.data, offset)
            assert offset + 8 + size <= length
            if kind == 0x4E4F534A:
                self.j = json.loads(self.data[offset+8:offset+8+size])
            elif kind == 0x004E4942:
                self.bin = memoryview(self.data)[offset+8:offset+8+size]
            offset += 8 + size
        assert len(self.j["buffers"]) == 1 and not self.j["buffers"][0].get("uri")
        assert not self.j.get("images") and not self.j.get("extensionsRequired")
        assert len(self.bin) >= self.j["buffers"][0]["byteLength"]
        self.parents = [-1] * len(self.j["nodes"])
        for i, node in enumerate(self.j["nodes"]):
            for child in node.get("children", []):
                assert self.parents[child] == -1
                self.parents[child] = i
        self.clips = {}
        for clip in self.j["animations"]:
            tracks = []
            for channel in clip["channels"]:
                sampler = clip["samplers"][channel["sampler"]]
                times = self.read(sampler["input"])[:, 0]
                values = self.read(sampler["output"])
                mode = sampler.get("interpolation", "LINEAR")
                assert mode in {"LINEAR", "STEP"} and len(times) == len(values)
                assert np.isfinite(times).all() and (np.diff(times) > 0).all()
                if mode == "STEP":
                    assert np.max(np.abs(values-values[0])) < 1e-6
                tracks.append((channel["target"]["node"], channel["target"]["path"], times, values, mode))
            self.clips[clip["name"]] = tracks

    def read(self, index):
        a = self.j["accessors"][index]
        assert "sparse" not in a
        view = self.j["bufferViews"][a["bufferView"]]
        assert view.get("buffer", 0) == 0
        dtype = np.dtype({5121: "u1", 5123: "<u2", 5125: "<u4", 5126: "<f4"}[a["componentType"]])
        components = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[a["type"]]
        stride = view.get("byteStride", components * dtype.itemsize)
        start = a.get("byteOffset", 0)
        assert stride >= components * dtype.itemsize
        assert start + (a["count"]-1)*stride + components*dtype.itemsize <= view["byteLength"]
        data = np.ndarray((a["count"], components), dtype=dtype, buffer=self.bin,
                          offset=view.get("byteOffset", 0)+start, strides=(stride, dtype.itemsize))
        if a.get("normalized"):
            data = data.astype(float) / np.iinfo(dtype).max
        return data

    def pose(self, clip=None, time=0):
        local = [{"translation": np.array(n.get("translation", [0, 0, 0]), dtype=float),
                  "rotation": np.array(n.get("rotation", [0, 0, 0, 1]), dtype=float),
                  "scale": np.array(n.get("scale", [1, 1, 1]), dtype=float)} for n in self.j["nodes"]]
        if clip:
            for node, field, times, values, mode in self.clips[clip]:
                a = max(0, int(np.searchsorted(times, time, side="right"))-1)
                b = min(a+1, len(times)-1)
                t = 0 if mode == "STEP" or a == b else np.clip((time-times[a])/(times[b]-times[a]), 0, 1)
                local[node][field] = slerp(values[a], values[b], t) if field == "rotation" else values[a]*(1-t)+values[b]*t
        out = {}
        def visit(i):
            if i not in out:
                n = self.j["nodes"][i]
                m = np.array(n["matrix"]).reshape(4, 4, order="F") if "matrix" in n else trs(**dict(t=local[i]["translation"], q=local[i]["rotation"], scale=local[i]["scale"]))
                out[i] = m if self.parents[i] < 0 else visit(self.parents[i]) @ m
            return out[i]
        for i in range(len(local)):
            visit(i)
        return out

    def audit(self):
        bind = self.pose()
        total_vertices, total_triangles, primitives = 0, 0, 0
        max_weight_error, bind_error = 0., 0.
        low, high = np.full(3, np.inf), np.full(3, -np.inf)
        index_types, meshes, materials = set(), [], []
        for node_index, node in enumerate(self.j["nodes"]):
            if "mesh" not in node:
                continue
            assert "skin" in node and "foot_L_production" not in node.get("name", "") and "foot_R_production" not in node.get("name", "")
            skin = self.j["skins"][node["skin"]]
            assert len(skin["joints"]) == 49
            inverse = self.read(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
            palette = np.array([bind[j] @ inverse[k] for k, j in enumerate(skin["joints"])])
            mesh_vertices, mesh_triangles = 0, 0
            mesh_low, mesh_high = np.full(3, np.inf), np.full(3, -np.inf)
            for p in self.j["meshes"][node["mesh"]]["primitives"]:
                assert p.get("mode", 4) == 4
                attrs = p["attributes"]
                pos, normal = self.read(attrs["POSITION"]), self.read(attrs["NORMAL"])
                joints, weights = self.read(attrs["JOINTS_0"]), self.read(attrs["WEIGHTS_0"])
                indices = self.read(p["indices"])
                assert len(pos) == len(normal) == len(joints) == len(weights)
                assert np.isfinite(pos).all() and np.isfinite(normal).all() and np.isfinite(weights).all()
                assert len(indices) % 3 == 0 and indices.max() < len(pos)
                assert len(np.unique(indices)) == len(pos), "Unused primitive vertices need separate accounting"
                assert joints.max() < len(skin["joints"]) and weights.min() >= 0
                error = np.max(np.abs(weights.sum(axis=1)-1))
                assert error < 2e-6
                max_weight_error = max(max_weight_error, float(error))
                index_types.add(self.j["accessors"][p["indices"]]["componentType"])
                for start in range(0, len(pos), 65536):
                    positions = pos[start:start+65536].astype(float)
                    joint_chunk, weight_chunk = joints[start:start+65536], weights[start:start+65536]
                    skinned = np.zeros_like(positions)
                    for k in range(4):
                        matrices = palette[joint_chunk[:, k]]
                        transformed = np.einsum("nij,nj->ni", matrices[:, :3, :3], positions) + matrices[:, :3, 3]
                        skinned += transformed * weight_chunk[:, k:k+1]
                    expected = positions @ bind[node_index][:3, :3].T + bind[node_index][:3, 3]
                    bind_error = max(bind_error, float(np.max(np.abs(expected-skinned))))
                    low = np.minimum(low, skinned.min(axis=0))
                    high = np.maximum(high, skinned.max(axis=0))
                    mesh_low = np.minimum(mesh_low, skinned.min(axis=0))
                    mesh_high = np.maximum(mesh_high, skinned.max(axis=0))
                mesh_vertices += len(pos)
                mesh_triangles += len(indices)//3
                primitives += 1
            meshes.append({"node": node.get("name"), "vertices": mesh_vertices, "triangles": mesh_triangles,
                           "bind_low": mesh_low.tolist(), "bind_high": mesh_high.tolist()})
            total_vertices += mesh_vertices
            total_triangles += mesh_triangles
        # Hair extends above the 1.75m anatomical head height; never rescale to hide that.
        assert bind_error < 1e-5 and 1.70 < high[1] < 1.90 and abs(low[1]) < .002, (bind_error, low, high)
        for material in self.j["materials"]:
            pbr = material["pbrMetallicRoughness"]
            color = pbr.get("baseColorFactor", [1]*4)
            if "leather" in material.get("name", "").lower():
                assert max(color[:3]) < .4, "White leather fallback!"
            materials.append({"name": material.get("name"), "color": color,
                              "roughness": pbr.get("roughnessFactor", 1), "metallic": pbr.get("metallicFactor", 1)})
        clips = []
        assert set(self.clips) == set(DURATIONS)
        for name, tracks in self.clips.items():
            first, end = min(float(t[2][0]) for t in tracks), max(float(t[2][-1]) for t in tracks)
            assert first == 0 and abs(end-DURATIONS[name]) < 1e-6
            a, b = self.pose(name, first), self.pose(name, end)
            loop_error = max(float(np.max(np.abs(a[n]-b[n]))) for n in a)
            assert loop_error < 1e-5
            clips.append({"name": name, "start_seconds": first, "duration_seconds": end, "loop_matrix_error": loop_error})
        return {"file": str(self.path.relative_to(ROOT)), "sha256": hashlib.sha256(self.data).hexdigest(),
                "bytes": len(self.data), "vertices": total_vertices, "triangles": total_triangles,
                "primitives": primitives, "meshes": meshes, "skins": len(self.j["skins"]),
                "index_component_types": sorted(index_types), "bind_position_error_m": bind_error,
                "bind_low": low.tolist(), "bind_high": high.tolist(), "max_weight_error": max_weight_error,
                "materials": materials, "clips": clips}


def main():
    previous, current = GLB(V002), GLB(V003)
    result = {"v002": previous.audit(), "v003": current.audit()}
    names_a = {previous.j["nodes"][i]["name"]: i for i in previous.j["skins"][0]["joints"]}
    names_b = {current.j["nodes"][i]["name"]: i for i in current.j["skins"][0]["joints"]}
    assert names_a.keys() == names_b.keys()
    a, b = previous.pose(), current.pose()
    result["bind_joint_matrix_delta_vs_v002"] = max(float(np.max(np.abs(a[names_a[n]]-b[names_b[n]]))) for n in names_a)
    assert result["bind_joint_matrix_delta_vs_v002"] < 1e-5
    result["animation_joint_matrix_delta_vs_v002"] = {}
    for name, duration in DURATIONS.items():
        delta = 0.
        for time in np.linspace(0, duration, round(duration*60)+1):
            a, b = previous.pose(name, time), current.pose(name, time)
            delta = max(delta, max(float(np.max(np.abs(a[names_a[n]]-b[names_b[n]]))) for n in names_a))
        assert delta < 2e-5, (name, delta)
        result["animation_joint_matrix_delta_vs_v002"][name] = delta
    export_report = json.loads((V003.parent / "export_report_v003.json").read_text(encoding="utf-8"))
    result["masked_blender_vertices"] = sum(m["masked_vertices"] for m in export_report["meshes"])
    assert sum(m["masked_triangles"] for m in export_report["meshes"]) == result["v003"]["triangles"]
    # Independently reopen the untouched assembly and evaluate coverage at REST, not its idle pose.
    bpy.ops.wm.open_mainfile(filepath=str(ROOT / export_report["source"]), load_ui=False, use_scripts=False)
    rig = bpy.data.objects["rig_hum_adult_common_v001"]
    rig.data.pose_position = "REST"
    result["rest_geometry_bounds_delta_vs_blend"] = {}
    for mesh_report in result["v003"]["meshes"]:
        obj = bpy.data.objects[mesh_report["node"]]
        assert obj.visible_get() and not obj.hide_render
        for modifier in obj.modifiers:
            if modifier.type == "ARMATURE":
                modifier.show_viewport = False
        bpy.context.view_layer.update()
        depsgraph = bpy.context.evaluated_depsgraph_get()
        evaluated = obj.evaluated_get(depsgraph)
        mesh = evaluated.to_mesh()
        coords = np.empty(len(mesh.vertices)*3, dtype=np.float32)
        mesh.vertices.foreach_get("co", coords)
        coords = coords.reshape(-1, 3).astype(float)
        world = np.array(obj.matrix_world)
        coords = coords @ world[:3, :3].T + world[:3, 3]
        # Blender -> glTF exactly once: (x,y,z) -> (x,z,-y).
        coords = coords[:, [0, 2, 1]] * [1, 1, -1]
        delta = max(float(np.max(np.abs(coords.min(axis=0)-mesh_report["bind_low"]))),
                    float(np.max(np.abs(coords.max(axis=0)-mesh_report["bind_high"]))))
        assert delta < 1e-5, (obj.name, delta)
        result["rest_geometry_bounds_delta_vs_blend"][obj.name] = delta
        evaluated.to_mesh_clear()
    # The source actions/rig were only evaluated in memory, never saved or altered on disk.
    for relative, expected_hash in export_report["protected_source_hashes"].items():
        source = ROOT / relative
        digest = hashlib.sha256()
        with source.open("rb") as stream:
            for chunk in iter(lambda: stream.read(1024*1024), b""):
                digest.update(chunk)
        assert digest.hexdigest() == expected_hash, relative
    result["protected_sources_unchanged"] = True
    result["note"] = "No C++/GLSL build, game execution, visual inspection or FPS benchmark performed."
    destination = V003.parent / "validation_test_export_v003.json"
    destination.write_text(json.dumps(result, ensure_ascii=False, indent=2)+"\n", encoding="utf-8")
    print("TEST3D_VALIDATION " + json.dumps({k: {f: result[k][f] for f in ("vertices", "triangles", "primitives", "index_component_types", "clips")} for k in ("v002", "v003")}), flush=True)
    print("TEST3D_JOINT_DELTA " + json.dumps(result["animation_joint_matrix_delta_vs_v002"]), flush=True)


if __name__ == "__main__":
    main()
