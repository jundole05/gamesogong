"""Read-only v017/v018 metadata, GLB and independent placement comparison. No game/build."""

import contextlib
import hashlib
import io
import json
from pathlib import Path
import re
import runpy

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = "Resources/Game/WorldSet_v018/world_set_manifest_v018.json"


def digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True).encode()).hexdigest()


def main():
    old = json.loads((ROOT / "Resources/Game/WorldSet_v017/world_set_manifest_v017.json").read_text())["resources"]
    new = json.loads((ROOT / MANIFEST).read_text())["resources"]
    changed = [key for key in old if old[key] != new[key]]
    assert len(old) == len(new) == 88 and len(changed) == 12
    assert all(key.startswith("bld_") for key in changed)
    heights = {}
    for key in changed:
        assert "VillageBuildings_v002/Exports/" in new[key]["glb"]
        for field in ("village", "theme", "role", "title", "skinned", "joints", "clips"):
            assert old[key][field] == new[key][field], (key, field)
        a, b = old[key]["bounds_m"], new[key]["bounds_m"]
        assert abs(a["width_x"] - b["width_x"]) < .101
        assert abs(a["depth_front_back"] - b["depth_front_back"]) < .101
        assert abs(a["height"] - b["height"]) < .201
        if a["max_xyz_blender"][2] != b["max_xyz_blender"][2]:
            heights[key] = {"old_top_m": a["max_xyz_blender"][2], "new_top_m": b["max_xyz_blender"][2],
                            "old_fade_height_m": a["height"], "new_fade_height_m": b["height"]}
    assert new["bld_mist_house_a"]["primitives"] == 9
    with contextlib.redirect_stdout(io.StringIO()):
        audit = runpy.run_path(str(ROOT / "docs/coding-requests/check_code002.py"), init_globals={"MANIFEST_RELATIVE": MANIFEST})
    assert len(audit["reports"]) == 88
    props = runpy.run_path(str(ROOT / "docs/coding-requests/check_code019.py"))
    props["source_contracts"]()
    before = props["helpers"]["fixture"](True, resource_override=old)
    after = props["helpers"]["fixture"](True, resource_override=new)
    signature = lambda layout: [(h["key"], h["origin"], h["quarter"], h["entrance"], props["tile_box"](h["box"]))
                                for h in layout["houses"]]
    assert signature(before) == signature(after)
    assert before["blocked"] == after["blocked"] and before["homes"] == after["homes"]
    comparisons = []
    for seed in (12345, 12346):
        npc_before = props["npc_fixture"](before, seed)
        npc_after = props["npc_fixture"](after, seed)
        assert npc_before == npc_after
        counts_before, positions_before = props["fixture"](before, old, seed)
        counts_after, positions_after = props["fixture"](after, new, seed)
        assert counts_before == counts_after and positions_before == positions_after
        comparisons.append({"seed": seed, "houses": len(before["houses"]), "npcs": len(npc_before),
                            "props": len(positions_before), "house_signature": digest(signature(before)),
                            "npc_signature": digest(npc_before), "prop_signature": digest(positions_before)})
    villages = []
    for village in range(1, 5):
        keys = [h["key"] for h in before["houses"] if h["village"] == village]
        villages.append({"village": village, "six_building_triangles_before": sum(old[k]["triangles"] for k in keys),
                         "six_building_triangles_after": sum(new[k]["triangles"] for k in keys),
                         "all_visible_opaque_batches_before": sum(old[k]["primitives"] for k in set(keys)),
                         "all_visible_opaque_batches_after": sum(new[k]["primitives"] for k in set(keys))})
    world = (ROOT / "SimpleGame/WorldSet.cpp").read_text(encoding="utf-8")
    assert re.search(r"WorldSet_v0(18|19|20)/world_set_manifest_v0\1\.json", world)
    assert re.search(r'!= "world_set_v0(?:18|19|20)"', world)
    assert '"world_set_manifest' in world.replace('\\"', '"')
    assert "VillageBuildings_v001" not in world and "VillageBuildings_v002" not in world
    assert "r.height = bounds.At(\"height\").Number()" in world
    assert 'array.at(2)' in world[world.index('float WorldSet::RoofHeight'):world.index('float WorldSet::WolfHeight')]
    assert "top = r.height * scale * 47.76505f" in world and "r.height * scale * OccluderRayMetresPerHeight" in world
    assert 'resources[i]->asset.primitives.size()' in world and 'r.asset.primitives.size()' in world
    assert 'geometry.push_back(gpu)' in (ROOT / "SimpleGame/SkinnedRenderer.cpp").read_text()
    header = (ROOT / "SimpleGame/PerformanceProfiler.h").read_text()
    profiler = (ROOT / "SimpleGame/PerformanceProfiler.cpp").read_text()
    assert 'ProfileScope scope(stage)' in world and '(resource - PineHouseA) / 3' in world
    for name, stage in zip(("pine", "amber", "mist", "ember"), ("Pine", "Amber", "Mist", "Ember")):
        assert f'cpu_village_{name}_buildings' in profiler and f'{stage}Buildings' in header
    stages = re.findall(r'\b\w+\b', header.split('enum class PerfStage')[1].split('{')[1].split('}')[0])
    stage_names = re.findall(r'"cpu_[^"]+"', profiler.split('StageNames[]')[1].split('};')[0])
    assert len(stages) - 1 == len(stage_names)  # Count is the sentinel, not a measured stage.
    print(json.dumps({"result": "passed", "assets": 88, "changed_buildings": 12, "unchanged_resources": 76,
                      "max_building_primitives": 9, "layout_comparisons": comparisons, "height_refresh": heights,
                      "geometry_totals_NOT_measured_performance": villages,
                      "scope": "independent flat-layout comparison and static source/GLB checks",
                      "not_run": ["C++ build", "game", "actual random-map coordinates", "visual QA", "CPU/GPU timing comparison"]}, indent=2))


if __name__ == "__main__":
    main()
