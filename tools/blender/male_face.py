"""Head-only reshaping for male NPC faces on the adult LODW v010 head.

The v010 head reads as a long face with small eyes and a tall egg-shaped skull.
`reshape(p)` keeps a masculine jaw but shortens the lower face a little, brings the
chin slightly forward, widens the cheekbones, enlarges the eye region a little,
narrows the nose and lowers the crown. It is zero at the neck seam,
so the head still meets the neck (seam at z 1.485) and the rig is unchanged. v010 coordinates:
front is +Y, left is +X.
"""

import math

from mathutils import Vector

EYES = (Vector((0.033, 0.06, 1.624)), Vector((-0.033, 0.06, 1.624)))
NOSE = Vector((0.0, 0.085, 1.59))


def smooth(t):
    t = min(max(t, 0.0), 1.0)
    return t * t * (3 - 2 * t)


def bump(x, centre, width):
    return math.exp(-((x - centre) / width) ** 2)


def reshape(p, s=None):
    """s: optional overrides of the strengths below."""
    k = dict(lower=0.05, chin=0.005, taper=0.24, cheek=0.03, face=0.03, eyes=0.12,
             nose_x=0.14, nose_y=0.06, crown=0.22, brow=0.0015, size=0.02, tuck=0.12)
    k.update(s or {})
    w = smooth((p.z - 1.49) / 0.03)
    if w <= 0:
        return p.copy()
    q = p.copy()
    front = smooth((p.y + 0.01) / 0.05)
    # Shorter lower face, chin a little forward.
    jaw = smooth((1.6 - p.z) / 0.06) * w
    q.z += (1.6 - p.z) * k["lower"] * jaw
    q.y += k["chin"] * bump(p.z, 1.54, 0.014) * front * w
    # The v010 lower face is as wide as the cheekbones (round, heavy jowls). Taper the
    # front of the jaw toward the chin; the jaw angles at the back stay, so it reads masculine.
    taper = smooth((1.595 - p.z) / 0.055) * smooth(p.y / 0.05) * w
    q.x *= 1 - k["taper"] * taper
    q.x *= 1 - k["face"] * front * smooth((1.66 - p.z) / 0.04) * w
    # Firm chin-to-neck line: pull the soft underside of the jaw back.
    q.y -= max(p.y, 0.0) * k["tuck"] * bump(p.z, 1.515, 0.02) * w
    # Cheekbones a touch wider under the eyes.
    q.x *= 1 + k["cheek"] * bump(p.z, 1.605, 0.013) * w * smooth((abs(p.x) - 0.02) / 0.03)
    # Head slightly smaller overall.
    q.x *= 1 - k["size"] * w
    q.y *= 1 - k["size"] * 0.5 * w
    # Eye region a little larger.
    for c in EYES:
        d = (p - c).length
        q += (p - c) * k["eyes"] * (1 - smooth((d - 0.012) / 0.016)) * w
    # Straighter, narrower nose.
    d = (p - NOSE).length
    n = (1 - smooth((d - 0.008) / 0.022)) * w
    q.x -= p.x * k["nose_x"] * n
    q.y -= (p.y - 0.06) * k["nose_y"] * n
    # Lower crown.
    crown = smooth((p.z - 1.66) / 0.03) * w
    q.z -= (p.z - 1.66) * k["crown"] * crown
    # Slightly firmer brow ridge.
    q.y += k["brow"] * bump(p.z, 1.645, 0.012) * front * w
    return q


def apply(obj, s=None):
    for v in obj.data.vertices:
        v.co = reshape(v.co, s)
    obj.data.update()
