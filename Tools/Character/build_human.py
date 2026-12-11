"""Arcane Realms: the realistic, customisable human, built on the Unreal mannequin's skeleton.

    blender -b -P Tools/Character/build_human.py -- --manny <SKM_Manny.fbx> --packs <mpfb_packs dir> --out <SourceAssets/Character>

What it does
  1. Makes a MakeHuman body with MPFB (CC0 base mesh, skins, eyes, brows, lashes, hair, beards).
  2. Records every customisation as a shape key (later a morph target): build, age, sex, and the face.
     Macro changes (age, weight...) are the difference between two whole MPFB humans; face changes are MakeHuman targets.
  3. Reshapes the body onto the joints of the Unreal mannequin (SK_Mannequin): uniform scale to its height, then each
     limb bone moved onto the mannequin's own bone by linear blend skinning with MakeHuman's weights.
  4. Re-weights the skin to the mannequin's bones (trunk spread over its five spine and two neck bones by height,
     limbs shared with the twist bones along their length), so the game's existing animation blueprint drives it.
  5. Writes one FBX per part (body with eyes / brows / lashes, each hairstyle, each beard), each carrying the same
     morph target names, plus the textures, and a manifest (parts, morphs, textures) the Unreal import script reads.
"""
import bpy, bmesh, json, math, os, shutil, sys
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
from bl_ext.blender_org.mpfb.services.humanservice import HumanService
from bl_ext.blender_org.mpfb.services.targetservice import TargetService

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
arg = lambda k, d=None: argv[argv.index(k) + 1] if k in argv else d
MANNY = arg("--manny")
PACKS = arg("--packs", "G:/GameDev/assets/mpfb_packs")
OUT = arg("--out")
SHOTS = arg("--shots")
SYS = os.path.join(PACKS, "makehuman_system_assets")
os.makedirs(os.path.join(OUT, "Textures"), exist_ok=True)
NOTES = []

# ------------------------------------------------------------------ what can be customised
MACROS = {          # morph name: changes to the default macro settings (the base is male, 25 years, average build)
    "Feminine": {"gender": 0.0},
    "Older": {"age": 1.0},
    "Younger": {"age": 0.375},
    "Heavy": {"weight": 1.0},
    "Slim": {"weight": 0.0},
    "Muscular": {"muscle": 1.0},
    "Soft": {"muscle": 0.0},
    "LongLimbed": {"proportions": 1.0},
}
BUST = ("Bust", {"gender": 0.0, "cupsize": 1.0}, {"gender": 0.0})   # on top of Feminine: fuller bust
FACE = {
    "NoseWide": ["nose-scale-horiz-incr"], "NoseNarrow": ["nose-scale-horiz-decr"],
    "NoseLong": ["nose-scale-vert-incr"], "NoseShort": ["nose-scale-vert-decr"],
    "NoseHump": ["nose-hump-incr"], "NoseUp": ["nose-point-up"],
    "ChinProminent": ["chin-prominent-incr"], "ChinReceding": ["chin-prominent-decr"],
    "JawWide": ["chin-width-incr"], "JawNarrow": ["chin-width-decr"],
    "CheekBones": ["l-cheek-bones-incr", "r-cheek-bones-incr"],
    "CheeksFull": ["l-cheek-volume-incr", "r-cheek-volume-incr"], "CheeksHollow": ["l-cheek-volume-decr", "r-cheek-volume-decr"],
    "EyesLarge": ["l-eye-scale-incr", "r-eye-scale-incr"], "EyesSmall": ["l-eye-scale-decr", "r-eye-scale-decr"],
    "BrowsHigh": ["eyebrows-trans-up"], "BrowsLow": ["eyebrows-trans-down"],
    "LipsFull": ["mouth-lowerlip-volume-incr", "mouth-upperlip-volume-incr"],
    "LipsThin": ["mouth-lowerlip-volume-decr", "mouth-upperlip-volume-decr"],
    "MouthWide": ["mouth-scale-horiz-incr"], "MouthNarrow": ["mouth-scale-horiz-decr"],
    "EarsLarge": ["l-ear-scale-incr", "r-ear-scale-incr"], "EarsSmall": ["l-ear-scale-decr", "r-ear-scale-decr"],
    "EarsPointed": ["l-ear-shape-pointed", "r-ear-shape-pointed"],
    "HeadSquare": ["head-square"], "HeadRound": ["head-round"], "HeadOval": ["head-oval"],
    "FaceAged": ["head-age-incr"],
}
HAIR = {   # part name: mhclo (relative to the packs folder)
    "Short": "makehuman_system_assets/hair/short02/short02.mhclo",
    "Cropped": "makehuman_system_assets/hair/short04/short04.mhclo",
    "Long": "makehuman_system_assets/hair/long01/long01.mhclo",
    "Ponytail": "makehuman_system_assets/hair/ponytail01/ponytail01.mhclo",
    "Braid": "makehuman_system_assets/hair/braid01/braid01.mhclo",
    "Curls": "makehuman_system_assets/hair/afro01/afro01.mhclo",
    "Bob": "makehuman_system_assets/hair/bob02/bob02.mhclo",
    "Mane": "hair01/hair/sonntag78_junglebook_hair/sonntag78_junglebook_hair.mhclo",
}
BEARD = {
    "Scruffy": "bodyparts05/clothes/wdg_scruffy_beard/wdg_scruffy_beard.mhclo",
    "Full": "bodyparts05/clothes/grinsegold_beard_sigmund_wip/grinsegold_beard_sigmund_wip.mhclo",
    "Viking": "bodyparts05/clothes/rehmanpolanski_beard_viking/rehmanpolanski_beard_viking.mhclo",
    "Faun": "bodyparts05/clothes/culturalibre_faun_beard/culturalibre_faun_beard.mhclo",
    "Moustache": "bodyparts05/clothes/rehmanpolanski_moustache_viking/rehmanpolanski_moustache_viking.mhclo",
}
FACE_PARTS = {   # merged into the body, each its own material slot
    "Eyes": ("makehuman_system_assets/eyes/low-poly/low-poly.mhclo", "Eyes"),
    "Brows": ("makehuman_system_assets/eyebrows/eyebrow001/eyebrow001.mhclo", "Eyebrows"),
    "Lashes": ("makehuman_system_assets/eyelashes/eyelashes01/eyelashes01.mhclo", "Eyelashes"),
}
SKINS = ["young_caucasian_male", "young_caucasian_female", "young_asian_male", "young_asian_female", "young_african_male",
         "young_african_female", "old_caucasian_male", "old_caucasian_female", "old_african_male", "old_asian_female"]


# ------------------------------------------------------------------ helpers
def full_coords(obj):
    """Every vertex (helpers too) with all shape keys mixed in."""
    if not obj.data.shape_keys:
        return np.array([v.co[:] for v in obj.data.vertices])
    k = obj.shape_key_add(name="__mix", from_mix=True)
    a = np.array([d.co[:] for d in k.data])
    obj.shape_key_remove(k)
    return a


def new_human(macro_changes):
    macro = TargetService.get_default_macro_info_dict()
    macro["gender"] = 1.0
    macro.update(macro_changes)
    return HumanService.create_human(mask_helpers=True, detailed_helpers=True, extra_vertex_groups=True,
                                     feet_on_ground=False, scale=0.1, macro_detail_dict=macro)


def delete(obj):
    for c in list(obj.children):
        delete(c)
    bpy.data.objects.remove(obj, do_unlink=True)


def mesh_arrays(obj):
    me = obj.data
    co = np.array([v.co[:] for v in me.vertices])
    faces = [list(p.vertices) for p in me.polygons]
    uvl = me.uv_layers.active
    uvs = [[tuple(uvl.data[li].uv) for li in p.loop_indices] for p in me.polygons] if uvl else None
    return co, faces, uvs


def read_mhmat_texture(mhclo):
    folder = os.path.dirname(mhclo)
    mat = None
    for line in open(mhclo, encoding="utf-8", errors="ignore"):
        if line.startswith("material "):
            mat = os.path.join(folder, line.split(None, 1)[1].strip())
    if not mat or not os.path.exists(mat):
        cands = [f for f in os.listdir(folder) if f.endswith(".mhmat")]
        mat = os.path.join(folder, cands[0]) if cands else None
    tex = {}
    if mat:
        for line in open(mat, encoding="utf-8", errors="ignore"):
            p = line.split(None, 1)
            if len(p) == 2 and p[0] in ("diffuseTexture", "normalmapTexture", "transparencyTexture"):
                f = os.path.join(os.path.dirname(mat), p[1].strip())
                if os.path.exists(f):
                    tex[p[0]] = f
    if "diffuseTexture" not in tex:
        pngs = [f for f in os.listdir(folder) if f.lower().endswith(".png") and "normal" not in f.lower() and "thumb" not in f.lower()]
        if pngs:
            tex["diffuseTexture"] = os.path.join(folder, pngs[0])
    return tex


def copy_tex(src, name):
    ext = os.path.splitext(src)[1].lower()
    dst = os.path.join(OUT, "Textures", name + ext)
    shutil.copyfile(src, dst)
    return os.path.basename(dst)


# ------------------------------------------------------------------ 1. the mannequin's joints
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=MANNY)
ARM = next(o for o in bpy.data.objects if o.type == "ARMATURE")
# The FBX holds the bones in centimetres under a 0.01-scaled empty: bake that scale into the bones (metres, scale 1).
mw = ARM.matrix_world.copy()
ARM.parent = None
ARM.matrix_world = mw
for o in [o for o in bpy.data.objects if o is not ARM]:
    bpy.data.objects.remove(o, do_unlink=True)
bpy.context.view_layer.objects.active = ARM
ARM.select_set(True)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
J = {b.name: np.array((ARM.matrix_world @ b.head_local)[:]) for b in ARM.data.bones}
JT = {b.name: np.array((ARM.matrix_world @ b.tail_local)[:]) for b in ARM.data.bones}
MANNY_BONES = [b.name for b in ARM.data.bones]

# ------------------------------------------------------------------ 2. base human and the macro morphs
variants = {}
for name, change in list(MACROS.items()) + [(BUST[0] + "_a", BUST[1]), (BUST[0] + "_b", BUST[2])]:
    h = new_human(change)
    variants[name] = full_coords(h)
    delete(h)
body = new_human({})
base_full = full_coords(body)
DELTA = {name: variants[name] - base_full for name in MACROS}
DELTA[BUST[0]] = variants[BUST[0] + "_a"] - variants[BUST[0] + "_b"]

missing = []
for name, targets in FACE.items():
    d = np.zeros_like(base_full)
    found = 0
    for t in targets:
        path = TargetService.target_full_path(t)
        if not path or not os.path.exists(path):
            missing.append(t)
            continue
        before = {k.name for k in body.data.shape_keys.key_blocks} if body.data.shape_keys else set()
        TargetService.load_target(body, path, weight=1.0, name="__t")
        kb = [k for k in body.data.shape_keys.key_blocks if k.name not in before][0]
        kb.value = 0.0
        ref = kb.relative_key
        d += np.array([x.co[:] for x in kb.data]) - np.array([x.co[:] for x in ref.data])
        body.shape_key_remove(kb)
        found += 1
    if found:
        DELTA[name] = d
if missing:
    NOTES.append("targets not found: " + ", ".join(missing))

TargetService.bake_targets(body)
HumanService.add_builtin_rig(body, "game_engine", import_weights=True)
RIG = body.parent
# work in world space throughout: MPFB keeps the mesh centred on its object and lifts the object onto the ground
BW = np.array(body.matrix_world)
BASE = np.array([v.co[:] for v in body.data.vertices]) @ BW[:3, :3].T + BW[:3, 3]
DELTA = {m: d @ BW[:3, :3].T for m, d in DELTA.items()}
N = len(BASE)
_c, BFACES, BUVS = mesh_arrays(body)

# MakeHuman weights as a dense matrix
MB = [b.name for b in RIG.data.bones]
MBI = {n: i for i, n in enumerate(MB)}
W = np.zeros((N, len(MB)))
gid = {g.index: g.name for g in body.vertex_groups}
for v in body.data.vertices:
    for g in v.groups:
        n = gid[g.group]
        if n in MBI:
            W[v.index, MBI[n]] = g.weight
s = W.sum(1)
W[s > 0] /= s[s > 0, None]
helper_groups = {body.vertex_groups[n].index for n in ("HelperGeometry", "JointCubes") if n in body.vertex_groups}
IS_SKIN = np.ones(N, bool)
for v in body.data.vertices:
    if any(g.group in helper_groups and g.weight > 0.5 for g in v.groups):
        IS_SKIN[v.index] = False

MH = {b.name: np.array((RIG.matrix_world @ b.head_local)[:]) for b in RIG.data.bones}
MHT = {b.name: np.array((RIG.matrix_world @ b.tail_local)[:]) for b in RIG.data.bones}
# MPFB centres the body on its hips: stand it (and its joints) on the ground before measuring anything
Z0 = np.array([0.0, 0.0, BASE[IS_SKIN, 2].min()])
BASE = BASE - Z0
for d in (MH, MHT):
    for k in d:
        d[k] = d[k] - Z0

# ------------------------------------------------------------------ 3. proxies (fitted by MPFB to the base body)
proxies = {}   # name -> dict(kind, co, faces, uvs, tex)
for name, (rel, kind) in FACE_PARTS.items():
    proxies[name] = (os.path.join(PACKS, rel), kind, "face")
for name, rel in HAIR.items():
    proxies["Hair_" + name] = (os.path.join(PACKS, rel), "Hair", "hair")
for name, rel in BEARD.items():
    proxies["Beard_" + name] = (os.path.join(PACKS, rel), "Clothes", "beard")
P = {}
for name, (mhclo, kind, group) in proxies.items():
    if not os.path.exists(mhclo):
        NOTES.append("missing asset " + mhclo)
        continue
    o = HumanService.add_mhclo_asset(mhclo, body, asset_type=kind, subdiv_levels=0, material_type="MAKESKIN")
    for m in list(o.modifiers):
        if m.type == "SUBSURF":
            o.modifiers.remove(m)
    bpy.context.view_layer.update()
    dg = bpy.context.evaluated_depsgraph_get()
    ev = o.evaluated_get(dg)
    me = ev.to_mesh()
    co = np.array([(o.matrix_world @ v.co)[:] for v in me.vertices]) - Z0
    faces = [list(p.vertices) for p in me.polygons]
    uvl = me.uv_layers.active
    uvs = [[tuple(uvl.data[li].uv) for li in p.loop_indices] for p in me.polygons] if uvl else None
    ev.to_mesh_clear()
    P[name] = {"co": co, "faces": faces, "uvs": uvs, "tex": read_mhmat_texture(mhclo), "group": group}
    bpy.data.objects.remove(o, do_unlink=True)

# bind every proxy vertex to the body surface (helpers included: MakeHuman fits proxies to them)
tris = []
for p in body.data.polygons:
    vs = list(p.vertices)
    for i in range(1, len(vs) - 1):
        tris.append((vs[0], vs[i], vs[i + 1]))
tris = np.array(tris)
bvh = BVHTree.FromPolygons([Vector(c) for c in BASE], tris.tolist())


def bind(points):
    idx = np.zeros((len(points), 3), int)
    bary = np.zeros((len(points), 3))
    for i, p in enumerate(points):
        loc, nrm, fi, dist = bvh.find_nearest(Vector(p))
        a, b, c = (BASE[j] for j in tris[fi])
        v0, v1, v2 = b - a, c - a, np.array(loc[:]) - a
        d00, d01, d11, d20, d21 = v0 @ v0, v0 @ v1, v1 @ v1, v2 @ v0, v2 @ v1
        den = d00 * d11 - d01 * d01 or 1e-12
        bv = (d11 * d20 - d01 * d21) / den
        bw = (d00 * d21 - d01 * d20) / den
        idx[i] = tris[fi]
        bary[i] = (1 - bv - bw, bv, bw)
    return idx, np.clip(bary, 0, 1)


for name, p in P.items():
    idx, bary = bind(p["co"])
    p["idx"], p["bary"] = idx, bary
    p["W"] = np.einsum("nk,nkb->nb", bary, W[idx])
    p["delta"] = {m: np.einsum("nk,nkc->nc", bary, d[idx]) for m, d in DELTA.items()}

# ------------------------------------------------------------------ 4. reshape onto the mannequin
K = J["head"][2] / MH["head"][2]
S = np.diag([K, K, K, 1.0])


def seg_matrix(h0, t0, h1, t1):
    """Moves the segment h0-t0 onto h1-t1: rotate, stretch along the segment, translate."""
    d0 = (t0 - h0); l0 = np.linalg.norm(d0); d0 /= l0
    d1 = (t1 - h1); l1 = np.linalg.norm(d1); d1 /= l1
    R = np.array(Vector(d0).rotation_difference(Vector(d1)).to_matrix())
    St = np.eye(3) + (l1 / l0 - 1.0) * np.outer(d0, d0)
    L = R @ St
    M = np.eye(4)
    M[:3, :3] = L
    M[:3, 3] = h1 - L @ h0
    return M


MS = {n: S.copy() for n in MB}
mh = {n: (S[:3, :3] @ MH[n]) for n in MH}
mht = {n: (S[:3, :3] @ MHT[n]) for n in MHT}
CH = {"upperarm": "lowerarm", "lowerarm": "hand", "thigh": "calf", "calf": "foot", "foot": "ball"}
for sd in ("l", "r"):
    for b, c in CH.items():
        MS[f"{b}_{sd}"] = seg_matrix(mh[f"{b}_{sd}"], mh[f"{c}_{sd}"], J[f"{b}_{sd}"], J[f"{c}_{sd}"]) @ S
    MS[f"hand_{sd}"] = seg_matrix(mh[f"hand_{sd}"], mh[f"middle_01_{sd}"], J[f"hand_{sd}"], J[f"middle_01_{sd}"]) @ S
    b = f"ball_{sd}"
    d0 = mht[b] - mh[b]
    MS[b] = seg_matrix(mh[b], mht[b], J[b], J[b] + d0) @ S
    for f in ("thumb", "index", "middle", "ring", "pinky"):
        for k in (1, 2, 3):
            b = f"{f}_0{k}_{sd}"
            if b not in mh or b not in J:
                continue
            if k < 3:
                n = f"{f}_0{k + 1}_{sd}"
                MS[b] = seg_matrix(mh[b], mh[n], J[b], J[n]) @ S
            else:
                pv = f"{f}_02_{sd}"
                d1 = J[b] - J[pv]; d1 /= np.linalg.norm(d1)
                l0 = np.linalg.norm(mht[b] - mh[b])
                MS[b] = seg_matrix(mh[b], mht[b], J[b], J[b] + d1 * l0) @ S
MSTACK = np.stack([MS[n] for n in MB])


def conform(co, w, deltas):
    A = np.einsum("nb,bij->nij", w, MSTACK)
    none = w.sum(1) < 1e-6
    A[none] = S
    out = np.einsum("nij,nj->ni", A[:, :3, :3], co) + A[:, :3, 3]
    dd = {m: np.einsum("nij,nj->ni", A[:, :3, :3], d) for m, d in deltas.items()}
    return out, dd


CO, CDELTA = conform(BASE, W, DELTA)
for p in P.values():
    p["co"], p["delta"] = conform(p["co"], p["W"], p["delta"])

# ------------------------------------------------------------------ 5. weights on the mannequin's bones
UB = {n: i for i, n in enumerate(MANNY_BONES)}
UW = np.zeros((N, len(MANNY_BONES)))


def add(col, w):
    UW[:, UB[col]] += w


def tent(z, anchors):
    """Shares of a value spread between anchors (name, position) by position, piecewise linear."""
    out = {n: np.zeros_like(z) for n, _ in anchors}
    zs = [a for _, a in anchors]
    for i, (n, a) in enumerate(anchors):
        w = np.zeros_like(z)
        if i == 0:
            w = np.where(z <= a, 1.0, w)
        if i == len(anchors) - 1:
            w = np.where(z >= a, 1.0, w)
        if i > 0:
            lo = zs[i - 1]
            w = np.where((z > lo) & (z <= a), (z - lo) / (a - lo), w)
        if i < len(anchors) - 1:
            hi = zs[i + 1]
            w = np.where((z > a) & (z < hi), (hi - z) / (hi - a), w)
        out[n] += w
    return out


def mid(a, b):
    return 0.5 * (J[a][2] + J[b][2])


trunk = sum(W[:, MBI[n]] for n in ("Root", "pelvis", "spine_01", "spine_02", "spine_03", "neck_01") if n in MBI)
spine_anchors = [("pelvis", J["spine_01"][2] - 0.01), ("spine_01", mid("spine_01", "spine_02")), ("spine_02", mid("spine_02", "spine_03")),
                 ("spine_03", mid("spine_03", "spine_04")), ("spine_04", mid("spine_04", "spine_05")), ("spine_05", mid("spine_05", "neck_01")),
                 ("neck_01", mid("neck_01", "neck_02")), ("neck_02", mid("neck_02", "head"))]
for n, share in tent(CO[:, 2], spine_anchors).items():
    add(n, trunk * share)
add("head", W[:, MBI["head"]])


def along(a, b):
    d = J[b] - J[a]
    return np.clip(((CO - J[a]) @ d) / (d @ d), 0, 1)


for sd in ("l", "r"):
    add(f"clavicle_{sd}", W[:, MBI[f"clavicle_{sd}"]])
    t = along(f"upperarm_{sd}", f"lowerarm_{sd}")
    for n, share in tent(t, [(f"upperarm_{sd}", 0.0), (f"upperarm_twist_01_{sd}", 0.33), (f"upperarm_twist_02_{sd}", 0.67), (f"upperarm_{sd}", 1.0)]).items():
        add(n, W[:, MBI[f"upperarm_{sd}"]] * share)
    t = along(f"lowerarm_{sd}", f"hand_{sd}")
    for n, share in tent(t, [(f"lowerarm_{sd}", 0.15), (f"lowerarm_twist_02_{sd}", 0.45), (f"lowerarm_twist_01_{sd}", 0.8)]).items():
        add(n, W[:, MBI[f"lowerarm_{sd}"]] * share)
    t = along(f"thigh_{sd}", f"calf_{sd}")
    for n, share in tent(t, [(f"thigh_{sd}", 0.0), (f"thigh_twist_01_{sd}", 0.33), (f"thigh_twist_02_{sd}", 0.67), (f"thigh_{sd}", 1.0)]).items():
        add(n, W[:, MBI[f"thigh_{sd}"]] * share)
    t = along(f"calf_{sd}", f"foot_{sd}")
    for n, share in tent(t, [(f"calf_{sd}", 0.0), (f"calf_twist_02_{sd}", 0.33), (f"calf_twist_01_{sd}", 0.67), (f"calf_{sd}", 1.0)]).items():
        add(n, W[:, MBI[f"calf_{sd}"]] * share)
    for b in ("hand", "foot", "ball"):
        add(f"{b}_{sd}", W[:, MBI[f"{b}_{sd}"]])
    for f in ("thumb", "index", "middle", "ring", "pinky"):
        for k in (1, 2, 3):
            b = f"{f}_0{k}_{sd}"
            if b in MBI and b in UB:
                add(b, W[:, MBI[b]])
s = UW.sum(1)
NOTES.append("skin vertices without weights after mapping: %d" % int(((s < 1e-6) & IS_SKIN).sum()))
UW[s > 0] /= s[s > 0, None]
UW[s <= 0, UB["pelvis"]] = 1.0

for name, p in P.items():
    w = np.einsum("nk,nkb->nb", p["bary"], UW[p["idx"]])
    if name == "Eyes":
        w = np.zeros_like(w); w[:, UB["head"]] = 1.0
    p["UW"] = w

# ------------------------------------------------------------------ 6. write clean meshes on the mannequin's armature
for o in [o for o in bpy.data.objects if o is not ARM]:
    bpy.data.objects.remove(o, do_unlink=True)
MORPHS = list(CDELTA.keys())


def build(name, parts):
    """parts: list of (co, faces, uvs, weights, deltas, material, keep_vertex_mask or None)."""
    verts, faces, uvs, mats, wts, dls, mnames = [], [], [], [], [], {m: [] for m in MORPHS}, []
    off = 0
    for co, fs, uv, w, dd, mat, keep in parts:
        if keep is not None:
            remap = -np.ones(len(co), int)
            remap[keep] = np.arange(keep.sum())
            fi = [i for i, f in enumerate(fs) if all(keep[j] for j in f)]
            fs2 = [[remap[j] for j in fs[i]] for i in fi]
            uv2 = [uv[i] for i in fi] if uv else None
            co, w = co[keep], w[keep]
            dd = {m: d[keep] for m, d in dd.items()}
            fs, uv = fs2, uv2
        if mat not in mnames:
            mnames.append(mat)
        mi = mnames.index(mat)
        verts.append(co); wts.append(w)
        for m in MORPHS:
            dls[m].append(dd.get(m, np.zeros_like(co)))
        for i, f in enumerate(fs):
            faces.append([j + off for j in f]); mats.append(mi)
            uvs.append(uv[i] if uv else [(0, 0)] * len(f))
        off += len(co)
    V = np.concatenate(verts); Wt = np.concatenate(wts)
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(v) for v in V], [], faces)
    uvl = me.uv_layers.new(name="UVMap")
    li = 0
    for p in me.polygons:
        for k, l in enumerate(p.loop_indices):
            uvl.data[l].uv = uvs[p.index][k]
        p.material_index = mats[p.index]
        p.use_smooth = True
    for mn in mnames:
        m = bpy.data.materials.get(mn) or bpy.data.materials.new(mn)
        me.materials.append(m)
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    for bi, bn in enumerate(MANNY_BONES):
        idx = np.nonzero(Wt[:, bi] > 1e-4)[0]
        if len(idx):
            g = ob.vertex_groups.new(name=bn)
            for i in idx:
                g.add([int(i)], float(Wt[i, bi]), "REPLACE")
    ob.shape_key_add(name="Basis")
    for m in MORPHS:
        D = np.concatenate(dls[m])
        if np.abs(D).max() < 1e-5:
            continue
        kb = ob.shape_key_add(name=m)
        kb.value = 0.0
        kb.data.foreach_set("co", (V + D).astype(np.float32).ravel())
    ob.parent = ARM
    mod = ob.modifiers.new("Armature", "ARMATURE")
    mod.object = ARM
    return ob


# body + eyes + brows + lashes; hair and beards each on their own
TEX = {}
parts = [(CO, BFACES, BUVS, UW, CDELTA, "M_Skin", IS_SKIN)]
for n, mat in (("Eyes", "M_Eyes"), ("Brows", "M_Brows"), ("Lashes", "M_Lashes")):
    if n in P:
        p = P[n]
        parts.append((p["co"], p["faces"], p["uvs"], p["UW"], p["delta"], mat, None))
        if "diffuseTexture" in p["tex"]:
            TEX[mat] = copy_tex(p["tex"]["diffuseTexture"], "T_" + n)
objs = {"Body": build("SKM_Human_Body", parts)}
for name, p in P.items():
    if p["group"] in ("hair", "beard"):
        mat = "M_" + name
        objs[name] = build("SKM_" + name, [(p["co"], p["faces"], p["uvs"], p["UW"], p["delta"], mat, None)])
        if "diffuseTexture" in p["tex"]:
            TEX[mat] = copy_tex(p["tex"]["diffuseTexture"], "T_" + name)
        if "normalmapTexture" in p["tex"]:
            TEX[mat + "_N"] = copy_tex(p["tex"]["normalmapTexture"], "T_" + name + "_N")

skins = {}
for sk in SKINS:
    folder = os.path.join(SYS, "skins", sk)
    if os.path.isdir(folder):
        png = [f for f in os.listdir(folder) if f.endswith("_diffuse.png")]
        if png:
            skins[sk] = copy_tex(os.path.join(folder, png[0]), "T_Skin_" + "".join(w.title() for w in sk.split("_")))
aksel = os.path.join(PACKS, "skins02/skins/mindfront_aksel_skin")
TEX["M_Skin_N"] = copy_tex(os.path.join(aksel, "Aksel_Skin_NRM.png"), "T_Skin_N")
TEX["M_Skin_S"] = copy_tex(os.path.join(aksel, "Aksel_Skin_SPEC.png"), "T_Skin_Spec")
eyes = {}
ed = os.path.join(SYS, "eyes", "materials")
for f in sorted(os.listdir(ed)):
    if f.endswith("_eye.png"):
        eyes[f[:-8]] = copy_tex(os.path.join(ed, f), "T_Eye_" + f[:-8].title())

# ------------------------------------------------------------------ 7. export
# The build file is kept in metres (build_garments.py measures the body in metres); the FBX files are written in centimetres.
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "human_build.blend"))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fbx_cm
fbx_cm.to_centimetres(ARM, objs.values())
for name, ob in objs.items():
    fbx_cm.export(ARM, ob, OUT)

height = float(CO[IS_SKIN, 2].max())
manifest = {"parts": {n: o.name for n, o in objs.items()}, "morphs": MORPHS, "materials": TEX, "skins": skins, "eyes": eyes,
            "height_m": round(height, 3), "scale_from_makehuman": round(float(K), 4), "notes": NOTES,
            "vertices": {n: len(o.data.vertices) for n, o in objs.items()}}
json.dump(manifest, open(os.path.join(OUT, "character_manifest.json"), "w"), indent=1)
print("HUMAN_DONE", json.dumps({k: manifest[k] for k in ("height_m", "notes", "vertices")}))
