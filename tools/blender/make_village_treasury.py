"""Village tax treasury (마을 금고).

Run headless (builds, exports and previews):
  blender -b --factory-startup --python tools/blender/make_village_treasury.py -- <out_dir>

  treasury   an iron-banded strongbox on a stone plinth under a small tiled roof, with a gold lock,
             a coin slot, coins spilled on the step and a tax ledger plate

Shares the build, export and preview steps of make_travel_props. Static mesh, front +Y, origin on the
ground at the footprint centre.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_travel_props as mtp  # noqa: E402
from make_village_buildings import box, cyl, gable  # noqa: E402


def treasury():
    gold = mtp.flat("gold", "#e0b04a", 0.32, 0.85)
    box("stone", (2.1, 1.6, 0.18), (0, 0, 0.09))  # stepped plinth
    box("stone", (1.8, 1.3, 0.2), (0, -0.05, 0.28))
    # Strongbox: plank body, iron bands, a rounded lid of stacked slabs.
    base = 0.38
    box("planks", (1.3, 0.84, 0.72), (0, 0, base + 0.36))
    for i, (w, d) in enumerate(((1.36, 0.9), (1.34, 0.78), (1.32, 0.56))):
        box("planks", (w, d, 0.11), (0, 0, base + 0.78 + i * 0.1))
    for x in (-0.52, 0.0, 0.52):
        box("iron_band", (0.11, 0.9, 0.74), (x, 0, base + 0.37))
        for i, d in enumerate((0.96, 0.84, 0.62)):
            box("iron_band", (0.12, d, 0.115), (x, 0, base + 0.78 + i * 0.1))
    box("iron_band", (1.36, 0.9, 0.07), (0, 0, base + 0.04))
    box("iron_band", (1.36, 0.9, 0.07), (0, 0, base + 0.69))
    box(gold, (0.3, 0.06, 0.34), (0, 0.47, base + 0.62))  # lock plate with a keyhole
    cyl("dark", 0.045, (0, 0.49, base + 0.64), (0, 0.515, base + 0.64), 10)
    box("dark", (0.035, 0.03, 0.12), (0, 0.5, base + 0.57))
    box("dark", (0.34, 0.1, 0.02), (0, 0, base + 1.04))  # coin slot
    for x in (-0.6, 0.6):  # gold corner studs
        for z in (0.16, 0.56):
            box(gold, (0.07, 0.05, 0.07), (x, 0.435, base + z))
    # Shelter: four posts and a tiled roof, so the treasury is easy to find from afar.
    for x in (-0.92, 0.92):
        for y in (-0.6, 0.6):
            cyl("planks", 0.065, (x, y, 0.1), (x, y, 2.12), 8)
        box("planks", (0.1, 1.3, 0.1), (x, 0, 2.08))
    for y in (-0.6, 0.6):
        box("planks", (1.95, 0.1, 0.1), (0, y, 2.08))
    gable("tile_red", 2.1, 1.45, 2.12, 0.55, ridge="x", over=0.14, thick=0.07)
    # Hanging sign with a big coin.
    box("planks", (0.74, 0.05, 0.4), (0, 0.66, 1.86))
    cyl(gold, 0.15, (0, 0.685, 1.86), (0, 0.72, 1.86), 16)
    box("dark", (0.07, 0.02, 0.07), (0, 0.725, 1.86), rot=(0, 0.785, 0))
    # Coins on the step.
    for i, (x, y, n) in enumerate(((0.55, 0.52, 4), (0.72, 0.44, 2), (-0.62, 0.5, 3), (0.4, 0.56, 1))):
        for k in range(n):
            cyl(gold, 0.07, (x + 0.008 * (k % 2), y, base + k * 0.028), (x, y, base + 0.024 + k * 0.028), 12)


if __name__ == "__main__":
    mtp.PREFIX = "village"
    mtp.PROPS = {"treasury": (treasury, "village tax treasury strongbox under a small roof")}
    mtp.main()
