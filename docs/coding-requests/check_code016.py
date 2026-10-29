"""Read-only variant assets, deterministic assignment fixture and source contracts.

Does not compile C++, run the game, or measure GPU performance.
"""

import collections
import contextlib
import io
import json
from pathlib import Path
import re
import runpy
import struct


ROOT = Path(__file__).resolve().parents[2]
MANIFEST = "Resources/Game/WorldSet_v014/world_set_manifest_v014.json"


def variant(seed, story):
    """Portable fnv1a32-fmix32-v1 specification (all arithmetic wraps at 32 bits)."""
    value = 2166136261
    for byte in seed.to_bytes(4, "little") + story.encode("utf-8"):
        value = ((value ^ byte) * 16777619) & 0xffffffff
    value ^= value >> 16
    value = (value * 0x85ebca6b) & 0xffffffff
    value ^= value >> 13
    value = (value * 0xc2b2ae35) & 0xffffffff
    value ^= value >> 16
    return "b" if value % 2 else "a"


def main():
    manifest = json.loads((ROOT / MANIFEST).read_text(encoding="utf-8"))
    previous = json.loads((ROOT / "Resources/Game/WorldSet_v013/world_set_manifest_v013.json")
                          .read_text(encoding="utf-8"))
    resources = manifest["resources"]
    for key, value in previous["resources"].items():
        assert resources[key] == value, key
    animation = (ROOT / "SimpleGame/WorldSetAnimation.cpp").read_text(encoding="utf-8")
    table = re.findall(r'\{Profession::(\w+), "(\w+)", "(\w+)"\}', animation)
    assert len(table) == 8 and len({row[0] for row in table}) == 8
    expected = {f"res_{slug}_{suffix}" for job, name, slug in table for suffix in ("a", "b")}
    assert set(resources) - set(previous["resources"]) == expected
    paths = set()
    report = {}
    for job, name, slug in table:
        assert job == name and slug == name.lower()
        for suffix in ("a", "b"):
            key = f"res_{slug}_{suffix}"
            resource = resources[key]
            assert resource["profession"] == name and resource["variant"] == suffix
            assert resource["glb"] not in paths
            paths.add(resource["glb"])
            data = (ROOT / resource["glb"]).read_bytes()
            length = struct.unpack_from("<I", data, 12)[0]
            glb = json.loads(data[20:20 + length])
            assert glb["skins"] and all(len(skin["joints"]) == 49 for skin in glb["skins"])
            clips = {clip["name"] for clip in glb["animations"]}
            assert clips == {clip["name"] for clip in resource["clips"]}
            assert len(clips) == (9 if job in ("Hunter", "Raider") else 8)
            assert 7 <= resource["primitives"] <= 12
            mapping = resource["clip_map"]
            for role in mapping.values():
                assert (role if isinstance(role, str) else role["clip"]) in clips
            if job == "Child":
                assert "attack" not in mapping and "weapon_nodes" not in resource
                assert abs(resource["bounds_m"]["height"] - 1.33) < .02
            elif job in ("Hunter", "Raider"):
                assert mapping["attack"]["clip"] == (
                    "hum_attack_bow" if job == "Hunter" else "hum_attack_dagger")
                nodes = [node.get("name") for node in glb["nodes"]]
                for role in ("hand", "worn"):
                    assert nodes.count(resource["weapon_nodes"][role]) == 1
            else:
                assert mapping["attack"]["clip"] == "hum_attack_sword"
            speeds = mapping["walk"]["speed_mps"], mapping["run"]["speed_mps"]
            assert speeds in {(1.15, 3), (1.1, 2.87), (.86, 2.25), (.87, 2.27)}
            report[key] = {"height": resource["bounds_m"]["height"], "speeds": speeds}

    # Test assignment against actual generated story IDs/jobs, without executing game layout.
    villages = (ROOT / "SimpleGame/WorldLayout.h").read_text(encoding="utf-8")
    regions = re.findall(r'\{"REGION_(\w+)",', villages)
    generation = (ROOT / "SimpleGame/FirstLevelVillages.cpp").read_text(encoding="utf-8")
    job_table = generation.split("const Profession jobs[] =", 1)[1].split("};", 1)[0]
    jobs = re.findall(r"Profession::(\w+)", job_table)
    assert len(regions) == 5 and len(jobs) == 20
    residents = [(f"NPC_{region}_{index + 1}", jobs[index])
                 for village, region in enumerate(regions)
                 for index in range(10 if village == 0 else 0, 19 if village == 0 else 20)]
    assert len(residents) == 89 and len({story for story, _ in residents}) == 89
    assigned = {story: variant(12345, story) for story, _ in residents}
    assert assigned == {story: variant(12345, story) for story, _ in reversed(residents)}
    restored = json.loads(json.dumps({"seed": 12345, "stories": list(assigned)}))
    assert assigned == {story: variant(restored["seed"], story) for story in restored["stories"]}
    changed = sum(assigned[story] != variant(12346, story) for story, _ in residents)
    assert changed > 0
    distribution = collections.defaultdict(collections.Counter)
    for story, job in residents:
        distribution[job][assigned[story]] += 1
    assert all(set(counts) == {"a", "b"} for counts in distribution.values())
    assert variant(0, "NPC_PINEWATCH_1") == "b"
    assert variant(12345, "NPC_PINEWATCH_1") == "a"
    assert variant(0xffffffff, "NPC_EMBERHOLLOW_20") == "b"

    contracts = runpy.run_path(str(ROOT / "docs/coding-requests/check_code015.py"))
    contracts["combat_guards"]()
    function = contracts["function"]
    hash_code = function(animation, "unsigned ResidentVariant(")
    assert all(value in hash_code for value in ("2166136261u", "16777619u", "0x85ebca6bu", "0xc2b2ae35u"))
    assert "std::hash" not in hash_code and "random" not in hash_code
    update = function(animation, "void WorldSet::UpdateNpc(")
    assert update.index("NpcBindings") < update.index("ResidentVariant(seed, story)")
    assert "Profession::Child ? -1 : attackPhase" in update
    load = function(animation, "void WorldSet::LoadNpcAsset(")
    assert load.index("npcAssets.count(key)") < load.index("r.asset.Load(")
    assert 'r.config.At("profession").String() != profession' in load
    assert 'r.config.At("variant").String() != variant' in load
    assert "i == 3 && !asset->canAttack" in load and "asset->clips[i] = -1" in load
    instance = function(animation, "void WorldSet::UpdateNpcInstance(")
    assert "if (!a.canAttack)" in instance
    assert instance.index("if (!visible") < instance.index("ProfileScope scope(PerfStage::NpcPose)")
    assert "PerfCounter::NpcPoseUpdates" in instance
    assert "npcStates.erase(id)" in instance
    profile = (ROOT / "SimpleGame/PerformanceProfiler.cpp").read_text(encoding="utf-8")
    assert '"cpu_npc_pose"' in profile and '"world_npc_instances"' in profile
    assert '"world_npc_pose_updates"' in profile
    main_source = (ROOT / "SimpleGame/SimpleGame.cpp").read_text(encoding="utf-8")
    assert '"--world-seed="' in main_source and "0xffffffffu - digit" in main_source
    first = (ROOT / "SimpleGame/FirstLevel.cpp").read_text(encoding="utf-8")
    assert "map.Generate(hasFixedWorldSeed ? fixedWorldSeed : random())" in first
    with contextlib.redirect_stdout(io.StringIO()):
        runpy.run_path(str(ROOT / "docs/coding-requests/check_code002.py"),
                       init_globals={"MANIFEST_RELATIVE": MANIFEST})
    print(json.dumps({"result": "passed", "unchanged_resources": len(previous["resources"]),
                      "variant_assets": len(expected), "resident_fixture_count": len(residents),
                      "seed_12345_distribution": distribution, "changed_for_seed_12346": changed,
                      "assets": report, "not_run": ["C++ build", "game", "save/load gameplay",
                                                          "20-NPC frame time", "visual QA", "GPU performance"]}, indent=2))


if __name__ == "__main__":
    main()
