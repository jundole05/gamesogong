"""Seamless PBR texture library for game props, generated with numpy.

Every map is built from periodic noise (random spectra filtered and inverted
with an FFT), so the textures tile with no seam by construction. Each material
returns base colour (sRGB), tangent normal (OpenGL +Y) and glTF MR
(G roughness, B metallic) arrays plus the world size one repeat covers.

Used by make_game_props.py inside Blender; it only needs numpy.
"""

import numpy as np


def periodic_noise(n, rng, beta=2.0, low=1.0, high=None, aspect=(1.0, 1.0)):
    """Seamless fractal noise in [0, 1]. beta: spectral falloff, low/high: band in
    cycles per tile, aspect: stretch (x, y) - a large y value gives streaks along y."""
    fx = np.fft.fftfreq(n) * n * aspect[0]
    fy = np.fft.fftfreq(n) * n * aspect[1]
    kx, ky = np.meshgrid(fx, fy)
    r = np.sqrt(kx * kx + ky * ky)
    amp = np.where(r >= low, 1.0 / np.maximum(r, 1e-6) ** (beta / 2), 0.0)
    if high is not None:
        amp *= np.exp(-((r / high) ** 2))
    spec = (rng.normal(size=(n, n)) + 1j * rng.normal(size=(n, n))) * amp
    field = np.real(np.fft.ifft2(spec))
    field -= field.min()
    return field / max(field.max(), 1e-9)


def srgb(hex_colour):
    h = hex_colour.lstrip("#")
    return np.array([int(h[i : i + 2], 16) / 255.0 for i in (0, 2, 4)], dtype=np.float32)


def lerp(a, b, t):
    return a + (b - a) * t[..., None]


def normal_from_height(height, strength):
    """Tangent-space normal (OpenGL +Y up in texture V) from a periodic height map."""
    dx = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * 0.5
    dy = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * 0.5
    n = np.stack([-dx * strength, -dy * strength, np.ones_like(height)], axis=-1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return n * 0.5 + 0.5


def mr(roughness, metallic=0.0):
    out = np.zeros(roughness.shape + (3,), dtype=np.float32)
    out[..., 0] = 1.0
    out[..., 1] = np.clip(roughness, 0.0, 1.0)
    out[..., 2] = metallic
    return out


def grass_ground(n, rng):
    """Meadow ground seen from above: mixed greens, dry patches, blade speckle."""
    broad = periodic_noise(n, rng, beta=3.0, low=1, high=12)
    mid = periodic_noise(n, rng, beta=2.0, low=4, high=60)
    blades = periodic_noise(n, rng, beta=0.6, low=60, high=n / 3)
    dry = np.clip((periodic_noise(n, rng, beta=3.0, low=1, high=8) - 0.62) * 4.0, 0, 1)
    base = lerp(srgb("#4c6443"), srgb("#7b8858"), broad * 0.7 + mid * 0.3)
    base = lerp(base, srgb("#8f8a5a"), dry * 0.55)
    base = lerp(base, srgb("#3d5236"), np.clip((0.35 - blades) * 3, 0, 1) * 0.6)
    base = lerp(base, srgb("#93a066"), np.clip((blades - 0.75) * 4, 0, 1) * 0.5)
    height = blades * 0.6 + mid * 0.4
    return base, normal_from_height(height, 6.0), mr(0.9 - blades * 0.08)


def wood_planks(n, rng, boards=4):
    """Weathered planks. Grain runs along texture V; one tile = `boards` boards."""
    grain = periodic_noise(n, rng, beta=1.4, low=2, high=120, aspect=(1.0, 0.04))
    knots = np.clip((periodic_noise(n, rng, beta=3.5, low=3, high=10) - 0.8) * 5, 0, 1)
    u = (np.arange(n) / n)[None, :].repeat(n, axis=0)
    board = np.floor(u * boards)
    tone = rng.uniform(-0.12, 0.12, size=boards)[board.astype(int)]
    edge = np.abs((u * boards) % 1.0 - 0.5) * 2  # 1 at the board edge
    gap = np.clip((edge - 0.94) * 25, 0, 1)
    base = lerp(srgb("#795b42"), srgb("#a17d57"), np.clip(grain * 0.8 + 0.1 + tone, 0, 1))
    base = lerp(base, srgb("#4a3626"), np.clip(knots * 0.7 + gap, 0, 1))
    height = grain * 0.4 - gap * 1.5 - knots * 0.2
    return base, normal_from_height(height, 4.0), mr(0.78 + grain * 0.1)


def canvas(n, rng):
    """Woven linen with soft stains."""
    x = np.arange(n)[None, :].repeat(n, axis=0)
    y = x.T
    weave = 0.5 + 0.25 * np.sin(x * np.pi * 2 / 4) * np.sign(np.sin(y * np.pi * 2 / 8)) + 0.25 * np.sin(y * np.pi * 2 / 4)
    stains = periodic_noise(n, rng, beta=3.0, low=1, high=10)
    base = lerp(srgb("#b8a483"), srgb("#d6c7a3"), periodic_noise(n, rng, beta=2.0, low=2, high=40) * 0.6)
    base = lerp(base, srgb("#8d7b5c"), np.clip((stains - 0.6) * 2.5, 0, 1) * 0.5)
    base *= (0.94 + weave[..., None] * 0.06)
    return base, normal_from_height(weave * 0.3, 3.0), mr(0.92 - weave * 0.04)


def stone(n, rng):
    """Mossy grey fieldstone."""
    big = periodic_noise(n, rng, beta=2.6, low=1, high=24)
    fine = periodic_noise(n, rng, beta=1.0, low=20, high=n / 3)
    moss = np.clip((periodic_noise(n, rng, beta=3.0, low=1, high=8) - 0.65) * 3, 0, 1)
    base = lerp(srgb("#6b6e66"), srgb("#8d8f86"), big * 0.7 + fine * 0.3)
    base = lerp(base, srgb("#536b4a"), moss * 0.5)
    return base, normal_from_height(big * 0.6 + fine * 0.4, 5.0), mr(0.86 + fine * 0.08)


def leather(n, rng):
    """Worn brown leather."""
    pores = periodic_noise(n, rng, beta=0.8, low=30, high=n / 3)
    wear = periodic_noise(n, rng, beta=2.8, low=1, high=12)
    base = lerp(srgb("#5a3f2e"), srgb("#7a5640"), wear * 0.8 + pores * 0.2)
    return base, normal_from_height(pores * 0.5 + wear * 0.2, 3.0), mr(0.7 - wear * 0.15)


def ash(n, rng):
    """Burnt ground under a campfire: ash, charcoal and a few embers."""
    big = periodic_noise(n, rng, beta=2.4, low=1, high=20)
    fine = periodic_noise(n, rng, beta=0.9, low=20, high=n / 3)
    base = lerp(srgb("#1d1b19"), srgb("#5c5853"), big * 0.6 + fine * 0.4)
    ember = np.clip((fine - 0.88) * 8, 0, 1) * np.clip((0.4 - big) * 4, 0, 1)
    base = lerp(base, srgb("#b5501f"), ember)
    return base, normal_from_height(big * 0.5 + fine * 0.5, 4.0), mr(0.95 - ember * 0.3)


def shore(n, rng):
    """Wet bank: dark mud, sand streaks and small pebbles."""
    big = periodic_noise(n, rng, beta=2.8, low=1, high=16)
    fine = periodic_noise(n, rng, beta=0.9, low=24, high=n / 3)
    pebbles = np.clip((periodic_noise(n, rng, beta=1.2, low=16, high=90) - 0.72) * 6, 0, 1)
    base = lerp(srgb("#3f3a2f"), srgb("#7d725a"), big * 0.7 + fine * 0.3)
    base = lerp(base, srgb("#8e8b80"), pebbles * 0.8)
    height = big * 0.3 + fine * 0.2 + pebbles * 0.6
    return base, normal_from_height(height, 5.0), mr(0.55 + fine * 0.25 - pebbles * 0.1)


def pine_needles(n, rng):
    """Conifer branch mass seen from outside: dark needles streaked along V."""
    streak = periodic_noise(n, rng, beta=0.9, low=20, high=n / 3, aspect=(1.0, 0.15))
    clumps = periodic_noise(n, rng, beta=2.6, low=2, high=20)
    base = lerp(srgb("#1f3a2a"), srgb("#4b6a3f"), clumps * 0.6 + streak * 0.4)
    base = lerp(base, srgb("#14261c"), np.clip((0.3 - streak) * 3, 0, 1) * 0.6)
    return base, normal_from_height(streak * 0.7 + clumps * 0.3, 6.0), mr(0.85 - streak * 0.1)


def pine_bark(n, rng):
    """Red-brown conifer bark: vertical plates and dark furrows (along V)."""
    plates = periodic_noise(n, rng, beta=1.8, low=3, high=60, aspect=(1.0, 0.25))
    furrow = np.clip((0.32 - plates) * 4, 0, 1)
    base = lerp(srgb("#5a3a2a"), srgb("#8a5c40"), plates)
    base = lerp(base, srgb("#2a1d16"), furrow)
    return base, normal_from_height(plates - furrow, 5.0), mr(0.88 + plates * 0.06)


def relic_stone(n, rng):
    """Pale weathered limestone with grey lichen and fine cracks."""
    big = periodic_noise(n, rng, beta=2.8, low=1, high=14)
    fine = periodic_noise(n, rng, beta=1.0, low=20, high=n / 3)
    cracks = np.clip((0.05 - np.abs(periodic_noise(n, rng, beta=2.0, low=3, high=40) - 0.5)) * 18, 0, 1)
    lichen = np.clip((periodic_noise(n, rng, beta=3.0, low=1, high=10) - 0.66) * 3, 0, 1)
    base = lerp(srgb("#a9a597"), srgb("#cfcabb"), big * 0.6 + fine * 0.4)
    base = lerp(base, srgb("#7f8a7b"), lichen * 0.5)
    base = lerp(base, srgb("#57554e"), cracks * 0.8)
    return base, normal_from_height(big * 0.4 + fine * 0.3 - cracks * 0.8, 4.0), mr(0.8 + fine * 0.1)


def lantern_paper(n, rng):
    """Warm oiled paper with faint fibres."""
    fibre = periodic_noise(n, rng, beta=0.8, low=30, high=n / 3, aspect=(0.3, 1.0))
    blot = periodic_noise(n, rng, beta=3.0, low=1, high=8)
    base = lerp(srgb("#d8783a"), srgb("#eda05a"), blot * 0.7 + fibre * 0.3)
    return base, normal_from_height(fibre * 0.2, 1.5), mr(0.58 + fibre * 0.06)


def wool(n, rng, dark, light):
    """Soft woven wool for clothing in two given colours (hex): fine twill,
    slight mottling and a few darker fibres."""
    x = np.arange(n)[None, :].repeat(n, axis=0)
    y = x.T
    twill = 0.5 + 0.5 * np.sin((x + y) * np.pi * 2 / 6)
    mottle = periodic_noise(n, rng, beta=2.6, low=1, high=14)
    fibre = periodic_noise(n, rng, beta=0.7, low=40, high=n / 3)
    base = lerp(srgb(dark), srgb(light), np.clip(mottle * 0.75 + fibre * 0.25, 0, 1))
    base *= (0.95 + twill[..., None] * 0.05)
    base = lerp(base, srgb(dark) * 0.7, np.clip((0.12 - fibre) * 5, 0, 1))
    return base, normal_from_height(twill * 0.25 + fibre * 0.2, 2.5), mr(0.88 - twill * 0.04)


LIBRARY = {
    # name: (builder, world size of one repeat in metres)
    "grass_ground": (grass_ground, 2.0),
    "wood_planks": (wood_planks, 1.0),
    "canvas": (canvas, 1.0),
    "stone": (stone, 0.5),
    "leather": (leather, 0.5),
    "ash": (ash, 0.8),
}

# Added for GameProps v002; kept separate so v001 seeds and textures stay identical.
LIBRARY_V002 = {
    "shore": (shore, 1.0),
    "pine_needles": (pine_needles, 1.0),
    "pine_bark": (pine_bark, 1.0),
    "relic_stone": (relic_stone, 1.0),
    "lantern_paper": (lantern_paper, 0.5),
}
