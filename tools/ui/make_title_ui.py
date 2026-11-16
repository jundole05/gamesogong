"""Title screen art for the 1280x720 game canvas: logo, painted dawn background
(parallax layers), menu buttons, save slot cards, region thumbnails and mockups.

Run with the project's Python (Pillow, numpy):
  python tools/ui/make_title_ui.py

Writes to Resources/UI/Title_v001:
  Background/title_bg_v001.png        flattened 1280x720 background (fallback)
  Background/layer_sky_v001.png       1344x720 parallax layers (32 px margin each
  Background/layer_far_v001.png         side). far/valley/near are transparent
  Background/layer_valley_v001.png      above their silhouettes and are drawn
  Background/layer_near_v001.png        in this order over the opaque sky
  Background/glow_seraph_v001.png     additive glow of the wreck (pulse it)
  Background/mist_band_v001.png       1024x160 horizontally tileable mist
  Background/shade_v001.png           1280x720 legibility shade for the menu side
  Background/mote_v001.png            32 px soft lantern mote for particles
  Logo/title_logo_v001.png            title logo 640x300
  Buttons/button_*.png                9-slice menu buttons 128x48 (corner 16)
  Buttons/menu_marker_v001.png        glowing shard shown left of the hovered item
  Saves/save_*.png                    save card frames, thumbnail frame, badges
  Saves/Thumbs/thumb_*.png            320x180 region thumbnails for save cards
  Saves/Icons/icon_*.png              24 px save card icons
  Panels/panel_frame_v001.png         9-slice panel 192 px (corner 40)
  Panels/dialog_frame_v001.png        9-slice dialog 128 px (corner 24)
  title_layout_v001.json              rectangles of every element in canvas pixels
  title_mockup_v001.png               main menu
  title_saves_mockup_v001.png         load panel with filled and empty slots
  title_confirm_mockup_v001.png       overwrite confirmation over the save panel
"""

import json
import math
import os

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "Resources", "UI", "Title_v001")
GAME_FONT = os.path.join(ROOT, "Resources", "Fonts", "Galmuri11", "Galmuri11.ttf")
LOGO_FONT = "C:/Windows/Fonts/batang.ttc"
W, H = 1280, 720
PAD = 32
LW = W + PAD * 2
HORIZON = 432

BRONZE, BRONZE_D, GOLD_T = (176, 138, 82), (96, 72, 44), (241, 211, 156)
CYAN, CYAN_L = (96, 214, 230), (196, 248, 252)
WARM = (255, 196, 118)
TEXT = (236, 229, 210)
DIM = (150, 160, 158)


# ---------------------------------------------------------------- helpers
def path(*parts):
    p = os.path.join(OUT, *parts)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    return p


def save(img, *parts):
    img.save(path(*parts), optimize=True)


def gfont(size):
    return ImageFont.truetype(GAME_FONT, size)


def lfont(size):
    return ImageFont.truetype(LOGO_FONT, size, index=0)


def mix(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def gradient(stops, n):
    """stops: [(pos 0..1, rgb)] -> (n, 3) float array"""
    pos = np.array([s[0] for s in stops])
    cols = np.array([s[1] for s in stops], np.float32)
    t = np.linspace(0, 1, n)
    return np.stack([np.interp(t, pos, cols[:, i]) for i in range(3)], axis=1)


def noise2(w, h, seed, scale=8, sx=1.0, sy=1.0):
    rng = np.random.default_rng(seed)
    gw, gh = max(2, int(w / (scale * sx)) + 2), max(2, int(h / (scale * sy)) + 2)
    small = rng.random((gh, gw)).astype(np.float32)
    img = Image.fromarray(np.uint8(small * 255)).resize((w, h), Image.BICUBIC)
    return np.asarray(img, np.float32) / 255.0


def fbm2(w, h, seed, scale=64, octaves=4, sx=1.0, sy=1.0):
    total, amp, norm = np.zeros((h, w), np.float32), 1.0, 0.0
    for o in range(octaves):
        total += noise2(w, h, seed + o * 17, max(1, scale / (2 ** o)), sx, sy) * amp
        norm += amp
        amp *= 0.5
    return total / norm


def ridge(n, seed, octaves=5, base_period=320.0):
    """1D fractal noise in [-1, 1] for n samples."""
    rng = np.random.default_rng(seed)
    x = np.arange(n, dtype=np.float32)
    out, amp, norm = np.zeros(n, np.float32), 1.0, 0.0
    period = base_period
    for _ in range(octaves):
        pts = int(n / period) + 3
        vals = rng.uniform(-1, 1, pts)
        xs = np.arange(pts) * period
        # smooth (cosine) interpolation between control points
        i = np.clip((x // period).astype(int), 0, pts - 2)
        f = (x - xs[i]) / period
        f = (1 - np.cos(f * math.pi)) / 2
        out += (vals[i] * (1 - f) + vals[i + 1] * f) * amp
        norm += amp
        amp *= 0.5
        period /= 2.1
    return out / norm


def layer_from_mask(mask, color_rgb):
    """mask: float (h,w) 0..1, color_rgb: (h,w,3) float or tuple."""
    h, w = mask.shape
    arr = np.zeros((h, w, 4), np.float32)
    arr[..., :3] = color_rgb
    arr[..., 3] = np.clip(mask, 0, 1) * 255
    return Image.fromarray(np.uint8(np.clip(arr, 0, 255)), "RGBA")


def glow(img, radius, strength=1.0):
    g = img.filter(ImageFilter.GaussianBlur(radius))
    if strength != 1.0:
        a = np.asarray(g, np.float32)
        a[..., 3] = np.clip(a[..., 3] * strength, 0, 255)
        g = Image.fromarray(np.uint8(a), "RGBA")
    return g


def add_light(base, light):
    """Additive blend of an RGBA light layer (premultiplied by alpha) onto RGBA base."""
    b = np.asarray(base, np.float32)
    lgt = np.asarray(light, np.float32)
    a = lgt[..., 3:4] / 255.0
    b[..., :3] = np.clip(b[..., :3] + lgt[..., :3] * a, 0, 255)
    return Image.fromarray(np.uint8(b), "RGBA")


def text_center(d, cx, y, s, f, fill, shadow=True):
    w = d.textlength(s, font=f)
    if shadow:
        d.text((cx - w / 2 + 1, y + 2), s, font=f, fill=(4, 8, 12, 200))
    d.text((cx - w / 2, y), s, font=f, fill=fill)


def text_left(d, x, y, s, f, fill, shadow=True):
    if shadow:
        d.text((x + 1, y + 2), s, font=f, fill=(4, 8, 12, 200))
    d.text((x, y), s, font=f, fill=fill)


def text_right(d, x, y, s, f, fill, shadow=True):
    text_left(d, x - d.textlength(s, font=f), y, s, f, fill, shadow)


# ---------------------------------------------------------------- background
SKY_STOPS = [
    (0.00, (11, 17, 38)),
    (0.30, (28, 42, 74)),
    (0.48, (62, 74, 108)),
    (0.56, (128, 112, 132)),
    (0.60, (206, 146, 122)),
    (0.64, (240, 186, 142)),
    (1.00, (246, 206, 160)),
]


def make_sky():
    col = gradient(SKY_STOPS, H)
    arr = np.repeat(col[:, None, :], LW, axis=1)
    # dawn glow behind the wreck, slightly right of centre
    yy, xx = np.mgrid[0:H, 0:LW].astype(np.float32)
    sun = np.exp(-(((xx - (PAD + 900)) / 420) ** 2 + ((yy - HORIZON) / 150) ** 2))
    arr += sun[..., None] * np.array([70, 40, 18], np.float32)
    # clouds: stretched noise bands, dark tops with warm underside
    n = fbm2(LW, H, 11, 90, 4, sx=3.5, sy=0.6)
    band = np.exp(-((yy - 250) / 90) ** 2) * 0.9 + np.exp(-((yy - 360) / 40) ** 2) * 0.7
    cloud = np.clip((n - 0.52) * 4.0, 0, 1) * band
    lit = np.clip((yy - 200) / 200, 0, 1)
    ccol = (np.array([40, 46, 72], np.float32)[None, None] * (1 - lit[..., None]) +
            np.array([186, 120, 118], np.float32)[None, None] * lit[..., None])
    arr = arr * (1 - cloud[..., None] * 0.75) + ccol * cloud[..., None] * 0.75
    # stars, fading toward the horizon
    rng = np.random.default_rng(5)
    img = Image.fromarray(np.uint8(np.clip(arr, 0, 255))).convert("RGBA")
    stars = Image.new("RGBA", (LW, H), (0, 0, 0, 0))
    sd = ImageDraw.Draw(stars)
    for _ in range(260):
        x, y = rng.uniform(0, LW), rng.uniform(0, 260) ** 1.0
        fade = max(0.0, 1 - y / 270) * (1 - cloud[int(y), int(x)])
        a = int(rng.uniform(60, 220) * fade)
        r = 1.6 if rng.random() < 0.06 else 0.7
        sd.ellipse([x - r, y - r, x + r, y + r], fill=(230, 236, 255, a))
    img = Image.alpha_composite(img, stars)
    img = Image.alpha_composite(img, glow(stars, 2, 0.7))
    return img


def mountains(seed, base, amp, color, haze, fog_to, softness=0.0):
    h = ridge(LW, seed, 6, 260)
    top = base - (h * 0.5 + 0.5) * amp
    yy = np.arange(H, dtype=np.float32)[:, None]
    mask = np.clip(yy - top[None, :] + 0.5, 0, 1)
    # vertical shade: lit tops, fog at the feet
    t = np.clip((yy - top[None, :]) / 120.0, 0, 1)
    rim = np.clip(1 - (yy - top[None, :]) / 6.0, 0, 1) * mask
    fog = np.clip((yy - (base - 30)) / 60.0, 0, 1)
    col = (np.array(color, np.float32) * (1 - t[..., None] * 0.2))
    col = col * (1 - fog[..., None]) + np.array(fog_to, np.float32) * fog[..., None]
    col = col + np.array(haze, np.float32) * rim[..., None] * 0.35
    lay = layer_from_mask(mask, col)
    if softness:
        lay = lay.filter(ImageFilter.GaussianBlur(softness))
    return lay


def seraph(layer, glow_layer):
    """The fallen wreck of the Seraph: a broken halo and crystal blades with cyan
    seams, half sunk into the far forest."""
    d = ImageDraw.Draw(layer)
    gd = ImageDraw.Draw(glow_layer)
    cx, cy = PAD + 912, 352
    body = (34, 40, 62, 255)
    edge = (70, 82, 112, 255)
    # broken halo: elliptical arc segments, tilted
    rot = math.radians(-14)

    def ring_pt(a, rx, ry):
        x, y = math.cos(a) * rx, math.sin(a) * ry
        return (cx + x * math.cos(rot) - y * math.sin(rot), cy + x * math.sin(rot) + y * math.cos(rot) - 40)

    for a0, a1 in ((150, 262), (276, 338), (350, 392)):
        outer = [ring_pt(math.radians(a), 190, 74) for a in np.linspace(a0, a1, 40)]
        inner = [ring_pt(math.radians(a), 172, 62) for a in np.linspace(a1, a0, 40)]
        d.polygon(outer + inner, fill=body)
        d.line(outer, fill=edge, width=2)
        seam = [ring_pt(math.radians(a), 181, 68) for a in np.linspace(a0 + 3, a1 - 3, 40)]
        gd.line(seam, fill=CYAN + (255,), width=3)
        d.line(seam, fill=CYAN_L + (255,), width=1)
    # crystal blades rising from the ground
    blades = [
        (cx - 70, 438, -0.30, 210, 34),
        (cx - 10, 440, 0.06, 286, 44),
        (cx + 58, 438, 0.28, 236, 36),
        (cx + 120, 440, 0.52, 150, 28),
        (cx - 128, 440, -0.62, 120, 24),
    ]
    for bx, by, lean, length, width in blades:
        tx, ty = bx + math.sin(lean) * length, by - math.cos(lean) * length
        nx, ny = math.cos(lean), math.sin(lean)
        poly = [
            (bx - nx * width / 2, by - ny * width / 2),
            (bx + (tx - bx) * 0.72 - nx * width * 0.42, by + (ty - by) * 0.72 - ny * width * 0.42),
            (tx, ty),
            (bx + (tx - bx) * 0.64 + nx * width * 0.46, by + (ty - by) * 0.64 + ny * width * 0.46),
            (bx + nx * width / 2, by + ny * width / 2),
        ]
        d.polygon(poly, fill=body)
        # lit facet on the dawn side
        d.polygon([poly[2], poly[3], poly[4], (bx, by)], fill=(46, 54, 80, 255))
        d.line([poly[0], poly[1], poly[2]], fill=edge, width=1)
        # seam down the blade
        seam = [(bx + (tx - bx) * f + nx * math.sin(f * 9) * 3, by + (ty - by) * f + ny * math.sin(f * 9) * 3)
                for f in np.linspace(0.05, 0.9, 12)]
        gd.line(seam, fill=CYAN + (255,), width=4)
        d.line(seam, fill=CYAN_L + (255,), width=1)
        gd.ellipse([tx - 5, ty - 5, tx + 5, ty + 5], fill=CYAN_L + (255,))
    # faint beam straight up from the heart of the wreck
    beam = Image.new("RGBA", layer.size, (0, 0, 0, 0))
    bd = ImageDraw.Draw(beam)
    bd.polygon([(cx - 10, 420), (cx + 10, 420), (cx + 50, 0), (cx - 50, 0)], fill=CYAN + (46,))
    beam = beam.filter(ImageFilter.GaussianBlur(22))
    glow_layer.alpha_composite(beam)
    # ground glow where it sinks into the forest
    pool = Image.new("RGBA", layer.size, (0, 0, 0, 0))
    ImageDraw.Draw(pool).ellipse([cx - 150, 420, cx + 150, 456], fill=CYAN + (70,))
    glow_layer.alpha_composite(pool.filter(ImageFilter.GaussianBlur(14)))


def conifer(d, x, base, h, color, rng):
    w = h * rng.uniform(0.32, 0.42)
    tiers = 4
    for i in range(tiers):
        t0 = i / tiers
        top = base - h * (1 - t0 * 0.78) if i else base - h
        y_bot = base - h * (0.62 - i * 0.2)
        hw = w * (0.36 + i * 0.2)
        jitter = rng.uniform(-2, 2)
        d.polygon([(x + jitter, top), (x - hw, y_bot), (x + hw, y_bot)], fill=color)
    d.rectangle([x - h * 0.03, base - h * 0.12, x + h * 0.03, base], fill=color)


def forest_band(seed, base, height, color, density, xrange=(0, LW), bias=None, fill_below=True):
    lay = Image.new("RGBA", (LW, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    rng = np.random.default_rng(seed)
    hill = ridge(LW, seed + 3, 4, 300) * 10
    x = xrange[0]
    while x < xrange[1]:
        dens = density * (bias(x) if bias else 1.0)
        if dens > 0.05 and rng.random() < dens:
            hh = height * rng.uniform(0.6, 1.25)
            conifer(d, x, base + hill[int(min(LW - 1, x))] + rng.uniform(-4, 4), hh, color, rng)
        x += rng.uniform(5, 11)
    # solid underbrush below the trunks
    x0, x1 = int(xrange[0]), int(min(LW, xrange[1]))
    pts = [(xx, base + hill[min(LW - 1, xx)] - height * 0.22) for xx in range(x0, x1 + 8, 8)]
    if fill_below:
        d.polygon(pts + [(pts[-1][0], H), (x0, H)], fill=color)
    else:  # a thin skirt only, so the meadow in front stays visible
        d.polygon(pts + [(p[0], p[1] + height * 0.3) for p in reversed(pts)], fill=color)
    return lay


def river_mask():
    """Ford river: wide at the bottom centre, winding to the horizon."""
    yy = np.arange(H, dtype=np.float32)
    t = np.clip((yy - 452) / (H - 452), 0, 1)  # 0 at far, 1 at bottom
    centre = PAD + 790 - 150 * t ** 1.3 + 40 * np.sin(t * 5.2)
    half = 6 + 190 * t ** 1.7
    xx = np.arange(LW, dtype=np.float32)[None, :]
    m = np.clip(half[:, None] - np.abs(xx - centre[:, None]), 0, 1)
    m[yy < 452] = 0
    return m, centre, half


def house(d, x, y, w, h, roof, wall, win, rng, lights):
    rh = h * 0.7
    d.rectangle([x, y - h, x + w, y], fill=wall)
    # timber frame and a shaded side
    d.rectangle([x + w * 0.7, y - h, x + w, y], fill=tuple(int(c * 0.8) for c in wall[:3]) + (255,))
    d.line([x, y - h * 0.5, x + w, y - h * 0.5], fill=roof, width=1)
    d.polygon([(x - 4, y - h), (x + w / 2, y - h - rh), (x + w + 4, y - h)], fill=roof)
    # dawn light catching the right slope of the roof
    d.line([(x + w / 2, y - h - rh), (x + w + 4, y - h)], fill=(150, 104, 86, 255), width=1)
    if rng.random() < 0.6:
        cxp = x + w * rng.uniform(0.62, 0.8)
        d.rectangle([cxp, y - h - rh * 0.8, cxp + 4, y - h - rh * 0.35], fill=roof)
    door = x + w * rng.uniform(0.15, 0.55)
    d.rectangle([door, y - h * 0.42, door + max(5, w * 0.1), y], fill=(24, 18, 18, 255))
    slots = max(1, int(w // 18))
    for i in range(slots):
        if rng.random() < 0.65:
            wx = x + w * (i + 0.5) / slots - 3
            if abs(wx - door) < 8:
                continue
            wy = y - h * rng.choice([0.78, 0.4])
            d.rectangle([wx, wy, wx + 5, wy + 6], fill=win)
            d.line([wx + 2.5, wy, wx + 2.5, wy + 6], fill=(120, 70, 40, 255), width=1)
            lights.append((wx + 2.5, wy + 3, 9))


def windmill(d, x, base, color, gd):
    d.polygon([(x - 13, base), (x - 7, base - 64), (x + 7, base - 64), (x + 13, base)], fill=color)
    d.polygon([(x - 10, base - 64), (x, base - 76), (x + 10, base - 64)], fill=color)
    hub = (x, base - 60)
    for k in range(4):
        a = math.radians(28 + k * 90)
        tip = (hub[0] + math.cos(a) * 46, hub[1] + math.sin(a) * 46)
        side = (math.cos(a + 1.57) * 5, math.sin(a + 1.57) * 5)
        mid = (hub[0] + math.cos(a) * 14, hub[1] + math.sin(a) * 14)
        d.line([hub, tip], fill=color, width=2)
        d.polygon([mid, tip, (tip[0] + side[0], tip[1] + side[1]), (mid[0] + side[0], mid[1] + side[1])],
                  fill=color)
    gd.rectangle([x - 2, base - 40, x + 2, base - 35], fill=WARM + (255,))


def flag(d, x, base, h, cloth, pole=(30, 26, 24, 255), wave=0.0):
    d.line([(x, base), (x, base - h)], fill=pole, width=2)
    pts = []
    for i in range(9):
        f = i / 8
        pts.append((x + f * 26, base - h + 2 + math.sin(f * 4 + wave) * 2.2))
    pts += [(p[0], p[1] + 16) for p in reversed(pts)]
    d.polygon(pts, fill=cloth)


def make_valley(glow_layer):
    lay = Image.new("RGBA", (LW, H), (0, 0, 0, 0))
    # meadow ground with distance shading
    yy, xx = np.mgrid[0:H, 0:LW].astype(np.float32)
    ground_top = 446 + ridge(LW, 31, 4, 280)[None, :] * 6
    m = np.clip(yy - ground_top + 0.5, 0, 1)
    t = np.clip((yy - 446) / (H - 446), 0, 1)
    gcol = gradient([(0, (66, 72, 78)), (0.18, (42, 56, 52)), (0.6, (26, 38, 34)), (1, (14, 22, 22))], H)
    col = np.repeat(gcol[:, None, :], LW, axis=1)
    tex = fbm2(LW, H, 41, 26, 3, sx=2.5, sy=0.8)
    col *= (0.86 + tex[..., None] * 0.28)
    # warm rim of dawn light on the far fields
    col += (np.exp(-((yy - 452) / 10) ** 2) * 1.0)[..., None] * np.array([60, 40, 22], np.float32)
    ground = layer_from_mask(m, col)
    lay.alpha_composite(ground)

    # river reflecting the sky, with ripple streaks
    rm, centre, half = river_mask()
    sky = gradient(SKY_STOPS, H)
    refl_idx = np.clip(HORIZON + 24 - (yy - 452) * 0.32, 0, H - 1).astype(int)
    rcol = sky[refl_idx] * (0.62 - t[..., None] * 0.22) + np.array([14, 24, 40], np.float32)
    ripple = fbm2(LW, H, 51, 10, 2, sx=7, sy=0.22)
    rcol *= (0.82 + ripple[..., None] * 0.3)
    rcol += (np.clip(ripple - 0.62, 0, 1) * 2.6 * (0.3 + t * 0.7))[..., None] * np.array([150, 140, 130], np.float32)
    # cyan afterglow streak from the wreck on the water
    streak = np.exp(-((xx - (PAD + 860 - (yy - 452) * 0.55)) / 26) ** 2) * np.clip((yy - 452) / 120, 0, 1)
    rcol += streak[..., None] * np.array([20, 70, 80], np.float32)
    bank = np.clip((half[:, None] - np.abs(xx - centre[:, None])) / (4 + 18 * t), 0, 1)
    river = layer_from_mask(rm, rcol * (0.45 + 0.55 * bank[..., None] ** 0.7))
    lay.alpha_composite(river)
    d = ImageDraw.Draw(lay)
    gd = ImageDraw.Draw(glow_layer)
    # ford stepping stones across the river
    rng = np.random.default_rng(61)
    for row_y in (548, 556):
        c, hw = centre[row_y], half[row_y]
        x = c - hw + 10
        while x < c + hw - 10:
            sw = rng.uniform(12, 20)
            d.ellipse([x, row_y - 3, x + sw, row_y + 5], fill=(40, 44, 48, 255))
            d.ellipse([x + 2, row_y - 4, x + sw - 2, row_y + 1], fill=(92, 88, 86, 255))
            d.line([x + 3, row_y - 4, x + sw - 4, row_y - 4], fill=(196, 160, 130, 255), width=1)
            x += sw + rng.uniform(6, 12)

    # village on the right bank: houses, plaza flags, lantern strings
    lights = []
    rng = np.random.default_rng(71)
    roof, wall = (34, 28, 32, 255), (44, 38, 42, 255)
    win = WARM + (255,)
    vx = PAD + 860
    # far row on the rise, then a nearer row around the plaza
    for ox, ow, oh, oy in [(-40, 44, 22, 478), (14, 52, 26, 482), (76, 40, 20, 476), (128, 58, 28, 484),
                           (196, 46, 24, 480), (252, 62, 30, 486), (322, 44, 22, 478)]:
        house(d, vx + ox, oy, ow, oh, roof, wall, win, rng, lights)
    for ox, ow, oh, oy in [(-10, 86, 44, 548), (226, 92, 46, 552), (330, 70, 38, 540)]:
        house(d, vx + ox, oy, ow, oh, (28, 22, 26, 255), (38, 32, 36, 255), win, rng, lights)
    # windmill to the north, on the far rise
    windmill(d, PAD + 690, 462, (34, 30, 34, 255), gd)
    # plaza flags: Arkhel blue and Varka rusty red, facing each other
    flag(d, vx + 104, 548, 66, (64, 104, 168, 255), wave=0.4)
    flag(d, vx + 196, 550, 66, (148, 62, 46, 255), wave=1.6)
    # lantern string between the flags, and along the street
    for (x0, y0), (x1, y1), n in (((vx + 104, 488), (vx + 196, 490), 7), ((vx + 30, 508), (vx + 104, 488), 5),
                                   ((vx + 196, 490), (vx + 272, 510), 5)):
        pts = []
        for i in range(n + 1):
            f = i / n
            pts.append((x0 + (x1 - x0) * f, y0 + (y1 - y0) * f + math.sin(f * math.pi) * 12))
        d.line(pts, fill=(30, 26, 24, 255), width=1)
        for i, (px, py) in enumerate(pts[1:-1]):
            c = WARM if i % 3 else (255, 150, 110)
            d.ellipse([px - 2.5, py, px + 2.5, py + 6], fill=c + (255,))
            lights.append((px, py + 3, 10))
    # plaza: a lit patch of trodden ground between the flags
    plaza = Image.new("RGBA", lay.size, (0, 0, 0, 0))
    ImageDraw.Draw(plaza).ellipse([vx + 70, 536, vx + 240, 566], fill=WARM + (60,))
    glow_layer.alpha_composite(plaza.filter(ImageFilter.GaussianBlur(10)))
    for x, y, r in lights:
        gd.ellipse([x - r, y - r, x + r, y + r], fill=WARM + (150,))
    # bank shading along the river edges
    return lay


def make_near():
    lay = Image.new("RGBA", (LW, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    rng = np.random.default_rng(81)
    col = (8, 13, 14, 255)
    # grass bank silhouettes, low at the centre to keep the river open
    edge = ridge(LW, 83, 5, 180)
    for x in range(0, LW, 3):
        cdist = abs(x - (PAD + 640)) / 640
        top = H - 26 - (cdist ** 1.6) * 90 - edge[x] * 14
        d.line([(x, H), (x, top)], fill=col, width=4)
    for _ in range(900):
        x = rng.uniform(0, LW)
        cdist = abs(x - (PAD + 640)) / 640
        base = H - 20 - (cdist ** 1.6) * 90
        h = rng.uniform(10, 40) * (0.5 + cdist)
        lean = rng.uniform(-8, 8)
        d.line([(x, base + 10), (x + lean, base - h)], fill=col, width=2)
    # wooden lantern post on the right with a hanging lantern
    px = PAD + 1196
    d.rectangle([px - 5, 380, px + 5, H], fill=col)
    d.rectangle([px - 5, 384, px + 44, 391], fill=col)
    d.line([(px + 38, 391), (px + 38, 408)], fill=col, width=2)
    d.polygon([(px + 28, 408), (px + 48, 408), (px + 46, 436), (px + 30, 436)], fill=(255, 190, 110, 255))
    d.rectangle([px + 26, 404, px + 50, 409], fill=col)
    d.rectangle([px + 28, 435, px + 48, 440], fill=col)
    d.line([(px + 38, 409), (px + 38, 435)], fill=(150, 90, 50, 255), width=1)
    return lay


def make_mist():
    w, h = 1024, 160
    xs = np.arange(w, dtype=np.float32)[None, :] / w * 2 * math.pi
    ys = np.arange(h, dtype=np.float32)[:, None] / h
    rng = np.random.default_rng(91)
    n = np.zeros((h, w), np.float32)
    for k in range(1, 9):  # periodic in x: integer frequencies
        phase = rng.uniform(0, 2 * math.pi)
        vy = rng.uniform(2, 7)
        n += np.sin(xs * k + phase + np.sin(ys * vy + k) * 1.4) / k
    n = (n - n.min()) / (n.max() - n.min())
    env = np.sin(ys * math.pi) ** 1.6
    a = np.clip((n - 0.3) * 1.6, 0, 1) * env * 120
    arr = np.zeros((h, w, 4), np.uint8)
    arr[..., :3] = (196, 192, 206)
    arr[..., 3] = np.uint8(a)
    return Image.fromarray(arr, "RGBA").filter(ImageFilter.GaussianBlur(3))


def make_shade():
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    left = np.clip(1 - xx / 760, 0, 1) ** 1.5 * 0.78
    bottom = np.clip((yy - 560) / 160, 0, 1) ** 2 * 0.5
    top = np.clip(1 - yy / 120, 0, 1) ** 2 * 0.3
    vign = np.clip(((xx - W / 2) / (W * 0.62)) ** 2 + ((yy - H / 2) / (H * 0.7)) ** 2 - 0.55, 0, 1) * 0.55
    a = np.clip(left + bottom + top + vign, 0, 0.86)
    arr = np.zeros((H, W, 4), np.uint8)
    arr[..., :3] = (5, 9, 16)
    arr[..., 3] = np.uint8(a * 255)
    return Image.fromarray(arr, "RGBA")


def make_mote():
    s = 32
    yy, xx = np.mgrid[0:s, 0:s].astype(np.float32)
    r = np.sqrt((xx - 15.5) ** 2 + (yy - 15.5) ** 2) / 16
    a = np.clip(1 - r, 0, 1) ** 2.2
    core = np.clip(1 - r * 4, 0, 1)
    arr = np.zeros((s, s, 4), np.float32)
    arr[..., 0], arr[..., 1], arr[..., 2] = 255, 200 + core * 55, 130 + core * 125
    arr[..., 3] = np.clip(a + core, 0, 1) * 255
    return Image.fromarray(np.uint8(arr), "RGBA")


def make_background():
    sky = make_sky()
    glow_layer = Image.new("RGBA", (LW, H), (0, 0, 0, 0))
    haze = (240, 190, 150)
    far = Image.new("RGBA", (LW, H), (0, 0, 0, 0))
    far.alpha_composite(mountains(21, 400, 120, (98, 96, 124), haze, (176, 140, 136), 1.0))
    far.alpha_composite(mountains(23, 424, 90, (64, 70, 98), haze, (124, 108, 120), 0.6))
    seraph(far, glow_layer)
    # far shadow forest, denser to the right ("그림자 숲"), swallowing the wreck's feet
    far.alpha_composite(forest_band(25, 446, 46, (40, 48, 62, 255), 0.55,
                                    bias=lambda x: 0.35 + 0.9 * min(1, max(0, (x - 300) / 700))))
    valley = Image.new("RGBA", (LW, H), (0, 0, 0, 0))
    valley.alpha_composite(make_valley(glow_layer))
    # near tree line on the left bank, behind the meadow
    valley.alpha_composite(forest_band(27, 470, 70, (22, 32, 34, 255), 0.7, (0, PAD + 560), fill_below=False))
    near = make_near()

    glow_img = glow(glow_layer, 10)
    glow_img = Image.alpha_composite(glow_img, glow(glow_layer, 3, 0.8))
    return sky, far, valley, near, glow_img


# ---------------------------------------------------------------- logo
def make_logo():
    w, h = 640, 300
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    big, small = lfont(150), lfont(50)
    main_text, top_text = "잔광", "에르마린의"
    # text mask for the big word
    mask = Image.new("L", (w, h), 0)
    md = ImageDraw.Draw(mask)
    bw = md.textlength(main_text, font=big)
    bx, by = (w - bw) / 2, 76
    md.text((bx, by), main_text, font=big, fill=255, stroke_width=3, stroke_fill=255)
    tw = md.textlength(top_text, font=small)
    tx, ty = (w - tw) / 2, 18
    md.text((tx, ty), top_text, font=small, fill=255, stroke_width=1, stroke_fill=255)

    # outer afterglow (cyan) and dark outline
    glow_m = mask.filter(ImageFilter.GaussianBlur(16))
    g = Image.new("RGBA", (w, h), CYAN + (0,))
    g.putalpha(glow_m.point(lambda v: int(v * 0.75)))
    img.alpha_composite(g)
    outline = mask.filter(ImageFilter.MaxFilter(7))
    o = Image.new("RGBA", (w, h), (24, 16, 12, 0))
    o.putalpha(outline)
    img.alpha_composite(o, (0, 3))
    img.alpha_composite(o)
    # gilt fill: vertical gradient, bright upper edge, bronze foot
    grad = gradient([(0, (255, 244, 214)), (0.42, (241, 211, 156)), (0.56, (204, 156, 92)),
                     (0.8, (150, 102, 58)), (1, (224, 178, 110))], h)
    fill = np.repeat(grad[:, None, :], w, axis=1)
    tex = fbm2(w, h, 101, 6, 2)
    fill *= (0.92 + tex[..., None] * 0.14)
    f = Image.fromarray(np.uint8(np.clip(fill, 0, 255))).convert("RGBA")
    f.putalpha(mask)
    img.alpha_composite(f)
    # inner bevel highlight
    hi = ImageChops.subtract(mask, mask.transform(mask.size, Image.AFFINE, (1, 0, 0, 0, 1, 2)))
    hl = Image.new("RGBA", (w, h), (255, 250, 230, 0))
    hl.putalpha(hi.point(lambda v: int(v * 0.8)))
    img.alpha_composite(hl)

    # ornament: lines with a glowing shard emblem between top word and big word
    d = ImageDraw.Draw(img)
    yline = 270
    cx = w / 2
    for sgn in (-1, 1):
        x0, x1 = cx + sgn * 26, cx + sgn * 236
        d.line([(x0, yline), (x1, yline)], fill=BRONZE + (255,), width=2)
        d.line([(x0, yline + 4), (x0 + sgn * 150, yline + 4)], fill=BRONZE_D + (255,), width=1)
        d.polygon([(x1, yline - 4), (x1 + sgn * 8, yline), (x1, yline + 4)], fill=GOLD_T + (255,))
    shard = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    sdr = ImageDraw.Draw(shard)
    sdr.polygon([(cx, yline - 16), (cx + 10, yline), (cx, yline + 16), (cx - 10, yline)], fill=CYAN_L + (255,))
    img.alpha_composite(glow(shard, 8, 1.2))
    d.polygon([(cx, yline - 14), (cx + 9, yline), (cx, yline + 14), (cx - 9, yline)],
              fill=(214, 252, 255, 255), outline=(40, 90, 110, 255))
    d.line([(cx, yline - 10), (cx, yline + 10)], fill=(120, 220, 236, 255), width=1)
    return img


# ---------------------------------------------------------------- frames
def leather(w, h, top=(28, 36, 48), bottom=(14, 19, 27), seed=1):
    y = np.linspace(0, 1, h)[:, None, None]
    base = np.array(top, np.float32) * (1 - y) + np.array(bottom, np.float32) * y
    base = np.repeat(base, w, axis=1)
    base += (noise2(w, h, seed, 6)[..., None] - 0.5) * 12
    return Image.fromarray(np.uint8(np.clip(base, 0, 255))).convert("RGBA")


def rounded_mask(w, h, r):
    m = Image.new("L", (w, h), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, w - 1, h - 1], radius=r, fill=255)
    return m


def button(state):
    w, h, r = 128, 48, 8
    pal = {
        "normal": ((32, 42, 54), (16, 22, 30), BRONZE_D, (120, 98, 66)),
        "hover": ((58, 66, 70), (28, 34, 40), BRONZE, GOLD_T),
        "pressed": ((14, 20, 28), (22, 30, 40), BRONZE_D, BRONZE),
        "disabled": ((30, 33, 38), (20, 22, 26), (58, 56, 54), (74, 72, 68)),
    }[state]
    img = leather(w, h, pal[0], pal[1], seed=7)
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([0, 0, w - 1, h - 1], radius=r, outline=(6, 9, 13), width=2)
    d.rounded_rectangle([2, 2, w - 3, h - 3], radius=r - 2, outline=pal[2], width=2)
    if state != "pressed":
        d.line([8, 5, w - 9, 5], fill=pal[3] + (140,), width=1)
    else:
        d.line([8, h - 6, w - 9, h - 6], fill=pal[3] + (110,), width=1)
    if state == "hover":
        gl = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        ImageDraw.Draw(gl).rounded_rectangle([5, 5, w - 6, h - 6], radius=6, outline=WARM + (120,), width=5)
        img = Image.alpha_composite(img, gl.filter(ImageFilter.GaussianBlur(5)))
        d = ImageDraw.Draw(img)
        d.rounded_rectangle([2, 2, w - 3, h - 3], radius=r - 2, outline=GOLD_T, width=1)
    # small diamond studs on the side caps
    for cx in (10, w - 11):
        c = GOLD_T if state == "hover" else pal[3]
        d.polygon([(cx, h / 2 - 4), (cx + 4, h / 2), (cx, h / 2 + 4), (cx - 4, h / 2)], fill=c)
    img.putalpha(rounded_mask(w, h, r))
    return img


def menu_marker():
    s = 40
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    sh = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    ImageDraw.Draw(sh).polygon([(8, 20), (20, 9), (34, 20), (20, 31)], fill=CYAN + (255,))
    img.alpha_composite(glow(sh, 5, 1.1))
    d = ImageDraw.Draw(img)
    d.polygon([(10, 20), (20, 11), (31, 20), (20, 29)], fill=(214, 252, 255), outline=(40, 90, 110))
    d.line([(14, 20), (27, 20)], fill=(120, 220, 236), width=1)
    return img


def panel_frame(size=192, corner=40):
    img = leather(size, size, (26, 34, 46), (12, 17, 25), seed=13)
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, size - 1, size - 1], outline=BRONZE_D, width=6)
    d.rectangle([4, 4, size - 5, size - 5], outline=BRONZE, width=2)
    d.rectangle([12, 12, size - 13, size - 13], outline=(70, 56, 36), width=1)
    for cx, cy in ((14, 14), (size - 15, 14), (14, size - 15), (size - 15, size - 15)):
        d.ellipse([cx - 9, cy - 9, cx + 9, cy + 9], fill=BRONZE_D, outline=BRONZE, width=2)
        d.polygon([(cx, cy - 4), (cx + 4, cy), (cx, cy + 4), (cx - 4, cy)], fill=CYAN_L)
    return img


def dialog_frame(size=128):
    img = leather(size, size, (30, 38, 50), (16, 21, 29), seed=17)
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, size - 1, size - 1], outline=BRONZE_D, width=4)
    d.rectangle([3, 3, size - 4, size - 4], outline=BRONZE, width=1)
    for cx, cy in ((10, 10), (size - 11, 10), (10, size - 11), (size - 11, size - 11)):
        d.polygon([(cx, cy - 5), (cx + 5, cy), (cx, cy + 5), (cx - 5, cy)], fill=GOLD_T)
    return img


def save_card(state):
    w, h, r = 160, 96, 6
    pal = {
        "normal": ((26, 34, 44), (14, 19, 26), BRONZE_D, (110, 92, 64)),
        "hover": ((40, 50, 60), (20, 27, 35), BRONZE, GOLD_T),
        "selected": ((30, 52, 60), (16, 30, 36), (90, 170, 184), CYAN_L),
        "empty": ((18, 23, 30), (12, 16, 21), (52, 60, 66), (70, 78, 82)),
    }[state]
    img = leather(w, h, pal[0], pal[1], seed=19)
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([0, 0, w - 1, h - 1], radius=r, outline=(6, 9, 13), width=2)
    if state == "empty":  # dashed rim: an open slot
        for x in range(10, w - 10, 12):
            d.line([x, 3, x + 6, 3], fill=pal[2], width=2)
            d.line([x, h - 4, x + 6, h - 4], fill=pal[2], width=2)
        for y in range(10, h - 10, 12):
            d.line([3, y, 3, y + 6], fill=pal[2], width=2)
            d.line([w - 4, y, w - 4, y + 6], fill=pal[2], width=2)
    else:
        d.rounded_rectangle([2, 2, w - 3, h - 3], radius=r - 1, outline=pal[2], width=2)
        d.line([8, 5, w - 9, 5], fill=pal[3] + (120,), width=1)
    if state in ("hover", "selected"):
        c = WARM if state == "hover" else CYAN
        gl = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        ImageDraw.Draw(gl).rounded_rectangle([5, 5, w - 6, h - 6], radius=5, outline=c + (110,), width=6)
        img = Image.alpha_composite(img, gl.filter(ImageFilter.GaussianBlur(6)))
        d = ImageDraw.Draw(img)
        # corner filigree
        for cx, cy, sx, sy in ((6, 6, 1, 1), (w - 7, 6, -1, 1), (6, h - 7, 1, -1), (w - 7, h - 7, -1, -1)):
            d.line([(cx, cy), (cx + sx * 14, cy)], fill=pal[3], width=2)
            d.line([(cx, cy), (cx, cy + sy * 14)], fill=pal[3], width=2)
    img.putalpha(rounded_mask(w, h, r))
    return img


def thumb_frame():
    w, h = 160, 96  # wraps a 144x81 thumbnail: 8 px sides, 7 px top, 8 px bottom
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, w - 1, h - 1], outline=(6, 9, 13), width=2)
    d.rectangle([2, 2, w - 3, h - 3], outline=BRONZE_D, width=3)
    d.rectangle([5, 5, w - 6, h - 6], outline=BRONZE, width=1)
    for cx, cy in ((4, 4), (w - 5, 4), (4, h - 5), (w - 5, h - 5)):
        d.polygon([(cx, cy - 4), (cx + 4, cy), (cx, cy + 4), (cx - 4, cy)], fill=GOLD_T)
    return img


def badge(text, color):
    f = gfont(12)
    tw = int(ImageDraw.Draw(Image.new("RGBA", (1, 1))).textlength(text, font=f))
    w, h = tw + 22, 20
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.polygon([(0, 0), (w, 0), (w - 6, h / 2), (w, h), (0, h)], fill=color + (240,))
    d.line([(1, 1), (w - 2, 1)], fill=tuple(min(255, v + 60) for v in color), width=1)
    d.text((7, 3), text, font=f, fill=(250, 244, 228))
    return img


def small_icon(kind, s=24):
    img = Image.new("RGBA", (s * 2, s * 2), (0, 0, 0, 0))  # draw at 2x then downsample
    d = ImageDraw.Draw(img)
    k = 2
    P = lambda pts: [(x * k, y * k) for x, y in pts]  # noqa: E731
    if kind == "level":
        d.polygon(P([(12, 2), (15, 9), (22, 9), (16.5, 13.5), (18.5, 21), (12, 16.5), (5.5, 21), (7.5, 13.5),
                     (2, 9), (9, 9)]), fill=GOLD_T, outline=BRONZE_D)
    elif kind == "playtime":
        d.polygon(P([(5, 2), (19, 2), (13, 12), (19, 22), (5, 22), (11, 12)]), fill=(206, 190, 150),
                  outline=(70, 56, 36))
        d.polygon(P([(7, 4), (17, 4), (12, 11)]), fill=(240, 214, 150))
        d.polygon(P([(12, 15), (17, 20), (7, 20)]), fill=(240, 214, 150))
    elif kind == "coin":
        d.ellipse(P([(3, 3), (21, 21)]), fill=(222, 178, 80), outline=(120, 84, 34), width=2)
        d.ellipse(P([(7, 7), (17, 17)]), outline=(250, 222, 140), width=2)
    elif kind == "date":
        d.rectangle(P([(3, 5), (21, 21)]), fill=(210, 204, 190), outline=(70, 60, 50), width=2)
        d.rectangle(P([(3, 5), (21, 9)]), fill=(150, 62, 46))
        for gx in (7, 12, 17):
            for gy in (12, 16):
                d.rectangle(P([(gx - 1, gy - 1), (gx + 1, gy + 1)]), fill=(90, 80, 70))
    elif kind == "delete":
        d.rectangle(P([(6, 7), (18, 21)]), fill=(150, 72, 62), outline=(60, 24, 20), width=2)
        d.rectangle(P([(4, 4), (20, 7)]), fill=(186, 96, 82))
        d.rectangle(P([(9, 2), (15, 4)]), fill=(186, 96, 82))
        for gx in (9.5, 12, 14.5):
            d.line(P([(gx, 10), (gx, 18)]), fill=(240, 200, 190), width=2)
    elif kind in ("dawn", "morning", "noon", "evening", "night"):
        sky = {"dawn": (120, 110, 150), "morning": (120, 170, 210), "noon": (90, 160, 220),
               "evening": (210, 120, 90), "night": (30, 40, 80)}[kind]
        d.ellipse(P([(1, 1), (23, 23)]), fill=sky, outline=(20, 24, 30), width=2)
        if kind == "night":
            d.ellipse(P([(7, 6), (17, 16)]), fill=(240, 236, 210))
            d.ellipse(P([(10, 4), (20, 14)]), fill=sky)
        else:
            sy = {"dawn": 17, "morning": 11, "noon": 8, "evening": 16}[kind]
            d.ellipse(P([(8, sy - 4), (16, sy + 4)]), fill=(255, 226, 150))
        d.chord(P([(1, 1), (23, 23)]), 20, 160, fill=(40, 62, 50))
    return img.resize((s, s), Image.LANCZOS)


# ---------------------------------------------------------------- thumbnails
def thumb(kind, tint):
    w, h = 320, 180
    sky_stops = {
        "riverford": [(0, (40, 56, 90)), (0.55, (220, 160, 130)), (1, (240, 200, 160))],
        "pinewatch": [(0, (60, 90, 120)), (0.6, (170, 196, 200)), (1, (200, 214, 210))],
        "amberfield": [(0, (90, 120, 170)), (0.6, (240, 208, 150)), (1, (250, 226, 170))],
        "mistharbor": [(0, (70, 86, 104)), (0.6, (160, 172, 180)), (1, (190, 198, 204))],
        "emberhollow": [(0, (30, 22, 34)), (0.6, (140, 64, 48)), (1, (200, 100, 60))],
        "empty": [(0, (16, 22, 30)), (1, (24, 30, 40))],
    }[kind]
    col = gradient(sky_stops, h)
    img = Image.fromarray(np.uint8(np.repeat(col[:, None, :], w, axis=1))).convert("RGBA")
    d = ImageDraw.Draw(img)
    rng = np.random.default_rng(sum(map(ord, kind)))
    if kind == "empty":
        d.polygon([(160, 60), (178, 90), (160, 120), (142, 90)], outline=(70, 90, 100), width=2)
        return img
    t = np.array(tint, np.float32) / 255

    def hills(base, amp, color, seed):
        r = ridge(w, seed, 4, 120)
        pts = [(x, base - (r[x] * 0.5 + 0.5) * amp) for x in range(w)]
        d.polygon(pts + [(w, h), (0, h)], fill=color)

    far_c = tuple(int(c * 0.55 + 40) for c in tint)
    near_c = tuple(int(c * 0.45) for c in tint)
    hills(104, 40, far_c, 3)
    if kind == "riverford":
        hills(122, 14, near_c, 5)
        d.polygon([(150, 122), (176, 122), (230, h), (90, h)], fill=(84, 104, 136))
        for yy in range(128, h, 7):
            d.line([(163 - (yy - 122) * 0.9, yy), (163 + (yy - 122) * 0.4, yy)], fill=(150, 160, 180), width=1)
        d.line([(150, 123), (176, 123)], fill=(240, 210, 170), width=1)
        for i in range(4):
            x = 200 + i * 26
            d.rectangle([x, 106, x + 18, 120], fill=(56, 48, 50))
            d.polygon([(x - 2, 106), (x + 9, 96), (x + 20, 106)], fill=(40, 32, 36))
            d.rectangle([x + 6, 110, x + 10, 114], fill=WARM)
        windmill(d, 290, 112, (44, 38, 42), d)
        d.line([(214, 92), (214, 120)], fill=(30, 26, 24), width=1)
        d.rectangle([214, 92, 226, 100], fill=(64, 104, 168))
        d.line([(250, 92), (250, 120)], fill=(30, 26, 24), width=1)
        d.rectangle([250, 92, 262, 100], fill=(148, 62, 46))
    elif kind == "pinewatch":
        hills(130, 16, near_c, 7)
        for i in range(26):
            conifer(d, rng.uniform(0, w), rng.uniform(128, 160), rng.uniform(30, 60), (24, 44, 40), rng)
        d.rectangle([150, 64, 170, 132], fill=(60, 50, 44))
        d.polygon([(144, 64), (160, 46), (176, 64)], fill=(40, 34, 32))
        d.rectangle([154, 70, 166, 78], fill=WARM)
        d.line([(160, 46), (160, 34)], fill=(30, 26, 24), width=1)
        d.rectangle([160, 34, 172, 41], fill=(64, 104, 168))
    elif kind == "amberfield":
        for i in range(8):
            y = 112 + i * 9
            c = mix((214, 170, 80), (160, 120, 50), i / 8)
            d.polygon([(0, y), (w, y - 6), (w, y + 10), (0, y + 14)], fill=c)
            d.line([(0, y), (w, y - 6)], fill=(240, 210, 130), width=1)
        for x in (60, 120, 250):
            d.ellipse([x, 120, x + 26, 140], fill=(190, 140, 60), outline=(120, 86, 40))
        d.rectangle([200, 100, 232, 116], fill=(120, 70, 50))
        d.polygon([(196, 100), (216, 86), (236, 100)], fill=(80, 44, 36))
    elif kind == "mistharbor":
        d.rectangle([0, 120, w, h], fill=(110, 130, 144))
        for y in range(124, h, 6):
            d.line([(rng.uniform(0, 60), y), (rng.uniform(200, w), y)], fill=(150, 166, 176), width=1)
        d.rectangle([40, 112, 180, 117], fill=(54, 46, 42))
        for x in range(46, 180, 22):
            d.line([(x, 117), (x, 132)], fill=(40, 34, 30), width=3)
        d.polygon([(210, 128), (270, 128), (260, 138), (220, 138)], fill=(60, 48, 40))
        d.line([(240, 128), (240, 96)], fill=(50, 40, 34), width=2)
        d.polygon([(242, 98), (262, 124), (242, 124)], fill=(200, 196, 184))
        mist = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        ImageDraw.Draw(mist).rectangle([0, 96, w, 130], fill=(210, 214, 220, 120))
        img.alpha_composite(mist.filter(ImageFilter.GaussianBlur(10)))
        d = ImageDraw.Draw(img)
    elif kind == "emberhollow":
        hills(140, 30, (40, 26, 26), 9)
        glow_l = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        gd = ImageDraw.Draw(glow_l)
        for i in range(5):
            x = 60 + i * 50
            d.rectangle([x, 128, x + 22, 146], fill=(46, 30, 28))
            d.polygon([(x - 2, 128), (x + 11, 116), (x + 24, 128)], fill=(30, 20, 20))
            gd.ellipse([x + 4, 132, x + 18, 144], fill=(255, 120, 50, 200))
        img.alpha_composite(glow_l.filter(ImageFilter.GaussianBlur(6)))
        d = ImageDraw.Draw(img)
        for i in range(40):
            x, y = rng.uniform(40, 280), rng.uniform(40, 130)
            d.ellipse([x, y, x + 2, y + 2], fill=(255, 170, 90))
        smoke = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        ImageDraw.Draw(smoke).ellipse([120, 30, 220, 110], fill=(60, 50, 56, 110))
        img.alpha_composite(smoke.filter(ImageFilter.GaussianBlur(14)))
    # gentle tint wash and vignette so the five read as one set
    arr = np.asarray(img, np.float32)
    arr[..., :3] = arr[..., :3] * (0.85 + 0.15 * t)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    v = np.clip(((xx - w / 2) / (w * 0.6)) ** 2 + ((yy - h / 2) / (h * 0.7)) ** 2 - 0.4, 0, 1)
    arr[..., :3] *= (1 - v[..., None] * 0.5)
    return Image.fromarray(np.uint8(np.clip(arr, 0, 255)), "RGBA")


# ---------------------------------------------------------------- layout + mockups
MENU = [("continue", "이어하기"), ("new", "새로 시작"), ("load", "불러오기"),
        ("settings", "환경설정"), ("quit", "끝내기")]


def layout():
    lay = {
        "canvas": [W, H],
        "parallax_margin": PAD,
        "logo": [70, 54, 640, 300],
        "subtitle": [70, 352, 640, 26],
        "menu_buttons": {},
        "menu_marker_offset": [-46, 4],
        "version": [24, 690, 300, 18],
        "hint": [956, 690, 300, 18],
        "save_panel": [220, 52, 840, 616],
        "save_title": [460, 66, 360, 40],
        "save_cards": [],
        "save_close": [1008, 74, 30, 30],
        "save_back_button": [530, 588, 220, 44],
        "save_hint": [220, 638, 840, 16],
        "confirm_dialog": [420, 250, 440, 220],
        "confirm_yes": [452, 398, 176, 44],
        "confirm_no": [652, 398, 176, 44],
        "wreck_glow_centre": [912, 352],
        "mist_band_y": 404,
    }
    for i, (key, _) in enumerate(MENU):
        lay["menu_buttons"][key] = [110, 410 + i * 54, 300, 46]
    for i in range(4):
        y = 120 + i * 118
        card = {
            "slot": "auto" if i == 0 else i,
            "card": [260, y, 760, 108],
            "thumb_frame": [272, y + 6, 160, 96],
            "thumb": [280, y + 13, 144, 81],
            "title": [452, y + 14, 300, 22],
            "region": [452, y + 44, 300, 20],
            "stats_row": [452, y + 76, 500, 20],
            "date": [1000, y + 16, 0, 18],
            "badge": [280, y + 17],
            "delete": [976, y + 70, 28, 28],
        }
        lay["save_cards"].append(card)
    return lay


def nine(img_src, w, h, corner):
    """Pillow version of the game's NineSlice for the mockups."""
    sw, sh = img_src.size
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    sx = [0, corner, sw - corner, sw]
    sy = [0, corner, sh - corner, sh]
    tx = [0, corner, w - corner, w]
    ty = [0, corner, h - corner, h]
    for j in range(3):
        for i in range(3):
            if tx[i + 1] <= tx[i] or ty[j + 1] <= ty[j]:
                continue
            piece = img_src.crop((sx[i], sy[j], sx[i + 1], sy[j + 1]))
            piece = piece.resize((tx[i + 1] - tx[i], ty[j + 1] - ty[j]), Image.BICUBIC)
            out.alpha_composite(piece, (tx[i], ty[j]))
    return out


def compose_background(sky, far, valley, near, glow_img, mist, shade, shift=0):
    canvas = Image.new("RGBA", (W, H))
    # parallax: deeper layers move less (sky 0.1, far 0.3, valley 0.6, near 1.0)
    for layer, k in ((sky, 0.1), (far, 0.3)):
        canvas.alpha_composite(layer.crop((PAD + int(shift * k), 0, PAD + int(shift * k) + W, H)))
    canvas = add_light(canvas, glow_img.crop((PAD + int(shift * 0.3), 0, PAD + int(shift * 0.3) + W, H)))
    m = mist.crop((0, 0, 1024, 160)).resize((W, 160))
    canvas.alpha_composite(m, (0, 404 - 80))
    canvas.alpha_composite(valley.crop((PAD + int(shift * 0.6), 0, PAD + int(shift * 0.6) + W, H)))
    m2 = np.asarray(m.transpose(Image.FLIP_LEFT_RIGHT), np.float32)
    m2[..., 3] *= 0.45
    canvas.alpha_composite(Image.fromarray(np.uint8(m2), "RGBA"), (0, 600 - 80))
    canvas.alpha_composite(near.crop((PAD + int(shift), 0, PAD + int(shift) + W, H)))
    lantern = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(lantern).ellipse([1196 + 38 - 40, 422 - 40, 1196 + 38 + 40, 422 + 40], fill=WARM + (140,))
    canvas = add_light(canvas, lantern.filter(ImageFilter.GaussianBlur(18)))
    # a few motes as the game would spawn them
    mote = make_mote()
    rng = np.random.default_rng(7)
    for _ in range(26):
        x, y = rng.uniform(600, 1260), rng.uniform(330, 690)
        s = int(rng.uniform(8, 22))
        mm = mote.resize((s, s))
        a = np.asarray(mm, np.float32)
        a[..., 3] *= rng.uniform(0.3, 0.9)
        canvas = add_light(canvas, _place(Image.fromarray(np.uint8(a), "RGBA"), int(x), int(y)))
    canvas.alpha_composite(shade)
    return canvas


def _place(img, x, y):
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    layer.alpha_composite(img, (x - img.width // 2, y - img.height // 2))
    return layer


def draw_button(canvas, frames, rect, label, state, marker=None):
    x, y, w, h = rect
    canvas.alpha_composite(nine(frames[state], w, h, 16), (x, y))
    d = ImageDraw.Draw(canvas)
    f = gfont(22)
    col = {"normal": TEXT, "hover": (255, 236, 190), "pressed": GOLD_T, "disabled": (110, 112, 110)}[state]
    text_center(d, x + w / 2, y + (h - 22) / 2 - 1, label, f, col)
    if marker is not None and state == "hover":
        canvas.alpha_composite(marker, (x - 46, y + 3))


def mockup_menu(bg, logo, frames, marker, lay):
    c = bg.copy()
    lx, ly, _, _ = lay["logo"]
    c.alpha_composite(logo, (lx, ly))
    d = ImageDraw.Draw(c)
    text_center(d, lx + 320, lay["subtitle"][1], "휴전 27년, 두 진영 사이의 여울목", gfont(18), (200, 206, 196))
    states = {"continue": "normal", "new": "hover", "load": "normal", "settings": "normal", "quit": "normal"}
    for key, label in MENU:
        draw_button(c, frames, lay["menu_buttons"][key], label, states[key], marker)
    d = ImageDraw.Draw(c)
    text_left(d, 24, 690, "v0.1  ·  자동 저장: 1일째 저녁, 여울목", gfont(13), DIM)
    text_right(d, 1256, 690, "↑↓ 이동   Enter 선택   Esc 뒤로", gfont(13), DIM)
    return c


SAMPLE_SAVES = [
    {"slot": "auto", "title": "자동 저장", "region": "여울목", "thumb": "riverford", "day": 3, "seg": "evening",
     "seg_k": "저녁", "level": 6, "play": "2시간 14분", "coins": 340, "date": "2026.11.16  21:40"},
    {"slot": 1, "title": "칸 1", "region": "솔바람 초소", "thumb": "pinewatch", "day": 2, "seg": "morning",
     "seg_k": "아침", "level": 4, "play": "1시간 32분", "coins": 128, "date": "2026.11.15  18:02"},
    {"slot": 2, "title": "칸 2", "region": "잿불골", "thumb": "emberhollow", "day": 5, "seg": "night",
     "seg_k": "밤", "level": 9, "play": "4시간 05분", "coins": 912, "date": "2026.11.12  23:17"},
    None,
]


def draw_save_panel(c, assets, lay, hover_index=1, selected_index=None, mode="불러오기"):
    c.alpha_composite(Image.new("RGBA", (W, H), (5, 10, 16, 170)))
    px, py, pw, ph = lay["save_panel"]
    c.alpha_composite(nine(assets["panel"], pw, ph, 40), (px, py))
    d = ImageDraw.Draw(c)
    # title ribbon area
    tx, ty, tw, th = lay["save_title"]
    text_center(d, tx + tw / 2, ty + 6, mode, gfont(26), GOLD_T)
    d.line([(tx + 20, ty + 40), (tx + tw - 20, ty + 40)], fill=BRONZE_D, width=1)
    cx, cy, _, _ = lay["save_close"]
    d.ellipse([cx, cy, cx + 30, cy + 30], fill=(40, 30, 26), outline=BRONZE, width=2)
    d.line([(cx + 10, cy + 10), (cx + 20, cy + 20)], fill=GOLD_T, width=2)
    d.line([(cx + 20, cy + 10), (cx + 10, cy + 20)], fill=GOLD_T, width=2)
    for i, card in enumerate(lay["save_cards"]):
        data = SAMPLE_SAVES[i]
        x, y, w, h = card["card"]
        state = "empty" if data is None else ("selected" if i == selected_index else
                                               "hover" if i == hover_index else "normal")
        c.alpha_composite(nine(assets["card_" + state], w, h, 16), (x, y))
        fx, fy, _, _ = card["thumb_frame"]
        tx2, ty2, tw2, th2 = card["thumb"]
        thumb_img = assets["thumb_" + (data["thumb"] if data else "empty")].resize((tw2, th2), Image.LANCZOS)
        c.alpha_composite(thumb_img, (tx2, ty2))
        c.alpha_composite(assets["thumb_frame"], (fx, fy))
        d = ImageDraw.Draw(c)
        f20, f16, f14 = gfont(20), gfont(16), gfont(14)
        nx, ny = card["title"][0], card["title"][1]
        if data is None:
            text_left(d, nx, ny + 2, f"칸 {card['slot']}", f20, (140, 146, 144))
            text_left(d, nx, ny + 34, "비어 있음 — 여기에 새로 저장할 수 있습니다", f16, (110, 118, 118))
            continue
        title_col = (255, 236, 190) if state == "hover" else TEXT
        text_left(d, nx, ny, data["title"], f20, title_col)
        tw_title = d.textlength(data["title"], font=f20)
        text_left(d, nx + tw_title + 14, ny + 4, f"{data['day']}일째  {data['seg_k']}", f16, GOLD_T)
        c.alpha_composite(assets["icon_" + data["seg"]], (int(nx + tw_title + 14 + d.textlength(
            f"{data['day']}일째  {data['seg_k']}", font=f16) + 8), ny + 1))
        d = ImageDraw.Draw(c)
        text_left(d, nx, card["region"][1], data["region"], f16, (196, 214, 204))
        sx, sy = card["stats_row"][0], card["stats_row"][1]
        for icon, value in (("level", f"레벨 {data['level']}"), ("playtime", data["play"]),
                            ("coin", f"{data['coins']}")):
            c.alpha_composite(assets["icon_" + icon], (int(sx), sy - 3))
            d = ImageDraw.Draw(c)
            text_left(d, sx + 30, sy, value, f14, TEXT)
            sx += 30 + d.textlength(value, font=f14) + 26
        text_right(d, card["date"][0], card["date"][1], data["date"], f14, DIM)
        if data["slot"] == "auto":
            c.alpha_composite(assets["badge_auto"], tuple(card["badge"]))
        elif state in ("hover", "selected"):
            dx, dy, _, _ = card["delete"]
            c.alpha_composite(assets["icon_delete"], (dx + 2, dy + 2))
    d = ImageDraw.Draw(c)
    draw_button(c, assets["buttons"], lay["save_back_button"], "뒤로", "normal")
    d = ImageDraw.Draw(c)
    text_center(d, W / 2, lay["save_hint"][1], ("칸을 눌러 불러옵니다" if mode == "불러오기" else "칸을 눌러 저장합니다") + "   ·   휴지통: 저장 지우기", gfont(13), DIM)
    return c


def mockup_saves(bg, assets, lay):
    return draw_save_panel(bg.copy(), assets, lay)


def mockup_confirm(bg, assets, lay):
    c = draw_save_panel(bg.copy(), assets, lay, hover_index=None, selected_index=2, mode="저장하기")
    c.alpha_composite(Image.new("RGBA", (W, H), (5, 10, 16, 120)))
    x, y, w, h = lay["confirm_dialog"]
    c.alpha_composite(nine(assets["dialog"], w, h, 24), (x, y))
    d = ImageDraw.Draw(c)
    text_center(d, x + w / 2, y + 30, "칸 2에 덮어쓸까요?", gfont(24), GOLD_T)
    text_center(d, x + w / 2, y + 76, "잿불골 · 5일째 밤 · 레벨 9", gfont(16), TEXT)
    text_center(d, x + w / 2, y + 102, "이전 기록은 되돌릴 수 없습니다.", gfont(14), (220, 150, 130))
    draw_button(c, assets["buttons"], lay["confirm_yes"], "덮어쓰기", "hover")
    draw_button(c, assets["buttons"], lay["confirm_no"], "취소", "normal")
    return c


# ---------------------------------------------------------------- main
def main():
    sky, far, valley, near, glow_img = make_background()
    mist, shade, mote = make_mist(), make_shade(), make_mote()
    save(sky.convert("RGB"), "Background", "layer_sky_v001.png")
    save(far, "Background", "layer_far_v001.png")
    save(valley, "Background", "layer_valley_v001.png")
    save(near, "Background", "layer_near_v001.png")
    save(glow_img, "Background", "glow_seraph_v001.png")
    save(mist, "Background", "mist_band_v001.png")
    save(shade, "Background", "shade_v001.png")
    save(mote, "Background", "mote_v001.png")
    bg_plain = compose_background(sky, far, valley, near, glow_img, mist, Image.new("RGBA", (W, H)))
    save(bg_plain.convert("RGB"), "Background", "title_bg_v001.png")
    bg = Image.alpha_composite(bg_plain, shade)

    logo = make_logo()
    save(logo, "Logo", "title_logo_v001.png")
    frames = {s: button(s) for s in ("normal", "hover", "pressed", "disabled")}
    for s, img in frames.items():
        save(img, "Buttons", f"button_{s}_v001.png")
    marker = menu_marker()
    save(marker, "Buttons", "menu_marker_v001.png")

    assets = {"buttons": frames, "panel": panel_frame(), "dialog": dialog_frame(), "thumb_frame": thumb_frame()}
    save(assets["panel"], "Panels", "panel_frame_v001.png")
    save(assets["dialog"], "Panels", "dialog_frame_v001.png")
    save(assets["thumb_frame"], "Saves", "save_thumb_frame_v001.png")
    for s in ("normal", "hover", "selected", "empty"):
        assets["card_" + s] = save_card(s)
        save(assets["card_" + s], "Saves", f"save_card_{s}_v001.png")
    assets["badge_auto"] = badge("자동", (60, 110, 120))
    save(assets["badge_auto"], "Saves", "save_badge_auto_v001.png")
    tints = {"riverford": 0x657d5c, "pinewatch": 0x536e63, "amberfield": 0x8b855a,
             "mistharbor": 0x527784, "emberhollow": 0x79655d, "empty": 0x303840}
    for k, t in tints.items():
        img = thumb(k, ((t >> 16) & 255, (t >> 8) & 255, t & 255))
        assets["thumb_" + k] = img
        save(img, "Saves", "Thumbs", f"thumb_{k}_v001.png")
    for k in ("level", "playtime", "coin", "date", "delete", "dawn", "morning", "noon", "evening", "night"):
        assets["icon_" + k] = small_icon(k)
        save(assets["icon_" + k], "Saves", "Icons", f"icon_{k}_v001.png")

    lay = layout()
    with open(path("title_layout_v001.json"), "w", encoding="utf-8") as f:
        json.dump(lay, f, ensure_ascii=False, indent=2)
    save(mockup_menu(bg, logo, frames, marker, lay).convert("RGB"), "title_mockup_v001.png")
    save(mockup_saves(bg, assets, lay).convert("RGB"), "title_saves_mockup_v001.png")
    save(mockup_confirm(bg, assets, lay).convert("RGB"), "title_confirm_mockup_v001.png")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
