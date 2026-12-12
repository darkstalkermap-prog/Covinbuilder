"""Arcane Realms: paint a wizard's face skin from his portrait.

    python Tools/Character/face_paint.py <face.npz> <portrait.png> <stock skin.png> <out.png> [--debug <dir>]
        [--crop x0,y0,x1,y1] [--lm name=x,y;...] [--size 2048] [--flatten 0.85] [--bright 1.0]

face.npz comes from Tools/Character/face_dump.py (his skin's triangles, UVs, rest shape, normals, landmarks).
Every skin texel facing forward is looked up in the portrait: the front view of his head (x across, z up) is bent onto
the portrait by a thin-plate spline through the landmarks (eyes, brows, nose tip, nostril wings, mouth), so the painted
eyes, brows and nose lie on his own. Only skin is taken: the portrait's beard, hair, hat and eyes are left out by colour
and the holes this leaves inside the face (eye openings, nostrils) are filled from the skin round them. The portrait's
broad light (the hat's shadow on the brow) is divided out, keeping the wrinkles, spots and ruddiness. The rest of the
body's skin is the stock skin re-toned to the face's colour, so neck, ears and hands match the face.
The result is meant to be used with SkinTint 1 (the tone is in the picture).
"""
import os
import sys

import numpy as np
from PIL import Image
from scipy.interpolate import RBFInterpolator
from scipy.ndimage import binary_erosion, binary_opening, gaussian_filter, map_coordinates

argv = sys.argv[1:]
FACE, PORTRAIT, STOCK, OUT = argv[:4]


def arg(name, default=None):
    return argv[argv.index(name) + 1] if name in argv else default


DEBUG = arg("--debug")
if DEBUG:
    os.makedirs(DEBUG, exist_ok=True)
SIZE = int(arg("--size", "2048"))
# the portrait's landmarks in pixels (portraits_ashroad_ivory_vigil.png, the left half: Ashroad); "_l" is HIS left
LM_PX = {"eye_l": (457, 348), "eye_r": (345, 349), "brow_l": (460, 326), "brow_r": (342, 327), "nose": (403, 406),
         "wing_l": (430, 418), "wing_r": (377, 418), "mouth": (405, 468)}
for kv in (arg("--lm", "") or "").split(";"):
    if "=" in kv:
        k, v = kv.split("=")
        LM_PX[k] = tuple(float(c) for c in v.split(","))
CROP = tuple(int(c) for c in arg("--crop", "250,250,560,520").split(","))   # where skin may be taken


def srgb2lin(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def lin2srgb(c):
    c = np.clip(c, 0, 1)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)


Z = np.load(FACE)
tri_v, tri_uv, pos, nrm = Z["tri_v"], Z["tri_uv"], Z["pos"], Z["nrm"]
LM3 = dict(zip([str(n) for n in Z["names"]], Z["lms"]))
P = np.asarray(Image.open(PORTRAIT).convert("RGB")).astype(float) / 255.0
H_, W_ = P.shape[:2]

# ------------------------------------------------------------------ the portrait's skin, its broad light divided out
mx, mn = P.max(2), P.min(2)
sat = (mx - mn) / np.maximum(mx, 1e-6)
rb = P[..., 0] - P[..., 2]
skin = (rb > float(arg("--rb", "0.13"))) & (sat > 0.25) & (mx > 0.18) & (P[..., 0] >= P[..., 1]) & (P[..., 1] >= P[..., 2] - 0.02)
box = np.zeros_like(skin)
box[CROP[1]:CROP[3], CROP[0]:CROP[2]] = True
skin &= box
yy, xx = np.mgrid[0:H_, 0:W_]
for k in ("eye_l", "eye_r"):
    ex, ey = LM_PX[k]
    skin &= ((xx - ex) / 19.0) ** 2 + ((yy - ey) / 9.0) ** 2 > 1.0          # the eye itself (iris, white, lashes)
skin = binary_opening(skin, iterations=1)
skin = binary_erosion(skin, iterations=2)
# the forehead under the brim is in the hat's shadow (dark, duller): taken with looser rules above the brows, where it
# joins the face (the painting stopped half way up his forehead and the stock skin showed above it)
if "--no-forehead" not in sys.argv:
    from scipy.ndimage import binary_dilation
    brow_y = min(LM_PX["brow_l"][1], LM_PX["brow_r"][1])
    loose = (rb > 0.05) & (sat > 0.15) & (mx > 0.08) & (P[..., 0] >= P[..., 1] - 0.01) & (yy < brow_y) & box
    for k in ("eye_l", "eye_r"):
        ex, ey = LM_PX[k]
        loose &= ((xx - ex) / 19.0) ** 2 + ((yy - ey) / 9.0) ** 2 > 1.0
    grow = skin.copy()
    for _ in range(int(arg("--forehead-reach", "40"))):
        nxt = grow | (binary_dilation(grow) & loose)
        if (nxt == grow).all():
            break
        grow = nxt
    grow = binary_erosion(binary_opening(grow, iterations=1), iterations=1) | skin
    print("PAINT forehead under the brim: %d more pixels" % int((grow & ~skin).sum()))
    skin = grow
mask_p = gaussian_filter(skin.astype(float), 1.5)
PL = srgb2lin(P)
lum = PL @ np.array([0.2126, 0.7152, 0.0722])
sig = float(arg("--light-sigma", "26"))
lw = gaussian_filter(lum * skin, sig)
ww = gaussian_filter(skin.astype(float), sig)
broad = lw / np.maximum(ww, 1e-4)
ref = float(np.median(lum[skin]))
flat = (np.maximum(broad, 1e-4) / ref) ** float(arg("--flatten", "0.85"))
PF = PL / flat[..., None]
print("PAINT portrait skin pixels %d, median luminance %.3f" % (skin.sum(), ref))

# ------------------------------------------------------------------ the front view of his head onto the portrait
names = [k for k in LM_PX if k in LM3]
src = np.array([[LM3[k][0], LM3[k][2]] for k in names])
dst = np.array([LM_PX[k] for k in names], float)
# a similarity from the eyes for the far field (and its frame of anchors), the spline through every landmark near
el, er = np.array([LM3["eye_l"][0], LM3["eye_l"][2]]), np.array([LM3["eye_r"][0], LM3["eye_r"][2]])
pl, pr = np.array(LM_PX["eye_l"], float), np.array(LM_PX["eye_r"], float)
s = np.linalg.norm(pl - pr) / np.linalg.norm(el - er)
cen3 = (el + er) / 2
cenp = (pl + pr) / 2


def sim(q):
    q = np.atleast_2d(q)
    return np.stack([cenp[0] + (q[:, 0] - cen3[0]) * s, cenp[1] - (q[:, 1] - cen3[1]) * s], 1)


ang = np.linspace(0, 2 * np.pi, 16, endpoint=False)
ring = cen3[None] + np.stack([np.cos(ang), np.sin(ang)], 1) * 0.14 + np.array([0, -0.03])
src_all = np.concatenate([src, ring])
dst_all = np.concatenate([dst, sim(ring)])
warp = RBFInterpolator(src_all, dst_all, kernel="thin_plate_spline", smoothing=float(arg("--smooth", "0.0")))
err = np.linalg.norm(sim(src) - dst, axis=1)
print("PAINT eye scale %.0f px/m; landmarks off the plain similarity by %s px" % (s, np.round(err, 1)))

# ------------------------------------------------------------------ the texels of his head's front
U = np.zeros((SIZE, SIZE, 3))
NN = np.zeros((SIZE, SIZE, 3))
HIT = np.zeros((SIZE, SIZE), bool)
headtri = np.all((pos[tri_v][:, :, 2] > cen3[1] - 0.20) & (pos[tri_v][:, :, 1] < 0.02), axis=1)
for t in np.nonzero(headtri)[0]:
    uv = tri_uv[t] * [SIZE, SIZE]
    uv[:, 1] = SIZE - uv[:, 1]
    x0, y0 = np.floor(uv.min(0)).astype(int)
    x1, y1 = np.ceil(uv.max(0)).astype(int)
    x0, y0 = max(x0, 0), max(y0, 0)
    x1, y1 = min(x1, SIZE - 1), min(y1, SIZE - 1)
    if x1 < x0 or y1 < y0:
        continue
    gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
    a, b, c = uv
    den = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
    if abs(den) < 1e-12:
        continue
    l1 = ((b[1] - c[1]) * (gx - c[0]) + (c[0] - b[0]) * (gy - c[1])) / den
    l2 = ((c[1] - a[1]) * (gx - c[0]) + (a[0] - c[0]) * (gy - c[1])) / den
    l3 = 1 - l1 - l2
    inside = (l1 >= -1e-3) & (l2 >= -1e-3) & (l3 >= -1e-3)
    if not inside.any():
        continue
    iy, ix = np.nonzero(inside)
    L = np.stack([l1[inside], l2[inside], l3[inside]], 1)
    vv = tri_v[t]
    U[y0 + iy, x0 + ix] = L @ pos[vv]
    NN[y0 + iy, x0 + ix] = L @ nrm[vv]
    HIT[y0 + iy, x0 + ix] = True
ty, tx = np.nonzero(HIT)
p3 = U[ty, tx]
n3 = NN[ty, tx]
n3 /= np.maximum(np.linalg.norm(n3, axis=1, keepdims=True), 1e-9)
px = warp(np.stack([p3[:, 0], p3[:, 2]], 1))
facing = np.clip((-n3[:, 1] - 0.30) / 0.40, 0, 1)
inside_p = (px[:, 0] > 0) & (px[:, 0] < W_ - 1) & (px[:, 1] > 0) & (px[:, 1] < H_ - 1)
coords = [px[:, 1], px[:, 0]]
col = np.stack([map_coordinates(PF[..., k], coords, order=1, mode="nearest") for k in range(3)], 1)
m = map_coordinates(mask_p, coords, order=1, mode="constant", cval=0.0)
inbox = map_coordinates(box.astype(float), coords, order=0, mode="constant", cval=0.0) > 0.5
w = facing * m * inside_p
# where the portrait shows no skin (the shaded side, wrinkles dark enough to fail the skin test, a strand of hair), the
# same place on the other side of his face (x mirrored), if that is skin: a face is nearly symmetric (--no-mirror)
if "--no-mirror" not in sys.argv:
    pxm = warp(np.stack([-p3[:, 0], p3[:, 2]], 1))
    cm_ = [pxm[:, 1], pxm[:, 0]]
    colm = np.stack([map_coordinates(PF[..., k], cm_, order=1, mode="nearest") for k in range(3)], 1)
    mm = map_coordinates(mask_p, cm_, order=1, mode="constant", cval=0.0)
    insm = (pxm[:, 0] > 0) & (pxm[:, 0] < W_ - 1) & (pxm[:, 1] > 0) & (pxm[:, 1] < H_ - 1)
    wm = facing * mm * insm * np.clip(1.0 - m, 0, 1)
    tot = w + wm
    col = (col * w[:, None] + colm * wm[:, None]) / np.maximum(tot, 1e-6)[:, None]
    print("PAINT mirrored from his other side: %d texels (weight > 0.5)" % int(((wm > 0.5) & (w < 0.5)).sum()))
    w = np.clip(tot, 0, 1)
print("PAINT texels of the head's front %d, painted (weight > 0.5) %d" % (len(ty), int((w > 0.5).sum())))

# ------------------------------------------------------------------ tones: the face from the portrait, the body re-toned
S = np.asarray(Image.open(STOCK).convert("RGB").resize((SIZE, SIZE), Image.LANCZOS)).astype(float) / 255.0
SL = srgb2lin(S)
good = w > 0.6
face_mean = np.median(col[good], axis=0)
stock_mean = np.median(SL[ty[good], tx[good]], axis=0)
tint_now = np.array([float(c) for c in arg("--tint-now", "0.42,0.56,0.84").split(",")])
lum3 = np.array([0.2126, 0.7152, 0.0722])
target_lum = float((stock_mean * tint_now) @ lum3) * float(arg("--bright", "1.0"))
target = face_mean * (target_lum / float(face_mean @ lum3))
gain = target / face_mean
ratio = target / stock_mean
print("PAINT face median %s (linear), stock there %s, target %s; body re-toned by %s"
      % (np.round(face_mean, 3), np.round(stock_mean, 3), np.round(target, 3), np.round(ratio, 3)))
OUTL = SL * ratio[None, None]
FACEC = np.zeros((SIZE, SIZE, 3))
WT = np.zeros((SIZE, SIZE))
FACEC[ty, tx] = col * gain
WT[ty, tx] = w
# holes inside the face (the eye openings, nostrils, a stray hair over the skin): skin from round them
fs = float(arg("--fill-sigma", "10"))
num = np.stack([gaussian_filter(FACEC[..., k] * WT, fs) for k in range(3)], -1)
den = gaussian_filter(WT, fs)
FILL = num / np.maximum(den, 1e-6)[..., None]
FACE_REGION = np.zeros((SIZE, SIZE))
FACE_REGION[ty, tx] = facing * inbox * inside_p
FACE_REGION = gaussian_filter(FACE_REGION, 2.0)
hole = np.clip(FACE_REGION - WT, 0, 1) * (den > 0.05)
blend = np.clip(WT + hole, 0, 1)
FACEALL = (FACEC * WT[..., None] + FILL * hole[..., None]) / np.maximum(blend, 1e-6)[..., None]
# no edge: near the painted part's rim its broad tone is drawn to the skin round it (the forehead under the hat is lit
# differently in the portrait than the stock skin above it, and a hard line showed where the painting stopped); deep
# inside, the portrait's own tone. And the rim itself is feathered.
from scipy.ndimage import distance_transform_edt
ls_ = float(arg("--edge-sigma", "10"))
inner = blend > 0.5
w_in = gaussian_filter(inner.astype(float), ls_)
F_low = np.stack([gaussian_filter(np.where(inner, FACEALL[..., k], 0.0), ls_) for k in range(3)], -1) / np.maximum(w_in, 1e-4)[..., None]
ring = (gaussian_filter(inner.astype(float), 3.0) > 0.02) & ~inner
w_out = gaussian_filter((~inner).astype(float), ls_)
S_low = np.stack([gaussian_filter(np.where(~inner, OUTL[..., k], 0.0), ls_) for k in range(3)], -1) / np.maximum(w_out, 1e-4)[..., None]
deep = np.clip(distance_transform_edt(inner) / float(arg("--edge-ramp", "28")), 0, 1)
corr = np.clip(S_low / np.maximum(F_low, 1e-4), 0.4, 2.5) ** (1 - deep)[..., None]
FACEALL = FACEALL * corr
# the painted part fades in over --edge-fade texels from its rim (cut where the portrait's skin ends, under the hat and
# at the beard, it was a hard rectangle: a smooth forehead above a wrinkled one)
_rim = distance_transform_edt(blend > 0.3)
_fade = np.clip(_rim / float(arg("--edge-fade", "18")), 0, 1)
_fade = _fade * _fade * (3 - 2 * _fade)
blend = np.clip(gaussian_filter(blend, float(arg("--feather", "2.5"))), 0, 1) * _fade
OUTL = OUTL * (1 - blend[..., None]) + FACEALL * blend[..., None]
# under the hat's band the scalp is never seen except through the slit where crown and brim meet (a pale sliver over his
# brow in Unreal) and in the brim's shadow: shaded from --under-hat (above the eyes) up to 1.8 cm higher, as the portrait's
# forehead darkens under the brim (--under-hat 0 for none)
_uh = float(arg("--under-hat", "0.036"))
if _uh > 0:
    _z = np.full((SIZE, SIZE), -1e9)
    _z[HIT] = U[HIT][:, 2]
    _t = np.clip((_z - (cen3[1] + _uh)) / float(arg("--under-hat-range", "0.018")), 0, 1)
    _t = _t * _t * (3 - 2 * _t)
    _fac = 1.0 - float(arg("--under-hat-dark", "0.9")) * gaussian_filter(_t, 2.0)
    OUTL = OUTL * _fac[..., None]
    print("PAINT under the hat: %d texels shaded" % int((_t > 0.05).sum()))
# less saturated all over (--sat): through the skin's subsurface the portrait's tone read orange in Unreal
_sat = float(arg("--sat", "0.78"))
_L = (OUTL @ lum3)[..., None]
OUTL = np.clip(_L + _sat * (OUTL - _L), 0, 1)
img = (lin2srgb(OUTL) * 255 + 0.5).astype(np.uint8)
Image.fromarray(img).save(OUT)
print("PAINT written", OUT)
# the portrait's wrinkles as relief too (--normal-in <the body's normal map> --normal-out <his>): the painted face's
# fine and middle detail read as height (dark furrows sink), laid over the body's own pore map where the face is painted
if arg("--normal-out"):
    NIN = np.asarray(Image.open(arg("--normal-in")).convert("RGB").resize((SIZE, SIZE), Image.LANCZOS)).astype(float) / 255.0
    base_n = NIN * 2 - 1
    lumf = (FACEALL @ lum3)
    used = blend > 0.3

    def mblur(x, sg):
        w_ = gaussian_filter(used.astype(float), sg)
        return gaussian_filter(np.where(used, x, 0.0), sg) / np.maximum(w_, 1e-4)
    lg = np.log(np.maximum(lumf, 1e-4))
    # mostly the middle band (furrows, crow's feet, folds): the fine band of a portrait smeared onto a head reads as
    # cracked clay in relief
    hgt = (mblur(lg, 0.6) - mblur(lg, 2.5)) * float(arg("--relief-fine", "0.35")) + (mblur(lg, 1.8) - mblur(lg, 7.0)) * 0.8
    hgt = np.where(used, hgt, 0.0) * gaussian_filter(blend, 1.0)
    gy_, gx_ = np.gradient(hgt)
    g_ = np.sqrt(gx_ ** 2 + gy_ ** 2)[used]
    k_ = float(arg("--tilt", "0.14")) / max(float(np.percentile(g_, 90)), 1e-6)
    dn = np.stack([-gx_ * k_, gy_ * k_, np.ones_like(gx_)], -1)       # OpenGL green, as MakeHuman's maps
    # whiteout blend of the two normal maps
    n_ = np.stack([base_n[..., 0] + dn[..., 0], base_n[..., 1] + dn[..., 1], base_n[..., 2] * dn[..., 2]], -1)
    n_ /= np.maximum(np.linalg.norm(n_, axis=2, keepdims=True), 1e-6)
    Image.fromarray(((n_ * 0.5 + 0.5) * 255 + 0.5).clip(0, 255).astype(np.uint8)).save(arg("--normal-out"))
    print("PAINT relief written", arg("--normal-out"), "scale %.1f" % k_)
if DEBUG:
    Image.fromarray((np.clip(blend, 0, 1) * 255).astype(np.uint8)).save(os.path.join(DEBUG, "blend.png"))
    Image.fromarray((mask_p * 255).astype(np.uint8)).save(os.path.join(DEBUG, "portrait_skin.png"))
    Image.fromarray((lin2srgb(np.clip(PF, 0, 1)) * 255).astype(np.uint8)).save(os.path.join(DEBUG, "portrait_flat.png"))
    # the head's front texels laid back over the portrait: where each lands
    chk = (P * 0.6 * 255).astype(np.uint8).copy()
    q = np.round(px[good]).astype(int)
    ok = (q[:, 0] >= 0) & (q[:, 0] < W_) & (q[:, 1] >= 0) & (q[:, 1] < H_)
    chk[q[ok, 1], q[ok, 0]] = (0, 255, 0)
    for k in names:
        x_, y_ = np.round(warp(np.array([[LM3[k][0], LM3[k][2]]]))[0]).astype(int)
        chk[max(y_ - 2, 0):y_ + 3, max(x_ - 2, 0):x_ + 3] = (255, 0, 0)
    Image.fromarray(chk[200:560, 230:580]).resize((700, 720)).save(os.path.join(DEBUG, "landing.png"))
