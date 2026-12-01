"""HUD v001: player status frame, health and experience bars, action bar slots and the minimap frame.

  python tools/ui/make_hud_ui.py

Same look as the inventory, title and dialogue screens (navy leather, bronze rims, gold studs, cyan
accents); colours and the leather helper come from make_title_ui. Output: Resources/UI/Hud_v001.
The game draws them in FirstLevel.cpp (status frame, minimap) and FirstLevelUI.cpp (action bar).
"""

import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import make_title_ui as title
from make_title_ui import BRONZE, BRONZE_D, CYAN, CYAN_L, GOLD_T, WARM, glow, leather, rounded_mask

OUT = os.path.join(title.ROOT, "Resources", "UI", "Hud_v001")
SS = 4


def save(img, name):
    path = os.path.join(OUT, name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.save(path)
    return img


def plate(w, h, seed, corner_studs=True, alpha=236, rim=BRONZE):
    """Leather plate with a double bronze rim (used as a 9-slice)."""
    img = leather(w, h, (24, 32, 44), (12, 17, 25), seed=seed)
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, w - 1, h - 1], outline=(6, 9, 13), width=2)
    d.rectangle([2, 2, w - 3, h - 3], outline=BRONZE_D, width=3)
    d.rectangle([5, 5, w - 6, h - 6], outline=rim, width=1)
    if corner_studs:
        for cx, cy in ((10, 10), (w - 11, 10), (10, h - 11), (w - 11, h - 11)):
            d.ellipse([cx - 5, cy - 5, cx + 5, cy + 5], fill=BRONZE_D, outline=BRONZE, width=1)
            d.polygon([(cx, cy - 2), (cx + 2, cy), (cx, cy + 2), (cx - 2, cy)], fill=CYAN_L)
    img.putalpha(Image.new("L", (w, h), alpha))
    return img


def status_frame():
    return plate(192, 96, 51)  # 9-slice corner 24


def actionbar_frame():
    img = plate(192, 96, 53)  # 9-slice corner 26
    d = ImageDraw.Draw(img)
    d.line([14, 9, 178, 9], fill=GOLD_T + (90,), width=1)
    return img


def minimap_frame(size=224):
    """Map frame (9-slice corner 40): rim, a title band and a dark inner bezel for the map."""
    img = plate(size, size, 55)
    d = ImageDraw.Draw(img)
    d.rectangle([8, 8, size - 9, 30], fill=(70, 50, 30, 255))
    d.line([10, 10, size - 11, 10], fill=(170, 124, 72, 255), width=1)
    d.line([10, 30, size - 11, 30], fill=BRONZE + (255,), width=1)
    d.rectangle([12, 34, size - 13, size - 13], fill=(8, 12, 17, 255), outline=BRONZE_D, width=2)
    d.rectangle([14, 36, size - 15, size - 15], outline=(40, 52, 60, 255), width=1)
    return img


def portrait_ring(s=100):
    big = s * SS
    img = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    c = big / 2
    hole = c - SS * 12
    ring = Image.new("L", (big, big), 0)
    rd = ImageDraw.Draw(ring)
    rd.ellipse([SS, SS, big - SS, big - SS], fill=255)
    rd.ellipse([c - hole, c - hole, c + hole, c + hole], fill=0)
    layer = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    ld = ImageDraw.Draw(layer)
    ld.ellipse([SS, SS, big - SS, big - SS], fill=(8, 11, 15, 255))
    ld.ellipse([SS * 4, SS * 4, big - SS * 4, big - SS * 4], fill=BRONZE_D + (255,))
    ld.ellipse([SS * 7, SS * 7, big - SS * 7, big - SS * 7], fill=BRONZE + (255,))
    ld.ellipse([SS * 9, SS * 9, big - SS * 9, big - SS * 9], fill=(150, 112, 64, 255))
    ld.ellipse([c - hole - SS * 2, c - hole - SS * 2, c + hole + SS * 2, c + hole + SS * 2], fill=(8, 11, 15, 255))
    for k in range(12):
        a = k * math.pi / 6
        x, y = c + math.cos(a) * (c - SS * 7.5), c + math.sin(a) * (c - SS * 7.5)
        r = SS * (2.2 if k % 3 == 0 else 1.4)
        ld.ellipse([x - r, y - r, x + r, y + r], fill=(GOLD_T if k % 3 == 0 else (120, 92, 56)) + (255,))
    for k in (0, 1, 2, 3):  # small cyan gems at the cardinal points
        a = k * math.pi / 2 - math.pi / 2
        x, y = c + math.cos(a) * (c - SS * 7.5), c + math.sin(a) * (c - SS * 7.5)
        ld.polygon([(x, y - SS * 3), (x + SS * 3, y), (x, y + SS * 3), (x - SS * 3, y)], fill=CYAN_L + (255,))
    img.paste(layer, (0, 0), ring)
    return img.resize((s, s), Image.LANCZOS)


def level_badge(s=40):
    big = s * SS
    img = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    c = big / 2
    pts = [(c + math.cos(a) * c * 0.96, c + math.sin(a) * c * 0.96) for a in
           [k * math.pi / 4 + math.pi / 8 for k in range(8)]]
    d.polygon(pts, fill=(8, 11, 15, 255))
    pts = [(c + math.cos(a) * c * 0.82, c + math.sin(a) * c * 0.82) for a in
           [k * math.pi / 4 + math.pi / 8 for k in range(8)]]
    d.polygon(pts, fill=BRONZE + (255,))
    d.ellipse([c * 0.36, c * 0.36, big - c * 0.36, big - c * 0.36], fill=(22, 30, 38, 255),
              outline=GOLD_T + (255,), width=SS)
    return img.resize((s, s), Image.LANCZOS)


def bar_trough(w=128, h=24):
    """Empty bar (9-slice corner 8): dark groove inside a thin bronze rim."""
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([0, 0, w - 1, h - 1], radius=6, fill=(6, 9, 13, 255))
    d.rounded_rectangle([1, 1, w - 2, h - 2], radius=5, outline=BRONZE_D, width=2)
    d.rounded_rectangle([3, 3, w - 4, h - 4], radius=4, fill=(22, 28, 30, 255))
    d.line([5, h - 6, w - 6, h - 6], fill=(34, 42, 44, 255), width=1)
    return img


def bar_fill(top, bottom, w=128, h=20):
    """Bar fill (stretched): vertical gradient, a gloss band and a darker lower edge."""
    y = np.linspace(0, 1, h)[:, None, None]
    rgb = np.array(top, np.float32) * (1 - y) + np.array(bottom, np.float32) * y
    rgb = np.repeat(rgb, w, axis=1)
    gloss = np.exp(-((np.linspace(0, 1, h) - 0.22) / 0.13) ** 2)[:, None, None] * 60
    rgb = rgb + gloss
    rgb[-3:] *= 0.72
    img = Image.fromarray(np.uint8(np.clip(rgb, 0, 255))).convert("RGBA")
    img.putalpha(rounded_mask(w, h, 3))
    return img


def slot(state, s=64):
    """Action slot (9-slice corner 12): recessed square, bronze rim, gold glint on hover."""
    pal = {
        "normal": ((30, 42, 54), (12, 18, 26), BRONZE_D, BRONZE),
        "hover": ((44, 56, 64), (18, 26, 34), BRONZE, GOLD_T),
        "pressed": ((10, 15, 22), (20, 28, 38), BRONZE_D, (130, 100, 60)),
        "active": ((26, 48, 56), (12, 26, 32), (80, 150, 162), CYAN_L),
    }[state]
    img = leather(s, s, pal[0], pal[1], seed=57)
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, s - 1, s - 1], outline=(6, 9, 13), width=2)
    d.rectangle([2, 2, s - 3, s - 3], outline=pal[2], width=2)
    d.line([4, 4, s - 5, 4], fill=pal[3] + (200,), width=1)
    d.line([4, 4, 4, s - 5], fill=pal[3] + (140,), width=1)
    d.line([5, s - 5, s - 5, s - 5], fill=(6, 9, 13, 200), width=1)
    if state in ("hover", "active"):
        gl = Image.new("RGBA", (s, s), (0, 0, 0, 0))
        c = WARM if state == "hover" else CYAN
        ImageDraw.Draw(gl).rectangle([5, 5, s - 6, s - 6], outline=c + (110,), width=4)
        img = Image.alpha_composite(img, gl.filter(ImageFilter.GaussianBlur(4)))
    return img


def key_tag(w=32, h=18):
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([0, 0, w - 1, h - 1], radius=4, fill=(10, 14, 20, 236), outline=BRONZE_D, width=1)
    d.line([3, 2, w - 4, 2], fill=(120, 96, 62, 200), width=1)
    return img


def map_icon(kind, s=16):
    big = s * SS
    img = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    u = big / 16.0
    edge = (8, 11, 15, 255)
    if kind == "village":  # little house
        d.polygon([(8 * u, 1 * u), (15 * u, 7 * u), (1 * u, 7 * u)], fill=edge)
        d.rectangle([3 * u, 6 * u, 13 * u, 15 * u], fill=edge)
        d.polygon([(8 * u, 2.6 * u), (13.2 * u, 7 * u), (2.8 * u, 7 * u)], fill=(214, 120, 84, 255))
        d.rectangle([4.2 * u, 7 * u, 11.8 * u, 13.8 * u], fill=GOLD_T + (255,))
        d.rectangle([7 * u, 10 * u, 9 * u, 13.8 * u], fill=(110, 76, 44, 255))
    elif kind == "camp":  # tent
        d.polygon([(8 * u, 1.5 * u), (15.5 * u, 14.5 * u), (0.5 * u, 14.5 * u)], fill=edge)
        d.polygon([(8 * u, 3.5 * u), (13.6 * u, 13.4 * u), (2.4 * u, 13.4 * u)], fill=(150, 214, 196, 255))
        d.polygon([(8 * u, 7 * u), (10 * u, 13.4 * u), (6 * u, 13.4 * u)], fill=(40, 70, 70, 255))
    elif kind == "player":  # arrow pointing right (+x); the game rotates it to the facing
        d.polygon([(15 * u, 8 * u), (2 * u, 1.5 * u), (5 * u, 8 * u), (2 * u, 14.5 * u)], fill=edge)
        d.polygon([(13 * u, 8 * u), (3.6 * u, 3.4 * u), (6 * u, 8 * u), (3.6 * u, 12.6 * u)],
                  fill=(255, 255, 255, 255))
        d.polygon([(13 * u, 8 * u), (3.6 * u, 3.4 * u), (6 * u, 8 * u)], fill=CYAN_L + (255,))
    elif kind == "quest":  # gold diamond
        d.polygon([(8 * u, 0.5 * u), (15.5 * u, 8 * u), (8 * u, 15.5 * u), (0.5 * u, 8 * u)], fill=edge)
        d.polygon([(8 * u, 2.5 * u), (13.5 * u, 8 * u), (8 * u, 13.5 * u), (2.5 * u, 8 * u)], fill=GOLD_T + (255,))
        d.polygon([(8 * u, 2.5 * u), (13.5 * u, 8 * u), (8 * u, 8 * u)], fill=(255, 244, 210, 255))
    else:  # turnin: cyan diamond
        d.polygon([(8 * u, 0.5 * u), (15.5 * u, 8 * u), (8 * u, 15.5 * u), (0.5 * u, 8 * u)], fill=edge)
        d.polygon([(8 * u, 2.5 * u), (13.5 * u, 8 * u), (8 * u, 13.5 * u), (2.5 * u, 8 * u)], fill=CYAN + (255,))
        d.polygon([(8 * u, 2.5 * u), (13.5 * u, 8 * u), (8 * u, 8 * u)], fill=CYAN_L + (255,))
    return img.resize((s, s), Image.LANCZOS)


def main():
    os.makedirs(OUT, exist_ok=True)
    save(status_frame(), "status_frame_v001.png")
    save(actionbar_frame(), "actionbar_frame_v001.png")
    save(minimap_frame(), "minimap_frame_v001.png")
    save(portrait_ring(), "portrait_ring_v001.png")
    save(level_badge(), "level_badge_v001.png")
    save(bar_trough(), "bar_trough_v001.png")
    save(bar_fill((96, 196, 104), (32, 104, 48)), "bar_health_v001.png")
    save(bar_fill((232, 118, 84), (128, 44, 36)), "bar_health_low_v001.png")
    save(bar_fill((120, 160, 222), (48, 76, 136)), "bar_exp_v001.png")
    for state in ("normal", "hover", "pressed", "active"):
        save(slot(state), "slot_%s_v001.png" % state)
    save(key_tag(), "key_tag_v001.png")
    for kind in ("village", "camp", "player", "quest", "turnin"):
        save(map_icon(kind), "Map/map_%s_v001.png" % kind)
    print("wrote", OUT)


if __name__ == "__main__":
    main()
