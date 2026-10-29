"""Independent spacing/terrain fixtures and source contracts; no C++ build or game."""

import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def overlaps(a, b):
    x, z = a[0] - b[0], a[1] - b[1]
    return abs(x - z) / math.sqrt(2) < 1.5 and abs(x + z) / math.sqrt(2) < 2


def tie(seed, identity, x, z):
    value = seed ^ 2166136261
    for byte in identity.encode():
        value = ((value ^ byte) * 16777619) & 0xffffffff
    value = ((value ^ x) * 16777619) & 0xffffffff
    return ((value ^ z) * 16777619) & 0xffffffff


def spacing_fixture(seed):
    placed = []
    moved = 0
    for village, centre in enumerate(((8.5, 18.5), (152.5, 18.5), (296.5, 18.5),
                                      (152.5, 162.5), (296.5, 162.5))):
        anchors = [centre] + [(centre[0] - 6 + i % 5 * 3, centre[1] - 8 + i // 5 * 4)
                              for i in range(19)]
        anchors[2] = anchors[0]  # Force a duplicate general resident beside a protected story anchor.
        for index, anchor in enumerate(anchors):
            chosen = anchor
            if any(overlaps(chosen, other) for other in placed):
                candidates = []
                for z in range(int(centre[1]) - 14, int(centre[1]) + 15):
                    for x in range(max(1, int(centre[0]) - 14), int(centre[0]) + 15):
                        point = x + .5, z + .5
                        if math.dist(point, centre) > 14 or (abs(point[0] - centre[0]) <= 3 and
                                                           abs(point[1] - centre[1]) <= 3):
                            continue
                        if any(overlaps(point, other) for other in placed):
                            continue
                        candidates.append((math.dist(point, anchor) ** 2,
                                           tie(seed, f"NPC_{village}_{index}", x, z), point))
                assert candidates
                chosen = min(candidates)[2]
                moved += 1
            placed.append(chosen)
        assert placed[village * 20] == centre
    assert not any(overlaps(a, b) for i, a in enumerate(placed) for b in placed[i + 1:])
    return placed, moved


def main():
    for seed in (0, 1, 12345, 12346, 0xffffffff):
        points, moved = spacing_fixture(seed)
        assert len(points) == 100 and moved >= 5
        assert (points, moved) == spacing_fixture(seed)
    source = (ROOT / "SimpleGame/FirstLevelWorldSet.cpp").read_text(encoding="utf-8")
    assert source.index("npc.SetPosition(entrance)") < source.index("ResolveNpcSpacing();")
    assert "item.story && score > 4.0001f" in source
    assert "map.At(x, y) != Ground::Grass" in source and "map.ProtectedRoad(x, y)" in source
    assert "npc_spacing_moved" in source and "overlap_pairs" in source
    assert "WorldSet::NamedNpc(npc.storyId)" in source and "keeper.GetPosition()" in source
    assert "map.FindPath(VillageDefinitions()[npc.homeVillage].centre, npc.home)" in source
    print(json.dumps({"result": "passed", "spacing_fixture": "5 seeds, 100 people, no remaining pairs",
                      "not_run": ["C++ build", "actual generated-map placement", "game", "visual QA"]}))


if __name__ == "__main__":
    main()
