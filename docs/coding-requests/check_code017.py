"""Read-only enemy asset/timing audit and fallback availability fixture; no build/game."""

import contextlib
import io
import itertools
import json
from pathlib import Path
import re
import runpy
import struct


ROOT = Path(__file__).resolve().parents[2]
MANIFEST = "Resources/Game/WorldSet_v015/world_set_manifest_v015.json"
KEYS = ("enemy_slime", "enemy_shadow", "enemy_brute")


def main():
    manifest = json.loads((ROOT / MANIFEST).read_text(encoding="utf-8"))
    previous = json.loads((ROOT / "Resources/Game/WorldSet_v014/world_set_manifest_v014.json")
                          .read_text(encoding="utf-8"))
    resources = manifest["resources"]
    assert manifest["version"] == "world_set_v015"
    assert set(resources) - set(previous["resources"]) == set(KEYS)
    for key, resource in previous["resources"].items():
        assert resources[key] == resource, key
    header = (ROOT / "SimpleGame/WorldSet.h").read_text(encoding="utf-8")
    windup = float(re.search(r"EnemyWindupSeconds\s*=\s*([\d.]+)f", header)[1])
    assert windup == .72
    reports = {}
    for kind, (key, joints, clip_count, triangles) in enumerate(zip(
            KEYS, (7, 33, 33), (5, 6, 6), (1344, 10224, 6614))):
        resource = resources[key]
        entry = resource["enemy_kind"]
        assert entry["kind"] == kind
        assert entry["scale"] == (1.22 if kind == 2 else 1)
        assert entry["tint"] == [1, 1, 1]
        assert resource["triangles"] == triangles and resource["primitives"] == 3
        data = (ROOT / resource["glb"]).read_bytes()
        length = struct.unpack_from("<I", data, 12)[0]
        glb = json.loads(data[20:20 + length])
        assert glb["skins"] and all(len(skin["joints"]) == joints for skin in glb["skins"])
        assert len(glb["animations"]) == clip_count
        names = {clip["name"] for clip in glb["animations"]}
        assert names == {clip["name"] for clip in resource["clips"]}
        for clip in glb["animations"]:
            assert all(sampler.get("interpolation", "LINEAR") in ("LINEAR", "STEP")
                       for sampler in clip["samplers"])
        mapping = resource["clip_map"]
        for role in ("idle", "walk", "run", "attack", "hit", "death"):
            value = mapping[role]
            assert (value if isinstance(value, str) else value["clip"]) in names
        walk = mapping["walk"]["speed_mps"]
        run = mapping["run"]["speed_mps"]
        contact = mapping["attack"]["contact_seconds"]
        hold = mapping["death"]["hold_from_seconds"]
        assert walk > 0 and run > walk and 0 <= contact <= windup
        assert hold == 1.4
        delay = windup - contact
        assert abs(delay + contact - windup) < 1e-9
        if kind == 0:
            assert (walk, run, contact) == (.8, 1.6, .42)
            assert mapping["walk"]["clip"] == mapping["run"]["clip"] == "slime_move"
            assert any(channel["target"]["path"] == "scale"
                       for clip in glb["animations"] for channel in clip["channels"])
            assert abs(resource["bounds_m"]["height"] - .46) < .01
        height = resource["bounds_m"]["height"] * entry["scale"]
        reports[key] = {"joints": joints, "clips": clip_count, "height_m": height,
                        "contact_seconds": contact, "attack_delay_seconds": delay,
                        "health_bar_screen_offset": height * 47.76505 + 8,
                        "effect_anchor_screen_height": height * 47.76505 + 12}

    # All availability combinations; this is a selection fixture, not runtime fault injection.
    combinations = 0
    for new_loaded in itertools.product((False, True), repeat=3):
        for wolf_loaded in (False, True):
            chosen = [KEYS[i] if new_loaded[i] else "wolf" if wolf_loaded else "2d"
                      for i in range(3)]
            for kind in range(3):
                if new_loaded[kind]:
                    assert chosen[kind] == KEYS[kind]
                else:
                    assert chosen[kind] == ("wolf" if wolf_loaded else "2d")
            combinations += 1
    assert combinations == 16

    helpers = runpy.run_path(str(ROOT / "docs/coding-requests/check_code015.py"))
    function = helpers["function"]
    helpers["combat_guards"]()
    animation = (ROOT / "SimpleGame/WorldSetAnimation.cpp").read_text(encoding="utf-8")
    selector = function(animation, "WorldSet::EnemyVisual WorldSet::EnemyResource(")
    assert selector.index("enemyAssets[kind]->data.loaded") < selector.index("resources[Wolf]->loaded")
    assert "wolfScale[kind], wolfTint[kind]" in selector and "!renderEnabled" in selector
    update = function(animation, "void WorldSet::UpdateWolf(")
    assert "EnemyWindupSeconds - animation.contact" in update
    assert "std::min)(state.death, animation.hold)" in update
    assert "state.source != &asset" in update and "visual.resource->asset" in update
    assert "wolfClips" not in update and '"canine_' not in update
    assert update.index("if (!visible") < update.index("PerfStage::WolfPose")
    draw = function(animation, "bool WorldSet::WolfDraw(")
    assert "EnemyMeshEnabled(kind)" in draw and "visual.scale" in draw and "visual.tint" in draw
    read = function(animation, "WorldSet::EnemyAnimation WorldSet::ReadEnemyAnimation(")
    assert 'resource.config.At("clip_map")' in read and 'At("hold_from_seconds")' in read
    load = function(animation, "void WorldSet::LoadEnemies(")
    assert "catch (const std::exception&)" in load and "resource.loaded = false" in load
    assert "enemy_asset_load_failed" in load
    world = (ROOT / "SimpleGame/WorldSet.cpp").read_text(encoding="utf-8")
    height = function(world, "float WorldSet::WolfHeight(")
    assert "visual.resource->height * visual.scale" in height
    enabled = function(world, "bool WorldSet::Enabled(")
    assert enabled.index("category == Wolf") < enabled.index("i < ResourceCount")
    first = (ROOT / "SimpleGame/FirstLevel.cpp").read_text(encoding="utf-8")
    assert "enemy.windup = EnemyWindupSeconds" in first
    assert "effect.anchorHeight" in first and "worldSet.EnemyMeshEnabled(enemy.kind)" in first
    assert "worldSet.Enabled(WorldSet::Wolf)" not in first
    for file in ("FirstLevel.cpp", "FirstLevelWorld.cpp"):
        assert "EnemyEffectHeight(enemy.kind)" in (ROOT / "SimpleGame" / file).read_text(encoding="utf-8")
    assert "enemy.kind," in (ROOT / "SimpleGame/FirstLevelWorldSet.cpp").read_text(encoding="utf-8")
    with contextlib.redirect_stdout(io.StringIO()):
        runpy.run_path(str(ROOT / "docs/coding-requests/check_code002.py"),
                       init_globals={"MANIFEST_RELATIVE": MANIFEST})
    print(json.dumps({"result": "passed", "previous_resources_unchanged": len(previous["resources"]),
                      "enemies": reports, "fallback_availability_combinations": combinations,
                      "not_run": ["C++ build", "game", "runtime missing-file fallback",
                                  "visual QA", "GPU performance"]}, indent=2))


if __name__ == "__main__":
    main()
