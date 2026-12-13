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
# behind his ears the scalp and nape under the hair showed through the strands as peach spots from behind (the sheet
# shows none): painted the hair's dark root colour from the hat down to the hairline, which runs from behind the ears'
# tops down to the nape (--no-scalp-tint for none; --scalp-tint r,g,b linear)
if "--no-scalp-tint" not in sys.argv:
    _U2 = np.zeros((SIZE, SIZE, 3))
    _H2 = np.zeros((SIZE, SIZE), bool)
    _bk = np.all((pos[tri_v][:, :, 2] > cen3[1] - 0.16) & (pos[tri_v][:, :, 1] > cen3[0] * 0 - 0.08), axis=1)
    for t in np.nonzero(_bk)[0]:
        uv = tri_uv[t] * [SIZE, SIZE]
        uv[:, 1] = SIZE - uv[:, 1]
        x0, y0 = np.floor(uv.min(0)).astype(int)
        x1, y1 = np.ceil(uv.max(0)).astype(int)
        x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, SIZE - 1), min(y1, SIZE - 1)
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
        _U2[y0 + iy, x0 + ix] = np.stack([l1[inside], l2[inside], l3[inside]], 1) @ pos[tri_v[t]]
        _H2[y0 + iy, x0 + ix] = True
    _hp = pos[(pos[:, 2] > cen3[1] + 0.04) & (pos[:, 2] < cen3[1] + 0.15)]
    _hp = _hp[np.abs(_hp[:, 0]) < 0.10]
    _cy = 0.5 * (_hp[:, 1].min() + _hp[:, 1].max())
    _q = _U2[_H2]
    _az = np.degrees(np.abs(np.arctan2(_q[:, 0], -(_q[:, 1] - _cy))))
    # the hairline: lower than a short-haired man's (the strands hang from the whole back of the head; between the
    # brim and the collar the bare nape showed as peach spots beside the hair's V); --scalp-line a,b,c,d at 95/112/140/180
    _sl = [float(x) for x in arg("--scalp-line", "0.05,-0.03,-0.10,-0.13").split(",")]
    _line = cen3[1] + np.interp(_az, [95.0, 112.0, 140.0, 180.0], _sl)
    _w = np.clip((_q[:, 2] - _line) / 0.012, 0, 1) * np.clip((_az - 95.0) / 15.0, 0, 1)
    _ear = (np.abs(_q[:, 0]) > 0.072) & (_q[:, 2] < cen3[1] + 0.035) & (_q[:, 1] < _cy + 0.035)
    _w[_ear] = 0.0
    _wm = np.zeros((SIZE, SIZE))
    _wm[_H2] = _w * _w * (3 - 2 * _w)
    _wm = np.clip(gaussian_filter(_wm, 2.0), 0, 1)
    _col = np.array([float(x) for x in arg("--scalp-tint", "0.075,0.062,0.052").split(",")])
    _lu = OUTL @ lum3
    _grain = np.clip(_lu / np.maximum(gaussian_filter(_lu, 6.0), 1e-4), 0.6, 1.4)     # the skin's stubble kept as grain
    OUTL = OUTL * (1 - _wm[..., None]) + (_col[None, None] * _grain[..., None]) * _wm[..., None]
    print("PAINT scalp behind the ears: %d texels hair-coloured (skull middle y %.3f)" % (int((_wm > 0.5).sum()), _cy))
    # below the hairline, the back of the neck lies in the hair's shadow down to the collar (--nape-shadow 0 for none)
    _ns = float(arg("--nape-shadow", "0.0"))
    if _ns > 0:
        _w2 = np.clip((_q[:, 2] - (cen3[1] - float(arg("--nape-to", "0.26")))) / 0.04, 0, 1) * np.clip((_az - 115.0) / 20.0, 0, 1)
        _w2 = _w2 * (1 - np.clip((_q[:, 2] - _line) / 0.012, 0, 1))
        _wn = np.zeros((SIZE, SIZE))
        _wn[_H2] = _w2
        _wn = np.clip(gaussian_filter(_wn, 3.0), 0, 1) * _ns
        _lu2 = (OUTL @ lum3)[..., None]
        _dk = _lu2 + 0.5 * (OUTL - _lu2)
        OUTL = OUTL * (1 - _wn[..., None]) + _dk * (1 - 0.85) * _wn[..., None] + _col[None, None] * 0.6 * _wn[..., None] * 0.85
        print("PAINT nape under the hair: %d texels shaded" % int((_wn > 0.3).sum()))
# the skin the long hair lies over is in its shade (--hair-ao <ashroad_strands.npz>): behind the skull's middle, skin
# within --hair-ao-r of a strand of the head hair is darkened by how close and how many strands pass (the shoulder
# tops beside the hair's V showed as peach spots between hair and collar from behind)
if arg("--hair-ao"):
    from scipy.spatial import cKDTree
    _Z = np.load(arg("--hair-ao"))
    _st = np.concatenate([[0], np.cumsum(_Z["lens"])[:-1]])
    _hp_ = np.concatenate([_Z["pts"][a:a + n] for a, n, nm in zip(_st, _Z["lens"], _Z["names"]) if str(nm).endswith("_Hair")])
    _kd = cKDTree(_hp_)
    _U3 = np.zeros((SIZE, SIZE, 3))
    _H3 = np.zeros((SIZE, SIZE), bool)
    _cyh = float(_cy) if "_cy" in dir() else -0.05
    # (--neck-shadow: the sides and front of his neck below the jaw too, see below)
    _nsd = float(arg("--neck-shadow", "0.95"))
    _side3 = (pos[tri_v][:, :, 2] < cen3[1] - 0.10) & (np.abs(pos[tri_v][:, :, 0]) < 0.24) if _nsd > 0 else False
    _bk3 = np.all((pos[tri_v][:, :, 2] > cen3[1] - float(arg("--hair-ao-down", "0.32"))) & ((pos[tri_v][:, :, 1] > _cyh - 0.04) | _side3)
                  & (pos[tri_v][:, :, 2] < cen3[1] + 0.12), axis=1)
    for t in np.nonzero(_bk3)[0]:
        uv = tri_uv[t] * [SIZE, SIZE]
        uv[:, 1] = SIZE - uv[:, 1]
        x0, y0 = np.floor(uv.min(0)).astype(int)
        x1, y1 = np.ceil(uv.max(0)).astype(int)
        x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, SIZE - 1), min(y1, SIZE - 1)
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
        _U3[y0 + iy, x0 + ix] = np.stack([l1[inside], l2[inside], l3[inside]], 1) @ pos[tri_v[t]]
        _H3[y0 + iy, x0 + ix] = True
    _q3 = _U3[_H3]
    _r = float(arg("--hair-ao-r", "0.035"))
    _cnt = np.array([len(x) for x in _kd.query_ball_point(_q3, _r)])
    _d, _ = _kd.query(_q3)
    _ao = np.clip(1 - _d / _r, 0, 1) ** 0.7 * np.clip(_cnt / 25.0, 0, 1) ** 0.5
    _ao *= np.clip((_q3[:, 1] - (_cyh - 0.04)) / 0.05, 0, 1)
    # and the back of the neck and shoulder tops between hair and collar, which no strand quite reaches (--hair-ao-back):
    # under the hair and the hood they are in shade, and from behind they showed as two peach spots by the collar
    _abk = float(arg("--hair-ao-back", "0.75"))
    if _abk > 0:
        _bz = np.clip((_q3[:, 2] - (cen3[1] - 0.32)) / 0.03, 0, 1) * (1 - np.clip((_q3[:, 2] - (cen3[1] - 0.10)) / 0.05, 0, 1))
        _by = np.clip((_q3[:, 1] - (_cyh + 0.00)) / 0.04, 0, 1)
        _ao = np.maximum(_ao, _abk * _bz * _by)
    # and the sides and front of his neck between the jaw and the collar (--neck-shadow, 0 for none): under the beard, the
    # brim and the mantle's high collar they are in deep shade in the portrait; in Unreal a patch of pink neck showed
    # between beard and collar from three-quarter and from the side
    if _nsd > 0:
        _nz = np.clip((_q3[:, 2] - (cen3[1] - 0.32)) / 0.03, 0, 1) * (1 - np.clip((_q3[:, 2] - (cen3[1] - 0.13)) / 0.025, 0, 1))
        _nx = 1 - np.clip((np.abs(_q3[:, 0]) - 0.20) / 0.04, 0, 1)
        _ao = np.maximum(_ao, _nsd * _nz * _nx)
    _ear3 = (np.abs(_q3[:, 0]) > 0.072) & (_q3[:, 2] < cen3[1] + 0.035) & (_q3[:, 2] > cen3[1] - 0.06) & (_q3[:, 1] < _cyh + 0.035)
    _ao[_ear3] *= 0.3
    _am = np.zeros((SIZE, SIZE))
    _am[_H3] = _ao
    _am = np.clip(gaussian_filter(_am, 3.0), 0, 1) * float(arg("--hair-ao-dark", "0.8"))
    OUTL = OUTL * (1 - _am[..., None])
    print("PAINT skin in the hair's shade: %d texels darkened (%d strand points)" % (int((_am > 0.2).sum()), len(_hp_)))
# the portrait's weathering, enlarged about three times onto his head, is a net of pale and dark blotches on the cheeks
# that read as cracked clay under Unreal's light (in the paint, not only the relief): where the painted face's middle
# detail runs no one way (the structure tensor's coherence) its contrast is cut by --albedo-net; wrinkle lines, crow's
# feet and folds keep theirs (--albedo-net 0 for the old)
_an = float(arg("--albedo-net", "0.5"))
if _an > 0:
    _used = blend > 0.3
    _lg = np.log(np.maximum(OUTL @ lum3, 1e-4))
    _lo = gaussian_filter(_lg, 6.0)
    _hp = _lg - _lo
    gy0, gx0 = np.gradient(gaussian_filter(_hp, 1.0))
    jxx, jxy, jyy = (gaussian_filter(gx0 * gx0, 4.0), gaussian_filter(gx0 * gy0, 4.0), gaussian_filter(gy0 * gy0, 4.0))
    _tr = jxx + jyy
    _coh = np.where(_tr > 1e-12, np.sqrt((jxx - jyy) ** 2 + 4 * jxy ** 2) / np.maximum(_tr, 1e-12), 0.0) ** 2
    _k = 1.0 - _an * (1.0 - gaussian_filter(_coh, 2.0)) * gaussian_filter(_used.astype(float) * np.clip(blend, 0, 1), 2.0)
    OUTL = OUTL * np.exp(_hp * (_k - 1.0))[..., None]
    print("PAINT face detail: net cut by up to %.2f (coherence median %.2f)" % (_an, float(np.median(_coh[_used]))))
# round the mouth, once the moustache stopped hanging over it: under the lower lip the portrait's skin is a muted brown
# half hidden by sparse hair, but painted with the lips' warmth it read through the subsurface as an orange-pink window
# in the beard (saturation 0.45 against the portrait's 0.25); and the lips' inner walls, which show along the parting,
# kept the stock skin's crimson and drew a hard red line through the moustache. --chin-mute z0,z1,halfx,sat,dark (under
# the lip), --slit-mute mouth_z,halfx,band,sat,dark (the parting's walls: not facing forward); "0" for none
_cm = arg("--chin-mute", "1.514,1.552,0.036,0.55,0.66")    # (dark 0.84, then 0.74, read as a pale bleached smear)
if _cm and _cm != "0":
    z0_, z1_, hx_, cs_, cd_ = (float(v) for v in _cm.split(","))
    _wz = np.clip((U[..., 2] - z0_) / 0.006, 0, 1) * np.clip((z1_ - U[..., 2]) / 0.003, 0, 1)
    # and the lower lip's underside up to its red edge (facing down, it caught the light as a pale streak under the lip)
    _nz = NN[..., 2] / np.maximum(np.linalg.norm(NN, axis=2), 1e-9)
    _wz = np.maximum(_wz, np.clip((z1_ + 0.0025 - U[..., 2]) / 0.001, 0, 1) * np.clip((U[..., 2] - z1_ + 0.004) / 0.002, 0, 1)
                     * np.clip((-0.2 - _nz) / 0.15, 0, 1))
    _wx = np.clip((hx_ - np.abs(U[..., 0])) / (0.35 * hx_), 0, 1)
    _wc = np.where(HIT & (U[..., 1] < -0.10) & (-NN[..., 1] > 0.2), _wz * _wx, 0.0)
    _wc = np.clip(gaussian_filter(_wc, 2.0), 0, 1)
    _Lc = (OUTL @ lum3)[..., None]
    _mut = (_Lc + cs_ * (OUTL - _Lc)) * cd_
    OUTL = OUTL * (1 - _wc[..., None]) + _mut * _wc[..., None]
    print("PAINT under the lower lip: %d texels muted" % int((_wc > 0.5).sum()))
_sm = arg("--slit-mute", "1.5592,0.027,0.0035,0.45,0.55")
if _sm and _sm != "0":
    mz_, hx_, bd_, ss_, sd_ = (float(v) for v in _sm.split(","))
    _nl = np.maximum(np.linalg.norm(NN, axis=2), 1e-9)
    _fw = -NN[..., 1] / _nl
    # the walls of the parting (not facing forward), and the mouth behind it: anything deeper than the lips' front
    # (the parting showed a flat crimson stripe, the stock skin's mouth, in the three-quarter view)
    _deep = np.clip((U[..., 1] - (-0.150 + 30.0 * U[..., 0] ** 2 + 0.004)) / 0.004, 0, 1)
    _ws = np.clip((bd_ - np.abs(U[..., 2] - mz_)) / (0.5 * bd_), 0, 1) * np.clip((hx_ - np.abs(U[..., 0])) / 0.004, 0, 1) \
        * np.maximum(np.clip((0.75 - _fw) / 0.35, 0, 1), _deep)
    _wd = np.clip((0.012 - np.abs(U[..., 2] - mz_)) / 0.004, 0, 1) * np.clip((0.032 - np.abs(U[..., 0])) / 0.006, 0, 1) * _deep
    _ws = np.maximum(_ws, _wd)
    _ws = np.where(HIT & (U[..., 1] < -0.04), _ws, 0.0)
    _ws = np.clip(gaussian_filter(_ws, 1.2), 0, 1)
    _Ls = (OUTL @ lum3)[..., None]
    _mut = (_Ls + ss_ * (OUTL - _Ls)) * sd_
    OUTL = OUTL * (1 - _ws[..., None]) + _mut * _ws[..., None]
    print("PAINT the lips' parting: %d texels muted" % int((_ws > 0.5).sum()))
# the inside of his mouth, dark (--mouth-dark z0,z1,halfx,dark; "0" for none): through the subsurface its back wall,
# 11 cm behind the lips, glowed as a flat salmon-red sliver in the parting (no light reaches it; the subsurface term
# carries its colour regardless). Inside = more than 8 mm behind the face's front at the same height and side.
# (2 cm up and down and 6.5 cm out it also took the nostrils' insides and the cheek behind the nose's wing: dark smudges;
# 1 cm up and down left the back wall seen through the parting from a little above, 2 cm below the lips)
_md = arg("--mouth-dark", "1.535,1.568,0.034,0.10")
if _md and _md != "0":
    mz0_, mz1_, hx_, dk_ = (float(v) for v in _md.split(","))
    mz_, hz_ = 0.5 * (mz0_ + mz1_), 0.5 * (mz1_ - mz0_)
    _band = HIT & (np.abs(U[..., 2] - mz_) < hz_ + 0.004) & (np.abs(U[..., 0]) < hx_ + 0.004) & (U[..., 1] < 0.0)
    _nl2 = np.maximum(np.linalg.norm(NN, axis=2), 1e-9)
    _fr = _band & (-NN[..., 1] / _nl2 > 0.3) & (U[..., 1] < -0.06)
    _bx = np.floor(U[..., 0] / 0.002).astype(int)
    _bz = np.floor(U[..., 2] / 0.002).astype(int)
    _front = {}
    for _x, _z, _y in zip(_bx[_fr], _bz[_fr], U[..., 1][_fr]):
        _k = (_x, _z)
        if _y < _front.get(_k, 9.0):
            _front[_k] = _y
    _iy, _ix = np.nonzero(_band)
    _wm = np.zeros(_band.shape)
    for _a, _b in zip(_iy, _ix):
        # the front nearest in the bins round it (a deep bin of its own has no front face)
        _f = min((_front.get((_bx[_a, _b] + i, _bz[_a, _b] + j), 9.0) for i in (-1, 0, 1) for j in (-1, 0, 1)))
        if _f < 1.0:
            _wm[_a, _b] = np.clip((U[_a, _b, 1] - _f - 0.008) / 0.004, 0, 1) \
                * np.clip((hz_ + 0.004 - abs(U[_a, _b, 2] - mz_)) / 0.004, 0, 1) * np.clip((hx_ + 0.004 - abs(U[_a, _b, 0])) / 0.004, 0, 1)
    _wm = np.clip(gaussian_filter(_wm, 1.5), 0, 1)
    _Lm = (OUTL @ lum3)[..., None]
    OUTL = OUTL * (1 - _wm[..., None]) + (_Lm + 0.3 * (OUTL - _Lm)) * dk_ * _wm[..., None]
    print("PAINT the mouth's inside: %d texels darkened" % int((_wm > 0.5).sum()))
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
    hgt = (mblur(lg, 0.6) - mblur(lg, 2.5)) * float(arg("--relief-fine", "0.25")) + (mblur(lg, 1.8) - mblur(lg, 7.0)) * 0.8
    hgt = np.where(used, hgt, 0.0) * gaussian_filter(blend, 1.0)
    # wrinkles are lines, the cheeks' cracked-clay look a net of blotches: the relief is kept where the detail runs one
    # way (the structure tensor's coherence) and only dark furrows sink fully, light ones rising by --relief-rise
    # (--relief-coherence 0 for the old)
    _rc = float(arg("--relief-coherence", "0.85"))
    if _rc > 0:
        gy0, gx0 = np.gradient(hgt)
        jxx, jxy, jyy = (gaussian_filter(gx0 * gx0, 3.0), gaussian_filter(gx0 * gy0, 3.0), gaussian_filter(gy0 * gy0, 3.0))
        tr = jxx + jyy
        df = np.sqrt((jxx - jyy) ** 2 + 4 * jxy ** 2)
        coh = np.where(tr > 1e-12, df / np.maximum(tr, 1e-12), 0.0) ** 2
        hgt = hgt * ((1.0 - _rc) + _rc * gaussian_filter(coh, 1.5))
        hgt = np.where(hgt < 0, hgt, hgt * float(arg("--relief-rise", "0.5")))
        print("PAINT relief kept along lines: coherence median %.2f where painted" % float(np.median(coh[used])))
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
