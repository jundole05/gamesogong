"""16x16 pixel map icons for the outer-region landmarks (same style as Hud_v001/Map).

  python tools/ui/make_landmark_map_icons.py
writes Resources/UI/Hud_v001/Map/map_landmark_<fortress|seraph|marsh|ember>_v001.png
map_chest_v001.png (an unopened reward chest) and map_waystone[_off]_v001.png (active / not yet active)
map_treasury_v001.png (a village tax treasury) and map_boss_v001.png (the field boss)
"""

import os

from PIL import Image

OUT = os.path.join(os.path.dirname(__file__), "..", "..", "Resources", "UI", "Hud_v001", "Map")
PALETTE = {
    ".": None,
    "k": (24, 20, 18, 255),  # outline
    "s": (168, 164, 150, 255),  # stone
    "S": (210, 206, 190, 255),  # stone light
    "d": (60, 56, 52, 255),  # dark opening
    "r": (196, 84, 60, 255),  # banner
    "c": (98, 228, 255, 255),  # crystal
    "C": (214, 250, 255, 255),  # crystal light
    "h": (226, 220, 204, 255),  # hull
    "b": (110, 90, 70, 255),  # bark
    "w": (52, 96, 98, 255),  # water
    "W": (92, 146, 146, 255),  # water light
    "e": (255, 122, 42, 255),  # ember
    "E": (255, 214, 120, 255),  # ember light
    "g": (96, 92, 88, 255),  # rock
    "o": (170, 112, 60, 255),  # chest wood
    "O": (206, 148, 86, 255),  # chest wood light
    "y": (240, 196, 76, 255),  # brass
    "i": (58, 60, 66, 255),  # iron band
}
CHEST = [
    "................",
    "................",
    "................",
    "...kkkkkkkkkk...",
    "..kOOiOOOOiOOk..",
    "..kOOiOOOOiOOk..",
    "..kooiooooiook..",
    "..kkkkkyykkkkk..",
    "..kOOiOyyOiOOk..",
    "..kooiooooiook..",
    "..kooiooooiook..",
    "..kooiooooiook..",
    "..kkkkkkkkkkkk..",
    "................",
    "................",
    "................",
]
WAYSTONE = [
    "................",
    ".......kk.......",
    "......kCck......",
    "......kcck......",
    ".......kk.......",
    "......kSSk......",
    "......kScSk.....",
    "......kSSSk.....",
    ".....kSdSSk.....",
    ".....kSSSSk.....",
    ".....kSdSSk.....",
    "....kSSSSSSk....",
    "...kssssssssk...",
    "..kssssssssssk..",
    "..kkkkkkkkkkkk..",
    "................",
]
TREASURY = [
    "................",
    "................",
    ".......kk.......",
    ".....kkrrkk.....",
    "...kkrrrrrrkk...",
    "..krrrrrrrrrrk..",
    "..kkkkkkkkkkkk..",
    "...k.kyyyyk.k...",
    "...kkyyddyykk...",
    "...kkydyyyykk...",
    "...kkyyddyykk...",
    "...kkyyyydykk...",
    "...kkyyddyykk...",
    "...k.kyyyyk.k...",
    "..kkkkkkkkkkkk..",
    "................",
]
BOSS = [
    "................",
    ".k............k.",
    ".kk..........kk.",
    ".khk........khk.",
    ".khhkkkkkkkkhhk.",
    "..khhhhhhhhhhk..",
    "..khhhhhhhhhhk..",
    "..khrrhhhhrrhk..",
    "..khrdrhhrdrhk..",
    "..khhrrhhrrhhk..",
    "...khhhkkhhhk...",
    "....khhhhhhk....",
    "....khkhhkhk....",
    "....khkhhkhk....",
    ".....kkkkkk.....",
    "................",
]
ICONS = {
    "fortress": [
        "................",
        "....k.kk.k......",
        "....kSkkSk.kkk..",
        "....kSSSSk.krrk.",
        "....kSdSSkkkrk..",
        "....kSSSSk.kk...",
        "....kSSdSk.k....",
        "....kSSSSk.k....",
        ".kk.kSSSSk.kk...",
        "kSSkkSdSSkkSSk..",
        "kSSSSSSSSSSSSk..",
        "kssssssssssssk..",
        "kssssddsssssk...",
        "kssssddssssssk..",
        "kkkkkkkkkkkkkk..",
        "................",
    ],
    "seraph": [
        "................",
        "......k.........",
        ".....kCk...k....",
        ".....kck..kCk...",
        "..k..kck..kck...",
        ".kCk.kckkkkck...",
        ".kck.kkhhhkkk...",
        ".kckkkhhhhhk....",
        "..kkkhhhhhk.k...",
        "...khhhhhkkCk...",
        "..khhhhhk.kck...",
        ".kkhhhhk..kck...",
        "kgggkkkggkkckk..",
        "kggggggggggggk..",
        ".kkkkkkkkkkkk...",
        "................",
    ],
    "marsh": [
        "................",
        "..k.....k.......",
        "..kbk..kbk..k...",
        "...kbkkbk..kbk..",
        "....kbbk..kbk...",
        ".....kbk.kbk....",
        ".....kbkkbk.....",
        ".....kbbbk......",
        ".....kbbk.......",
        ".....kbbk.......",
        "..kkkkbbkkkkk...",
        ".kwWwwbbwwWwwk..",
        "kwwwWwwwwwwWwwk.",
        "kwWwwwwwWwwwwwk.",
        ".kkkkkkkkkkkkk..",
        "................",
    ],
    "ember": [
        "................",
        "......kk........",
        ".....kggk.......",
        "....kgggkk......",
        "...kggggggk.....",
        "...kgegggggk....",
        "..kgggegggggk...",
        "..kggggggeggk...",
        ".kgggkkkkgggk...",
        ".kggkddddkgggk..",
        "kgggkdEedkggggk.",
        "kgggkdeEdkggggk.",
        "kggkeEeEekgggk..",
        ".kkkkkkkkkkkkk..",
        "................",
        "................",
    ],
}


def main():
    os.makedirs(OUT, exist_ok=True)
    ICONS["chest"] = CHEST
    ICONS["waystone"] = WAYSTONE
    ICONS["treasury"] = TREASURY
    ICONS["boss"] = BOSS
    ICONS["waystone_off"] = [row.replace("C", "S").replace("c", "s") for row in WAYSTONE]
    for name, rows in ICONS.items():
        assert len(rows) == 16 and all(len(r) == 16 for r in rows), name
        image = Image.new("RGBA", (16, 16), (0, 0, 0, 0))
        for y, row in enumerate(rows):
            for x, ch in enumerate(row):
                if PALETTE[ch]:
                    image.putpixel((x, y), PALETTE[ch])
        plain = name in ("chest", "waystone", "waystone_off", "treasury", "boss")
        file = "map_" + name + "_v001.png" if plain else "map_landmark_" + name + "_v001.png"
        image.save(os.path.join(OUT, file))
        print("ICON", name)


if __name__ == "__main__":
    main()
