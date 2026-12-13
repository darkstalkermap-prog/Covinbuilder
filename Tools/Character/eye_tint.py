"""Arcane Realms: a wizard's own eye picture from one of the game's eye pictures.

    python Tools/Character/eye_tint.py <T_Eye_*.png> <out.png> [--iris r,g,b] [--chroma 0.25] [--white r,g,b] [--corner 0.5] [--corner-color 0.40,0.25,0.22]

The game's eye pictures (MakeHuman, CC0) hold two eyeballs, each a pupil in an iris in a pinkish white. The iris is
found round each pupil by its colour, kept for its pattern (brightness) and given the wanted colour (sRGB, --iris) at
--chroma of its own saturation; the white is multiplied by --white (an old man's whites are duller and warmer than the
stock's clean white, which made his eyes stare). Ashroad: pale grey-blue, as the portrait's eyes read against his skin.
"""
import sys

import numpy as np
from PIL import Image
from scipy import ndimage

argv = sys.argv[1:]
SRC, OUT = argv[:2]


def arg(name, default=None):
    return argv[argv.index(name) + 1] if name in argv else default


IRIS = np.array([float(c) for c in arg("--iris", "0.31,0.34,0.37").split(",")])
CHROMA = float(arg("--chroma", "0.25"))
WHITE = np.array([float(c) for c in arg("--white", "0.86,0.82,0.78").split(",")])
E = np.asarray(Image.open(SRC).convert("RGB")).astype(float) / 255.0
H, W = E.shape[:2]
lum = E.mean(2)
lab, n = ndimage.label(lum < 0.08)
sizes = ndimage.sum(np.ones_like(lum), lab, range(1, n + 1))
# the two pupils: the dark blobs of about the same size that are not the big round blob in the corner
cands = sorted([(abs(s - np.median(sizes[sizes > 100])), i + 1) for i, s in enumerate(sizes) if s > 100])
yy, xx = np.mgrid[0:H, 0:W]
OUTI = E.copy()
iris_all = np.zeros((H, W))
limbus = np.zeros((H, W))
far = np.ones((H, W))
for _, li in cands[:2]:
    ys, xs = np.nonzero(lab == li)
    cy, cx = ys.mean(), xs.mean()
    rp = np.sqrt(len(ys) / np.pi)
    r = np.hypot(xx - cx, yy - cy)
    # the iris: the game's eye pictures share one layout, the iris 3.8 times the pupil's radius (by colour the search
    # stopped at the iris's inner, lighter ring)
    edge = rp * float(arg("--iris-ratio", "3.8"))
    m = np.clip((edge + 2 - r) / 5.0, 0, 1)
    iris_all = np.maximum(iris_all, m * (r > rp * 0.9))
    limbus = np.maximum(limbus, np.clip(1 - np.abs(r - (edge - 4)) / 9.0, 0, 1))
    # how far round the ball from this iris (in iris radii past its edge): the corners
    _c = [float(x) for x in arg("--corner-from", "1.35,2.2").split(",")]
    # (from the NEAREST iris: the maximum over both eyes made every texel 'far' and shaded the whole white evenly)
    far = np.minimum(far, np.clip((r / edge - _c[0]) / (_c[1] - _c[0]), 0, 1))
    print("EYE pupil at (%d, %d) radius %.0f, iris radius %.0f" % (cx, cy, rp, edge))
L = E @ np.array([0.2126, 0.7152, 0.0722])
Lt = float(IRIS @ np.array([0.2126, 0.7152, 0.0722]))
grey = L[..., None] * (IRIS / Lt)[None, None]
own = E - L[..., None]
new_iris = grey + own * CHROMA
new_iris = new_iris * (1 - float(arg("--limbus", "0.55")) * limbus[..., None])        # the dark ring round an iris
OUTI = E * (1 - iris_all[..., None]) + new_iris * iris_all[..., None]
# the white: everything of each eyeball that is not iris or pupil
wm = np.clip(1 - iris_all * 2, 0, 1) * (lum > 0.08)
OUTI = OUTI * (1 - wm[..., None]) + OUTI * WHITE[None, None] * wm[..., None]
# and darker towards the corners, where the lids shade it (the portrait's whites taper into shadow; flat to the corner,
# the white showed as a grey wedge past the iris, worst once the lower lashes were gone): --corner 0 for none
# towards a shadowed, warm corner (the lids' inner skin in shade), not grey: --corner-color (sRGB 0..1)
_cw = float(arg("--corner", "0.5")) * (far ** 1.2) * wm
_cc = np.array([float(x) for x in arg("--corner-color", "0.40,0.25,0.22").split(",")])
OUTI = OUTI * (1 - _cw[..., None]) + _cc[None, None] * _cw[..., None]
Image.fromarray((np.clip(OUTI, 0, 1) * 255 + 0.5).astype(np.uint8)).save(OUT)
print("EYE written", OUT)
