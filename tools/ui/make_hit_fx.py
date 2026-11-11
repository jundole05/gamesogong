"""Hit feedback effects v001: hand-drawn sprite sheets for combat juice.

  python tools/ui/make_hit_fx.py

Everything is drawn here with Pillow as flat-shaded, faceted shapes to match
the game's soft low-poly look (supersampled 4x, then reduced). Output in
Resources/Effects/HitFx_v001:
  Sheets/<name>.png       horizontal frame strips (frame size in the manifest)
  Particles/<name>_<i>.png  single sprites for a particle system
  Screen/hurt_vignette.png  red screen-edge overlay
  Font/damage_<style>.png + damage_font_v001.json  damage number glyph atlases
  fx_manifest_v001.json   frames, fps, blend mode, world size, tint rules
  Preview/hit_fx_preview_v001.png
"""

import json
import math
import os
import random

from PIL import Image, ImageDraw, ImageFilter, ImageFont

VERSION = "v001"
OUT = os.path.join("Resources", "Effects", "HitFx_" + VERSION)
SS = 4  # supersampling
FONT = os.path.join("Resources", "Fonts", "Galmuri11", "Galmuri11.ttf")
rng = random.Random(25)


def canvas(w, h):
    return Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0))


def reduce(img):
    return img.resize((img.width // SS, img.height // SS), Image.LANCZOS)


def mix(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(len(a)))


def alpha_scale(img, k):
    r, g, b, a = img.split()
    return Image.merge("RGBA", (r, g, b, a.point(lambda v: int(v * k))))


def facet_poly(d, pts, light, dark, alpha=255):
    """Fill a convex polygon as a fan of facets from its centre, shaded by facet direction."""
    cx = sum(p[0] for p in pts) / len(pts)
    cy = sum(p[1] for p in pts) / len(pts)
    for i in range(len(pts)):
        a, b = pts[i], pts[(i + 1) % len(pts)]
        mx, my = (a[0] + b[0]) / 2 - cx, (a[1] + b[1]) / 2 - cy
        t = 0.5 + 0.5 * (-mx * 0.6 - my * 0.8) / (math.hypot(mx, my) + 1e-6)  # light from upper left
        d.polygon([(cx, cy), a, b], fill=mix(dark, light, t) + (alpha,))


def blob(cx, cy, r, n=7, wobble=0.22):
    return [(cx + math.cos(2 * math.pi * i / n + 0.3) * r * (1 + rng.uniform(-wobble, wobble)),
             cy + math.sin(2 * math.pi * i / n + 0.3) * r * (1 + rng.uniform(-wobble, wobble))) for i in range(n)]


def strip(frames):
    w, h = frames[0].size
    s = Image.new("RGBA", (w * len(frames), h), (0, 0, 0, 0))
    for i, f in enumerate(frames):
        s.alpha_composite(f, (i * w, 0))
    return s


# ---------- sheets ----------

def slash_frames(n=6, w=256, h=160):
    """Crescent sword trail: sweeps in over the first frames, then thins and fades."""
    frames = []
    for f in range(n):
        img = canvas(w, h)
        d = ImageDraw.Draw(img)
        sweep = min(1.0, (f + 1) / 3)
        fade = 1.0 if f < 3 else 1 - (f - 2) / (n - 2)
        thin = 1.0 if f < 3 else 1 - 0.45 * (f - 2) / (n - 3)
        cx, cy, R = w * SS * 0.5, h * SS * 1.02, h * SS * 0.86
        a0, a1 = math.radians(205), math.radians(335)
        end = a0 + (a1 - a0) * sweep
        segs = 22
        outer, inner = [], []
        for i in range(segs + 1):
            a = a0 + (end - a0) * i / segs
            t = i / segs
            th = math.sin(math.pi * min(1, t * 1.05)) ** 0.7 * h * SS * 0.2 * thin
            outer.append((cx + math.cos(a) * R, cy + math.sin(a) * R))
            inner.append((cx + math.cos(a) * (R - th), cy + math.sin(a) * (R - th)))
        glow = canvas(w, h)
        gd = ImageDraw.Draw(glow)
        gd.polygon(outer + inner[::-1], fill=(255, 226, 170, int(220 * fade)))
        glow = glow.filter(ImageFilter.GaussianBlur(10 * SS))
        img.alpha_composite(glow)
        for i in range(segs):  # faceted band: alternating two tones, brighter toward the leading edge
            t = i / segs
            col = mix((255, 236, 190), (255, 255, 252), t)
            col2 = mix((255, 214, 150), (255, 250, 236), t)
            a = int(255 * fade * (0.6 + 0.4 * t))
            d.polygon([outer[i], outer[i + 1], inner[i]], fill=col + (a,))
            d.polygon([inner[i], outer[i + 1], inner[i + 1]], fill=col2 + (a,))
        d.line(outer, fill=(255, 255, 255, int(255 * fade)), width=2 * SS)
        frames.append(reduce(img))
    return frames


def flash_frames(n=5, s=128):
    """Impact flash: four-point star with a ring, popping out and fading."""
    frames = []
    for f in range(n):
        img = canvas(s, s)
        d = ImageDraw.Draw(img)
        t = f / (n - 1)
        c = s * SS / 2
        R = s * SS * (0.22 + 0.26 * t ** 0.6)
        fade = 1 - t ** 1.4
        glow = canvas(s, s)
        ImageDraw.Draw(glow).ellipse([c - R * 0.7, c - R * 0.7, c + R * 0.7, c + R * 0.7],
                                     fill=(255, 236, 190, int(200 * fade)))
        img.alpha_composite(glow.filter(ImageFilter.GaussianBlur(6 * SS)))
        rot = 0.25 * t
        for k in range(4):
            a = rot + k * math.pi / 2
            tip = (c + math.cos(a) * R, c + math.sin(a) * R)
            l = (c + math.cos(a + 0.5) * R * 0.18, c + math.sin(a + 0.5) * R * 0.18)
            r = (c + math.cos(a - 0.5) * R * 0.18, c + math.sin(a - 0.5) * R * 0.18)
            d.polygon([(c, c), l, tip], fill=(255, 250, 232, int(255 * fade)))
            d.polygon([(c, c), tip, r], fill=(255, 226, 168, int(255 * fade)))
        for k in range(4):  # short diagonal rays
            a = rot + math.pi / 4 + k * math.pi / 2
            tip = (c + math.cos(a) * R * 0.55, c + math.sin(a) * R * 0.55)
            d.polygon([(c, c), (c + math.cos(a + 0.4) * R * 0.1, c + math.sin(a + 0.4) * R * 0.1), tip],
                      fill=(255, 240, 210, int(220 * fade)))
        rr = R * (0.6 + 0.5 * t)
        d.ellipse([c - rr, c - rr, c + rr, c + rr], outline=(255, 244, 220, int(200 * fade * (t > 0.15))),
                  width=int(SS * (3 - 2 * t)))
        frames.append(reduce(img))
    return frames


def puff_frames(n, s, light, dark, count, spread, rise, alpha=235, seed=1, ground=False):
    """Faceted cloud puffs drifting outward and fading (defeat dust, smoke, dodge dust)."""
    r = random.Random(seed)
    parts = []
    for _ in range(count):
        a = r.uniform(0, 2 * math.pi)
        parts.append((a, r.uniform(0.4, 1.0), r.uniform(0.11, 0.2), r.uniform(0, 1)))
    frames = []
    for f in range(n):
        img = canvas(s, s)
        d = ImageDraw.Draw(img)
        t = (f + 1) / n
        for a, sp, size, ph in sorted(parts, key=lambda p: math.sin(p[0])):
            dist = spread * sp * (1 - (1 - t) ** 2)
            x = s * SS * (0.5 + math.cos(a) * dist)
            yv = math.sin(a) * dist * (0.35 if ground else 1.0)
            y = s * SS * (0.5 + yv - rise * t - (0.0 if not ground else -0.18))
            rad = s * SS * size * (0.6 + 0.8 * t)
            fade = 1.0 if t < 0.25 else (1 - (t - 0.25) / 0.75) ** 1.6
            pts = blob(x, y, rad, n=7, wobble=0.18)
            facet_poly(d, pts, light, dark, int(alpha * fade))
        frames.append(reduce(img))
    return frames


def burst_frames(particles, n=6, s=160, spread=0.38, gravity=0.0, seed=3):
    """Debris burst made from particle sprites flying out of the hit point."""
    r = random.Random(seed)
    parts = [(r.uniform(-2.6, -0.5) if gravity else r.uniform(0, 2 * math.pi), r.uniform(0.45, 1.0),
              r.choice(particles), r.uniform(0, 360), r.uniform(-200, 200)) for _ in range(12)]
    frames = []
    for f in range(n):
        img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
        t = (f + 1) / n
        for a, sp, p, rot0, spin in parts:
            dist = spread * sp * (1 - (1 - t) ** 2.2)
            x = s * (0.5 + math.cos(a) * dist)
            y = s * (0.5 + math.sin(a) * dist + gravity * t * t)
            k = 1 - max(0, t - 0.5) * 2
            sp_img = p.rotate(rot0 + spin * t, resample=Image.BICUBIC, expand=True)
            sc = 0.75 + 0.25 * (1 - t)
            sp_img = sp_img.resize((max(1, int(sp_img.width * sc)), max(1, int(sp_img.height * sc))), Image.LANCZOS)
            sp_img = alpha_scale(sp_img, k)
            img.alpha_composite(sp_img, (int(x - sp_img.width / 2), int(y - sp_img.height / 2)))
        frames.append(img)
    return frames


def sparkle_frames(n=8, s=96):
    """Loot twinkle: two four-point stars pulsing out of phase (loops)."""
    frames = []
    stars = [(0.5, 0.48, 0.34, 0.0), (0.72, 0.3, 0.17, 0.45), (0.3, 0.66, 0.13, 0.7)]
    for f in range(n):
        img = canvas(s, s)
        d = ImageDraw.Draw(img)
        for x, y, size, ph in stars:
            k = 0.5 - 0.5 * math.cos(2 * math.pi * ((f / n + ph) % 1))
            if k < 0.06:
                continue
            c = (x * s * SS, y * s * SS)
            R = size * s * SS * (0.45 + 0.55 * k)
            glow = canvas(s, s)
            ImageDraw.Draw(glow).ellipse([c[0] - R * 0.6, c[1] - R * 0.6, c[0] + R * 0.6, c[1] + R * 0.6],
                                         fill=(255, 240, 190, int(140 * k)))
            img.alpha_composite(glow.filter(ImageFilter.GaussianBlur(4 * SS)))
            for j in range(4):
                a = j * math.pi / 2 + 0.2 * k
                tip = (c[0] + math.cos(a) * R, c[1] + math.sin(a) * R)
                w = R * 0.16
                d.polygon([c, (c[0] + math.cos(a + 1.2) * w, c[1] + math.sin(a + 1.2) * w), tip],
                          fill=(255, 252, 238, int(255 * k)))
                d.polygon([c, tip, (c[0] + math.cos(a - 1.2) * w, c[1] + math.sin(a - 1.2) * w)],
                          fill=(255, 226, 150, int(255 * k)))
        frames.append(reduce(img))
    return frames


# ---------- particles ----------

def particle(size, draw):
    img = canvas(size, size)
    draw(ImageDraw.Draw(img), size * SS)
    return reduce(img)


def fur(i):
    def dr(d, S):
        r = random.Random(40 + i)
        c = S / 2
        a = r.uniform(0, math.pi)
        L, W = S * 0.42, S * 0.11
        bend = r.uniform(-0.25, 0.25)
        pts = []
        for k in range(7):
            t = k / 6
            w = W * math.sin(math.pi * min(1, t * 1.15)) ** 0.6
            x = (t - 0.5) * 2 * L
            y = bend * L * (t - 0.5) ** 2 * 4
            pts.append((x, y - w))
        for k in range(6, -1, -1):
            t = k / 6
            w = W * math.sin(math.pi * min(1, t * 1.15)) ** 0.6
            pts.append(((t - 0.5) * 2 * L, bend * L * (t - 0.5) ** 2 * 4 + w))
        rot = [(c + x * math.cos(a) - y * math.sin(a), c + x * math.sin(a) + y * math.cos(a)) for x, y in pts]
        half = len(rot) // 2
        d.polygon(rot, fill=(112, 98, 86, 255))
        d.polygon(rot[:half] + [(c, c)], fill=(168, 152, 134, 255))
    return particle(48, dr)


def jelly(i):
    def dr(d, S):
        c = S / 2
        r = S * (0.28 + 0.06 * (i % 2))
        pts = blob(c, c + S * 0.03, r, n=8, wobble=0.1)
        if i % 3 == 0:  # tear drop
            pts = [(c, c - r * 1.5)] + [p for p in pts if p[1] > c - r * 0.2]
        facet_poly(d, pts, (166, 232, 128), (64, 150, 72), 215)
        d.ellipse([c - r * 0.5, c - r * 0.55, c - r * 0.1, c - r * 0.2], fill=(240, 255, 226, 230))
    return particle(40, dr)


def smoke(i):
    def dr(d, S):
        c = S / 2
        facet_poly(d, blob(c, c, S * 0.36, n=8, wobble=0.25), (88, 72, 104), (22, 16, 30), 205)
        facet_poly(d, blob(c + S * 0.1, c - S * 0.08, S * 0.18, n=6), (118, 96, 138), (40, 30, 52), 190)
    return particle(56, dr)


def spark(i):
    def dr(d, S):
        c = S / 2
        L, W = S * (0.42 - 0.05 * (i % 2)), S * 0.06
        d.polygon([(c - L, c), (c, c - W), (c + L * 0.6, c), (c, c + W)], fill=(255, 168, 64, 255))
        d.polygon([(c - L * 0.6, c), (c, c - W * 0.5), (c + L * 0.4, c), (c, c + W * 0.5)], fill=(255, 246, 200, 255))
    return particle(40, dr)


def shard(i):  # generic bright chip for the default hit
    def dr(d, S):
        c = S / 2
        r = random.Random(70 + i)
        pts = [(c + math.cos(a) * S * r.uniform(0.15, 0.32), c + math.sin(a) * S * r.uniform(0.15, 0.32))
               for a in sorted(r.uniform(0, 2 * math.pi) for _ in range(4))]
        facet_poly(d, pts, (255, 250, 230), (240, 200, 140), 255)
    return particle(28, dr)


# ---------- screen and font ----------

def vignette(w=640, h=360):
    img = Image.new("L", (w, h), 0)
    px = img.load()
    for y in range(h):
        for x in range(w):
            dx, dy = (x / w - 0.5) * 2, (y / h - 0.5) * 2
            r = max(abs(dx) ** 3 + abs(dy) ** 3, 0) ** (1 / 3)  # rounded rectangle distance
            px[x, y] = int(255 * min(1, max(0, (r - 0.62) / 0.38)) ** 1.6 * 0.78)
    red = Image.new("RGBA", (w, h), (196, 22, 26, 0))
    red.putalpha(img.filter(ImageFilter.GaussianBlur(3)))
    return red


STYLES = {
    "normal": {"fill": (255, 246, 222), "fill2": (255, 214, 150), "outline": (58, 36, 22), "scale": 3},
    "critical": {"fill": (255, 206, 92), "fill2": (255, 120, 48), "outline": (70, 18, 10), "scale": 4},
    "player": {"fill": (255, 128, 116), "fill2": (214, 40, 44), "outline": (52, 8, 10), "scale": 3},
    "heal": {"fill": (198, 255, 170), "fill2": (88, 200, 104), "outline": (16, 52, 24), "scale": 3},
}
GLYPHS = "0123456789+-!"
WORDS = {"critical_word": ("치명타", "critical"), "dodge_word": ("회피", "normal"), "miss_word": ("빗나감", "normal")}


def glyph_image(text, style):
    st = STYLES[style]
    font = ImageFont.truetype(FONT, 12)
    ascent, descent = font.getmetrics()  # same box for every glyph, so digits share a baseline
    l, _, r, _ = font.getbbox(text)
    w, h = r - l + 2, ascent + descent + 2
    mask = Image.new("L", (w, h), 0)
    ImageDraw.Draw(mask).text((1 - l, 1), text, font=font, fill=255)
    mask = mask.point(lambda v: 255 if v > 110 else 0)  # crisp pixel glyph
    k = st["scale"]
    mask = mask.resize((w * k, h * k), Image.NEAREST)
    W, H = mask.width, mask.height
    grad = Image.new("RGBA", (W, H))
    gd = ImageDraw.Draw(grad)
    for y in range(H):
        gd.line([(0, y), (W, y)], fill=mix(st["fill"], st["fill2"], y / max(1, H - 1)) + (255,))
    body = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    body.paste(grad, (0, 0), mask)
    o = k  # outline thickness in px
    out = Image.new("RGBA", (W + 2 * o, H + 2 * o + o), (0, 0, 0, 0))
    edge = mask.filter(ImageFilter.MaxFilter(2 * o + 1)) if o > 0 else mask
    big = Image.new("L", out.size, 0)
    big.paste(mask.filter(ImageFilter.MaxFilter(3)), (o, o))
    big = big.filter(ImageFilter.MaxFilter(2 * o - 1 if o > 1 else 3))
    shadow = Image.new("L", out.size, 0)
    shadow.paste(big, (0, o))
    out.paste(Image.new("RGBA", out.size, st["outline"] + (150,)), (0, 0), shadow)
    out.paste(Image.new("RGBA", out.size, st["outline"] + (255,)), (0, 0), big)
    out.alpha_composite(body, (o, o))
    del edge
    return out


def font_atlas(style):
    imgs = [(g, glyph_image(g, style)) for g in GLYPHS]
    H = max(i.height for _, i in imgs)
    W = sum(i.width for _, i in imgs) + len(imgs)
    atlas = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    x, rects = 0, {}
    for g, i in imgs:
        atlas.alpha_composite(i, (x, H - i.height))
        rects[g] = {"x": x, "y": H - i.height, "w": i.width, "h": i.height, "advance": i.width - 3 * STYLES[style]["scale"]}
        x += i.width + 1
    return atlas, rects


# ---------- main ----------

def save(img, *path):
    p = os.path.join(OUT, *path)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    img.save(p)
    return p.replace("\\", "/")


def main():
    man = {"version": "hit_fx_" + VERSION, "sheets": {}, "particles": {}, "screen": {}, "font": {}}

    def sheet(name, frames, fps, blend, size_m, use, **extra):
        path = save(strip(frames), "Sheets", name + ".png")
        man["sheets"][name] = dict(file=path, frames=len(frames), frame_w=frames[0].width, frame_h=frames[0].height,
                                   fps=fps, loop=extra.pop("loop", False), blend=blend, size_m=size_m, use=use, **extra)
        return frames

    sheet("slash_trail", slash_frames(), 30, "additive", [1.6, 1.0],
          "검 휘두르기 궤적. 플레이어 앞, 공격 방향으로 회전. 공격 클립 시작 0.08초 뒤 재생", billboard=False)
    sheet("hit_flash", flash_frames(), 30, "additive", [0.9, 0.9], "모든 타격 순간의 섬광. 맞은 지점(적 가슴 높이)")
    groups = {
        "fur": ("wolf", [fur(i) for i in range(4)], "늑대 털 조각", 0.0, "alpha"),
        "jelly": ("slime", [jelly(i) for i in range(4)], "슬라임 젤리 방울", 0.25, "alpha"),
        "smoke": ("shadow", [smoke(i) for i in range(4)], "그림자 검은 연기", -0.05, "alpha"),
        "spark": ("raider", [spark(i) for i in range(4)], "약탈자 금속 불꽃", 0.12, "additive"),
        "chip": ("default", [shard(i) for i in range(4)], "기본 파편(그 밖의 적)", 0.1, "additive"),
    }
    burst_imgs = {}
    for name, (enemy, parts, use, gravity, blend) in groups.items():
        files = [save(p, "Particles", "%s_%d.png" % (name, i)) for i, p in enumerate(parts)]
        man["particles"][name] = {"enemy": enemy, "files": files, "blend": blend, "size_m": 0.16, "count": [6, 9],
                                  "speed_mps": [1.6, 3.2], "gravity_mps2": round(-9.0 * gravity * 4, 2),
                                  "life_s": [0.35, 0.6], "use": use}
        burst_imgs[name] = sheet("burst_" + name, burst_frames(parts, gravity=gravity, seed=len(name)), 24, blend,
                                 [1.0, 1.0], use + " 묶음(파티클 대신 시트로 쓸 때)", enemy=enemy)
    sheet("defeat_dust", puff_frames(8, 192, (244, 238, 226), (186, 174, 156), 9, 0.3, 0.12, 170, seed=4), 16, "alpha",
          [1.6, 1.6], "적이 쓰러질 때 먼지. 적 색으로 곱해서 써도 된다(tint)", tint="enemy")
    sheet("defeat_smoke", puff_frames(8, 192, (96, 78, 112), (20, 14, 28), 10, 0.3, 0.2, seed=5), 14, "alpha",
          [1.8, 1.8], "그림자 적이 쓰러질 때 검은 연기")
    sheet("dodge_dust", puff_frames(6, 160, (230, 214, 184), (170, 148, 118), 7, 0.36, 0.02, 160, seed=6, ground=True),
          18, "alpha", [1.3, 1.3], "회피 시작 지점 발밑 흙먼지(바닥에 붙여 그림)")
    sheet("loot_sparkle", sparkle_frames(), 10, "additive", [0.6, 0.6],
          "떨어진 전리품 위 반짝임(반복). 등급 색으로 곱한다", loop=True, tint="grade")
    man["screen"]["hurt_vignette"] = {
        "file": save(vignette(), "Screen", "hurt_vignette.png"), "use": "플레이어가 맞을 때 화면 가장자리",
        "stretch": "full_screen", "blend": "alpha",
        "curve": "맞는 순간 불투명도 0.85, 0.45초 동안 0으로. 체력 25% 이하면 0.25~0.4로 천천히 맥박"}
    words = {}
    for style in STYLES:
        atlas, rects = font_atlas(style)
        man["font"][style] = {"file": save(atlas, "Font", "damage_%s.png" % style), "glyphs": rects}
    for key, (text, style) in WORDS.items():
        words[key] = {"file": save(glyph_image(text, style), "Font", key + ".png"), "text": text}
    man["font_words"] = words
    man["font_note"] = "Galmuri11(SIL OFL 1.1)로 픽셀 글자를 그려 키웠다. 숫자는 advance만큼 띄워 이어 붙인다"
    with open(os.path.join(OUT, "fx_manifest_" + VERSION + ".json"), "w", encoding="utf-8") as f:
        json.dump(man, f, ensure_ascii=False, indent=2)
    preview(man)
    print("FX_DONE", len(man["sheets"]), len(man["particles"]))


def preview(man):
    rows = []
    font = ImageFont.truetype(FONT, 12)
    for name, s in man["sheets"].items():
        img = Image.open(s["file"])
        rows.append((name + " · " + s["use"][:30], img, s["blend"]))
    W = 1500
    H = sum(min(r[1].height, 200) + 34 for r in rows) + 420
    sheet = Image.new("RGBA", (W, H), (46, 52, 50, 255))
    d = ImageDraw.Draw(sheet)
    y = 10
    for title, img, blend in rows:
        d.text((12, y), title, font=font, fill=(236, 228, 210))
        y += 20
        k = min(1.0, 200 / img.height, (W - 24) / img.width)
        im = img.resize((int(img.width * k), int(img.height * k)), Image.LANCZOS)
        if blend == "additive":  # show additive frames on a darker strip, as they would read in game
            sheet.paste((26, 30, 30, 255), [12, y, 12 + im.width, y + im.height])
        sheet.alpha_composite(im, (12, y))
        y += im.height + 14
    d.text((12, y), "파티클 · 피격 화면 · 데미지 숫자", font=font, fill=(236, 228, 210))
    y += 22
    x = 12
    for name, p in man["particles"].items():
        for f in p["files"]:
            im = Image.open(f).resize((64, 64), Image.LANCZOS)
            sheet.alpha_composite(im, (x, y))
            x += 70
    v = Image.open(man["screen"]["hurt_vignette"]["file"]).resize((320, 180))
    base = Image.new("RGBA", (320, 180), (110, 140, 96, 255))
    base.alpha_composite(v)
    sheet.alpha_composite(base, (W - 340, y))
    y += 200
    x = 12
    for style, fdata in man["font"].items():
        atlas = Image.open(fdata["file"])
        for txt in ("128", "-37", "+25"):
            for ch in txt:
                g = fdata["glyphs"][ch]
                sheet.alpha_composite(atlas.crop((g["x"], g["y"], g["x"] + g["w"], g["y"] + g["h"])), (x, y))
                x += g["advance"]
            x += 30
        x += 20
    y += 70
    x = 12
    for key, wd in man["font_words"].items():
        im = Image.open(wd["file"])
        sheet.alpha_composite(im, (x, y))
        x += im.width + 30
    save(sheet.convert("RGB"), "Preview", "hit_fx_preview_" + VERSION + ".png")


if __name__ == "__main__":
    main()
