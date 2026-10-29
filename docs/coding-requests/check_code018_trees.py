"""Independent thinning/connectivity fixture, not C++ map generation or game execution."""

from collections import deque
import json
from pathlib import Path
import runpy

ROOT = Path(__file__).resolve().parents[2]
layout = runpy.run_path(str(ROOT / "docs/coding-requests/check_code018_layout.py"))
W, H = layout["W"], layout["H"]
water, road = layout["water"], layout["road"]


def keep(seed, x, y):
    value = (seed ^ x * 73856093 ^ y * 19349663) & 0xffffffff
    value = ((value ^ value >> 16) * 0x7feb352d) & 0xffffffff
    value = ((value ^ value >> 15) * 0x846ca68b) & 0xffffffff
    return (value ^ value >> 16) % 3 == 0


def fixture(seed):
    # Separated field obstacles keep baseline land connected; a sealed tree pocket tests restoration.
    cells = {}
    for y in range(H):
        for x in range(W):
            boundary = x in (0, W - 1) or y in (0, H - 1)
            cells[x, y] = ("water" if water(x, y) else "tree" if boundary else "grass" if road(x, y)
                           else "rock" if x % 5 == 2 and y % 5 == 2
                           else "tree" if x % 3 == 1 and y % 3 == 1 else "grass")
    pocket = next((x, 100) for x in range(50, 80) if not keep(seed, x, 100))
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            cells[pocket[0] + dx, pocket[1] + dy] = "tree" if dx == dy == 0 else "rock"
    original = cells.copy()

    def flood(seen, queue):
        while queue:
            x, y = queue.popleft()
            for p in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                if p not in seen and cells.get(p) == "grass":
                    seen.add(p)
                    queue.append(p)
        return seen

    reached = flood({(8, 18)}, deque([(8, 18)]))
    assert len(reached) == sum(tile == "grass" for tile in cells.values())
    trees = [p for p, tile in cells.items() if tile == "tree" and
             0 < p[0] < W - 1 and 0 < p[1] < H - 1]
    removed = [p for p in trees if not keep(seed, *p)]
    for p in removed:
        cells[p] = "grass"
    queue = deque()
    for x, y in removed:
        p = (x, y)
        if any(q in reached for q in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1))):
            reached.add(p)
            queue.append(p)
    flood(reached, queue)
    isolated = 0
    for p in removed:
        if p not in reached:
            cells[p] = "tree"
            isolated += 1
    assert isolated >= 1 and cells[pocket] == "tree"
    assert len(reached) == sum(tile == "grass" for tile in cells.values())
    assert all(cells[p] == tile for p, tile in original.items() if tile in ("rock", "water") or
               p[0] in (0, W - 1) or p[1] in (0, H - 1))
    after = sum(cells[p] == "tree" for p in trees)
    assert .30 < after / len(trees) < .36
    return {"seed": seed, "before": len(trees), "after": after, "isolated_kept": isolated}


def main():
    reports = []
    for seed in (0, 1, 12345, 12346, 0xffffffff):
        result = fixture(seed)
        assert result == fixture(seed)
        reports.append(result)
    source = (ROOT / "SimpleGame/LevelMap.cpp").read_text(encoding="utf-8")
    thinning = source[source.index("// Thin only interior trees"):source.index("reachableCount = walkableCount = 0")]
    assert "random()" not in thinning and "Carve(" not in thinning
    assert "cells[at] != Ground::Tree" in thinning and "hash % 3 != 0" in thinning
    assert "cells[at] = Ground::Tree" in thinning and "isolatedKept" in thinning
    assert '"field_tree_tiles' in thinning.replace('\\"', '"')
    assert "y = 1; y < Height - 1" in thinning and "x = 1; x < Width - 1" in thinning
    first = (ROOT / "SimpleGame/FirstLevel.cpp").read_text(encoding="utf-8")
    assert first.index("map.Generate(") < first.index("CreateActors();")
    assert "tile == Ground::Tree || tile == Ground::Rock" in first and "scenery.emplace_back(position, tile)" in first
    world = (ROOT / "SimpleGame/WorldSet.cpp").read_text(encoding="utf-8")
    assert "for (const Actor* actor : scenery)" in world
    assert "Distance(position, {152.5f, 18.5f}) <= 14" in world
    print(json.dumps({"result": "passed", "scope": "independent thinning fixture, NOT generated game map",
                      "fixtures": reports, "preserved": ["rock tiles", "boundary", "water", "connected land"],
                      "not_run": ["C++ build", "game", "actual seed counts", "visual QA", "performance"]}))


if __name__ == "__main__":
    main()
