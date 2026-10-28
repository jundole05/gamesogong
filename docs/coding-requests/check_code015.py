"""Read-only weapon GLB audit and child combat source guards; no build/game execution."""

import contextlib
import io
import json
from pathlib import Path
import re
import runpy
import struct


ROOT = Path(__file__).resolve().parents[2]
MANIFEST = "Resources/Game/WorldSet_v013/world_set_manifest_v013.json"


def source(name):
    return (ROOT / "SimpleGame" / name).read_text(encoding="utf-8")


def function(text, signature):
    start = text.index(signature)
    begin = text.index("{", start)
    depth = 1
    end = begin + 1
    # Used only for the simple combat functions below (no braces in string literals).
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[begin:end]


def compact(text):
    return re.sub(r"\s+", "", text)


def combat_guards():
    text = source("FirstLevelWorld.cpp")
    start = compact(function(text, "void FirstLevel::StartResidentAttack("))
    guard = start[:start.index("npc.attackTarget=")]
    assert "npc.job==Profession::Child||IsChildActor(target.GetId())" in guard
    assert "npc.attack.active=false;return;" in guard
    assert start.count("npc.attack.Start(") == 1
    assert text.count(".attack.Start(") == 1
    update = compact(function(text, "void FirstLevel::UpdateResidentAttacks("))
    guard = update[:update.index("npc.attack.Advance(")]
    assert "npc.job==Profession::Child" in guard
    assert "npc.attack.active&&IsChildActor(npc.attackTarget)" in guard
    assert "npc.attack.active=false;continue;" in guard
    resolve = compact(function(text, "void FirstLevel::ResolveResidentAttack("))
    guard = resolve[:resolve.index("Actor*target=")]
    assert "npc.job==Profession::Child||IsChildActor(npc.attackTarget)" in guard
    assert "return;" in guard
    assert resolve.index("victim.job==Profession::Child") < resolve.index("victim.health=")
    player = compact(function(text, "void FirstLevel::AttackResident("))
    assert player.index("npc.job==Profession::Child") < player.index("npc.health=")
    assert text.count("victim.job != Profession::Child") >= 2
    classify = compact(function(text, "bool FirstLevel::IsChildActor("))
    assert "resident.GetId()==id" in classify and "resident.job==Profession::Child" in classify
    assert "npc.job!=Profession::Child&&npc.attack.active?npc.attack.Phase():-1" in compact(
        source("FirstLevelWorldSet.cpp"))
    assert "npc.job==Profession::Child?-1:npc.attack.Phase()" in compact(text)


def main():
    manifest = json.loads((ROOT / MANIFEST).read_text(encoding="utf-8"))
    previous = json.loads((ROOT / "Resources/Game/WorldSet_v012/world_set_manifest_v012.json")
                          .read_text(encoding="utf-8"))
    resources = manifest["resources"]
    changed = {"npc_saha": ("hum_attack_bow", 31590),
               "npc_danwoo": ("hum_attack_bow", 31910),
               "npc_rak": ("hum_attack_dagger", 31296)}
    assert manifest["version"] == "world_set_v013"
    assert set(resources) == set(previous["resources"])
    report = {}
    for key, resource in resources.items():
        if key not in changed:
            assert resource == previous["resources"][key], key
            if key.startswith("npc_"):
                assert resource["clip_map"]["attack"]["clip"] == "hum_attack_sword"
            continue
        clip, triangles = changed[key]
        assert resource["clip_map"]["attack"]["clip"] == clip
        assert resource["triangles"] == triangles and resource["primitives"] == 12
        data = (ROOT / resource["glb"]).read_bytes()
        size = struct.unpack_from("<I", data, 12)[0]
        glb = json.loads(data[20:20 + size])
        assert glb["skins"] and all(len(skin["joints"]) == 49 for skin in glb["skins"])
        assert len(glb["animations"]) == 9
        names = {animation["name"] for animation in glb["animations"]}
        assert names == {entry["name"] for entry in resource["clips"]}
        for mapping in resource["clip_map"].values():
            assert (mapping if isinstance(mapping, str) else mapping["clip"]) in names
        parents = {}
        for index, node in enumerate(glb["nodes"]):
            for child in node.get("children", []):
                parents[child] = index
        nodes = {}
        for role in ("hand", "worn"):
            matches = [i for i, node in enumerate(glb["nodes"])
                       if node.get("name") == resource["weapon_nodes"][role]]
            assert len(matches) == 1
            nodes[role] = matches[0]
        assert nodes["hand"] != nodes["worn"]
        primitives = [(i, primitive) for i, node in enumerate(glb["nodes"]) if "mesh" in node
                      for primitive in glb["meshes"][node["mesh"]]["primitives"]]

        def allowed(node, hidden):
            while node >= 0:
                if node == hidden:
                    return False
                node = parents.get(node, -1)
            return True

        modes = {}
        for mode, hidden_role in (("rest", "hand"), ("attack", "worn")):
            visible = [(node, primitive) for node, primitive in primitives
                       if allowed(node, nodes[hidden_role])]
            other_role = "worn" if hidden_role == "hand" else "hand"
            assert not any(node == nodes[hidden_role] for node, _ in visible)
            assert any(node == nodes[other_role] for node, _ in visible)
            assert len(visible) == 11
            modes[mode] = {"primitives": len(visible), "triangles": sum(
                glb["accessors"][primitive["indices"]]["count"] // 3 for _, primitive in visible)}
        report[key] = modes

    combat_guards()
    render = source("SkinnedRenderer.cpp")
    draw = function(render, "void MeshRenderer::Draw(")
    assert draw.index("visibility->Allows(asset, p.node)") < draw.index("glDrawElements(")
    dispatch = function(render, "void DrawMeshes(")
    assert dispatch.count("item.visibility);") == 2
    assert "item.visibility->Allows(*item.asset, primitive.node)" in dispatch
    assert "current = asset.nodes[current].parent" in source("SkinnedRenderer.h")
    npc = source("WorldSetAnimation.cpp")
    assert 'r.config.At("weapon_nodes").At(role).String()' in npc
    assert '"NPC_SAHA"' not in function(npc, "void WorldSet::UpdateNpcInstance(")
    assert "s.weaponAttack = !idleOnly && health > 0 && attackPhase >= 0" in npc
    assert "&npcAsset.attackingVisibility" in npc and "&npcAsset.restingVisibility" in npc
    assert "float t = next == 3" in npc and "? attackPhase" in npc
    with contextlib.redirect_stdout(io.StringIO()):
        runpy.run_path(str(ROOT / "docs/coding-requests/check_code002.py"),
                       init_globals={"MANIFEST_RELATIVE": MANIFEST})
    print(json.dumps({"result": "passed", "unchanged_resources": len(resources) - len(changed),
                      "visible_weapon_modes": report, "child_source_guards": "passed",
                      "not_run": ["C++ build", "game", "visual QA", "GPU performance"]}, indent=2))


if __name__ == "__main__":
    main()
