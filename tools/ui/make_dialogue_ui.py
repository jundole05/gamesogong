"""Dialogue and quest UI v001: conversation box, choices, quest tracker, journal parts, NPC markers.

  python tools/ui/make_dialogue_ui.py

Same look as the inventory and title screens (navy leather, bronze rims, gold studs, cyan accents);
the colours and leather helper come from make_title_ui. Output: Resources/UI/Dialogue_v001.
The game reads the images directly (FirstLevelDialogue.cpp); coordinates live in the code.
"""

import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import make_title_ui as title
from make_title_ui import BRONZE, BRONZE_D, CYAN, CYAN_L, GOLD_T, WARM, glow, leather, rounded_mask

OUT = os.path.join(title.ROOT, "Resources", "UI", "Dialogue_v001")
SS = 4  # supersampling for the small drawn icons


def save(img, name):
    path = os.path.join(OUT, name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.save(path)
    return img


def dialogue_frame(size=192):
    """9-slice frame (corner 36) for the conversation box: leather, double bronze rim, studs."""
    img = leather(size, size, (24, 32, 44), (12, 17, 25), seed=31)
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, size - 1, size - 1], outline=(6, 9, 13), width=2)
    d.rectangle([2, 2, size - 3, size - 3], outline=BRONZE_D, width=4)
    d.rectangle([6, 6, size - 7, size - 7], outline=BRONZE, width=1)
    d.rectangle([12, 12, size - 13, size - 13], outline=(64, 52, 34), width=1)
    for cx, cy in ((13, 13), (size - 14, 13), (13, size - 14), (size - 14, size - 14)):
        d.ellipse([cx - 7, cy - 7, cx + 7, cy + 7], fill=BRONZE_D, outline=BRONZE, width=2)
        d.polygon([(cx, cy - 3), (cx + 3, cy), (cx, cy + 3), (cx - 3, cy)], fill=CYAN_L)
    # soft inner shade so text sits on a slightly darker field
    shade = Image.new("L", (size, size), 0)
    ImageDraw.Draw(shade).rectangle([14, 14, size - 15, size - 15], outline=255, width=8)
    dark = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    dark.putalpha(shade.filter(ImageFilter.GaussianBlur(6)).point(lambda v: v // 3))
    img = Image.alpha_composite(img, dark)
    img.putalpha(Image.new("L", (size, size), 240))
    return img


def name_plate(w=256, h=44):
    """Bronze ribbon behind the speaker's name (9-slice, corner 22)."""
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.polygon([(0, 6), (20, 6), (12, h // 2 + 3), (20, h)], fill=(64, 42, 26, 255))
    d.polygon([(w, 6), (w - 20, 6), (w - 12, h // 2 + 3), (w - 20, h)], fill=(64, 42, 26, 255))
    body = leather(w - 28, h - 6, (122, 80, 44), (84, 54, 30), seed=33)
    img.alpha_composite(body, (14, 0))
    d = ImageDraw.Draw(img)
    d.rectangle([14, 0, w - 15, h - 7], outline=BRONZE, width=2)
    d.line([22, 5, w - 23, 5], fill=(198, 150, 92, 255), width=1)
    d.line([22, h - 11, w - 23, h - 11], fill=(60, 38, 20, 255), width=1)
    return img


def emblem_frame(s=88):
    """Round medallion that holds the speaker's job emblem."""
    big = s * SS
    img = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    c = big / 2
    d.ellipse([0, 0, big - 1, big - 1], fill=(6, 9, 13, 255))
    d.ellipse([SS * 3, SS * 3, big - SS * 3, big - SS * 3], fill=BRONZE_D + (255,))
    d.ellipse([SS * 6, SS * 6, big - SS * 6, big - SS * 6], fill=BRONZE + (255,))
    d.ellipse([SS * 9, SS * 9, big - SS * 9, big - SS * 9], fill=(20, 28, 38, 255))
    # inner gradient: a little lighter at the top
    inner = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    ImageDraw.Draw(inner).ellipse([SS * 10, SS * 10, big - SS * 10, c], fill=(60, 74, 86, 70))
    img.alpha_composite(inner.filter(ImageFilter.GaussianBlur(SS * 6)))
    d = ImageDraw.Draw(img)
    for k in range(8):  # studs on the ring
        a = k * math.pi / 4 + math.pi / 8
        x, y = c + math.cos(a) * (c - SS * 4.5), c + math.sin(a) * (c - SS * 4.5)
        d.ellipse([x - SS * 1.6, y - SS * 1.6, x + SS * 1.6, y + SS * 1.6], fill=GOLD_T + (255,))
    return img.resize((s, s), Image.LANCZOS)


def job_icon(kind, s=56):
    """Flat two-tone emblems for the eight professions (drawn in a 56 px box)."""
    big = s * SS
    img = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    u = big / 56.0

    def P(*pts):
        return [(x * u, y * u) for x, y in pts]

    gold, gold_d = GOLD_T + (255,), (170, 128, 70, 255)
    cyan, steel = CYAN_L + (255,), (196, 206, 214, 255)
    if kind == "mayor":  # scroll with a seal
        d.rounded_rectangle([10 * u, 14 * u, 46 * u, 42 * u], radius=4 * u, fill=(236, 220, 186, 255))
        d.ellipse([6 * u, 10 * u, 16 * u, 46 * u], fill=(206, 186, 150, 255))
        d.ellipse([40 * u, 10 * u, 50 * u, 46 * u], fill=(206, 186, 150, 255))
        for y in (21, 27, 33):
            d.line(P((18, y), (38, y)), fill=(120, 96, 70, 255), width=int(2 * u))
        d.ellipse([30 * u, 32 * u, 42 * u, 44 * u], fill=(184, 54, 50, 255))
    elif kind == "investigator":  # magnifying glass
        d.line(P((34, 34), (48, 48)), fill=gold_d, width=int(7 * u))
        d.ellipse([8 * u, 8 * u, 38 * u, 38 * u], fill=gold)
        d.ellipse([13 * u, 13 * u, 33 * u, 33 * u], fill=(120, 196, 214, 255))
        d.ellipse([16 * u, 16 * u, 23 * u, 23 * u], fill=cyan)
    elif kind == "hunter":  # bow and arrow
        d.arc([4 * u, 6 * u, 40 * u, 50 * u], 285, 75, fill=gold, width=int(5 * u))
        d.line(P((30, 9), (30, 47)), fill=(230, 226, 214, 255), width=int(1.5 * u))
        d.line(P((8, 28), (50, 28)), fill=steel, width=int(3 * u))
        d.polygon(P((50, 28), (42, 23), (42, 33)), fill=steel)
        d.polygon(P((8, 28), (4, 23), (12, 23), (14, 28), (12, 33), (4, 33)), fill=(200, 96, 70, 255))
    elif kind == "healer":  # leaf over a cross
        d.rounded_rectangle([22 * u, 8 * u, 34 * u, 48 * u], radius=3 * u, fill=(236, 230, 218, 255))
        d.rounded_rectangle([8 * u, 22 * u, 48 * u, 34 * u], radius=3 * u, fill=(236, 230, 218, 255))
        d.polygon(P((28, 44), (16, 34), (18, 20), (28, 14), (38, 20), (40, 34)), fill=(104, 186, 110, 255))
        d.line(P((28, 44), (28, 20)), fill=(54, 120, 66, 255), width=int(2 * u))
    elif kind == "merchant":  # coin pouch
        d.polygon(P((18, 16), (38, 16), (48, 34), (44, 48), (12, 48), (8, 34)), fill=(160, 104, 58, 255))
        d.polygon(P((18, 16), (38, 16), (34, 10), (22, 10)), fill=(120, 76, 40, 255))
        d.line(P((16, 18), (40, 18)), fill=gold, width=int(3 * u))
        d.ellipse([22 * u, 28 * u, 36 * u, 42 * u], fill=gold)
        d.ellipse([25 * u, 31 * u, 33 * u, 39 * u], fill=gold_d)
    elif kind == "child":  # paper star
        pts = []
        for k in range(10):
            r = 22 if k % 2 == 0 else 10
            a = -math.pi / 2 + k * math.pi / 5
            pts.append((28 + math.cos(a) * r, 30 + math.sin(a) * r))
        d.polygon(P(*pts), fill=(255, 214, 110, 255))
        d.polygon(P(pts[0], pts[1], (28, 30), pts[9]), fill=(255, 236, 170, 255))
    elif kind == "artisan":  # hammer
        d.line(P((18, 46), (36, 22)), fill=(150, 104, 62, 255), width=int(6 * u))
        d.polygon(P((26, 14), (44, 28), (50, 20), (34, 8)), fill=steel)
        d.polygon(P((34, 8), (50, 20), (48, 22), (32, 10)), fill=(240, 244, 248, 255))
    else:  # raider: crossed daggers
        for flip in (1, -1):
            a = (10, 46) if flip > 0 else (46, 46)
            b = (44, 12) if flip > 0 else (12, 12)
            d.line(P(a, b), fill=steel, width=int(5 * u))
            mx, my = a[0] + (b[0] - a[0]) * 0.28, a[1] + (b[1] - a[1]) * 0.28
            d.line(P((mx - 6, my - 6 * flip), (mx + 6, my + 6 * flip)), fill=(150, 60, 70, 255), width=int(4 * u))
    shadow = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    shadow.putalpha(img.getchannel("A").filter(ImageFilter.GaussianBlur(SS * 1.5)).point(lambda v: v * 3 // 5))
    out = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    out.alpha_composite(shadow, (0, int(SS * 1.5)))
    out.alpha_composite(img)
    return out.resize((s, s), Image.LANCZOS)


def choice(state, w=160, h=44):
    """Choice button (9-slice, corner 16) with a dark socket on the left for the key badge."""
    pal = {
        "normal": ((30, 40, 52), (16, 22, 30), BRONZE_D, (110, 92, 64)),
        "hover": ((52, 62, 68), (26, 32, 40), BRONZE, GOLD_T),
        "pressed": ((14, 20, 28), (22, 30, 40), BRONZE_D, BRONZE),
        "disabled": ((28, 31, 36), (19, 21, 25), (58, 56, 54), (72, 70, 66)),
    }[state]
    r = 7
    img = leather(w, h, pal[0], pal[1], seed=37)
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([0, 0, w - 1, h - 1], radius=r, outline=(6, 9, 13), width=2)
    d.rounded_rectangle([2, 2, w - 3, h - 3], radius=r - 2, outline=pal[2], width=2)
    d.rounded_rectangle([6, 6, 38, h - 7], radius=4, fill=(8, 12, 17, 255), outline=pal[2], width=1)
    if state != "pressed":
        d.line([44, 5, w - 9, 5], fill=pal[3] + (130,), width=1)
    if state == "hover":
        gl = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        ImageDraw.Draw(gl).rounded_rectangle([5, 5, w - 6, h - 6], radius=6, outline=WARM + (120,), width=5)
        img = Image.alpha_composite(img, gl.filter(ImageFilter.GaussianBlur(5)))
        d = ImageDraw.Draw(img)
        d.rounded_rectangle([2, 2, w - 3, h - 3], radius=r - 2, outline=GOLD_T, width=1)
    cx = w - 12
    c = GOLD_T if state == "hover" else pal[3]
    d.polygon([(cx, h / 2 - 4), (cx + 4, h / 2), (cx, h / 2 + 4), (cx - 4, h / 2)], fill=c)
    img.putalpha(rounded_mask(w, h, r))
    return img


def tracker_frame(size=128):
    """Translucent frame (9-slice, corner 20) for the on-screen quest tracker and the top status bar."""
    img = leather(size, size, (22, 30, 40), (12, 17, 24), seed=41)
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, size - 1, size - 1], outline=(6, 9, 13), width=1)
    d.rectangle([1, 1, size - 2, size - 2], outline=BRONZE_D, width=2)
    d.rectangle([4, 4, size - 5, size - 5], outline=(120, 96, 62), width=1)
    for cx, cy in ((8, 8), (size - 9, 8), (8, size - 9), (size - 9, size - 9)):
        d.polygon([(cx, cy - 4), (cx + 4, cy), (cx, cy + 4), (cx - 4, cy)], fill=GOLD_T)
    img.putalpha(Image.new("L", (size, size), 214))
    return img


def quest_icon(kind, s=24):
    big = s * SS
    img = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    u = big / 24.0
    if kind == "active":  # gold diamond
        d.polygon([(12 * u, 2 * u), (22 * u, 12 * u), (12 * u, 22 * u), (2 * u, 12 * u)], fill=(120, 86, 40, 255))
        d.polygon([(12 * u, 5 * u), (19 * u, 12 * u), (12 * u, 19 * u), (5 * u, 12 * u)], fill=GOLD_T + (255,))
        d.polygon([(12 * u, 5 * u), (19 * u, 12 * u), (12 * u, 12 * u)], fill=(255, 240, 200, 255))
    elif kind == "turnin":  # cyan diamond: report back
        d.polygon([(12 * u, 2 * u), (22 * u, 12 * u), (12 * u, 22 * u), (2 * u, 12 * u)], fill=(30, 90, 104, 255))
        d.polygon([(12 * u, 5 * u), (19 * u, 12 * u), (12 * u, 19 * u), (5 * u, 12 * u)], fill=CYAN + (255,))
        d.polygon([(12 * u, 5 * u), (19 * u, 12 * u), (12 * u, 12 * u)], fill=CYAN_L + (255,))
    elif kind == "done":  # check in a green ring
        d.ellipse([2 * u, 2 * u, 22 * u, 22 * u], fill=(40, 84, 52, 255))
        d.ellipse([4 * u, 4 * u, 20 * u, 20 * u], fill=(94, 170, 104, 255))
        d.line([(7.5 * u, 12.5 * u), (10.5 * u, 15.5 * u), (16.5 * u, 8.5 * u)], fill=(236, 252, 230, 255),
               width=int(2.6 * u), joint="curve")
    elif kind == "failed":  # muted cross
        d.ellipse([2 * u, 2 * u, 22 * u, 22 * u], fill=(76, 44, 42, 255))
        d.ellipse([4 * u, 4 * u, 20 * u, 20 * u], fill=(150, 84, 76, 255))
        d.line([(8 * u, 8 * u), (16 * u, 16 * u)], fill=(250, 226, 220, 255), width=int(2.6 * u))
        d.line([(16 * u, 8 * u), (8 * u, 16 * u)], fill=(250, 226, 220, 255), width=int(2.6 * u))
    else:  # growth: upward chevrons
        d.ellipse([2 * u, 2 * u, 22 * u, 22 * u], fill=(36, 52, 70, 255))
        for y in (13, 8):
            d.line([(7 * u, (y + 4) * u), (12 * u, (y - 1) * u), (17 * u, (y + 4) * u)], fill=CYAN_L + (255,),
                   width=int(2.4 * u), joint="curve")
    return img.resize((s, s), Image.LANCZOS)


def marker(kind, w=36, h=52):
    """Floating sign over an NPC: gold '!' offers something new, cyan '?' waits for a report."""
    big_w, big_h = w * SS, h * SS
    img = Image.new("RGBA", (big_w, big_h), (0, 0, 0, 0))
    u = big_w / 36.0
    fill, edge, light = ((255, 204, 96), (120, 70, 24), (255, 244, 200)) if kind == "new" else \
        ((110, 222, 236), (24, 84, 98), (220, 252, 255))
    shape = Image.new("RGBA", (big_w, big_h), (0, 0, 0, 0))
    d = ImageDraw.Draw(shape)
    if kind == "new":
        d.polygon([(11 * u, 4 * u), (25 * u, 4 * u), (21 * u, 32 * u), (15 * u, 32 * u)], fill=fill + (255,))
        d.ellipse([12 * u, 36 * u, 24 * u, 48 * u], fill=fill + (255,))
    else:
        d.arc([7 * u, 3 * u, 29 * u, 25 * u], 190, 90, fill=fill + (255,), width=int(7 * u))
        d.line([(21.5 * u, 22 * u), (18 * u, 26 * u), (18 * u, 32 * u)], fill=fill + (255,), width=int(7 * u))
        d.ellipse([12.5 * u, 36 * u, 23.5 * u, 47 * u], fill=fill + (255,))
    halo = glow(shape, SS * 4, 1.2)
    a = shape.getchannel("A")
    rim = Image.new("RGBA", (big_w, big_h), edge + (255,))
    rim.putalpha(a.filter(ImageFilter.MaxFilter(int(SS * 2) * 2 + 1)))
    img.alpha_composite(halo)
    img.alpha_composite(rim)
    img.alpha_composite(shape)
    hl = Image.new("RGBA", (big_w, big_h), (0, 0, 0, 0))
    hd = ImageDraw.Draw(hl)
    if kind == "new":
        hd.polygon([(13 * u, 6 * u), (18 * u, 6 * u), (17 * u, 28 * u), (16 * u, 28 * u)], fill=light + (200,))
    else:
        hd.arc([10 * u, 6 * u, 26 * u, 22 * u], 200, 270, fill=light + (200,), width=int(2.5 * u))
    img.alpha_composite(hl)
    return img.resize((w, h), Image.LANCZOS)


def key_badge(s=28):
    big = s * SS
    img = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([0, 0, big - 1, big - 1], radius=SS * 6, fill=(6, 9, 13, 255))
    d.rounded_rectangle([SS * 2, SS * 2, big - SS * 2, big - SS * 2], radius=SS * 5, fill=BRONZE_D + (255,))
    d.rounded_rectangle([SS * 3, SS * 3, big - SS * 3, big - SS * 3], radius=SS * 4, fill=(34, 42, 52, 255),
                        outline=BRONZE + (255,), width=SS)
    return img.resize((s, s), Image.LANCZOS)


def divider(w=512, h=12):
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    c = h // 2
    for x in range(w):
        t = 1 - abs(x - w / 2) / (w / 2)
        a = int(255 * min(1, t * 2.2))
        d.point((x, c), fill=BRONZE + (a,))
        d.point((x, c + 1), fill=(40, 30, 20, a // 2))
    d.polygon([(w / 2, c - 5), (w / 2 + 6, c), (w / 2, c + 5), (w / 2 - 6, c)], fill=GOLD_T + (255,))
    d.polygon([(w / 2, c - 2), (w / 2 + 2, c), (w / 2, c + 2), (w / 2 - 2, c)], fill=CYAN_L + (255,))
    return img


def gauge(kind, w=128, h=14):
    """World gauge: 'frame' is the empty trough (9-slice, corner 6); 'fill' is stretched inside it."""
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    if kind == "frame":
        d.rounded_rectangle([0, 0, w - 1, h - 1], radius=5, fill=(8, 12, 17, 255), outline=BRONZE_D, width=2)
        d.line([4, h - 4, w - 5, h - 4], fill=(30, 38, 46, 255), width=1)
    else:
        y = np.linspace(0, 1, h)[:, None]
        shade = 1.18 - 0.36 * y
        a = np.full((h, w), 255, np.uint8)
        rgb = np.clip(np.repeat(shade, w, axis=1)[..., None] * 200, 0, 255).astype(np.uint8)
        img = Image.fromarray(np.dstack([rgb[..., 0], rgb[..., 0], rgb[..., 0], a]), "RGBA")
        img.putalpha(rounded_mask(w, h, 4))
    return img


def main():
    os.makedirs(OUT, exist_ok=True)
    save(dialogue_frame(), "dialogue_frame_v001.png")
    save(name_plate(), "name_plate_v001.png")
    save(emblem_frame(), "emblem_frame_v001.png")
    for kind in ("mayor", "investigator", "hunter", "healer", "merchant", "child", "artisan", "raider"):
        save(job_icon(kind), "Jobs/job_%s_v001.png" % kind)
    for state in ("normal", "hover", "pressed", "disabled"):
        save(choice(state), "choice_%s_v001.png" % state)
    save(key_badge(), "key_badge_v001.png")
    save(tracker_frame(), "tracker_frame_v001.png")
    for kind in ("active", "turnin", "done", "failed", "growth"):
        save(quest_icon(kind), "Icons/quest_%s_v001.png" % kind)
    save(marker("new"), "marker_new_v001.png")
    save(marker("turnin"), "marker_turnin_v001.png")
    save(divider(), "divider_v001.png")
    save(gauge("frame"), "gauge_frame_v001.png")
    save(gauge("fill"), "gauge_fill_v001.png")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
