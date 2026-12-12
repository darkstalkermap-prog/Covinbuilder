"""Arcane Realms: a wizard's face for painting from his portrait (Tools/Character/face_paint.py).

    blender -b SourceAssets/Character/Wizards/Ashroad/ashroad_body.blend -P Tools/Character/face_dump.py -- <out.npz> [--sliders <json>]

Writes his skin's triangles with their UVs, his body with his sliders (and AshroadFace when the body has it) in the
rest pose, vertex normals, and his face's landmarks (eye centres, nose tip, mouth slit and corners, nostril wings, brow
centres), all in metres, the body facing -y.
"""
import json
import sys

import bpy
import numpy as np

argv = sys.argv[sys.argv.index("--") + 1:]
OUT = argv[0]


def arg(name, default=None):
    return argv[argv.index(name) + 1] if name in argv else default


ASH = json.loads(arg("--sliders", "{}")) or {
    "Older": 1.0, "Slim": 0.45, "Soft": 0.15, "LongLimbed": 0.25, "FaceAged": 1.0, "HeadSquare": 0.15, "HeadOval": 0.5,
    "NoseNarrow": 0.1, "NoseLong": 0.35, "NoseHump": 0.3, "ChinProminent": 0.15, "JawNarrow": 0.1, "CheekBones": 0.5,
    "CheeksHollow": 0.55, "EyesSmall": 0.1, "BrowsLow": 0.1, "LipsThin": 0.45, "EarsLarge": 0.15}
ob = bpy.data.objects["SKM_Human_Body"]
me = ob.data
if "AshroadFace" in me.shape_keys.key_blocks:
    ASH["AshroadFace"] = 1.0
NV = len(me.vertices)
co = np.empty(NV * 3, np.float32)
me.shape_keys.key_blocks["Basis"].data.foreach_get("co", co)
CO = co.reshape(-1, 3).astype(float)
MA = CO.copy()
for kb in me.shape_keys.key_blocks[1:]:
    w = ASH.get(kb.name, 0.0)
    if w:
        k = np.empty(NV * 3, np.float32)
        kb.data.foreach_get("co", k)
        MA += w * (k.reshape(-1, 3) - CO)
# triangles of the skin, with their loop UVs
uvl = me.uv_layers.active.data
tri_v, tri_uv = [], []
for p in me.polygons:
    if p.material_index != 0:
        continue
    vs = list(p.vertices)
    ls = list(p.loop_indices)
    for j in range(1, len(vs) - 1):
        tri_v.append((vs[0], vs[j], vs[j + 1]))
        tri_uv.append([tuple(uvl[ls[0]].uv), tuple(uvl[ls[j]].uv), tuple(uvl[ls[j + 1]].uv)])
tri_v = np.array(tri_v)
tri_uv = np.array(tri_uv)
# vertex normals of his shape (area weighted)
a, b, c = MA[tri_v[:, 0]], MA[tri_v[:, 1]], MA[tri_v[:, 2]]
fn = np.cross(b - a, c - a)
VN = np.zeros_like(MA)
for k in range(3):
    np.add.at(VN, tri_v[:, k], fn)
VN /= np.maximum(np.linalg.norm(VN, axis=1, keepdims=True), 1e-12)
# outward: on the face the normals must point forward (-y)
SK = np.zeros(NV, bool)
SK[tri_v.ravel()] = True
eyes = np.array(sorted(set(i for p in me.polygons if p.material_index == 1 for i in p.vertices)))
EYE_Z = float(MA[eyes, 2].mean())
front = SK & (np.abs(MA[:, 0]) < 0.03) & (np.abs(MA[:, 2] - EYE_Z + 0.04) < 0.02)
if VN[front, 1].mean() > 0:
    VN = -VN
el = MA[eyes[MA[eyes, 0] > 0]].mean(0)
er = MA[eyes[MA[eyes, 0] < 0]].mean(0)
mid = SK & (np.abs(MA[:, 0]) < 0.004)
cand = np.nonzero(mid & (MA[:, 2] < EYE_Z - 0.01) & (MA[:, 2] > EYE_Z - 0.09))[0]
nose = MA[cand[np.argmin(MA[cand, 1])]]


def front_y(z, x=0.0, halfw=0.004):
    m = SK & (np.abs(MA[:, 0] - x) < halfw) & (np.abs(MA[:, 2] - z) < 0.002)
    return float(MA[m, 1].min()) if m.any() else 9.0


# the mouth slit: on the midline, the deepest notch of the profile between the upper and lower lip
zs = np.arange(nose[2] - 0.055, nose[2] - 0.012, 0.0005)
prof = np.array([front_y(z) for z in zs])
# lips stand forward: the slit is the most posterior point between the two most forward lip points
ok = prof < 8
zs, prof = zs[ok], prof[ok]
up_i = int(np.argmin(prof[zs > nose[2] - 0.035])) + int(np.sum(zs <= nose[2] - 0.035))
lo_i = int(np.argmin(prof[zs < nose[2] - 0.030]))
lo_i, up_i = min(lo_i, up_i), max(lo_i, up_i)
slit_i = lo_i + int(np.argmax(prof[lo_i:up_i + 1]))
mouth_z = float(zs[slit_i])
mouth = np.array([0.0, float(prof[slit_i]), mouth_z])
# the mouth's corners: the farthest skin points sideways along the slit that are still forward of the cheeks
band = SK & (np.abs(MA[:, 2] - mouth_z) < 0.003) & (MA[:, 1] < mouth[1] + 0.012)
corners = []
for sgn in (1, -1):
    m = band & (MA[:, 0] * sgn > 0)
    i = np.nonzero(m)[0]
    corners.append(MA[i[np.argmax(np.abs(MA[i, 0]))]] if len(i) else mouth + np.array([sgn * 0.025, 0, 0]))
# the nostril wings: widest skin points at the nose's base height
nb = nose[2] - 0.012
band = SK & (np.abs(MA[:, 2] - nb) < 0.003) & (MA[:, 1] < nose[1] + 0.025)
wings = []
for sgn in (1, -1):
    i = np.nonzero(band & (MA[:, 0] * sgn > 0))[0]
    wings.append(MA[i[np.argmax(np.abs(MA[i, 0]))]])
bi = [i for i, m in enumerate(me.materials) if m and "Brow" in m.name]
bv = np.array(sorted(set(v for p in me.polygons if p.material_index in bi for v in p.vertices)))
brows = [MA[bv[MA[bv, 0] * s > 0]].mean(0) for s in (1, -1)] if len(bv) else [el + [0, 0, 0.02], er + [0, 0, 0.02]]
LM = {"eye_l": el, "eye_r": er, "nose": nose, "mouth": mouth, "mouth_l": corners[0], "mouth_r": corners[1],
      "wing_l": wings[0], "wing_r": wings[1], "brow_l": brows[0], "brow_r": brows[1]}
for k, v in LM.items():
    print("FACE %-8s %s" % (k, np.round(v, 4)))
np.savez_compressed(OUT, tri_v=tri_v, tri_uv=tri_uv, pos=MA, nrm=VN, names=np.array(list(LM.keys())),
                    lms=np.array(list(LM.values())))
print("FACE written", OUT, len(tri_v), "triangles")
