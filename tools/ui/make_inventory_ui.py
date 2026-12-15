"""Inventory UI art and a full-screen mockup for the 1280x720 game canvas.

Run with the project's Python (Pillow, numpy):
  python tools/ui/make_inventory_ui.py

Reads the item icons from Resources/UI/Items_v001/Icons and writes to
Resources/UI/Inventory_v001:
  Frames/panel_frame.png      9-slice main panel (corner 40 px): dark blue-black
                              leather with a bronze double border and corner studs
  Frames/tooltip_frame.png    9-slice tooltip (corner 20 px)
  Frames/header_ribbon.png    title ribbon
  Frames/slot_t0..t5.png      item slots 96 px: empty, common, fine, rare, heroic, legendary
                              (tier colour rim, inner glow from fine up)
  Frames/slot_hover.png       hover / drop-target overlay
  Frames/slot_weapon_empty.png, slot_armor_empty.png  faded silhouettes
  Icons/stat_*.png            48 px stat icons: attack, defense, health, agility,
                              strength, interval
  Atlas/items_atlas_v001.png  all item icons (128 px cells) + items_atlas_v001.json
  inventory_mockup_v001.png   the redesigned screen with a tooltip open
  inventory_layout_v001.json  rectangles of every element in canvas pixels
"""

import json
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
ICONS = os.path.join(ROOT, "Resources", "UI", "Items_v001", "Icons")
ICONS_V2 = os.path.join(ROOT, "Resources", "UI", "Items_v002", "Icons")  # equipment; wins over v001
OUT = os.path.join(ROOT, "Resources", "UI", "Inventory_v001")
FONT = "C:/Windows/Fonts/malgun.ttf"
FONT_B = "C:/Windows/Fonts/malgunbd.ttf"
TIER = {0: (72, 90, 101), 1: (181, 184, 173), 2: (101, 191, 130), 3: (103, 159, 231), 4: (180, 123, 226), 5: (242, 145, 58)}
BRONZE, BRONZE_D, GOLD_T = (176, 138, 82), (96, 72, 44), (241, 211, 156)
INK = (10, 16, 24)


def font(size, bold=False):
    return ImageFont.truetype(FONT_B if bold else FONT, size)


def noise(w, h, seed, scale=6, amount=10):
    rng = np.random.default_rng(seed)
    small = rng.normal(0, 1, (h // scale + 2, w // scale + 2))
    img = Image.fromarray(np.uint8(np.clip(128 + small * amount, 0, 255))).resize((w, h), Image.BICUBIC)
    return np.asarray(img, dtype=np.float32) - 128


def leather(w, h, top=(28, 36, 48), bottom=(14, 19, 27), seed=1):
    y = np.linspace(0, 1, h)[:, None, None]
    base = np.array(top, np.float32) * (1 - y) + np.array(bottom, np.float32) * y
    base = np.repeat(base, w, axis=1)
    base += noise(w, h, seed)[..., None] * 0.6
    base += noise(w, h, seed + 1, 2, 6)[..., None] * 0.4
    return Image.fromarray(np.uint8(np.clip(base, 0, 255))).convert("RGBA")


def panel(w, h, corner=40, seed=1):
    img = leather(w, h, seed=seed)
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, w - 1, h - 1], outline=BRONZE_D, width=6)
    d.rectangle([4, 4, w - 5, h - 5], outline=BRONZE, width=2)
    d.rectangle([12, 12, w - 13, h - 13], outline=(70, 56, 36), width=1)
    for cx, cy in ((14, 14), (w - 15, 14), (14, h - 15), (w - 15, h - 15)):
        d.ellipse([cx - 9, cy - 9, cx + 9, cy + 9], fill=BRONZE_D, outline=BRONZE, width=2)
        d.ellipse([cx - 3, cy - 3, cx + 3, cy + 3], fill=GOLD_T)
    shade = Image.new("L", (w, h), 0)
    sd = ImageDraw.Draw(shade)
    sd.rectangle([16, 16, w - 17, h - 17], outline=255, width=10)
    shade = shade.filter(ImageFilter.GaussianBlur(8))
    dark = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    dark.putalpha(shade.point(lambda v: v // 3))
    return Image.alpha_composite(img, dark)


def slot(tier, size=96, seed=3):
    img = leather(size, size, (16, 24, 34), (8, 13, 19), seed)
    d = ImageDraw.Draw(img)
    c = TIER[tier]
    if tier >= 2:  # inner glow in the tier colour
        glow = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        gd = ImageDraw.Draw(glow)
        gd.rectangle([6, 6, size - 7, size - 7], outline=c + (150,), width=8)
        glow = glow.filter(ImageFilter.GaussianBlur(7))
        img = Image.alpha_composite(img, glow)
        d = ImageDraw.Draw(img)
    d.rectangle([0, 0, size - 1, size - 1], outline=(6, 9, 13), width=2)
    d.rectangle([2, 2, size - 3, size - 3], outline=c, width=3)
    d.line([5, 5, size - 6, 5], fill=tuple(min(255, v + 50) for v in c), width=1)
    if tier >= 3:
        for cx, cy in ((7, 7), (size - 8, 7), (7, size - 8), (size - 8, size - 8)):
            d.polygon([(cx, cy - 4), (cx + 4, cy), (cx, cy + 4), (cx - 4, cy)], fill=GOLD_T)
    return img


def silhouette(icon_path, size=96):
    ic = Image.open(icon_path).convert("RGBA").resize((size - 20, size - 20), Image.LANCZOS)
    a = np.asarray(ic)[..., 3]
    sil = np.zeros((size - 20, size - 20, 4), np.uint8)
    sil[..., :3] = (120, 140, 155)
    sil[..., 3] = (a * 0.22).astype(np.uint8)
    out = slot(0, size)
    s = Image.fromarray(sil)
    out.alpha_composite(s, (10, 10))
    return out


def stat_icon(kind, size=48):
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    k = size / 48
    P = lambda pts: [(x * k, y * k) for x, y in pts]  # noqa: E731
    if kind == "attack":
        d.polygon(P([(36, 6), (42, 6), (42, 12), (20, 34), (14, 28)]), fill=(214, 220, 226))
        d.line(P([(10, 26), (22, 38)]), fill=(208, 170, 90), width=int(5 * k))
        d.line(P([(14, 34), (7, 41)]), fill=(120, 80, 50), width=int(5 * k))
    elif kind == "defense":
        d.polygon(P([(24, 5), (40, 11), (38, 28), (24, 43), (10, 28), (8, 11)]), fill=(103, 159, 231), outline=(220, 230, 240))
        d.line(P([(24, 9), (24, 39)]), fill=(220, 230, 240), width=int(2 * k))
    elif kind == "health":
        d.ellipse(P([(7, 10), (25, 28)]), fill=(214, 84, 84))
        d.ellipse(P([(23, 10), (41, 28)]), fill=(214, 84, 84))
        d.polygon(P([(8, 22), (40, 22), (24, 41)]), fill=(214, 84, 84))
        d.ellipse(P([(12, 14), (18, 20)]), fill=(250, 190, 190))
    elif kind == "agility":
        d.polygon(P([(38, 6), (14, 30), (10, 42), (22, 38), (44, 12)]), fill=(101, 191, 130))
        d.line(P([(40, 9), (10, 42)]), fill=(230, 245, 230), width=int(2 * k))
    elif kind == "strength":
        d.rectangle(P([(10, 20), (38, 28)]), fill=(200, 140, 90))
        for x in (8, 34):
            d.rounded_rectangle(P([(x, 12), (x + 7, 36)]), radius=2 * k, fill=(150, 150, 160))
    elif kind == "interval":
        d.ellipse(P([(8, 8), (40, 40)]), outline=(241, 211, 156), width=int(3 * k))
        d.line(P([(24, 24), (24, 13)]), fill=(241, 211, 156), width=int(3 * k))
        d.line(P([(24, 24), (32, 28)]), fill=(241, 211, 156), width=int(3 * k))
    return img


def ribbon(w=360, h=56):
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.polygon([(0, 8), (30, 8), (18, h // 2 + 4), (30, h)], fill=(70, 46, 28))
    d.polygon([(w, 8), (w - 30, 8), (w - 18, h // 2 + 4), (w - 30, h)], fill=(70, 46, 28))
    d.rectangle([22, 0, w - 22, h - 8], fill=(112, 70, 38), outline=BRONZE, width=2)
    d.line([30, 6, w - 30, 6], fill=(170, 120, 70), width=1)
    return img


def icon(name, size):
    path = os.path.join(ICONS_V2, "icon_" + name + ".png")
    if not os.path.exists(path):
        path = os.path.join(ICONS, "icon_" + name + ".png")
    return Image.open(path).convert("RGBA").resize((size, size), Image.LANCZOS)


def put(canvas, img, x, y):
    canvas.alpha_composite(img, (int(x), int(y)))


def text(d, xy, s, size, fill=(225, 225, 220), bold=False, anchor="la"):
    d.text(xy, s, font=font(size, bold), fill=fill, anchor=anchor)


def mockup(layout):
    W, H = 1280, 720
    bg = Image.new("RGBA", (W, H), (30, 44, 36, 255))  # stand-in for the dimmed game behind
    g = noise(W, H, 9, 40, 40)
    bg = Image.fromarray(np.uint8(np.clip(np.asarray(bg, np.float32)[..., :3] + g[..., None] * 0.5, 0, 255))).convert("RGBA")
    bg.alpha_composite(Image.new("RGBA", (W, H), (0, 0, 0, 150)))
    c = bg
    px, py, pw, ph = layout["panel"]
    put(c, panel(pw, ph), px, py)
    rx, ry, rw, rh = layout["title_ribbon"]
    put(c, ribbon(rw, rh), rx, ry)
    d = ImageDraw.Draw(c)
    text(d, (rx + rw / 2, ry + 23), "인벤토리", 26, GOLD_T, True, "mm")
    # Left: equipment
    lx, ly = layout["equipment_title"][:2]
    text(d, (lx, ly), "캐릭터 장비", 22, GOLD_T, True)
    d.line([lx, ly + 34, lx + 340, ly + 34], fill=BRONZE_D, width=2)
    fx, fy, fw, fh = layout["portrait"]
    put(c, panel(fw, fh, seed=4), fx, fy)
    sh = Image.new("RGBA", (fw, fh), (0, 0, 0, 0))
    ImageDraw.Draw(sh).ellipse([fw / 2 - 60, fh - 52, fw / 2 + 60, fh - 30], fill=(0, 0, 0, 120))
    put(c, sh.filter(ImageFilter.GaussianBlur(4)), fx, fy)
    text(d, (fx + fw / 2, fy + fh / 2 - 10), "(3D 캐릭터)", 16, (110, 125, 135), anchor="mm")
    text(d, (fx + fw / 2, fy + fh - 22), "레벨 7 모험가", 17, (230, 230, 225), anchor="mm")
    for key, item, label in (("weapon_slot", "weapon_vanguard_t3", "무기"), ("armor_slot", "armor_guardian_t2", "갑옷")):
        sx, sy, ss, _ = layout[key]
        tier = int(item[-1])
        put(c, slot(tier, ss), sx, sy)
        put(c, icon(item, ss - 12), sx + 6, sy + 6)
        text(d, (sx + ss / 2, sy + ss + 14), label, 16, (201, 181, 133), anchor="mm")
    stats = [("attack", "공격력", "38", (167, 210, 181)), ("defense", "방어력", "12", (167, 190, 230)),
             ("health", "최대 체력", "164", (230, 170, 170)), ("agility", "민첩", "+4", (167, 210, 181)),
             ("strength", "힘", "+3", (230, 200, 160)), ("interval", "공격 간격", "0.62초", (241, 211, 156))]
    sx0, sy0, sw, sh_ = layout["stats_box"]
    put(c, panel(sw, sh_, 20, seed=5), sx0, sy0)
    for i, (k, label, value, col) in enumerate(stats):
        col_x = sx0 + 18 + (i % 2) * (sw // 2)
        row_y = sy0 + 16 + (i // 2) * 40
        put(c, stat_icon(k, 30), col_x, row_y)
        text(d, (col_x + 40, row_y + 15), label, 16, (200, 205, 200), anchor="lm")
        text(d, (col_x + sw // 2 - 40, row_y + 15), value, 17, col, True, "rm")
    # Right: bag
    bx, by = layout["bag_title"][:2]
    text(d, (bx, by), "모험가의 가방", 22, GOLD_T, True)
    d.line([bx, by + 34, bx + 520, by + 34], fill=BRONZE_D, width=2)
    cx_, cy_ = layout["coins"][:2]
    put(c, icon("coin", 34), cx_, cy_ - 4)
    text(d, (cx_ + 42, cy_ + 13), "1,240", 19, GOLD_T, True, "lm")
    put(c, icon("potion", 34), cx_ + 150, cy_ - 4)
    text(d, (cx_ + 192, cy_ + 13), "× 3", 19, (230, 180, 180), True, "lm")
    text(d, (bx + 520, cy_ + 13), "11 / 24칸", 17, (185, 201, 206), anchor="rm")
    bag = ["weapon_tracker_t1", "armor_tracker_t2", "weapon_guardian_t4", "armor_vanguard_t1", "weapon_tracker_t3",
           "armor_guardian_t1", "weapon_vanguard_t2", "armor_vanguard_t4", "weapon_guardian_t1", "armor_tracker_t3",
           "weapon_vanguard_t1"]
    for i, cell in enumerate(layout["bag_cells"]):
        x, y, s, _ = cell
        tier = int(bag[i][-1]) if i < len(bag) else 0
        put(c, slot(tier, s, seed=10 + i), x, y)
        if i < len(bag):
            put(c, icon(bag[i], s - 10), x + 5, y + 5)
            for k in range(tier):  # rank pips
                d.rectangle([x + 8 + k * 8, y + s - 9, x + 13 + k * 8, y + s - 6], fill=TIER[tier])
        if i == 2:
            put(c, Image.new("RGBA", (s, s), (255, 255, 255, 22)), x, y)
            d.rectangle([x, y, x + s - 1, y + s - 1], outline=(243, 213, 139), width=2)
    hx, hy = layout["hints"][:2]
    text(d, (hx, hy), "클릭: 장착 · 해제     드래그: 장비 교체 · 가방 정리     Q: 물약     I / Esc: 닫기", 15, (185, 201, 206))
    text(d, (hx, hy + 24), "등급  ", 15, (185, 201, 206))
    for i, (name, t) in enumerate((("일반", 1), ("고급", 2), ("희귀", 3), ("영웅", 4))):
        x = hx + 44 + i * 70
        d.rectangle([x, hy + 28, x + 12, hy + 40], fill=TIER[t])
        text(d, (x + 18, hy + 24), name, 15, TIER[t])
    kx, ky, kw, kh = layout["close"]
    d.ellipse([kx, ky, kx + kw, ky + kh], fill=(60, 30, 26), outline=BRONZE, width=2)
    text(d, (kx + kw / 2, ky + kh / 2 - 1), "×", 22, GOLD_T, True, "mm")
    # Tooltip for the hovered heroic guardian sword
    tx, ty, tw, th = layout["tooltip"]
    tip = panel(tw, th, 20, seed=7)
    put(c, tip, tx, ty)
    put(c, slot(4, 76), tx + 14, ty + 14)
    put(c, icon("weapon_guardian_t4", 68), tx + 18, ty + 18)
    text(d, (tx + 104, ty + 20), "영웅 수호자의 검", 20, TIER[4], True)
    text(d, (tx + 104, ty + 50), "무기 · 검", 15, (185, 201, 206))
    text(d, (tx + 104, ty + 72), "체력 계열", 15, (230, 170, 170))
    d.line([tx + 14, ty + 104, tx + tw - 14, ty + 104], fill=BRONZE_D, width=1)
    rows = [("attack", "공격력", "+16"), ("health", "체력", "+4")]
    for i, (k, label, v) in enumerate(rows):
        y = ty + 114 + i * 30
        put(c, stat_icon(k, 24), tx + 16, y)
        text(d, (tx + 48, y + 12), label, 16, (220, 220, 215), anchor="lm")
        text(d, (tx + 170, y + 12), v, 16, (167, 210, 181), True, "lm")
    d.line([tx + 14, ty + 180, tx + tw - 14, ty + 180], fill=BRONZE_D, width=1)
    text(d, (tx + 16, ty + 188), "장착 시 변화", 16, GOLD_T, True)
    changes = [("공격력", "▲ 4", (120, 210, 140)), ("최대 체력", "▲ 8", (120, 210, 140)), ("힘", "▼ 3", (230, 110, 100)),
               ("공격 간격", "＝", (185, 201, 206))]
    for i, (label, v, col) in enumerate(changes):
        x = tx + 16 + (i % 2) * 150
        y = ty + 216 + (i // 2) * 26
        text(d, (x, y), label, 15, (210, 210, 205))
        text(d, (x + 128, y), v, 15, col, True, "ra")
    d.line([tx + 14, ty + th - 40, tx + tw - 14, ty + th - 40], fill=BRONZE_D, width=1)
    text(d, (tx + 30, ty + th - 32), "클릭 또는 무기 칸으로 끌어서 장착", 14, (201, 181, 133))
    return c


def main():
    for sub in ("Frames", "Icons", "Atlas"):
        os.makedirs(os.path.join(OUT, sub), exist_ok=True)
    panel(256, 256).save(os.path.join(OUT, "Frames", "panel_frame.png"))
    panel(128, 128, 20, seed=7).save(os.path.join(OUT, "Frames", "tooltip_frame.png"))
    ribbon().save(os.path.join(OUT, "Frames", "header_ribbon.png"))
    for t in range(6):
        slot(t).save(os.path.join(OUT, "Frames", "slot_t%d.png" % t))
    hover = Image.new("RGBA", (96, 96), (255, 255, 255, 22))
    ImageDraw.Draw(hover).rectangle([0, 0, 95, 95], outline=(243, 213, 139, 255), width=3)
    hover.save(os.path.join(OUT, "Frames", "slot_hover.png"))
    silhouette(os.path.join(ICONS, "icon_weapon_guardian_t1.png")).save(os.path.join(OUT, "Frames", "slot_weapon_empty.png"))
    silhouette(os.path.join(ICONS, "icon_armor_guardian_t1.png")).save(os.path.join(OUT, "Frames", "slot_armor_empty.png"))
    for k in ("attack", "defense", "health", "agility", "strength", "interval"):
        stat_icon(k).save(os.path.join(OUT, "Icons", "stat_%s.png" % k))

    # Item atlas: 128 px cells, 8 columns.
    names = sorted({f[5:-4] for d in (ICONS, ICONS_V2) for f in os.listdir(d) if f.startswith("icon_") and f.endswith(".png")})
    cols = 8
    rows = math.ceil(len(names) / cols)
    atlas = Image.new("RGBA", (cols * 128, rows * 128), (0, 0, 0, 0))
    index = {}
    for i, n in enumerate(names):
        x, y = (i % cols) * 128, (i // cols) * 128
        atlas.alpha_composite(icon(n, 128), (x, y))
        index[n] = [x, y, 128, 128]
    atlas.save(os.path.join(OUT, "Atlas", "items_atlas_v001.png"))
    with open(os.path.join(OUT, "Atlas", "items_atlas_v001.json"), "w", encoding="utf-8") as f:
        json.dump({"size": list(atlas.size), "cells": index}, f, ensure_ascii=False, indent=2)

    layout = {
        "canvas": [1280, 720],
        "panel": [130, 70, 1020, 590],
        "title_ribbon": [460, 48, 360, 56],
        "close": [1114, 82, 30, 30],
        "equipment_title": [170, 120, 340, 34],
        "portrait": [255, 168, 170, 230],
        "weapon_slot": [158, 220, 84, 84],
        "armor_slot": [438, 220, 84, 84],
        "stats_box": [150, 428, 400, 136],
        "bag_title": [590, 120, 520, 34],
        "coins": [590, 168, 520, 34],
        "bag_cells": [[590 + (i % 6) * 88, 214 + (i // 6) * 88, 80, 80] for i in range(24)],
        "hints": [170, 580, 940, 46],
        "tooltip": [760, 226, 330, 312],
        "notes": {
            "slot_frames": "Frames/slot_t<tier>.png by EquipmentItem tier (0 empty); scale to the cell size",
            "icons": "Atlas/items_atlas_v001.json cells; item key <kind>_<variant>_t<tier> with kind weapon|armor, "
                     "variant guardian|tracker|vanguard (EquipmentItem::variant 0|1|2); coin, potion, herb, relic",
            "panel_frames": "9-slice: panel_frame corner 40 px, tooltip_frame corner 20 px",
            "tooltip": "anchored next to the hovered slot and kept inside the canvas",
        },
    }
    with open(os.path.join(OUT, "inventory_layout_v001.json"), "w", encoding="utf-8") as f:
        json.dump(layout, f, ensure_ascii=False, indent=2)
    mockup(layout).convert("RGB").save(os.path.join(OUT, "inventory_mockup_v001.png"))
    print("UI_DONE", len(names))


if __name__ == "__main__":
    main()
