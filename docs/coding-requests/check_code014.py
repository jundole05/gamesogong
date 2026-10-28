"""Read-only child rig/clip audit; does not build or execute the game."""

import contextlib
import io
import json
from pathlib import Path
import runpy
import struct


ROOT = Path(__file__).resolve().parents[2]
MANIFEST = "Resources/Game/WorldSet_v012/world_set_manifest_v012.json"


def load_glb(resource):
    data = (ROOT / resource["glb"]).read_bytes()
    length = struct.unpack_from("<I", data, 12)[0]
    return json.loads(data[20:20 + length]), data[28 + length:]


def read_floats(document, binary, index):
    accessor = document["accessors"][index]
    assert accessor["componentType"] == 5126 and "sparse" not in accessor
    view = document["bufferViews"][accessor["bufferView"]]
    width = {"SCALAR": 1, "VEC3": 3, "VEC4": 4}[accessor["type"]]
    stride = view.get("byteStride", width * 4)
    offset = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
    return [struct.unpack_from("<" + "f" * width, binary, offset + i * stride)
            for i in range(accessor["count"])]


def main():
    manifest = json.loads((ROOT / MANIFEST).read_text(encoding="utf-8"))
    previous = json.loads((ROOT / "Resources/Game/WorldSet_v011/world_set_manifest_v011.json")
                          .read_text(encoding="utf-8"))
    resources = manifest["resources"]
    assert manifest["version"] == "world_set_v012"
    assert set(resources) - set(previous["resources"]) == {"npc_nari"}
    for key, value in previous["resources"].items():
        assert resources[key] == value, key

    nari = resources["npc_nari"]
    assert (nari["triangles"], nari["primitives"], nari["joints"]) == (25613, 8, 49)
    assert abs(nari["bounds_m"]["height"] - 1.33) < .01
    walk = nari["clip_map"]["walk"]["speed_mps"]
    run = nari["clip_map"]["run"]["speed_mps"]
    assert (walk, run) == (.87, 2.27)
    assert abs((2.2 - walk) / (run - walk) - .95) < 1e-6
    rgba = nari["silhouette"].rsplit("(", 1)[1].split(")", 1)[0]
    assert [float(value) for value in rgba.split(",")] == [1, .85, .5, .35]

    child, binary = load_glb(nari)
    adult, adult_binary = load_glb(resources["npc_yena"])
    joints = {joint for skin in child["skins"] for joint in skin["joints"]}
    adult_joints = {adult["nodes"][joint]["name"]
                    for skin in adult["skins"] for joint in skin["joints"]}
    assert len(joints) == 49
    assert {child["nodes"][joint]["name"] for joint in joints} == adult_joints
    adult_nodes = {node["name"]: node for node in adult["nodes"]}
    joint_error = max(
        abs(value - .79 * reference)
        for joint in joints
        for value, reference in zip(
            child["nodes"][joint].get("translation", [0, 0, 0]),
            adult_nodes[child["nodes"][joint]["name"]].get("translation", [0, 0, 0])))
    assert joint_error < 1e-5

    tracks = {}
    for clip in adult["animations"]:
        for channel in clip["channels"]:
            target = channel["target"]
            tracks[clip["name"], adult["nodes"][target["node"]]["name"], target["path"]] = (
                clip, channel)
    assert len(child["animations"]) == 8
    names = {clip["name"] for clip in child["animations"]}
    assert names == {clip["name"] for clip in nari["clips"]}
    for mapping in nari["clip_map"].values():
        assert (mapping if isinstance(mapping, str) else mapping["clip"]) in names
    errors = {}
    counts = {}
    constant_interpolation_differences = 0
    for clip in child["animations"]:
        for channel in clip["channels"]:
            target = channel["target"]
            path = target["path"]
            name = child["nodes"][target["node"]]["name"]
            reference_clip, reference_channel = tracks[clip["name"], name, path]
            sampler = clip["samplers"][channel["sampler"]]
            reference_sampler = reference_clip["samplers"][reference_channel["sampler"]]
            assert sampler.get("interpolation", "LINEAR") in {"LINEAR", "STEP"}
            assert read_floats(child, binary, sampler["input"]) == read_floats(
                adult, adult_binary, reference_sampler["input"])
            values = read_floats(child, binary, sampler["output"])
            reference_values = read_floats(adult, adult_binary, reference_sampler["output"])
            assert len(values) == len(reference_values)
            if sampler.get("interpolation", "LINEAR") != reference_sampler.get("interpolation", "LINEAR"):
                # Constant channels may export as either STEP or LINEAR without changing motion.
                for rows in (values, reference_values):
                    assert max(abs(value - first) for row in rows
                               for value, first in zip(row, rows[0])) < 1e-7
                constant_interpolation_differences += 1
            factor = .79 if path == "translation" else 1
            error = max(abs(value - factor * reference)
                        for row, reference_row in zip(values, reference_values)
                        for value, reference in zip(row, reference_row))
            errors[path] = max(errors.get(path, 0), error)
            counts[path] = counts.get(path, 0) + 1
            assert error < 1e-5, (clip["name"], name, path, error)
    assert counts == {"translation": 392, "rotation": 392, "scale": 392}

    with contextlib.redirect_stdout(io.StringIO()):
        runpy.run_path(str(ROOT / "docs/coding-requests/check_code002.py"),
                       init_globals={"MANIFEST_RELATIVE": MANIFEST})
    print(json.dumps({"result": "passed", "previous_resources_unchanged": len(previous["resources"]),
                      "height_m": nari["bounds_m"]["height"], "primitives": 8,
                      "run_blend_at_2_2_mps": (2.2 - walk) / (run - walk),
                      "joint_translation_max_error": joint_error,
                      "clip_tracks_checked": counts, "clip_max_errors": errors,
                      "constant_interpolation_differences": constant_interpolation_differences,
                      "not_run": ["build", "game", "visual QA", "GPU performance",
                                  "actual generated-map navigation"]}, indent=2))


if __name__ == "__main__":
    main()
