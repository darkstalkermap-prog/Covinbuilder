"""Arcane Realms: a wizard's outfit generated from his reference sheet, fitted to the game's human and skeleton.

    blender -b SourceAssets/Character/human_build.blend -P Tools/Character/fit_outfit.py -- \
        --outfit <generated.glb> --albedo <reference projection png> --out SourceAssets/Character/Wizards/Ashroad \
        --name Ashroad [--debug <dir>] [--only Hat,Cloak,Robe,Gear,Boots]

The outfit is a mesh made by Hunyuan3D-2mv from the sheet's four views (front, left, back, right) and painted with the
sheet itself (G:/GameDev/tools/ref_project.py), so its drapes, layers, patches and colours are the sheet's. The figure's
own head, hair, beard and hands are cut away: the game's body, face and hands wear it, and the hair and beard stay his
own swappable pieces. What is left is cut into swappable pieces by what they are (colour and place):

    SKM_<Name>_OHat    the hat: rigid on the head, fitted to the head the game gives him
    SKM_<Name>_Mantle  the dark shawl and cloak over the shoulders, down to the shins
    SKM_<Name>_Robe    the light grey robe: sleeves, belted body, layered skirts
    SKM_<Name>_OGear   belt, pouch, bag and their straps
    SKM_<Name>_OBoots  boots

Fitting: the figure is scaled so his eyes are at the body's eye height (from the sheet: eyes at 0.885 of the figure's
height), centred on the body, and the body is posed with its arms where the figure's hang. Each point then takes the
skin weights of the nearest posed body point (smoothed over the cloth); cloth that hangs free below the hips takes a
skirt's weights instead (spine, pelvis and both thighs blended by side, a share of the calves behind), so the robes do
not split like trousers. Every point is then moved back to the bind pose by the inverse of its own blended bone matrix,
and written in the base body's space with the body morphs of the nearest skin point, like the wardrobe's garments.
"""
import json
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector, kdtree
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
_src = open(os.path.join(HERE, "build_garments.py"), encoding="utf-8").read()
exec(compile(_src.split("# ------------------------------------------------------------------ main")[0], "build_garments.py", "exec"))
sys.path.insert(0, HERE)
import fbx_cm  # noqa: E402

NAME = arg("--name", "Ashroad")
OUTFIT = os.path.abspath(arg("--outfit"))
ALBEDO = arg("--albedo")
DEBUG = arg("--debug")
WANT = set(arg("--only", "OHat,Robes,Mantle,Robe,OGear,OBoots").split(","))
EYE_SHARE = float(arg("--eye-share", "0.885"))
if DEBUG:
    os.makedirs(DEBUG, exist_ok=True)
STATS = {}

# ------------------------------------------------------------------ the body with his sliders (as in build_ashroad.py)
ALLK = [k.name for k in me.shape_keys.key_blocks if k.name != "Basis"]
DALL = {}
for k in ALLK:
    a_ = np.empty(NV * 3, np.float32)
    me.shape_keys.key_blocks[k].data.foreach_get("co", a_)
    DALL[k] = a_.reshape(-1, 3) - CO
ASH = json.loads(arg("--sliders", "{}")) or {
    "Older": 1.0, "Slim": 0.45, "Soft": 0.15, "LongLimbed": 0.25, "FaceAged": 1.0, "HeadSquare": 0.15, "HeadOval": 0.5,
    "NoseNarrow": 0.1, "NoseLong": 0.35, "NoseHump": 0.3, "ChinProminent": 0.15, "JawNarrow": 0.1, "CheekBones": 0.5,
    "CheeksHollow": 0.55, "EyesSmall": 0.1, "BrowsLow": 0.1, "LipsThin": 0.45, "EarsLarge": 0.15}
# his own body (Tools/Character/build_ashroad_body.py, run this tool on ashroad_body.blend) has one more morph: the
# portrait's face beyond the sliders
if "AshroadFace" in me.shape_keys.key_blocks and "--no-ashroad-face" not in sys.argv:
    ASH["AshroadFace"] = 1.0
ASHD = np.zeros_like(CO)
for k, wgt in ASH.items():
    ASHD += wgt * DALL[k]
MA = CO + ASHD
EYEV = sorted(set(i for p in me.polygons if p.material_index == 1 for i in p.vertices))
EYE_Z = float(MA[EYEV, 2].mean())
TOP_Z = float(MA[SKIN, 2].max())
SKIN_POLYS = [list(p.vertices) for p in me.polygons if p.material_index == 0]
print("FIT body: eyes %.3f top %.3f" % (EYE_Z, TOP_Z))


def bone_mats():
    """Armature-space skinning matrix of every bone (posed @ rest^-1), as an (NB, 4, 4) array."""
    bpy.context.view_layer.update()
    M = np.zeros((NB, 4, 4))
    for i, bn in enumerate(BONES):
        M[i] = np.array(ARM.pose.bones[bn].matrix @ ARM.data.bones[bn].matrix_local.inverted())
    return M


def skin(points, w, M):
    """Linear blend skinning of points (n x 3) with weights w (n x NB) and bone matrices M."""
    Mv = np.einsum("vb,bij->vij", w, M)
    ph = np.concatenate([points, np.ones((len(points), 1))], axis=1)
    return np.einsum("vij,vj->vi", Mv, ph)[:, :3], Mv


def unskin(points, Mv):
    ph = np.concatenate([points, np.ones((len(points), 1))], axis=1)
    inv = np.linalg.inv(Mv)
    return np.einsum("vij,vj->vi", inv, ph)[:, :3]


def posed_head(name):
    bpy.context.view_layer.update()
    return np.array(ARM.pose.bones[name].matrix.to_translation())


def turn(name, q):
    bpy.context.view_layer.update()
    pb = ARM.pose.bones[name]
    c = pb.matrix.to_translation()
    pb.matrix = Matrix.Translation(c) @ q.to_matrix().to_4x4() @ Matrix.Translation(-c) @ pb.matrix
    bpy.context.view_layer.update()


def aim(name, child, target):
    cur = Vector(posed_head(child) - posed_head(name)).normalized()
    want = Vector(np.asarray(target) - posed_head(name)).normalized()
    turn(name, cur.rotation_difference(want))


def reach(sd, wrist, bend_fwd=0.06):
    """Two-bone reach: upper arm and forearm so the wrist lands on `wrist`, the elbow bent backwards (pole behind)."""
    S = posed_head("upperarm_" + sd)
    L1 = float(np.linalg.norm(J["lowerarm_" + sd] - J["upperarm_" + sd]))
    L2 = float(np.linalg.norm(J["hand_" + sd] - J["lowerarm_" + sd]))
    d = np.asarray(wrist) - S
    D = min(float(np.linalg.norm(d)), (L1 + L2) * 0.999)
    u = d / np.linalg.norm(d)
    pole = np.array([0.0, 1.0, 0.0])                     # elbows point back (the body faces -y)
    pole = pole - u * np.dot(pole, u)
    pole /= np.linalg.norm(pole)
    a1 = math.acos(np.clip((L1 * L1 + D * D - L2 * L2) / (2 * L1 * D), -1, 1))
    elbow = S + u * (L1 * math.cos(a1)) + pole * (L1 * math.sin(a1))
    aim("upperarm_" + sd, "lowerarm_" + sd, elbow)
    aim("lowerarm_" + sd, "hand_" + sd, S + u * D)
    return elbow


# ------------------------------------------------------------------ the generated outfit
bpy.ops.object.select_all(action="DESELECT")
before = set(bpy.data.objects)
bpy.ops.import_scene.gltf(filepath=OUTFIT)
new = [o for o in bpy.data.objects if o not in before]
meshes = [o for o in new if o.type == "MESH"]
bpy.ops.object.select_all(action="DESELECT")
for o in meshes:
    o.select_set(True)
bpy.context.view_layer.objects.active = meshes[0]
if len(meshes) > 1:
    bpy.ops.object.join()
FIT = bpy.context.view_layer.objects.active
FIT.name = "Outfit"
bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM")
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
for o in new:
    if o is not FIT and o.name in bpy.data.objects:
        bpy.data.objects.remove(o, do_unlink=True)
fme = FIT.data
bm = bmesh.new()
bm.from_mesh(fme)
bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
bm.to_mesh(fme)
bm.free()
GIMG = next((nd.image for m in fme.materials if m and m.use_nodes for nd in m.node_tree.nodes
             if nd.type == "TEX_IMAGE" and nd.image is not None), None)


def co_of(ob):
    v = np.empty(len(ob.data.vertices) * 3)
    ob.data.vertices.foreach_get("co", v)
    return v.reshape(-1, 3)


def pixels(img):
    w, h = img.size
    px = np.empty(w * h * 4, np.float32)
    img.pixels.foreach_get(px)
    return px.reshape(h, w, 4)


GPX = pixels(GIMG)
if ALBEDO:
    _ai = bpy.data.images.load(os.path.abspath(ALBEDO))
    APX = pixels(_ai)
else:
    _ai, APX = GIMG, GPX
NVF = len(fme.vertices)
LI = np.empty(len(fme.loops), np.int64)
fme.loops.foreach_get("vertex_index", LI)
UVL = np.empty(len(fme.loops) * 2)
fme.uv_layers.active.data.foreach_get("uv", UVL)
UVL = UVL.reshape(-1, 2)


def vertex_colour(px):
    h, w = px.shape[:2]
    uv = UVL % 1.0
    c = px[np.minimum((uv[:, 1] * h).astype(int), h - 1), np.minimum((uv[:, 0] * w).astype(int), w - 1), :3]
    out = np.zeros((NVF, 3))
    np.add.at(out, LI, c)
    return out / np.maximum(np.bincount(LI, minlength=NVF), 1)[:, None]


VCG = vertex_colour(GPX)          # the generator's own paint
VCA = vertex_colour(APX)          # the sheet laid on
P0 = co_of(FIT)
print("FIT outfit: %d verts, %d faces, bbox %s .. %s" % (NVF, len(fme.polygons), P0.min(0).round(3), P0.max(0).round(3)))

# which way does it face? the boots' toes point forward
zmin, zmax = P0[:, 2].min(), P0[:, 2].max()
Hf = zmax - zmin
feet = P0[P0[:, 2] < zmin + 0.03 * Hf]
fy = feet[:, 1]
toward = -1.0 if (fy.min() - np.median(fy)) ** 2 > (fy.max() - np.median(fy)) ** 2 else 1.0
if toward > 0:          # toes towards +y: turn half round so he faces -y like the body
    FIT.matrix_world = Matrix.Rotation(math.pi, 4, "Z")
    bpy.context.view_layer.update()
    bpy.ops.object.select_all(action="DESELECT")
    FIT.select_set(True)
    bpy.context.view_layer.objects.active = FIT
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    P0 = co_of(FIT)
print("FIT faced", "+y (turned)" if toward > 0 else "-y")
STATS["turned"] = bool(toward > 0)

# ------------------------------------------------------------------ size and place
zmin, zmax = P0[:, 2].min(), P0[:, 2].max()
Hf = zmax - zmin
SOLE_Z = float(MA[SKIN, 2].min())
TARGET_H = (EYE_Z - SOLE_Z) / EYE_SHARE
S_FIG = TARGET_H / Hf
P1 = (P0 - np.array([0.0, 0.0, zmin])) * S_FIG + np.array([0.0, 0.0, SOLE_Z])
H = TARGET_H


def rel(z):
    return (np.asarray(z) - SOLE_Z) / H


# x: the middle of the two boots; y: half the boots' middle, half the nose tip's (the face must sit in his head)
soles = P1[rel(P1[:, 2]) < 0.025]
dx = -0.5 * (np.percentile(soles[:, 0], 2) + np.percentile(soles[:, 0], 98))
bfy = 0.5 * (np.percentile(soles[:, 1], 2) + np.percentile(soles[:, 1], 98))
foot_mid_y = 0.5 * (J["foot_l"][1] + J["ball_l"][1]) if "ball_l" in J else J["foot_l"][1]
nose_band = P1[(np.abs(P1[:, 0] + dx) < 0.03) & (np.abs(P1[:, 2] - (EYE_Z - 0.045)) < 0.015)]
fig_nose_y = float(np.percentile(nose_band[:, 1], 1)) if len(nose_band) else bfy
bodyn = MA[SKIN & (np.abs(MA[:, 0]) < 0.01) & (np.abs(MA[:, 2] - (EYE_Z - 0.045)) < 0.012)]
our_nose_y = float(bodyn[:, 1].min())
dy_feet = float(foot_mid_y - bfy)
dy_nose = our_nose_y - fig_nose_y
SHIFT_SHARE = float(arg("--nose-share", "0.5"))
dy = (1 - SHIFT_SHARE) * dy_feet + SHIFT_SHARE * dy_nose
P1 = P1 + np.array([dx, dy, 0.0])
# the sheet's old man is narrower in the shoulders than the game's body: the cloth above the hips is widened (and
# deepened) about the body's middle line, fading out below the hips and above the chin (the hat is seated on its own)
WIDEN = float(arg("--widen", "1.07"))
DEEPEN = float(arg("--deepen", "1.05"))
_zc = (EYE_Z - 0.115)
_kw = smooth(float(J["pelvis"][2]) - 0.10, float(J["spine_03"][2]), P1[:, 2]) * (1 - smooth(_zc - 0.04, _zc + 0.03, P1[:, 2]))
_cy = float(J["spine_03"][1])
P1[:, 0] = P1[:, 0] * (1 + (WIDEN - 1) * _kw)
P1[:, 1] = _cy + (P1[:, 1] - _cy) * (1 + (DEEPEN - 1) * _kw)
STATS.update(widen=WIDEN, deepen=DEEPEN)
STATS.update(scale=S_FIG, height=H, dx=dx, dy=dy, dy_feet=dy_feet, dy_nose=dy_nose)
print("FIT scale %.4f -> height %.3f; shift x %.3f y %.3f (feet say %.3f, nose says %.3f)" % (S_FIG, H, dx, dy, dy_feet, dy_nose))
fme.vertices.foreach_set("co", P1.astype(np.float32).ravel())
fme.update()


# ------------------------------------------------------------------ mesh neighbours
EV = np.empty(len(fme.edges) * 2, np.int64)
fme.edges.foreach_get("vertices", EV)
EV = EV.reshape(-1, 2)
NBR = [[] for _ in range(NVF)]
for a_, b_ in EV:
    NBR[a_].append(b_)
    NBR[b_].append(a_)
DEG = np.array([len(n) for n in NBR], float)


def even(vals, rounds, keep=0.5, mask=None):
    """Averages per-vertex values over mesh neighbours (rounds times); mask: only these vertices change."""
    v = np.array(vals, float)
    for _ in range(rounds):
        acc = np.zeros_like(v)
        np.add.at(acc, EV[:, 0], v[EV[:, 1]])
        np.add.at(acc, EV[:, 1], v[EV[:, 0]])
        avg = acc / np.maximum(DEG, 1)[(...,) + (None,) * (v.ndim - 1)]
        nv = v * keep + avg * (1 - keep)
        if mask is not None:
            nv[~mask] = v[~mask]
        v = nv
    return v


# ------------------------------------------------------------------ colours: what is skin, what is hair
def hsv(c):
    mx, mn = c.max(1), c.min(1)
    v = mx
    s = np.where(mx > 1e-6, (mx - mn) / np.maximum(mx, 1e-6), 0)
    return s, v


SAT_A, VAL_A = hsv(VCA)
RED_A = VCA[:, 0] / np.maximum(VCA.sum(1), 1e-6)
SKINLIKE = (RED_A > float(arg("--skin-red", "0.385"))) & (VAL_A > 0.18) & (SAT_A > 0.12) & (SAT_A < 0.6)


# ------------------------------------------------------------------ the figure's arms and hands
SHOULDER_X = float(J["upperarm_l"][0])
HANDS = {}
for sd, sgn in (("l", 1.0), ("r", -1.0)):
    m = (sgn * P1[:, 0] > 0.6 * SHOULDER_X) & (rel(P1[:, 2]) > 0.36) & (rel(P1[:, 2]) < 0.62) & SKINLIKE
    pts = P1[m]
    if len(pts) < 30:
        print("FIT no hand found on side", sd, len(pts))
        continue
    # the biggest connected skin patch on that side is the hand
    idx = np.nonzero(m)[0]
    lab = -np.ones(NVF, int)
    best, bestn = None, 0
    for s0 in idx:
        if lab[s0] >= 0:
            continue
        stack, comp = [s0], []
        lab[s0] = s0
        while stack:
            v = stack.pop()
            comp.append(v)
            for n_ in NBR[v]:
                if m[n_] and lab[n_] < 0:
                    lab[n_] = s0
                    stack.append(n_)
        if len(comp) > bestn:
            best, bestn = comp, len(comp)
    hp = P1[best]
    top = hp[hp[:, 2] > np.percentile(hp[:, 2], 88)]
    HANDS[sd] = dict(ids=np.array(best), wrist=top.mean(0), centre=hp.mean(0), low=float(hp[:, 2].min()))
    print("FIT hand %s: %d verts, wrist %s, centre %s" % (sd, len(best), np.round(top.mean(0), 3), np.round(hp.mean(0), 3)))
STATS["hands"] = {k: dict(wrist=v["wrist"].round(3).tolist(), centre=v["centre"].round(3).tolist()) for k, v in HANDS.items()}

# pose the body like the figure: the sheet stance (Tools/Character/build_poses.py: palms to the thighs, fingers
# loosely curled), the shoulders rounded a little forward and down like an old man's, the wrists on the figure's wrists
_ps = open(os.path.join(HERE, "build_poses.py"), encoding="utf-8").read()
_pg = {"__name__": "build_poses_lib", "__file__": os.path.join(HERE, "build_poses.py"), "NO_POSE_MAIN": True}
_saved_argv = sys.argv
sys.argv = [sys.argv[0], "--"]
exec(compile(_ps, "build_poses.py", "exec"), _pg)
sys.argv = _saved_argv
# the sheet's hands hang loose, the fingers gently bent and together (the general pose's full curl made near fists of
# them; at half of it, on the game body whose old-age morph tore the knuckles, they read as a stiff claw)
_pg["CURL_SCALE"] = float(arg("--curl-scale", "0.8"))
_pg["sheet_pose"]()
CLAV_FWD = math.radians(float(arg("--clav-fwd", "0")))
CLAV_DROP = math.radians(float(arg("--clav-drop", "4")))
for sd, sx in (("l", 1.0), ("r", -1.0)):
    turn("clavicle_" + sd, Quaternion((0, 0, 1), -sx * CLAV_FWD))      # the shoulder comes forward (the body faces -y)
    turn("clavicle_" + sd, Quaternion((0, 1, 0), sx * CLAV_DROP))      # and down
# the elbow: of the places it can be with the wrist on the figure's wrist, the one that keeps most of his arm inside
# the figure's sleeve and cloak (a crossing cannot be pushed out afterwards)
OUT_BVH = BVHTree.FromPolygons([Vector(c) for c in P1], [list(p.vertices) for p in fme.polygons])
ARMV = {sd: np.nonzero(SKIN & (ARMW > 0.5) & (HANDW < 0.3) & ((MA[:, 0] > 0) == (sd == "l")))[0] for sd in ("l", "r")}


_trunk_polys = [list(p.vertices) for p in me.polygons if p.material_index == 0 and ARMW[list(p.vertices)].max() < 0.2]
TRUNK_BVH = BVHTree.FromPolygons([Vector(c) for c in MA], _trunk_polys)


def arm_outside(sd):
    pts, _ = skin(MA[ARMV[sd]], W[ARMV[sd]], bone_mats())
    out = 0
    for q in pts[::3]:
        loc, nrm, fi, dist = OUT_BVH.find_nearest(Vector(q), 0.5)
        if loc is None or np.dot(q - np.array(loc), np.array(nrm)) > -0.005:
            out += 1
        loc, nrm, fi, dist = TRUNK_BVH.find_nearest(Vector(q), 0.2)
        if loc is not None and np.dot(q - np.array(loc), np.array(nrm)) < 0.004:
            out += 2                                     # in his own side
    return out


def reach_inside(sd, wrist):
    S = posed_head("upperarm_" + sd)
    L1 = float(np.linalg.norm(J["lowerarm_" + sd] - J["upperarm_" + sd]))
    L2 = float(np.linalg.norm(J["hand_" + sd] - J["lowerarm_" + sd]))
    d = np.asarray(wrist) - S
    D = min(float(np.linalg.norm(d)), (L1 + L2) * 0.999)
    u = d / np.linalg.norm(d)
    e1 = np.array([0.0, 1.0, 0.0]) - u * u[1]
    e1 /= np.linalg.norm(e1)
    e2 = np.cross(u, e1)
    a1 = math.acos(np.clip((L1 * L1 + D * D - L2 * L2) / (2 * L1 * D), -1, 1))
    keep = {n: ARM.pose.bones[n].matrix_basis.copy() for n in ("upperarm_" + sd, "lowerarm_" + sd, "hand_" + sd)}
    best = None
    for deg in range(-90, 91, 15):
        ph = math.radians(deg)
        elbow = S + u * (L1 * math.cos(a1)) + (math.cos(ph) * e1 + math.sin(ph) * e2) * (L1 * math.sin(a1))
        for n, m in keep.items():
            ARM.pose.bones[n].matrix_basis = m
        aim("upperarm_" + sd, "lowerarm_" + sd, elbow)
        aim("lowerarm_" + sd, "hand_" + sd, S + u * D)
        o = arm_outside(sd)
        if best is None or o < best[0]:
            best = (o, deg, elbow)
    for n, m in keep.items():
        ARM.pose.bones[n].matrix_basis = m
    aim("upperarm_" + sd, "lowerarm_" + sd, best[2])
    aim("lowerarm_" + sd, "hand_" + sd, S + u * D)
    print("FIT elbow %s: turned %d deg from straight back, %d of %d arm points outside the cloth" % (sd, best[1], best[0], len(ARMV[sd][::3])))
    STATS["elbow_" + sd] = {"deg": best[1], "outside": best[0]}


for sd in ("l", "r"):
    if sd in HANDS:
        reach_inside(sd, HANDS[sd]["wrist"])
        # the hand hangs between the forearm's line and straight down, as on the sheet (aimed at the figure's hand
        # patch it bent sharply out at the wrist)
        _fa = posed_head("hand_" + sd) - posed_head("lowerarm_" + sd)
        _fa = _fa / np.linalg.norm(_fa)
        _hd = _fa * float(arg("--hand-follow", "0.2")) + np.array([0.0, 0.0, -1.0])
        _hd = _hd / np.linalg.norm(_hd)
        aim("hand_" + sd, "middle_01_" + sd, posed_head("hand_" + sd) + _hd * 0.1)
        # the arm's new line turned the palm: face it to the thigh again (a little back), the forearm turning about its
        # own line and the twist bones taking back part of it, as build_poses does; old hands hang a little more curled
        sx = 1.0 if sd == "l" else -1.0
        axis = Vector(posed_head("hand_" + sd) - posed_head("lowerarm_" + sd)).normalized()
        want = Vector((-sx, float(arg("--palm-back", "0.35")), 0.0)).normalized()
        n = _pg["palm_normal"](sd)
        n_p = (n - axis * n.dot(axis)).normalized()
        w_p = (want - axis * want.dot(axis)).normalized()
        ang = math.atan2(axis.dot(n_p.cross(w_p)), n_p.dot(w_p))
        turn("lowerarm_" + sd, Quaternion(axis, ang))
        for tw, share in (("lowerarm_twist_02_" + sd, -0.6), ("lowerarm_twist_01_" + sd, -0.3)):
            if tw in ARM.pose.bones:
                turn(tw, Quaternion(axis, ang * share))
        # the body's rest hand has its fingers spread: an old man's hanging hand has them together
        n_palm = _pg["palm_normal"](sd)
        mid_dir = Vector(posed_head("middle_02_" + sd) - posed_head("middle_01_" + sd)).normalized()
        for f, deg in (("index", float(arg("--close-index", "14"))), ("ring", float(arg("--close-ring", "12"))),
                       ("pinky", float(arg("--close-pinky", "22")))):
            if "%s_01_%s" % (f, sd) not in ARM.pose.bones:
                continue
            tip = Vector(posed_head("%s_02_%s" % (f, sd)) - posed_head("%s_01_%s" % (f, sd))).normalized()
            best = max((1.0, -1.0), key=lambda sg: (Quaternion(n_palm, sg * math.radians(deg)) @ tip).dot(mid_dir))
            turn("%s_01_%s" % (f, sd), Quaternion(n_palm, best * math.radians(deg)))
        for f, ang3 in (("index", (2, 4, 2)), ("middle", (3, 5, 2)), ("ring", (4, 6, 3)), ("pinky", (5, 7, 3))):
            _pg["curl"](sd, f, ang3)
        _pg["curl"](sd, "thumb", (-4, -6, 0))
        # a relaxed hanging thumb lies along the index finger's side, its tip beside the finger's middle joint (the
        # body's rest hand held it off like a hand round a cup, and turned in it closed an "OK" ring with the index):
        # the thumb is aimed at that place, nearly straight, its last joint bent a little towards the palm
        def _tail(n):
            bpy.context.view_layer.update()
            return np.array(ARM.pose.bones[n].tail)
        if arg("--thumb-aim", "1") != "0" and "thumb_03_" + sd in ARM.pose.bones:
            rad = posed_head("index_01_" + sd) - posed_head("pinky_01_" + sd)
            rad = rad / np.linalg.norm(rad)
            pal = np.array(_pg["palm_normal"](sd))
            pip = posed_head("index_02_" + sd)
            dip = posed_head("index_03_" + sd)
            reach_ = float(arg("--thumb-reach", "0.35"))       # 0 = beside the middle joint, 1 = beside the last joint
            tgt = pip + (dip - pip) * reach_ + rad * float(arg("--thumb-side", "0.014")) + pal * float(arg("--thumb-palm", "0.006"))
            g0 = float(np.linalg.norm(_tail("thumb_03_" + sd) - tgt))
            aim("thumb_01_" + sd, "thumb_02_" + sd, tgt)
            aim("thumb_02_" + sd, "thumb_03_" + sd, tgt)
            cur = Vector(_tail("thumb_03_" + sd) - posed_head("thumb_03_" + sd)).normalized()
            turn("thumb_03_" + sd, cur.rotation_difference(Vector(tgt - posed_head("thumb_03_" + sd)).normalized()))
            for n_, deg in (("thumb_02_" + sd, float(arg("--thumb-bend2", "6"))), ("thumb_03_" + sd, float(arg("--thumb-bend3", "14")))):
                d_ = _tail(n_) - posed_head(n_)
                ax = Vector(np.cross(d_, pal)).normalized()
                tip0 = _tail(n_)
                best = None
                for sg in (1.0, -1.0):
                    keep_m = ARM.pose.bones[n_].matrix_basis.copy()
                    turn(n_, Quaternion(ax, sg * math.radians(deg)))
                    sc_ = float(np.dot(_tail(n_) - tip0, pal))
                    ARM.pose.bones[n_].matrix_basis = keep_m
                    if best is None or sc_ > best[0]:
                        best = (sc_, sg)
                turn(n_, Quaternion(ax, best[1] * math.radians(deg)))
            print("FIT thumb %s aimed beside the index: tip to that place %.3f -> %.3f" % (sd, g0, float(np.linalg.norm(_tail("thumb_03_" + sd) - tgt))))
        print("FIT palm %s turned %.0f deg, now faces %s" % (sd, math.degrees(ang), tuple(round(c, 2) for c in _pg["palm_normal"](sd))))
# his sliders move the skin but not the joints ("Older" lifts his hands 5 cm and his finger roots 8 cm off their bones),
# so a curled finger turned about the young body's knuckle and tore off the hand (in Unreal as here). The pose is
# re-expressed so every bone moves the skin about the joint where HIS skin has it: the joints moved with the sliders
# (each joint by the skin round it: the vertices it shares with its parent bone), the same local turns, and each bone
# posed (rotation and place) so its skinning matrix is the one that rig would give. Unreal takes the bones' places
# from the pose, so the exported pose carries it.
if "--young-joints" not in sys.argv:
    bpy.context.view_layer.update()
    _par = {b.name: (b.parent.name if b.parent else None) for b in ARM.data.bones}
    _kids = {}
    for bn in BONES:
        if _par[bn]:
            _kids.setdefault(_par[bn], []).append(bn)

    def _branch(bn):
        out = [bn]
        for k in _kids.get(bn, []):
            out += _branch(k)
        return out
    _JD = {}
    for bn in BONES:                                        # parents come before children in ARM.data.bones
        i = BI[bn]
        p_ = _par[bn]
        # the joint's skin: weighted to this bone and to anything above it, near the joint (the finger roots share
        # their skin with the hand, not with the metacarpal bones between, which carry none)
        if p_:
            _up = np.ones(NB, bool)
            _up[[BI[x] for x in _branch(bn)]] = False
            w_ = np.sqrt(W[:, i] * W[:, _up].sum(1)) * (np.linalg.norm(CO - J[bn], axis=1) < 0.05)
        else:
            w_ = np.zeros(NV)
        w_[~SKIN] = 0.0
        if w_.sum() < 0.5:
            near = np.exp(-np.sum((CO - J[bn]) ** 2, axis=1) / (0.03 ** 2))
            w_ = W[:, i] * near * SKIN
        if w_.sum() < 0.05:
            _JD[bn] = _JD[p_] if p_ else np.zeros(3)
        else:
            _JD[bn] = (ASHD * w_[:, None]).sum(0) / w_.sum()
    _R = {bn: ARM.data.bones[bn].matrix_local.copy() for bn in BONES}
    _B = {bn: ARM.pose.bones[bn].matrix_basis.copy() for bn in BONES}
    _P2, _D2 = {}, {}
    for bn in BONES:
        p_ = _par[bn]
        if p_:
            _P2[bn] = _P2[p_] @ _R[p_].inverted() @ Matrix.Translation(Vector(_JD[bn] - _JD[p_])) @ _R[bn] @ _B[bn]
        else:
            _P2[bn] = Matrix.Translation(Vector(_JD[bn])) @ _R[bn] @ _B[bn]
        _D2[bn] = _P2[bn] @ _R[bn].inverted() @ Matrix.Translation(Vector(-_JD[bn]))
    bpy.ops.object.mode_set(mode="OBJECT") if bpy.context.object and bpy.context.object.mode != "OBJECT" else None
    _conn = [b.name for b in ARM.data.bones if b.use_connect]
    if _conn:
        bpy.context.view_layer.objects.active = ARM
        bpy.ops.object.mode_set(mode="EDIT")
        for eb in ARM.data.edit_bones:
            eb.use_connect = False
        bpy.ops.object.mode_set(mode="OBJECT")
    for bn in BONES:
        ARM.pose.bones[bn].matrix = _D2[bn] @ _R[bn]
        bpy.context.view_layer.update()
    _chk = bone_mats()
    _err = max(float(np.abs(_chk[BI[bn]] - np.array(_D2[bn])).max()) for bn in BONES)
    _jd = {bn: round(float(np.linalg.norm(_JD[bn])) * 100, 1) for bn in ("lowerarm_l", "hand_l", "middle_01_l", "middle_02_l", "foot_l", "ball_l", "head")
           if bn in _JD}
    STATS["joints_moved_cm"] = _jd
    print("FIT joints follow his sliders: moved (cm) %s; %d bones unconnected; matrix error %.2g" % (_jd, len(_conn), _err))
MPOSE = bone_mats()
POSED, _ = skin(MA, W, MPOSE)
for sd in ("l", "r"):
    print("FIT posed %s: elbow %s wrist %s" % (sd, np.round(posed_head("lowerarm_" + sd), 3), np.round(posed_head("hand_" + sd), 3)))


def debug_views(tag, cols=None, body=True, box=None, views=("front", "left", "back", "right"), px=900):
    """Workbench views of the outfit (vertex colours: cols, else the sheet's paint) with the posed body in grey."""
    if not DEBUG:
        return
    sc = bpy.context.scene
    cc = VCA if cols is None else cols
    attr = fme.color_attributes.get("dbg") or fme.color_attributes.new("dbg", "FLOAT_COLOR", "POINT")
    a4 = np.concatenate([np.clip(cc, 0, 1), np.ones((NVF, 1))], 1).astype(np.float32)
    attr.data.foreach_set("color", a4.ravel())
    fme.color_attributes.active_color = attr
    bo = bpy.data.objects.get("dbg_body")
    if bo is None:
        bme = bpy.data.meshes.new("dbg_body")
        bme.from_pydata([tuple(v) for v in POSED], [], SKIN_POLYS)
        bo = bpy.data.objects.new("dbg_body", bme)
        sc.collection.objects.link(bo)
    else:
        bo.data.vertices.foreach_set("co", POSED.astype(np.float32).ravel())
        bo.data.update()
    bo.hide_render = not body
    for o in sc.objects:
        if o.type == "MESH" and o not in (FIT, bo):
            o.hide_render = True
    sc.render.engine = "BLENDER_WORKBENCH"
    sc.display.shading.light = "STUDIO"
    sc.display.shading.color_type = "VERTEX"
    sc.render.film_transparent = False
    x0, x1, z0, z1 = box if box else (-0.55, 0.55, SOLE_Z - 0.02, SOLE_Z + H + 0.02)
    w, h = x1 - x0, z1 - z0
    sc.render.resolution_x = max(64, int(px * w / h))
    sc.render.resolution_y = px
    cam = bpy.data.objects.get("dbg_cam") or bpy.data.objects.new("dbg_cam", bpy.data.cameras.new("dbg_cam"))
    if cam.name not in sc.collection.objects:
        sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = max(w, h)
    cam.data.clip_end = 100
    yaw = {"front": 0.0, "left": 90.0, "back": 180.0, "right": 270.0}
    for v in views:
        a = math.radians(yaw[v])
        ox = 0.5 * (x0 + x1)
        cam.location = Vector((math.sin(a) * 10 + math.cos(a) * ox, -math.cos(a) * 10 + math.sin(a) * ox, 0.5 * (z0 + z1)))
        cam.rotation_euler = (math.radians(90), 0, a)
        sc.render.filepath = os.path.join(DEBUG, "%s_%s.png" % (tag, v))
        bpy.ops.render.render(write_still=True)


debug_views("a_placed")

if "--stop-after-pose" in sys.argv:
    FIT.hide_render = True
    debug_views("p_body", box=(-0.5, 0.5, 0.70, 1.30), px=700, views=("front", "left"))
    # close views of each posed hand, framed on its own skin (the debug box is for whole-body views)
    _sc_ = bpy.context.scene
    bo = bpy.data.objects.get("dbg_body")
    _cam = bpy.data.objects.get("dbg_cam")
    _sc_.render.resolution_x = _sc_.render.resolution_y = 800
    _cam.data.ortho_scale = float(arg("--hand-frame", "0.24"))
    for sd in ("l", "r"):
        _hm = SKIN & (HANDW > 0.3) & ((MA[:, 0] > 0) == (sd == "l"))
        _c = POSED[_hm].mean(0)
        for v, yaw in (("front", 0), ("out", 90 if sd == "l" else 270), ("back", 180), ("in", 270 if sd == "l" else 90), ("below", None)):
            if yaw is None:
                _cam.location = Vector((_c[0], _c[1], _c[2] - 5))
                _cam.rotation_euler = (0, 0, 0)
                _cam.rotation_euler = (math.radians(180), 0, 0)
            else:
                a = math.radians(yaw)
                _cam.location = Vector((_c[0] + math.sin(a) * 5, _c[1] - math.cos(a) * 5, _c[2]))
                _cam.rotation_euler = (math.radians(90), 0, a)
            _sc_.render.filepath = os.path.join(DEBUG, "p_hand_%s_%s.png" % (sd, v))
            bpy.ops.render.render(write_still=True)
    print("FIT stopped after the pose")
    raise SystemExit(0)

if "--stop-after-place" in sys.argv:
    print("FIT stopped after placing")
    raise SystemExit(0)

# ------------------------------------------------------------------ faces: what each one is
NF = len(fme.polygons)
FV = [list(p.vertices) for p in fme.polygons]
FC = np.array([P1[f].mean(0) for f in FV])                 # face centres (figure pose)
FCOL = np.array([VCA[f].mean(0) for f in FV])              # the sheet's paint
FCOLG = np.array([VCG[f].mean(0) for f in FV])             # the generator's paint
FS, FVAL = hsv(FCOL)
FRED = FCOL[:, 0] / np.maximum(FCOL.sum(1), 1e-6)
FBLUE = FCOL[:, 2] / np.maximum(FCOL.sum(1), 1e-6)
FH = rel(FC[:, 2])
FNB = [[] for _ in range(NF)]                              # faces sharing an edge
_edge_faces = {}
for fi, f in enumerate(FV):
    for k in range(len(f)):
        e = (min(f[k], f[(k + 1) % len(f)]), max(f[k], f[(k + 1) % len(f)]))
        _edge_faces.setdefault(e, []).append(fi)
for fl in _edge_faces.values():
    for a_ in fl:
        for b_ in fl:
            if a_ != b_:
                FNB[a_].append(b_)


def flood(seeds, ok):
    """Faces reachable from seeds through faces where ok holds."""
    got = np.zeros(NF, bool)
    stack = [s for s in seeds if ok[s]]
    got[stack] = True
    while stack:
        f = stack.pop()
        for n_ in FNB[f]:
            if not got[n_] and ok[n_]:
                got[n_] = True
                stack.append(n_)
    return got


CUT, OHAT, MANTLE, ROBE, OGEAR, OBOOTS = range(6)
PIECE = {OHAT: "OHat", MANTLE: "Robes" if "--split-cloth" not in sys.argv else "Mantle", ROBE: "Robe", OGEAR: "OGear", OBOOTS: "OBoots"}
LAB = np.full(NF, -1)
HEAD_AX = np.array([0.0, float(np.mean(MA[SKIN & (HEADW > 0.6), 1]))])
CHIN = EYE_Z - float(arg("--chin-below-eyes", "0.115"))
dhead = np.linalg.norm(FC[:, :2] - HEAD_AX, axis=1)

# the hat: from its tip down through its dark felt and cord, never below the eyes' height less a little
# the hat by its shape: the brim's underside (faces looking down, in a ring wider than the head) gives, round the head,
# the height below which the hat ends; the hat is what hangs together with its tip above that
FN = np.array([tuple(p.normal) for p in fme.polygons])
ANG = np.arctan2(FC[:, 0] - HEAD_AX[0], -(FC[:, 1] - HEAD_AX[1]))
NBIN = 36
abin = ((ANG + math.pi) / (2 * math.pi) * NBIN).astype(int) % NBIN
ring = (dhead > 0.14) & (dhead < 0.26) & (FC[:, 2] > EYE_Z - 0.12) & (FN[:, 2] < -0.4)
BRIM = np.full(NBIN, np.nan)
for b in range(NBIN):
    m = ring & (abin == b)
    if m.sum() >= 3:
        BRIM[b] = float(np.median(FC[m, 2]))
# a crown bent backwards looks down too (its tip's underside): a brim is never well above the eyes
okb = ~np.isnan(BRIM) & (BRIM < EYE_Z + float(arg("--brim-max", "0.04")))
if okb.any():
    xb = np.arange(NBIN)
    BRIM = np.interp(xb, np.concatenate([xb[okb] - NBIN, xb[okb], xb[okb] + NBIN]), np.tile(BRIM[okb], 3))
else:
    BRIM[:] = EYE_Z + 0.03
STATS["brim_z"] = [round(float(BRIM.min()), 3), round(float(BRIM.max()), 3)]
print("FIT brim height %.3f .. %.3f (eyes %.3f); by angle from the front:" % (BRIM.min(), BRIM.max(), EYE_Z), np.round(BRIM, 3).tolist())
hat_ok = (FC[:, 2] >= BRIM[abin] - float(arg("--brim-slack", "0.015"))) & (dhead < 0.34)
# close round the head and below the crown's foot it is the figure's hair hanging beside the face, not hat (it stood
# in front of his cheeks as dark shards; our own hair hangs there)
# "below the crown" = below the brim's own underside next to the head (a drooping side brim is lower than the eyes)
ring_in = (dhead > 0.12) & (dhead < 0.19) & (FC[:, 2] > EYE_Z - 0.12) & (FN[:, 2] < -0.4)
BRIM_IN = np.full(NBIN, np.nan)
for b in range(NBIN):
    m = ring_in & (abin == b)
    if m.sum() >= 3:
        BRIM_IN[b] = float(np.percentile(FC[m, 2], 75))
okb = ~np.isnan(BRIM_IN) & (BRIM_IN < EYE_Z + float(arg("--brim-max", "0.04")) + 0.03)
if okb.any():
    xb = np.arange(NBIN)
    BRIM_IN = np.interp(xb, np.concatenate([xb[okb] - NBIN, xb[okb], xb[okb] + NBIN]), np.tile(BRIM_IN[okb], 3))
else:
    BRIM_IN = BRIM.copy()
print("FIT brim underside by the head:", np.round(BRIM_IN, 3).tolist())
hat_ok &= ~((dhead < float(arg("--hat-in", "0.17"))) & (FC[:, 2] < BRIM_IN[abin] - float(arg("--crown-foot", "0.02"))))
# and hanging (upright) faces close round the head with the brim right above them are hair under the brim (a brim
# lies flat; the crown narrows upward, so nothing is above its walls)
_under = np.zeros(NF, bool)
for fi in np.nonzero(hat_ok & (dhead < float(arg("--hat-front-in", "0.20"))) & (np.abs(FN[:, 2]) < 0.6) & (FC[:, 1] < HEAD_AX[1] + 0.02)
                     & (FC[:, 2] < EYE_Z + 0.02))[0]:
    loc, nrm, hfi, dist = OUT_BVH.ray_cast(Vector(FC[fi] + np.array([0.0, 0.0, 0.004])), Vector((0.0, 0.0, 1.0)), 0.12)
    if loc is not None and hfi != fi:
        _under[fi] = True
hat_ok &= ~_under
STATS["hair_under_brim_faces"] = int(_under.sum())
# behind his head the figure's hair hung from the drooping back brim to its shoulders and fused with it: a slab down
# to the mantle (seen from the side, a board under the brim). Its faces stand upright with the brim well above them;
# the brim's own underside has only its top layer just above it (closer than --back-under-gap)
_under_b = np.zeros(NF, bool)
_bgap = float(arg("--back-under-gap", "0.03"))
for fi in np.nonzero(hat_ok & (dhead < float(arg("--back-under-r", "0.30"))) & (np.abs(FN[:, 2]) < float(arg("--back-under-upright", "0.6")))
                     & (FC[:, 1] > HEAD_AX[1] + 0.02) & (FC[:, 2] < EYE_Z + 0.02))[0]:
    loc, nrm, hfi, dist = OUT_BVH.ray_cast(Vector(FC[fi] + np.array([0.0, 0.0, 0.004])), Vector((0.0, 0.0, 1.0)), 0.25)
    if loc is not None and hfi != fi and dist > _bgap:
        _under_b[fi] = True
if "--cut-back-slab" in sys.argv:  # off: the crown under its bent-back tip looks the same and was holed
    hat_ok &= ~_under_b
STATS["hair_under_back_brim_faces"] = int(_under_b.sum())
print("FIT hair under the back brim: %d faces" % int(_under_b.sum()))
# at his sides the figure's hair hung from the drooping brim's edge as two upright flaps (dark shards under the brim
# beside his face in Unreal, past the reach of the rules above): upright faces at the sides, below the brim's own
# height there, with hat above them (--keep-side-flaps for the old)
_flap = np.zeros(NF, bool)
if "--keep-side-flaps" not in sys.argv:
    for fi in np.nonzero(hat_ok & (dhead < float(arg("--flap-r", "0.32"))) & (np.abs(FN[:, 2]) < float(arg("--flap-upright", "0.55")))
                         & (np.abs(np.sin(ANG)) > 0.5) & (FC[:, 2] < BRIM[abin] - float(arg("--flap-below", "0.01"))))[0]:
        loc, nrm, hfi, dist = OUT_BVH.ray_cast(Vector(FC[fi] + np.array([0.0, 0.0, 0.004])), Vector((0.0, 0.0, 1.0)), 0.18)
        if loc is not None and hfi != fi:
            _flap[fi] = True
    hat_ok &= ~_flap
STATS["hair_flaps_at_sides"] = int(_flap.sum())
print("FIT hair flaps under the brim at his sides: %d faces" % int(_flap.sum()))
tip = int(np.argmax(FC[:, 2]))
hat = flood([tip], hat_ok)
LAB[hat] = OHAT
_lo = hat & (FC[:, 2] < EYE_Z - 0.01) & (FC[:, 1] < HEAD_AX[1] + 0.02)
if _lo.any():
    print("FIT hat below the eyes in front: %d faces; dhead %s; z %s; z - underside %s" % (int(_lo.sum()),
          np.round(np.percentile(dhead[_lo], [5, 25, 50, 75, 95]), 3).tolist(), np.round(np.percentile(FC[_lo, 2], [5, 50, 95]), 3).tolist(),
          np.round(np.percentile(FC[_lo, 2] - BRIM_IN[abin[_lo]], [5, 50, 95]), 3).tolist()))
if "--stop-after-hat" in sys.argv:
    if arg("--hat-dump", ""):
        np.savez(arg("--hat-dump", ""), FC=FC, FN=FN, hat=hat, hat_ok=hat_ok, head_ax=HEAD_AX, eye_z=EYE_Z, chin=CHIN,
                 skin=POSED[SKIN] if "POSED" in globals() else MA[SKIN])
    for b in range(NBIN):
        m = ring & (abin == b)
        print("BIN", b, int(m.sum()), np.round(np.percentile(FC[m, 2], [5, 50, 95]), 3) if m.any() else "-", int((hat & (abin == b)).sum()))
    _c = np.zeros((NVF, 3)) + 0.5
    _pr = [float(x) for x in arg("--hat-probe", "0,0,9").split(",")]
    _probe = hat & (FC[:, 2] < _pr[0]) & (dhead < _pr[1]) & (FC[:, 1] > HEAD_AX[1] + _pr[2])
    print("PROBE faces", int(_probe.sum()), "z", np.round(np.percentile(FC[_probe, 2], [0, 50, 100]), 3).tolist() if _probe.any() else "-",
          "dhead", np.round(np.percentile(dhead[_probe], [0, 50, 100]), 3).tolist() if _probe.any() else "-",
          "normal z", np.round(np.percentile(FN[_probe, 2], [5, 50, 95]), 2).tolist() if _probe.any() else "-")
    for fi, f in enumerate(FV):
        if _probe[fi] or _under_b[fi]:
            _c[f] = (0.9, 0.1, 0.1)
        elif hat[fi]:
            _c[f] = (0.9, 0.7, 0.1)
        elif hat_ok[fi]:
            _c[f] = (0.2, 0.7, 0.9)
    debug_views("h_hat", cols=_c, box=(-0.32, 0.32, 1.40, 1.92), views=("front", "left", "back", "right"), px=700)
    raise SystemExit(0)

# hands: the hand patches found above and every skin-coloured face beside them
MENDF = np.zeros(NF, bool)
HOLEF = np.zeros(NF, bool)
_tv = np.nonzero(SKIN & (ARMW < 0.2))[0]
_tkd = kdtree.KDTree(len(_tv))
for i in _tv:
    _tkd.insert(Vector(POSED[i]), int(i))
_tkd.balance()
for sd, hd in HANDS.items():
    _cut_before = LAB == CUT
    hv = np.zeros(NVF, bool)
    hv[hd["ids"]] = True
    fh = np.array([hv[f].mean() > 0.5 for f in FV])
    sgn = 1.0 if sd == "l" else -1.0
    dn = hd["centre"] - hd["wrist"]
    dn = dn / max(np.linalg.norm(dn), 1e-9)
    t_ = (FC - hd["wrist"]) @ dn
    r_ = np.linalg.norm(FC - hd["wrist"] - t_[:, None] * dn, axis=1)
    # nothing above the wrist is hand: the ochre patches on the lower sleeves are near skin colour, and the skin flood
    # and the hand ball below ate the cuffs (ragged cuffs with shards round his wrists); --cuff-keep -1 for the old cut
    _ck = float(arg("--cuff-keep", "0.005"))
    above_wrist = (t_ < -_ck) if _ck >= 0 else np.zeros(NF, bool)
    skinf = (FRED > float(arg("--skin-red", "0.385"))) & (FS > 0.12) & (sgn * FC[:, 0] > 0.5 * SHOULDER_X) & (FC[:, 2] < hd["wrist"][2] + 0.03) \
        & ~above_wrist
    LAB[flood(np.nonzero(fh & ~above_wrist)[0], skinf | (fh & ~above_wrist)) & (LAB < 0)] = CUT
    STATS["cuff_kept_" + sd] = int((above_wrist & fh).sum())
    # and the shaded rest of the figure's hand (dark fingers the skin colour missed): past the wrist, close round the
    # hand's line; they hung round his own hand as dark shreds
    past = (t_ > float(arg("--past-wrist", "0.015"))) & (t_ < 0.21) & (r_ < float(arg("--hand-r", "0.05"))) & (LAB < 0)
    # skin-coloured scraps a little further out (the figure's fingers spread wider than his)
    past |= (t_ > -0.01) & (t_ < 0.22) & (r_ < 0.10) & (FRED > float(arg("--skin-red", "0.385")) - 0.005) & (LAB < 0)
    past |= (np.linalg.norm(FC - hd["centre"], axis=1) < float(arg("--hand-ball", "0.15"))) & (FRED > 0.375) & (FS > 0.08) & (LAB < 0)
    past &= ~above_wrist
    # (--mend-hands: mended into the cloth round them instead of cut; the mended cloth took arm and leg weights at
    # once and stretched into spikes when posed)
    if "--mend-hands" in sys.argv:
        MENDF |= past
    else:
        LAB[past] = CUT
    # and whatever lies right on his own posed hand (the figure's fingers lay where his are now)
    _hv = np.nonzero(SKIN & (HANDW > 0.5) & ((POSED[:, 0] > 0) == (sd == "l")))[0]
    if len(_hv):
        _hk = kdtree.KDTree(len(_hv))
        for i in _hv:
            _hk.insert(Vector(POSED[i]), int(i))
        _hk.balance()
        _gap = float(arg("--hand-gap", "0.045"))
        near_ = np.zeros(NF, bool)
        for fi in np.nonzero((LAB < 0) & ~above_wrist & (np.linalg.norm(FC - hd["centre"], axis=1) < 0.22))[0]:
            if _hk.find(Vector(FC[fi]))[2] < _gap:
                near_[fi] = True
        LAB[near_] = CUT
        STATS["on_his_hand_" + sd] = int(near_.sum())
        # what was cut here but lies clear of his hand, nearer his leg than his hand, is the skirt the figure's hand
        # rested on: put back as a patch (laid on his leg, painted like the cloth round it), else it is a hole
        _hole = np.zeros(NF, bool)
        _far = float(arg("--hole-clear", "0.0"))
        # and what lies clear of his hand by --hole-hand-clear, even when nearer it than his leg: his hand hangs against
        # his thigh, and the skirt the figure's hand covered there was left a hole beside it (his dark trousers showed
        # through as black shards round both hands in Unreal); -1 for the old rule
        _hhc = float(arg("--hole-hand-clear", "0.01"))
        _hreach = float(arg("--hole-reach", "0.10"))
        for fi in np.nonzero((LAB == CUT) & ~_cut_before)[0]:
            dh = _hk.find(Vector(FC[fi]))[2]
            dt_ = _tkd.find(Vector(FC[fi]))[2]
            if (dh > _far and dt_ < dh and dt_ < 0.08) or (_hhc >= 0 and dh > _hhc and dt_ < _hreach):
                _hole[fi] = True
        LAB[_hole] = -1
        HOLEF |= _hole
        STATS["skirt_put_back_" + sd] = int(_hole.sum())
    STATS["hand_past_wrist_" + sd] = int(past.sum())

# the head: face, ears, the hair and beard round it (everything in the head's column above the chin that is not hat)
headcol = (FC[:, 2] > CHIN) & (dhead < float(arg("--head-r", "0.17"))) & (LAB < 0)
# and the hair hanging behind and beside the head under the brim
headcol |= (FC[:, 2] > CHIN) & (FC[:, 2] < BRIM[abin]) & (dhead < float(arg("--hair-r", "0.24"))) & \
           (FC[:, 1] > HEAD_AX[1] - 0.02) & (LAB < 0)
LAB[headcol] = CUT
STATS["faces"] = {"hat": int((LAB == OHAT).sum()), "cut": int((LAB == CUT).sum())}


def fsmooth(vals, rounds):
    """Averages per-face values over edge neighbours."""
    v = np.array(vals, float)
    for _ in range(rounds):
        nv = v.copy()
        for f in range(NF):
            if FNB[f]:
                nv[f] = 0.5 * v[f] + 0.5 * np.mean(v[FNB[f]], axis=0)
        v = nv
    return v


def majority(lab, rounds, among):
    """Each face of the given labels takes the label most of its neighbours have (small specks go)."""
    lab = lab.copy()
    for _ in range(rounds):
        new = lab.copy()
        for f in range(NF):
            if lab[f] not in among or not FNB[f]:
                continue
            nl = [lab[n_] for n_ in FNB[f] if lab[n_] in among]
            if nl:
                vals, cnt = np.unique(nl + [lab[f]], return_counts=True)
                new[f] = vals[np.argmax(cnt)]
        lab = new
    return lab


SVAL = fsmooth(FVAL, int(arg("--val-rounds", "3")))
SRED = fsmooth(FRED, 2)
SSAT = fsmooth(FS, 2)
free = LAB < 0
# boots: below the robe's hem and close to the legs
HEM = float(arg("--hem", "0.115"))
_ft = FC[FH < 0.04]
legax = {"l": np.median(_ft[_ft[:, 0] > 0][:, :2], axis=0), "r": np.median(_ft[_ft[:, 0] < 0][:, :2], axis=0)}
print("FIT feet at", np.round(legax["l"], 3), np.round(legax["r"], 3))
dleg = np.minimum(np.linalg.norm(FC[:, :2] - legax["l"], axis=1), np.linalg.norm(FC[:, :2] - legax["r"], axis=1))


def _dfoot(ax):
    # forward (-y) counts for less: the toe cap reaches far ahead of the leg, the robe's hem between the legs does not
    d = FC[:, :2] - ax
    return np.hypot(d[:, 0], np.where(d[:, 1] < 0, d[:, 1] * float(arg("--boot-fwd", "0.55")), d[:, 1]))


dfoot = np.minimum(_dfoot(legax["l"]), _dfoot(legax["r"]))
boots = free & (((FH < HEM) & (dfoot < float(arg("--boot-r", "0.10")))) | (FH < float(arg("--sole", "0.05"))))
LAB[boots] = OBOOTS
_lowfree = (LAB < 0) & (FH < HEM)
STATS["below_hem_not_boot"] = int(_lowfree.sum())
print("FIT boots: %d faces; below the hem and not boot: %d (furthest from a leg %.3f)" % (int(boots.sum()), int(_lowfree.sum()),
      float(dleg[_lowfree].max()) if _lowfree.any() else 0.0))
# gear: leather (brown, saturated, dark) at the belt and below it in front and at the sides
leather = (SRED > float(arg("--gear-red", "0.40"))) & (SSAT > float(arg("--gear-sat", "0.32"))) & (SVAL < float(arg("--gear-val", "0.40")))
gear_zone = (FH > float(arg("--gear-lo", "0.38"))) & (FH < float(arg("--gear-hi", "0.62")))
LAB[free & (LAB < 0) & leather & gear_zone] = OGEAR
# the rest: dark wool is the mantle, light wool the robe
rest = LAB < 0
VAL_SPLIT = float(arg("--val-split", "0.30"))
LAB[rest & (SVAL < VAL_SPLIT)] = MANTLE
LAB[rest & (SVAL >= VAL_SPLIT)] = ROBE
LAB = majority(LAB, int(arg("--clean-rounds", "3")), (MANTLE, ROBE, OGEAR))
DARKF = LAB == MANTLE                                      # the dark mantle (for the weights)
if "--split-cloth" not in sys.argv:
    LAB[(LAB == ROBE) | (LAB == OGEAR)] = MANTLE
LAB[np.isin(LAB, (MANTLE, ROBE, OGEAR)) & (FC[:, 2] > CHIN + float(arg("--cloth-top", "0.03")))] = CUT
# the figure's long hair hanging at its sides under the brim is dark, so it was taken for mantle: two upright flaps
# from the brim down to the shoulders (dark shards beside his face under the hat in Unreal). Upright cloth beside the
# head, above the mantle's top, with the hat right above it, is cut (--keep-hair-flaps for the old)
if "--keep-hair-flaps" not in sys.argv:
    _side = np.abs(FC[:, 0] - HEAD_AX[0])
    _cand = np.nonzero(np.isin(LAB, (MANTLE, ROBE, OGEAR)) & (FC[:, 2] > CHIN - float(arg("--flap-low", "0.05")))
                       & (_side > 0.08) & (_side < 0.32) & (np.abs(FN[:, 2]) < 0.65))[0]
    _hf = np.zeros(NF, bool)
    for fi in _cand:
        loc, nrm, hfi, dist = OUT_BVH.ray_cast(Vector(FC[fi] + np.array([0.0, 0.0, 0.004])), Vector((0.0, 0.0, 1.0)), 0.20)
        # through other flap faces up to the brim: the first hat face above, if any, within reach
        hops = 0
        while loc is not None and hfi is not None and LAB[hfi] != OHAT and hops < 6:
            loc, nrm, hfi, d2 = OUT_BVH.ray_cast(Vector(np.array(loc) + np.array([0.0, 0.0, 0.003])), Vector((0.0, 0.0, 1.0)), 0.20)
            hops += 1
        if loc is not None and hfi is not None and LAB[hfi] == OHAT and float(loc[2]) - FC[fi, 2] < 0.20:
            _hf[fi] = True
    LAB[_hf] = CUT
    STATS["hair_flaps_cut"] = int(_hf.sum())
    print("FIT the figure's hair under the brim at its sides (taken for cloth): %d faces cut" % int(_hf.sum()))

# scraps: a piece's islands smaller than this many faces (left round the cut hands, face and hair) are dropped
SCRAP = int(arg("--scrap", "60"))
_par = np.arange(NVF * 8)


def _find(a):
    r = a
    while _par[r] != r:
        r = _par[r]
    while _par[a] != r:
        _par[a], a = r, _par[a]
    return r


for fi, f in enumerate(FV):
    if LAB[fi] >= 0 and LAB[fi] != CUT:
        base_ = int(LAB[fi]) * NVF
        r0 = _find(base_ + f[0])
        for v in f[1:]:
            r1 = _find(base_ + v)
            if r1 != r0:
                _par[r1] = r0
_roots = np.array([_find(int(LAB[fi]) * NVF + FV[fi][0]) if (LAB[fi] >= 0 and LAB[fi] != CUT) else -1 for fi in range(NF)])
_ok = _roots >= 0
_u, _inv, _cnt_i = np.unique(_roots[_ok], return_inverse=True, return_counts=True)
_small = np.zeros(NF, bool)
_small[np.nonzero(_ok)[0]] = _cnt_i[_inv] < SCRAP
LAB[_small] = CUT
STATS["scrap_faces"] = int(_small.sum())
print("FIT scraps dropped: %d faces in %d islands" % (int(_small.sum()), int((_cnt_i < SCRAP).sum())))

# round the cut hands the cloth's edge was a fringe of teeth and shreds still joined to it by a corner or a thin strip
# (the figure's shaded fingers and the skirt they rested on; dark shards hanging beside his hands in Unreal): there,
# faces with fewer than two kept neighbours go, over and over, then whatever the zone splits into that is small
# (--hand-fringe 0 for the old edge)
_fr_rounds = int(arg("--hand-fringe", "6"))
if _fr_rounds > 0:
    _zone = np.zeros(NF, bool)
    for sd, hd in HANDS.items():
        _zone |= (np.linalg.norm(FC - hd["centre"], axis=1) < float(arg("--fringe-r", "0.20"))) & \
                 (FC[:, 2] < hd["wrist"][2] + float(arg("--fringe-up", "0.04")))
    _kept = (LAB >= 0) & (LAB != CUT)
    _gone = np.zeros(NF, bool)

    def _teeth():
        for _ in range(_fr_rounds):
            _drop = np.array([_zone[f] and _kept[f] and sum(1 for n_ in FNB[f] if _kept[n_] and LAB[n_] == LAB[f]) < 2
                              for f in range(NF)])
            if not _drop.any():
                break
            _kept[_drop] = False
            _gone[_drop] = True
    _teeth()
    # an opening: strips thinner than about 2k faces in the zone (shreds still joined by a strip) vanish when the
    # kept cloth is eaten k rings in from its edge, and are not grown back when it grows k rings out again
    _k = int(arg("--fringe-open", "2"))
    _er = _kept.copy()
    for _ in range(_k):
        _er = _er & np.array([(not _zone[f]) or all(_er[n_] for n_ in FNB[f]) and len(FNB[f]) >= 3 for f in range(NF)])
    _di = _er.copy()
    for _ in range(_k):
        _di = _di | (_kept & np.array([any(_di[n_] for n_ in FNB[f]) for f in range(NF)]))
    _thin = _zone & _kept & ~_di
    _kept[_thin] = False
    _gone[_thin] = True
    _teeth()
    # pieces of the zone that hang on the rest by a thread: the zone's kept faces grouped among themselves, and any
    # group under --fringe-min faces that touches the zone's border by fewer than 3 edges is a shred
    _zk = np.nonzero(_zone & _kept)[0]
    _grp = -np.ones(NF, int)
    _ng = 0
    for f0 in _zk:
        if _grp[f0] >= 0:
            continue
        st = [f0]
        _grp[f0] = _ng
        while st:
            f = st.pop()
            for n_ in FNB[f]:
                if _grp[n_] < 0 and _zone[n_] and _kept[n_] and LAB[n_] == LAB[f]:
                    _grp[n_] = _ng
                    st.append(n_)
        _ng += 1
    _fmin = int(arg("--fringe-min", "40"))
    _shred = 0
    for g in range(_ng):
        mem = np.nonzero(_grp == g)[0]
        if len(mem) >= _fmin:
            continue
        links = sum(1 for f in mem for n_ in FNB[f] if not _zone[n_] and _kept[n_] and LAB[n_] == LAB[f])
        if links < 3:
            _kept[mem] = False
            _gone[mem] = True
            _shred += 1
    LAB[_gone] = CUT
    STATS["hand_fringe_faces"] = int(_gone.sum())
    print("FIT hand fringe: %d faces dropped (teeth and %d shreds) round the hands" % (int(_gone.sum()), _shred))

# where the figure's own beard and hair lay on the cloth: kept as cloth (our beard and hair cover it), smoothed flat and
# painted with the cloth round it
COVER = np.zeros(NF, bool)
beard_box = (np.abs(FC[:, 0]) < float(arg("--beard-halfw", "0.10"))) & (FC[:, 2] < CHIN + 0.01) & \
            (FC[:, 2] > CHIN - float(arg("--beard-len", "0.33"))) & (FC[:, 1] < HEAD_AX[1] - 0.02)
hair_box = (FC[:, 2] < CHIN + 0.05) & (FC[:, 2] > SOLE_Z + float(arg("--hair-low", "0.70")) * H) & \
           (FC[:, 1] > HEAD_AX[1] - 0.03) & (np.abs(FC[:, 0]) < float(arg("--hair-halfw", "0.20")))
COVER = ((beard_box & (SVAL > float(arg("--beard-val", "0.40")))) | (hair_box & (SVAL > float(arg("--hair-val", "0.32"))))) & (LAB != CUT) & (LAB != OHAT)
COVER = fsmooth(COVER.astype(float), 2) > 0.5
COVER &= (LAB != CUT) & (LAB != OHAT)
# behind his head the figure's hair fell from the brim over the mantle; kept as cloth, its patch hung from the hat's
# brim to his neck as a board across his shoulders (its edge on the hat was held there). The faces next to the hat are
# cut, so the patch is free there and lies on his neck like the hood's fold (see the rims below)
BEHIND = (FC[:, 1] > HEAD_AX[1] - 0.02) & (FC[:, 2] > CHIN - float(arg("--nape-reach", "0.25")))
_hv = np.zeros(NVF, bool)
for fi in np.nonzero(LAB == OHAT)[0]:
    _hv[FV[fi]] = True
for _ in range(int(arg("--nape-rings", "2"))):
    _grow = _hv.copy()
    for fi in np.nonzero(COVER & BEHIND)[0]:
        if _hv[FV[fi]].any():
            _grow[FV[fi]] = True
    _hv = _grow
_napecut = COVER & BEHIND & np.array([_hv[f].any() for f in FV])
LAB[_napecut] = CUT
COVER &= ~_napecut
STATS["nape_hair_cut"] = int(_napecut.sum())
COVER |= MENDF & (LAB != CUT) & (LAB != OHAT)
COVER |= HOLEF & (LAB != CUT) & (LAB != OHAT)
# the skirt put back beside his hands is the figure's hand mesh, a closed surface: relaxed into a membrane its back and
# palm layers pressed together, crumpled and interleaved (shards beside his hands in Unreal, half of them facing his
# leg). Only the layer facing away from his leg is kept, a sheet that relaxes flat (--hole-both-layers for the old)
# The layer cut still crumpled; by default the figure's hand mesh goes altogether and a lining laid on his own hip and
# thigh under the skirt (see LINING below) fills the gap: it moves with his body exactly and is painted as the robe
# (--hole-patch for the put-back patches)
HOLE_CUT = np.zeros(0, int)
if "--hole-patch" not in sys.argv and (HOLEF & COVER).any():
    HOLE_CUT = np.nonzero(HOLEF & COVER)[0]
    LAB[HOLE_CUT] = CUT
    COVER[HOLE_CUT] = False
    HOLEF[HOLE_CUT] = False
    STATS["hole_faces_cut_for_lining"] = int(len(HOLE_CUT))
    print("FIT skirt by the hands: %d faces of the figure's hand cut (a lining fills the gap)" % len(HOLE_CUT))
    # round the gap the sheet's paint is the shadow between the figure's hand and its skirt: faces painted near black
    # there drew as black shards beside both hands in Unreal. They go too (the lining fills behind them), and so do
    # scraps of cloth there that the cuts left hanging by a few faces (--keep-dark-shards for neither)
    if "--keep-dark-shards" not in sys.argv:
        _dk = kdtree.KDTree(len(HOLE_CUT))
        for i, fi in enumerate(HOLE_CUT):
            _dk.insert(Vector(FC[fi]), i)
        _dk.balance()
        _dreach = float(arg("--dark-shard-reach", "0.09"))
        _dthr = float(arg("--dark-shard", "0.075"))
        _ah_, _aw_ = APX.shape[:2]
        _Lum = APX[..., :3] @ np.array([0.3, 0.59, 0.11])
        _near_gap = np.zeros(NF, bool)
        _dark = []
        for fi in np.nonzero((LAB != CUT) & (LAB != OHAT) & (LAB != OBOOTS))[0]:
            if _dk.find(Vector(FC[fi]))[2] > _dreach:
                continue
            _near_gap[fi] = True
            _li = list(fme.polygons[fi].loop_indices)
            _u = np.vstack([UVL[_li], UVL[_li].mean(0, keepdims=True)])
            _xs = np.clip((_u[:, 0] * _aw_).astype(int), 0, _aw_ - 1)
            _ys = np.clip((_u[:, 1] * _ah_).astype(int), 0, _ah_ - 1)
            if float(_Lum[_ys, _xs].mean()) < _dthr:
                _dark.append(fi)
        _dark = np.array(_dark, int)
        LAB[_dark] = CUT
        _near_gap[_dark] = False
        # scraps: pieces of the kept cloth near the gap joined to the rest by fewer than --scrap-links faces
        _scrap = []
        _seen = np.zeros(NF, bool)
        _keep_ = (LAB != CUT) & (LAB != OHAT) & (LAB != OBOOTS)
        for f0 in np.nonzero(_near_gap & _keep_)[0]:
            if _seen[f0]:
                continue
            mem, st = [f0], [f0]
            _seen[f0] = True
            while st:
                f = st.pop()
                for n_ in FNB[f]:
                    if not _seen[n_] and _near_gap[n_] and _keep_[n_]:
                        _seen[n_] = True
                        st.append(n_)
                        mem.append(n_)
            links = sum(1 for f in mem for n_ in FNB[f] if _keep_[n_] and not _near_gap[n_])
            if len(mem) < int(arg("--scrap-faces", "40")) and links < int(arg("--scrap-links", "4")):
                _scrap += mem
        _scrap = np.array(_scrap, int)
        LAB[_scrap] = CUT
        # and the ragged edge itself: tongues of pale cloth narrower than about 2k faces, which drew as shards over the
        # dark lining, are opened away (eroded k rings from the gap, grown back k rings: only the tongues stay gone)
        _k = int(arg("--gap-open", "3"))
        _kp = (LAB != CUT) & (LAB != OHAT) & (LAB != OBOOTS)
        _zz = _near_gap & _kp
        _er = _kp.copy()
        for _ in range(_k):
            _er = _er & np.array([(not _zz[f]) or (len(FNB[f]) >= 3 and all(_er[n_] for n_ in FNB[f])) for f in range(NF)])
        _di = _er.copy()
        for _ in range(_k):
            _di = _di | (_kp & np.array([any(_di[n_] for n_ in FNB[f]) for f in range(NF)]))
        _tongue = np.nonzero(_zz & ~_di)[0]
        LAB[_tongue] = CUT
        HOLE_CUT = np.concatenate([HOLE_CUT, _dark, _scrap, _tongue])
        STATS["hand_gap_dark_shards"] = [int(len(_dark)), int(len(_scrap)), int(len(_tongue))]
        print("FIT round the gaps by the hands: %d faces painted near black, %d in loose scraps and %d in ragged tongues cut" % (
            len(_dark), len(_scrap), len(_tongue)))
if "--hole-both-layers" not in sys.argv and (HOLEF & COVER).any():
    _tb1 = BVHTree.FromPolygons([Vector(c) for c in POSED], _trunk_polys)
    _inw = []
    for fi in np.nonzero(HOLEF & COVER)[0]:
        _q = P1[FV[fi]]
        _n = np.zeros(3)
        for k in range(1, len(_q) - 1):
            _n += np.cross(_q[k] - _q[0], _q[k + 1] - _q[0])
        _c = _q.mean(0)
        loc, nrm, _f, dist = _tb1.find_nearest(Vector(_c), 0.6)
        if loc is None:
            continue
        _o = _c - np.array(loc)
        _o = _o / max(float(np.linalg.norm(_o)), 1e-9)
        if float(_n @ _o) < -float(arg("--hole-layer-tol", "0.0")) * float(np.linalg.norm(_n)):
            _inw.append(fi)
    _inw = np.array(_inw, int)
    LAB[_inw] = CUT
    COVER[_inw] = False
    HOLEF[_inw] = False
    STATS["hole_inner_layer_cut"] = int(len(_inw))
    print("FIT skirt by the hands: %d faces of the figure's palm layer cut, %d kept" % (len(_inw), int((HOLEF & COVER).sum())))
STATS["faces"].update({PIECE[k]: int((LAB == k).sum()) for k in PIECE}, cover=int(COVER.sum()))
print("FIT faces:", STATS["faces"])

PALETTE = np.array([[0.8, 0.1, 0.1], [0.9, 0.7, 0.1], [0.15, 0.15, 0.45], [0.75, 0.75, 0.75], [0.6, 0.3, 0.1], [0.2, 0.6, 0.2]])
VLAB = np.zeros((NVF, 3))
_cnt = np.zeros(NVF)
for fi, f in enumerate(FV):
    c = PALETTE[LAB[fi]] if not COVER[fi] else np.array([0.9, 0.2, 0.9])
    VLAB[f] += c
    _cnt[f] += 1
VLAB /= np.maximum(_cnt, 1)[:, None]
debug_views("b_labels", cols=VLAB)
debug_views("b_labels_head", cols=VLAB, box=(-0.3, 0.3, 1.25, 1.95), px=800, views=("front", "left"))
debug_views("b_labels_hands", cols=VLAB, box=(-0.45, 0.45, 0.70, 1.25), px=700, views=("front", "left", "right"))
debug_views("b_labels_feet", cols=VLAB, box=(-0.35, 0.35, -0.02, 0.30), px=700, views=("front", "left"))

# smooth the covered places: each vertex inside them moves to the average of its neighbours until the patch hangs
# like a membrane between the cloth round it
cv_in = np.zeros(NVF, bool)
cv_out = np.zeros(NVF, bool)
for fi, f in enumerate(FV):
    (cv_in if COVER[fi] else cv_out)[f] = True
# behind his head a patch's edge is held only by cloth kept round it, not by what was cut or by the hat
_held = np.zeros(NVF, bool)
for fi in np.nonzero(~COVER & (LAB != CUT) & (LAB != OHAT))[0]:
    _held[FV[fi]] = True
_bv = np.zeros(NVF, bool)
for fi in np.nonzero(COVER & BEHIND)[0]:
    _bv[FV[fi]] = True
cv_out[_bv & ~_held] = False
mend_v = np.zeros(NVF, bool)
for fi in np.nonzero(MENDF & COVER)[0]:
    mend_v[FV[fi]] = True
if mend_v.any():
    # a mended place hangs from the cloth kept round it only: where it meets a cut its edge is free (fixed there,
    # the figure's fingers kept their shape as shards), and a mended piece that touches no kept cloth is cut
    kept_v = np.zeros(NVF, bool)
    for fi in np.nonzero((LAB != CUT) & ~COVER)[0]:
        kept_v[FV[fi]] = True
    cv_out = kept_v | (cv_out & ~mend_v)
    _mf = np.nonzero(MENDF & COVER)[0]
    _p2 = {}

    def _f2(x):
        while _p2.get(x, x) != x:
            _p2[x] = _p2.get(_p2[x], _p2[x])
            x = _p2[x]
        return x
    for fi in _mf:
        r0 = _f2(int(FV[fi][0]))
        for v in FV[fi][1:]:
            r1 = _f2(int(v))
            if r1 != r0:
                _p2[r1] = r0
    _held = {}
    for fi in _mf:
        r = _f2(int(FV[fi][0]))
        _held[r] = _held.get(r, False) or bool(kept_v[FV[fi]].any())
    _free = np.array([not _held[_f2(int(FV[fi][0]))] for fi in _mf], bool)
    LAB[_mf[_free]] = CUT
    COVER[_mf[_free]] = False
    STATS["mend_free_cut"] = int(_free.sum())
    print("FIT mended near the hands: %d faces, %d of them hanging free (cut)" % (len(_mf), int(_free.sum())))
    mend_v[:] = False
    for fi in np.nonzero(MENDF & COVER)[0]:
        mend_v[FV[fi]] = True
inner = cv_in & ~cv_out
P2 = P1.copy()
if inner.any():
    P2 = even(P2, int(arg("--cover-rounds", "250")), keep=0.0, mask=inner)
if inner.any():
    # rings in from the patch's rim: the rim stays with the cloth round it, from four rings in the patch lies on his
    # posed body just off the skin (the figure's beard stood out from its chest: a membrane over its rim hung in front
    # of our beard)
    ring = np.full(NVF, 99)
    ring[cv_in & cv_out] = 0
    for r_ in range(1, 8):
        a_ = ring[EV[:, 0]] == r_ - 1
        b_ = ring[EV[:, 1]] == r_ - 1
        nxt = np.zeros(NVF, bool)
        nxt[EV[a_, 1]] = True
        nxt[EV[b_, 0]] = True
        ring[nxt & inner & (ring == 99)] = r_
    _bvh0 = BVHTree.FromPolygons([Vector(c) for c in POSED], SKIN_POLYS)
    _bvht = BVHTree.FromPolygons([Vector(c) for c in POSED], _trunk_polys)
    hole_v = np.zeros(NVF, bool)
    for fi in np.nonzero(HOLEF & COVER)[0]:
        hole_v[FV[fi]] = True
    lie = float(arg("--cover-lie", "0.016"))
    # the skirt put back beside his hands stays a membrane level with the cloth round it, only held clear of his skin
    # (laid on his leg it sank 4 to 8 cm under the skirt round it and read as a black hole in Unreal);
    # --hole-lay-leg for the old
    _hmem = "--hole-lay-leg" not in sys.argv
    # ... and on ONE smooth sheet: the put-back faces are the figure's hand mesh, its back and palm layers pressed
    # together by the relaxing, crumpled and interleaved (shards beside his hands, half of them facing his leg). Each
    # point goes onto his leg's surface lifted by the stand-off the skirt has round the patch (weighted by nearness
    # to the patch's rim points), so the layers lie in one surface level with the cloth round it (--hole-crumpled)
    _sheet = _hmem and "--hole-sheet" in sys.argv          # (tried: the hand mesh's points landed far apart, spikes)
    _rimd = None
    if _sheet:
        _kept_cloth = np.zeros(NVF, bool)
        for fi in np.nonzero(~COVER & (LAB != CUT))[0]:
            _kept_cloth[FV[fi]] = True
        _rv = np.nonzero(hole_v & _kept_cloth)[0]
        _rl, _rd = [], []
        # rim points on the sleeve's cuff (nearer his arm than his leg) stand far off the leg and lifted the sheet into a
        # flap: only the skirt's rim counts, and no more than --hole-sheet-max off the leg
        _smax = float(arg("--hole-sheet-max", "0.04"))
        for v in _rv:
            loc, nrm, fi_, dist = _bvht.find_nearest(Vector(P2[v]), 0.5)
            if loc is None:
                continue
            l0 = _bvh0.find_nearest(Vector(P2[v]), 0.5)
            if l0[0] is not None and dist - l0[3] > 0.01:
                continue
            _rl.append(np.array(loc))
            _rd.append(min(max(float((P2[v] - np.array(loc)) @ np.array(nrm)), lie), _smax))
        if len(_rl) >= 3:
            _rimd = (np.array(_rl), np.array(_rd))
            STATS["hole_sheet_rim"] = [len(_rl), round(float(np.median(_rd)), 4)]
            print("FIT skirt by the hands: laid on one sheet from %d rim points (stand-off median %.3f)" % (len(_rl), float(np.median(_rd))))
    for v in np.nonzero(inner & ~mend_v)[0]:
        if _hmem and hole_v[v]:
            if _rimd is not None:
                loc, nrm, fi_, dist = _bvht.find_nearest(Vector(P2[v]), 0.5)
                if loc is not None:
                    _dd = np.linalg.norm(_rimd[0] - np.array(loc), axis=1)
                    _w = 1.0 / np.maximum(_dd, 0.004) ** 2
                    P2[v] = np.array(loc) + np.array(nrm) * max(float((_w * _rimd[1]).sum() / _w.sum()), lie)
                    continue
            loc, nrm, fi_, dist = _bvh0.find_nearest(Vector(P2[v]), 0.4)
            if loc is not None and (P2[v] - np.array(loc)) @ np.array(nrm) < lie:
                P2[v] = np.array(loc) + np.array(nrm) * lie
            continue
        # skirt patches by the hands lie on his leg, never on his hand
        loc, nrm, fi_, dist = (_bvht if hole_v[v] else _bvh0).find_nearest(Vector(P2[v]), 0.4)
        if loc is None:
            continue
        k = min(ring[v], 4) / 4.0
        P2[v] = P2[v] * (1 - k) + (np.array(loc) + np.array(nrm) * lie) * k
if mend_v.any():
    _handv = np.nonzero(SKIN & (HANDW > 0.5))[0]
    _hkd = kdtree.KDTree(len(_handv))
    for i in _handv:
        _hkd.insert(Vector(POSED[i]), int(i))
    _hkd.balance()
    _tbvh = BVHTree.FromPolygons([Vector(c) for c in POSED], _trunk_polys)
    _clear = float(arg("--mend-hand-clear", "0.025"))
    _moved = 0
    for v in np.nonzero(mend_v & inner)[0]:
        co_, i_, d_ = _hkd.find(Vector(P2[v]))
        if d_ is None or d_ > _clear:
            continue
        loc, nrm, fi_, dist = _tbvh.find_nearest(Vector(P2[v]), 0.3)
        if loc is None:
            continue
        P2[v] = np.array(loc) + np.array(nrm) * float(arg("--cover-lie", "0.016"))
        _moved += 1
    STATS["mend_under_hand"] = _moved
    print("FIT mended cloth laid under his hands: %d points" % _moved)
STATS["cover_moved_max"] = float(np.linalg.norm(P2 - P1, axis=1).max())

# the hat's inner rim round his head: the cut between hat and the figure's forehead and hair follows its triangles and
# is saw-toothed (a jagged black band across the forehead under the brim); evened along its own edge
_other_v = np.zeros(NVF, bool)
for fi in np.nonzero((LAB != CUT) & (LAB != OHAT))[0]:
    _other_v[FV[fi]] = True


def _hat_edges():
    he = {}
    for fi in np.nonzero(LAB == OHAT)[0]:
        f = FV[fi]
        for k in range(len(f)):
            e = (min(f[k], f[(k + 1) % len(f)]), max(f[k], f[(k + 1) % len(f)]))
            he[e] = he.get(e, 0) + 1
    return he


# slivers on the hat's edge (where its cut ran through the figure's fused hair at the back): long thin triangles with
# two open sides stood out of his hair as dark spikes; clipped, a few rounds
_ears = 0
for _ in range(int(arg("--rim-ears", "6"))):
    _he = _hat_edges()
    _clip = []
    for fi in np.nonzero(LAB == OHAT)[0]:
        f = FV[fi]
        if len(f) != 3 or _other_v[f].any():
            continue
        es = [(min(f[k], f[(k + 1) % 3]), max(f[k], f[(k + 1) % 3])) for k in range(3)]
        if sum(_he[e] == 1 for e in es) < 2:
            continue
        L = [np.linalg.norm(P2[e[0]] - P2[e[1]]) for e in es]
        A = 0.5 * np.linalg.norm(np.cross(P2[f[1]] - P2[f[0]], P2[f[2]] - P2[f[0]]))
        if max(L) ** 2 / max(2 * A, 1e-12) > float(arg("--rim-ear-aspect", "3.0")):
            _clip.append(fi)
    if not _clip:
        break
    LAB[np.array(_clip)] = CUT
    _ears += len(_clip)
STATS["hat_rim_slivers_clipped"] = _ears
_he = _hat_edges()
_bn = {}
for (a_, b_), c_ in _he.items():
    if c_ == 1:
        _bn.setdefault(a_, []).append(b_)
        _bn.setdefault(b_, []).append(a_)
_dh_v = np.linalg.norm(P2[:, :2] - HEAD_AX[:2], axis=1)
_rimv = np.array([v for v, nb in _bn.items() if len(nb) == 2 and not _other_v[v] and _dh_v[v] < float(arg("--rim-r", "0.21"))
                  and P2[v, 2] < EYE_Z + 0.14], int)
if len(_rimv):
    _nb = np.array([_bn[v] for v in _rimv])
    _before = P2[_rimv].copy()
    for _ in range(int(arg("--rim-rounds", "40"))):
        P2[_rimv] = 0.5 * P2[_rimv] + 0.25 * (P2[_nb[:, 0]] + P2[_nb[:, 1]])
    STATS["hat_rim_evened"] = int(len(_rimv))
    print("FIT hat rim evened: %d points, moved up to %.3f" % (len(_rimv), float(np.linalg.norm(P2[_rimv] - _before, axis=1).max())))
# the rest of the hat's edge (brim, and its bottom at the back hanging into his hair): evened without shrinking it
# (Taubin: a step in, a slightly larger step out)
_rimset = set(_rimv.tolist())
_rimo = np.array([v for v, nb in _bn.items() if len(nb) == 2 and not _other_v[v] and v not in _rimset], int)
if len(_rimo):
    _nbo = np.array([_bn[v] for v in _rimo])
    _before = P2[_rimo].copy()
    for _ in range(int(arg("--brim-rounds", "30"))):
        for _k in (0.5, -0.53):
            _avg = 0.5 * (P2[_nbo[:, 0]] + P2[_nbo[:, 1]])
            P2[_rimo] = P2[_rimo] + _k * (_avg - P2[_rimo])
    STATS["hat_edge_evened"] = int(len(_rimo))
    print("FIT hat edge evened: %d points, %d slivers clipped, moved up to %.3f" % (len(_rimo), _ears,
          float(np.linalg.norm(P2[_rimo] - _before, axis=1).max())))

# the mantle's top behind his neck, where the figure's hair was cut away under the back brim: saw-toothed, with
# slivers standing up into his hair; clipped and evened the same way (points the hat also uses stay put)
_cl_sel = (LAB != CUT) & (LAB != OHAT)
_hat_v = np.zeros(NVF, bool)
for fi in np.nonzero(LAB == OHAT)[0]:
    _hat_v[FV[fi]] = True
_nape_box = lambda q: (q[:, 1] > HEAD_AX[1] - 0.04) & (q[:, 2] > CHIN - float(arg("--nape-edge-below-chin", "0.30"))) \
    & (np.linalg.norm(q[:, :2] - HEAD_AX, axis=1) < 0.32)


def _open_edges(sel):
    he = {}
    for fi in np.nonzero(sel)[0]:
        f = FV[fi]
        for k in range(len(f)):
            e = (min(f[k], f[(k + 1) % len(f)]), max(f[k], f[(k + 1) % len(f)]))
            he[e] = he.get(e, 0) + 1
    return he


_mclip = 0
for _ in range(int(arg("--nape-ears", "6"))):
    _he = _open_edges(_cl_sel)
    _clip = []
    for fi in np.nonzero(_cl_sel & _nape_box(FC))[0]:
        f = FV[fi]
        if len(f) != 3 or _hat_v[f].any():
            continue
        es = [(min(f[k], f[(k + 1) % 3]), max(f[k], f[(k + 1) % 3])) for k in range(3)]
        if sum(_he[e] == 1 for e in es) < 2:
            continue
        L = [np.linalg.norm(P2[e[0]] - P2[e[1]]) for e in es]
        A = 0.5 * np.linalg.norm(np.cross(P2[f[1]] - P2[f[0]], P2[f[2]] - P2[f[0]]))
        if max(L) ** 2 / max(2 * A, 1e-12) > float(arg("--rim-ear-aspect", "3.0")):
            _clip.append(fi)
    if not _clip:
        break
    LAB[np.array(_clip)] = CUT
    COVER[np.array(_clip)] = False
    _cl_sel = (LAB != CUT) & (LAB != OHAT)
    _mclip += len(_clip)
_he = _open_edges(_cl_sel)
_bnm = {}
for (a_, b_), c_ in _he.items():
    if c_ == 1:
        _bnm.setdefault(a_, []).append(b_)
        _bnm.setdefault(b_, []).append(a_)
_nm = np.array([v for v, nb in _bnm.items() if len(nb) == 2 and not _hat_v[v]], int)
if len(_nm):
    _nm = _nm[_nape_box(P2[_nm])]
if len(_nm):
    _nbm = np.array([_bnm[v] for v in _nm])
    _before = P2[_nm].copy()
    for _ in range(int(arg("--nape-rounds", "30"))):
        for _k in (0.5, -0.53):
            _avg = 0.5 * (P2[_nbm[:, 0]] + P2[_nbm[:, 1]])
            P2[_nm] = P2[_nm] + _k * (_avg - P2[_nm])
    print("FIT mantle edge behind the neck evened: %d points, %d slivers clipped, moved up to %.3f" % (len(_nm), _mclip,
          float(np.linalg.norm(P2[_nm] - _before, axis=1).max())))
STATS["nape_edge"] = [int(len(_nm)), _mclip]

# ------------------------------------------------------------------ keep: the faces that are pieces; their vertices
# behind and beside his head, between the collar and the brim: strips of the figure's hair kept as cloth (they hung
# from the brim to the collar as dark straps either side of his neck, and the faces that shared points with the hat
# were drawn out into spikes when its back brim was unfolded). Cloth there that touches the hat goes, then strips
# thinner than about 2k faces (an opening, as round the hands) and pieces that hang on the rest by a thread
# (--keep-head-strips for the old)
if "--keep-head-strips" not in sys.argv:
    _hz = (LAB != CUT) & (LAB != OHAT) & (FC[:, 2] > CHIN - float(arg("--strip-below-chin", "0.09"))) & \
        (dhead < float(arg("--strip-r", "0.34"))) & (FC[:, 1] > HEAD_AX[1] + float(arg("--strip-behind", "0.06")))
    _hatv = np.zeros(NVF, bool)
    for fi in np.nonzero(LAB == OHAT)[0]:
        _hatv[FV[fi]] = True
    _touch = _hz & np.array([bool(_hatv[f].any()) for f in FV])
    # and the collar's corners that rise beside his neck as two flaps (black flaps with his shoulders' skin round them,
    # seen from behind): cloth beside the neck above --collar-cap below the chin is cut
    _cap = (LAB != CUT) & (LAB != OHAT) & (FC[:, 2] > CHIN - float(arg("--collar-cap", "0.02"))) & \
        (np.abs(FC[:, 0] - HEAD_AX[0]) > float(arg("--collar-cap-x", "0.10"))) & (FC[:, 1] > HEAD_AX[1] + 0.03) & (dhead < 0.30)
    _touch |= _cap
    _hz |= _cap
    LAB[_touch] = CUT
    _kp = (LAB != CUT) & (LAB != OHAT)
    _zz = _hz & _kp
    _k = int(arg("--strip-open", "2"))
    _er = _kp.copy()
    for _ in range(_k):
        _er = _er & np.array([(not _zz[f]) or (len(FNB[f]) >= 3 and all(_er[n_] for n_ in FNB[f])) for f in range(NF)])
    _di = _er.copy()
    for _ in range(_k):
        _di = _di | (_kp & np.array([any(_di[n_] for n_ in FNB[f]) for f in range(NF)]))
    _thin = _zz & ~_di
    LAB[_thin] = CUT
    _kp &= ~_thin
    _zz &= ~_thin
    _grp = -np.ones(NF, int)
    _ng = 0
    _cut_g = 0
    for f0 in np.nonzero(_zz)[0]:
        if _grp[f0] >= 0:
            continue
        st = [f0]
        _grp[f0] = _ng
        mem = [f0]
        while st:
            f = st.pop()
            for n_ in FNB[f]:
                if _grp[n_] < 0 and _zz[n_]:
                    _grp[n_] = _ng
                    st.append(n_)
                    mem.append(n_)
        links = sum(1 for f in mem for n_ in FNB[f] if _kp[n_] and not _zz[n_])
        if links < 3 or (len(mem) < int(arg("--strip-min", "60")) and links < 6):
            LAB[np.array(mem)] = CUT
            _cut_g += len(mem)
        _ng += 1
    STATS["head_strips_cut"] = {"touching_hat": int(_touch.sum()), "collar_cap": int(_cap.sum()), "thin": int(_thin.sum()), "loose": _cut_g}
    print("FIT behind his head: %d faces touching the hat, %d in thin strips, %d in loose pieces cut" % (
        int(_touch.sum()), int(_thin.sum()), _cut_g))
KEEPF = LAB != CUT
VPIECE = np.full(NVF, -1)
for fi, f in enumerate(FV):
    if KEEPF[fi]:
        for v in f:
            if VPIECE[v] < 0 or LAB[fi] == OHAT or (LAB[fi] == MANTLE and VPIECE[v] != OHAT):
                VPIECE[v] = LAB[fi]
USED = VPIECE >= 0

# ------------------------------------------------------------------ weights on the posed body
POSED_KD_ALL = kdtree.KDTree(int(SKIN.sum()))
POSED_KD_NOARM = kdtree.KDTree(int((SKIN & (ARMW < 0.3)).sum()))
for i in np.nonzero(SKIN)[0]:
    POSED_KD_ALL.insert(Vector(POSED[i]), int(i))
for i in np.nonzero(SKIN & (ARMW < 0.3))[0]:
    POSED_KD_NOARM.insert(Vector(POSED[i]), int(i))
POSED_KD_ALL.balance()
POSED_KD_NOARM.balance()


def seg_dist(p, a, b):
    ab = b - a
    t = np.clip(((p - a) @ ab) / max(ab @ ab, 1e-12), 0, 1)
    return np.linalg.norm(p - (a + t[:, None] * ab), axis=1), t


# sleeves: cloth round the posed arm, nearer the arm's line than the trunk's skin, takes the ARM's weights only (from
# the arm's own skin; a hand's share goes to the forearm so a cuff does not twist with the wrist). The sheet's sleeves
# are wide: a narrow tube left their lower half on the trunk, the weights were mixed, and in the bind pose they stood
# out like wings. The dark mantle beside a hanging hand stays on the trunk below the elbow.
ARM_TUBE = float(arg("--arm-tube", "0.18"))
# how much nearer the arm's line than the trunk's skin a point must be to go with the arm. The web that stretches from
# a swinging sleeve to his flank in the walk is the generator's: the figure's arms hung against its sides and each
# sleeve's inner side is fused to the robe's flank; 1.0 here changed nothing seen
ARM_NEAR = float(arg("--arm-near", "0.75"))
VDARK = np.zeros(NVF, bool)
for fi, f in enumerate(FV):
    if DARKF[fi]:
        VDARK[f] = True
d_trunk = np.full(NVF, 9.0)
for v in np.nonzero(USED)[0]:
    co_, i, d = POSED_KD_NOARM.find(Vector(P2[v]))
    d_trunk[v] = d
in_arm = np.zeros(NVF, bool)
for sd in ("l", "r"):
    sh, el, wr = posed_head("upperarm_" + sd), posed_head("lowerarm_" + sd), posed_head("hand_" + sd)
    tip = wr + (wr - el) / max(np.linalg.norm(wr - el), 1e-6) * 0.06
    d1, _ = seg_dist(P2, sh, el)
    d2, _ = seg_dist(P2, el, tip)
    da = np.minimum(d1, d2)
    in_arm |= (da < ARM_TUBE) & (da < ARM_NEAR * d_trunk) & ((~VDARK) | (P2[:, 2] > el[2] + 0.04)) & (P2[:, 2] > wr[2] - 0.12) \
        & (VPIECE != OHAT) & (VPIECE != OBOOTS) & ((P2[:, 0] > 0) == (sd == "l"))
# one or two stray points do not make a sleeve
in_arm = (even(in_arm.astype(float)[:, None], 3, keep=0.3, mask=USED)[:, 0] > 0.5) & USED
STATS["sleeve_points_near"] = int(in_arm.sum())
# The rule above kept only the cloth nearer the arm than the trunk: the sheet's wide sleeves hang beside his hips, so
# most of each sleeve stayed on the trunk and in the walk the bare arm swung out through it. A sleeve is the LIGHT
# cloth that hangs together round the arm: grown from the cloth close round the arm's line through light faces within
# a wide tube, from the shoulder to just below the cuff (--old-sleeves: the rule above alone).
SLEEVE_F = np.zeros(NF, bool)
if "--old-sleeves" not in sys.argv:
    _fc2 = np.array([P2[f].mean(0) for f in FV])
    _usedf = np.array([all(USED[v] for v in f) for f in FV])
    for sd in ("l", "r"):
        sh, el, wr = posed_head("upperarm_" + sd), posed_head("lowerarm_" + sd), posed_head("hand_" + sd)
        tip = wr + (wr - el) / max(np.linalg.norm(wr - el), 1e-6) * 0.06
        _da = np.minimum(seg_dist(_fc2, sh, el)[0], seg_dist(_fc2, el, tip)[0])
        _cand = _usedf & ~DARKF & (LAB != OHAT) & (LAB != OBOOTS) & (LAB != OGEAR) & ((_fc2[:, 0] > 0) == (sd == "l")) \
            & (_da < float(arg("--sleeve-tube", "0.24"))) & (_fc2[:, 2] > wr[2] - float(arg("--sleeve-below", "0.10"))) \
            & (_fc2[:, 2] < sh[2] + 0.06)
        _seed = _cand & (_da < float(arg("--sleeve-seed", "0.07")))
        _got = flood(list(np.nonzero(_seed)[0]), _cand)
        SLEEVE_F |= _got
        STATS["sleeve_faces_" + sd] = int(_got.sum())
    for fi in np.nonzero(SLEEVE_F)[0]:
        in_arm[FV[fi]] = True
    in_arm &= USED
STATS["sleeve_points"] = int(in_arm.sum())
# how much of each point goes with the arm: all of a sleeve, fading over a few rings into the cloth round it (a hard
# edge tore the mantle where the sleeve's inner side is fused to it)
ARM_SHARE = in_arm.astype(float)
if "--old-sleeves" not in sys.argv:
    # The generated outfit is ONE shell round body and arms (cross-sections, 2026-12-12): below the elbow the sleeve is
    # only the side of that shell where the arm is, and its paint is as dark as the mantle's. So every point of the
    # shell close round the arm's line goes with the arm whatever its colour, all of it within --sleeve-near of the
    # line, none beyond --sleeve-far (the cloth between arm and flank stretches; the arm no longer swings out bare).
    _near, _far = float(arg("--sleeve-near", "0.08")), float(arg("--sleeve-far", "0.16"))
    for sd in ("l", "r"):
        sh, el, wr = posed_head("upperarm_" + sd), posed_head("lowerarm_" + sd), posed_head("hand_" + sd)
        tip = wr + (wr - el) / max(np.linalg.norm(wr - el), 1e-6) * 0.06
        _dv = np.minimum(seg_dist(P2, sh, el)[0], seg_dist(P2, el, tip)[0])
        _sg = smooth(_far, _near, _dv) * smooth(wr[2] - 0.16, wr[2] - 0.08, P2[:, 2]) * smooth(sh[2] + 0.05, sh[2] - 0.03, P2[:, 2])
        _sg[(VPIECE == OHAT) | (VPIECE == OBOOTS) | ((P2[:, 0] > 0) != (sd == "l")) | ~USED] = 0.0
        ARM_SHARE = np.maximum(ARM_SHARE, _sg)
    ARM_SHARE = np.maximum(even(ARM_SHARE[:, None], int(arg("--sleeve-fade", "4")), keep=0.5, mask=USED)[:, 0], ARM_SHARE)
    ARM_SHARE[~USED] = 0.0
    ARM_SHARE[ARM_SHARE < 0.05] = 0.0
    in_arm |= ARM_SHARE >= 0.5
    STATS["sleeve_points_share"] = int((ARM_SHARE >= 0.5).sum())
if DEBUG:
    _arms = {sd: np.array([posed_head(n + sd) for n in ("upperarm_", "lowerarm_", "hand_")]) for sd in ("l", "r")}
    np.savez(os.path.join(DEBUG, "sleeves.npz"), fc=np.array([P2[f].mean(0) for f in FV]), dark=DARKF, sleeve=SLEEVE_F,
             lab=LAB, fcol=FCOL, used=np.array([all(USED[v] for v in f) for f in FV]), arm_l=_arms["l"], arm_r=_arms["r"],
             skin=POSED[SKIN], armw=ARMW[SKIN])
    _sc = VCA * 0.5
    _sc[:, 0] += 0.5 * ARM_SHARE
    _sc[~USED, 2] += 0.5
    debug_views("g_sleeves", cols=_sc, views=("front", "left", "back", "right"))
    debug_views("g_sleeves_arms", cols=_sc, box=(-0.5, 0.5, 0.65, 1.55), px=900, views=("front", "left", "back", "right"))
if "--stop-after-sleeves" in sys.argv:
    print("FIT sleeves:", {k: v for k, v in STATS.items() if k.startswith("sleeve")})
    raise SystemExit(0)
ARM_SKIN = SKIN & (ARMW > 0.5)
POSED_KD_ARM = kdtree.KDTree(int(ARM_SKIN.sum()))
for i in np.nonzero(ARM_SKIN)[0]:
    POSED_KD_ARM.insert(Vector(POSED[i]), int(i))
POSED_KD_ARM.balance()
HANDB = {sd: [BI[n] for n in BI if n.endswith("_" + sd) and (n.startswith("hand") or any(n.startswith(f) for f in
         ("thumb", "index", "middle", "ring", "pinky")))] for sd in ("l", "r")}
NEAR = np.zeros(NVF, int)
WV = np.zeros((NVF, NB))
for v in np.nonzero(USED)[0]:
    s_ = ARM_SHARE[v]
    tree = POSED_KD_ARM if s_ >= 0.5 else POSED_KD_NOARM
    co_, i, d = tree.find(Vector(P2[v]))
    NEAR[v] = i
    if s_ > 0.0:
        sd = "l" if P2[v, 0] > 0 else "r"
        wa = W[POSED_KD_ARM.find(Vector(P2[v]))[1]].copy()
        hs = wa[HANDB[sd]].sum()
        wa[HANDB[sd]] = 0.0
        wa[BI["lowerarm_" + sd]] += hs
        w = wa * s_ + W[POSED_KD_NOARM.find(Vector(P2[v]))[1]] * (1.0 - s_)
    else:
        w = W[i].copy()
    WV[v] = w
# below the hips the robe and the mantle hang as skirts: a blend of pelvis and thighs, not trousers
HIP_Z = float(J["pelvis"][2])
skirtish = USED & (VPIECE != OBOOTS) & (VPIECE != OHAT) & ~in_arm
k_sk = smooth(HIP_Z - 0.02, HIP_Z - float(arg("--skirt-full", "0.30")), P2[:, 2])
for v in np.nonzero(skirtish & (k_sk > 0))[0]:
    WV[v] = WV[v] * (1 - k_sk[v]) + weights_trunk_skirt(P2[v]) * k_sk[v]
# the hat: the head alone
WV[VPIECE == OHAT] = 0.0
WV[VPIECE == OHAT, BI["head"]] = 1.0
# evened over the cloth (the hat and the boots keep theirs)
soft = USED & (VPIECE != OHAT)
WV = even(WV, int(arg("--weight-rounds", "6")), keep=0.5, mask=soft)
WV[~USED] = 0
WV = WV / np.maximum(WV.sum(1, keepdims=True), 1e-9)
# the skirt put back beside his hands hangs from his hips and thighs like the skirt round it: it lay by his hand, so it
# took a share of his forearm (up to 0.6) and the cloth's evening spread it; a blend of a turned forearm and a thigh is
# far from rigid, its inverse threw the patch's bind-pose points 13 cm out along the arm, and posed again in Unreal
# (or by the pose file in Blender) the patches folded behind themselves: black holes beside both hands.
# Arm bones are taken off them and the skirt ring round them (--hole-arm-weights for the old)
if "--hole-arm-weights" not in sys.argv and (HOLEF & COVER).any():
    _hsk = np.zeros(NVF, bool)
    for fi in np.nonzero(HOLEF & COVER)[0]:
        _hsk[FV[fi]] = True
    for _ in range(int(arg("--hole-skirt-rings", "2"))):
        _g = _hsk.copy()
        for fi in np.nonzero(LAB != CUT)[0]:
            if _hsk[FV[fi]].any():
                _g[FV[fi]] = True
        _hsk = _g
    _hsk &= USED & ~in_arm & (VPIECE != OHAT) & (VPIECE != OBOOTS)
    _armb = [BI[n] for n in BI if any(n.startswith(p_) for p_ in ("clavicle", "upperarm", "lowerarm", "hand", "thumb", "index",
                                                               "middle", "ring", "pinky"))]
    _was = WV[_hsk][:, _armb].sum(1)
    for v in np.nonzero(_hsk)[0]:
        w = WV[v].copy()
        w[_armb] = 0.0
        if w.sum() < 0.3:
            w = weights_trunk_skirt(P2[v])
        WV[v] = w / max(float(w.sum()), 1e-9)
    STATS["hole_skirt_arm_weight_removed"] = [int(_hsk.sum()), round(float(_was.max()) if len(_was) else 0.0, 3)]
    print("FIT skirt by the hands: arm weights taken off %d points (at most %.2f)" % (int(_hsk.sum()), float(_was.max()) if len(_was) else 0.0))
# keep at most 6 bones a vertex
order = np.argsort(-WV, axis=1)
WV[np.arange(NVF)[:, None], order[:, 6:]] = 0.0
WV = WV / np.maximum(WV.sum(1, keepdims=True), 1e-9)

# ------------------------------------------------------------------ off the posed body
POSED_BVH = BVHTree.FromPolygons([Vector(c) for c in POSED], SKIN_POLYS)
GAP = float(arg("--gap", "0.010"))
GAP_BOOT = float(arg("--gap-boot", "0.004"))
# boots are also kept off a smooth hull round each foot: pushed off the bare toes, points between them went every way
# (the boot crumpled) and the toe tips still came through between its points
FOOTW = bsum(W, lambda n: n.startswith("foot") or n.startswith("ball"))
FOOT_HULL = {}
for _sd in ("l", "r"):
    _fv = np.nonzero(SKIN & (FOOTW > 0.5) & ((POSED[:, 0] > 0) == (_sd == "l")))[0]
    if len(_fv) < 8:
        continue
    _bm = bmesh.new()
    for i in _fv:
        _bm.verts.new(Vector(POSED[i]))
    bmesh.ops.convex_hull(_bm, input=list(_bm.verts))
    for _f in [f for f in _bm.faces]:
        pass
    _loose = [v for v in _bm.verts if not v.link_faces]
    bmesh.ops.delete(_bm, geom=_loose, context="VERTS")
    bmesh.ops.recalc_face_normals(_bm, faces=list(_bm.faces))
    FOOT_HULL[_sd] = BVHTree.FromBMesh(_bm)
    _bm.free()
GAP_HULL = float(arg("--gap-foot-hull", "0.013"))
GAP_TOE = float(arg("--gap-toe", "0.012"))       # more ahead of the ball of the foot (the toe cap's faces are wide)
BALL_Y = {sd: float(posed_head("ball_" + sd)[1]) for sd in ("l", "r") if "ball_" + sd in ARM.pose.bones}


def needs(points):
    need = np.zeros_like(points)
    for v in np.nonzero(USED & (VPIECE != OHAT))[0]:
        loc, nrm, fi, dist = POSED_BVH.find_nearest(Vector(points[v]), 0.3)
        if loc is None:
            continue
        g = GAP_BOOT if VPIECE[v] == OBOOTS else GAP
        side = np.dot(points[v] - np.array(loc), np.array(nrm))
        if side < g:
            need[v] = np.array(loc) + np.array(nrm) * g - points[v]
        if VPIECE[v] == OBOOTS:
            _s = "l" if points[v][0] > 0 else "r"
            hb = FOOT_HULL.get(_s)
            if hb is not None:
                hl, hn, _, _ = hb.find_nearest(Vector(points[v]), 0.3)
                if hl is not None:
                    gh = GAP_HULL + GAP_TOE * float(np.clip((BALL_Y.get(_s, -9.0) - points[v][1]) / 0.05, 0.0, 1.0))
                    if hn[2] < -0.85:
                        gh = min(gh, 0.003)          # the sole stays on the ground (pushed down, the boots sank into it)
                    hs = np.dot(points[v] - np.array(hl), np.array(hn))
                    if hs < gh:
                        hneed = np.array(hl) + np.array(hn) * gh - points[v]
                        if np.linalg.norm(hneed) > np.linalg.norm(need[v]):
                            need[v] = hneed
    return need


P3 = P2.copy()
for it in range(int(arg("--push-rounds", "3"))):
    nd = needs(P3)
    mag = np.linalg.norm(nd, axis=1)
    # evened over the cloth so it moves as a sheet, never less than a point itself needs
    sm = even(nd, int(arg("--soft", "10")), keep=0.4, mask=USED & (VPIECE != OHAT))
    P3 = P3 + sm
    print("FIT push round %d: %d points inside, deepest %.3f" % (it, int((mag > 1e-6).sum()), float(mag.max())))
    if it == 0:
        for z0 in np.arange(0.0, 1.8, 0.1):
            m = (mag > 1e-6) & (P3[:, 2] >= z0) & (P3[:, 2] < z0 + 0.1)
            if m.any():
                print("   z %.1f-%.1f: %d inside, deepest %.3f" % (z0, z0 + 0.1, int(m.sum()), float(mag[m].max())))
nd = needs(P3)
P3 = P3 + nd
STATS["pushed_last"] = int((np.linalg.norm(nd, axis=1) > 1e-6).sum())

# the cut's outline beside his hands evened along itself: cut face by face it was a row of teeth (dark triangles of the
# lining and the robe's inside between them, beside his left hand and the satchel); each outline point moves towards
# the middle of its two neighbours on the outline (--cut-even rounds, --cut-even-reach from the cut; --rough-cut: none)
if len(HOLE_CUT) and "--rough-cut" not in sys.argv:
    _rc = [c_ for c_, n_ in PIECE.items() if n_ == "Robes"]
    _ec = {}
    for fi in np.nonzero(KEEPF & np.isin(LAB, _rc))[0]:
        f = FV[fi]
        for k in range(len(f)):
            e = (min(f[k], f[k - 1]), max(f[k], f[k - 1]))
            _ec[e] = _ec.get(e, 0) + 1
    _bn = {}
    for (a_, b_), c_ in _ec.items():
        if c_ == 1:
            _bn.setdefault(a_, []).append(b_)
            _bn.setdefault(b_, []).append(a_)
    _ck = kdtree.KDTree(len(HOLE_CUT))
    for i, fi in enumerate(HOLE_CUT):
        _ck.insert(Vector(FC[fi]), i)
    _ck.balance()
    _reach_c = float(arg("--cut-even-reach", "0.12"))
    _cv = np.array([v for v, nb in _bn.items() if len(nb) == 2 and _ck.find(Vector(P1[v]))[2] < _reach_c], int)
    if len(_cv):
        _ca = np.array([_bn[v] for v in _cv], int)
        _p0 = P3[_cv].copy()
        for _ in range(int(arg("--cut-even", "8"))):
            P3[_cv] = 0.5 * P3[_cv] + 0.25 * (P3[_ca[:, 0]] + P3[_ca[:, 1]])
        STATS["cut_outline_evened"] = {"points": int(len(_cv)),
                                       "moved_median": round(float(np.median(np.linalg.norm(P3[_cv] - _p0, axis=1))), 4)}
        print("FIT cut outline by the hands evened: %d points, moved %.3f (median)" % (
            len(_cv), float(np.median(np.linalg.norm(P3[_cv] - _p0, axis=1)))))

# ------------------------------------------------------------------ back to the bind pose, into the base body's space
WMAT = np.einsum("vb,bij->vij", WV, MPOSE)
WMAT[~USED] = np.eye(4)
PB = unskin(P3, WMAT)
# morphs from the nearest skin point in the bind pose: the body's morphs (the garment follows a heavier or slimmer body)
KD_BIND = kdtree.KDTree(int(SKIN.sum()))
for i in np.nonzero(SKIN)[0]:
    KD_BIND.insert(Vector(MA[i]), int(i))
KD_BIND.balance()
NEARB = np.zeros(NVF, int)
for v in np.nonzero(USED)[0]:
    NEARB[v] = KD_BIND.find(Vector(PB[v]))[1]
fall = np.ones(NVF)
dist_skin = np.linalg.norm(PB - MA[NEARB], axis=1)
fall = 1.0 - 0.5 * smooth(0.08, 0.30, dist_skin)          # cloth hanging far off the skin follows it a little less
BD = {k: DELTA[k][NEARB] * fall[:, None] for k in BODY_MORPHS if k in DELTA}
BD = {k: even(v, 3, keep=0.5, mask=USED) for k, v in BD.items()}
ASH_BODY = sum((ASH.get(k, 0.0) * BD[k] for k in BD), np.zeros_like(PB))
PBASE = PB - ASH_BODY
# the hat: rigid on the head, set on the base head the way the lookdev sets his hats (scale about the feet, then lift)
HAT_S = float(arg("--hat-scale", "0.997"))
HAT_DZ = float(arg("--hat-dz", "-0.0293"))
hv = VPIECE == OHAT
# seated on his head: scaled about his head's middle and moved so his skull and the hair on it (gap) are inside the
# crown everywhere, as little bigger and as little moved as will do (the brim then stays just above his eyes)
if hv.any():
    hat_faces = [FV[fi] for fi in range(NF) if LAB[fi] == OHAT]
    HB = BVHTree.FromPolygons([Vector(c) for c in P3], hat_faces)
    C = np.array([HEAD_AX[0], HEAD_AX[1], EYE_Z + 0.02])
    hq = MA[SKIN & (HEADW > 0.5) & (MA[:, 2] > EYE_Z + float(arg("--hat-from", "0.045")))]
    hq = hq[np.random.default_rng(3).choice(len(hq), min(500, len(hq)), replace=False)]
    HGAP = float(arg("--hat-gap", "0.015"))

    def hat_misses(sc, dy, dz):
        d = np.array([0.0, dy, dz])
        O = C - d / sc
        bad = 0
        for q in hq:
            pp = C + (q - C - d) / sc
            v = pp - O
            L = float(np.linalg.norm(v))
            loc, nrm, fi, dist = HB.ray_cast(Vector(O), Vector(v / L), 1.0)
            if loc is None or dist < L + HGAP / sc:
                bad += 1
        return bad

    best = None
    # --hat-seat scale,back,up: a fixed seat. The search tests a random sample of the skull, so a 1 mm change of his eye
    # height (the gaze turn) drew another sample and the seat jumped from (1.000, -0.015, 0.040) to (1.075, -0.045, 0.015):
    # a bigger hat set lower hid the hair at his temples. --hat-clear still moves out any hat point left on the skull
    _fixed = arg("--hat-seat", "")
    if _fixed:
        _sc, _dy, _dz = [float(x) for x in _fixed.split(",")]
        best = (0.0, _sc, _dy, _dz, hat_misses(_sc, _dy, _dz))
    for sc in (np.arange(0.95, 1.40, 0.025) if best is None else []):
        for dz in np.arange(-0.02, 0.061, 0.005):
            for dy in np.arange(-0.06, 0.061, 0.015):
                b = hat_misses(sc, dy, dz)
                if b <= 0.004 * len(hq):
                    cost = abs(sc - 1.0) + float(arg("--hat-dy-cost", "1.0")) * abs(dy) + float(arg("--hat-dz-cost", "4.0")) * abs(dz)
                    if best is None or cost < best[0]:
                        best = (cost, sc, dy, dz, b)
        if best is not None and abs(sc - 1.0) > best[0] + 0.05:
            break
    if best is None:
        best = (0, 1.0, 0.0, 0.0, -1)
        print("FIT hat: no seat found, left as it is")
    _, hs, hdy, hdz, hb = best
    P3[hv] = C + hs * (P3[hv] - C) + np.array([0.0, hdy, hdz])
    STATS["hat_seat"] = {"scale": round(float(hs), 3), "dy": round(float(hdy), 3), "dz": round(float(hdz), 3), "misses": int(hb)}
    print("FIT hat seated: scale %.3f, back %.3f, up %.3f (%d of %d skull points still outside)" % (hs, hdy, hdz, hb, len(hq)))
    # the seat is tested on a sample of the skull: the crown of his forehead still met the band's front (a peach spot of
    # skin through the hat in Unreal). Every hat point closer to the skull than --hat-clear, seen from the head's middle,
    # is moved out to it, the move spread over its neighbours (--hat-clear 0 for the old)
    _clr = float(arg("--hat-clear", "0.007"))
    if _clr > 0:
        _hpolys = [p_ for p_ in SKIN_POLYS if all(HEADW[v] > 0.3 for v in p_)]
        _HS = BVHTree.FromPolygons([Vector(c) for c in MA], _hpolys)
        _hvi = np.nonzero(hv)[0]
        _push = np.zeros(NVF)
        for i in _hvi:
            d_ = P3[i] - C
            L_ = float(np.linalg.norm(d_))
            if L_ < 1e-6:
                continue
            loc, nrm, fi_, dist = _HS.ray_cast(Vector(C), Vector(d_ / L_), L_ + 0.05)
            if loc is not None and L_ < dist + _clr:
                _push[i] = dist + _clr - L_
        _nb = [[] for _ in range(NVF)]
        for fi_ in np.nonzero(LAB == OHAT)[0]:
            f_ = FV[fi_]
            for a_ in f_:
                _nb[a_].extend(b_ for b_ in f_ if b_ != a_)
        for _ in range(4):
            _np = _push.copy()
            for i in _hvi:
                if _nb[i]:
                    _np[i] = max(_push[i], 0.7 * float(np.mean(_push[_nb[i]])))
            _push = _np
        _moved = _push > 1e-5
        for i in np.nonzero(_moved)[0]:
            d_ = P3[i] - C
            P3[i] = P3[i] + _push[i] * d_ / max(float(np.linalg.norm(d_)), 1e-6)
        STATS["hat_cleared_points"] = int(_moved.sum())
        print("FIT hat cleared off the skull: %d points moved out, at most %.4f" % (int(_moved.sum()), float(_push.max())))
    # the back brim: the generator hung it straight down behind his head, a wall under the band 8 cm long with the cord's
    # tails on it (from behind, a grey board cut level at the bottom with the figure's hair below it); the sheet's back
    # brim lies out like the sides', a little drooped. Turned up and drawn out (--keep-back-wall for the old)
    def unfold_back(Q, ax, eye_z, frm, droop, length, hinge, log=print):
        """Q: hat points (n,3), ax: the skull's middle (x, y). Below a hinge at the band's foot (at eye height + hinge[0..2] at
        90, 140 and 180 degrees from the front) each 10-degree slice of the back is turned up about the hinge, as one piece
        (its thickness kept), from its own droop to droop degrees, and drawn out to length; both fade in from frm degrees."""
        a = np.degrees(np.arctan2(Q[:, 0] - ax[0], -(Q[:, 1] - ax[1])))
        r = np.hypot(Q[:, 0] - ax[0], Q[:, 1] - ax[1])
        aa = np.abs(a)
        wa = smooth(frm, frm + 45.0, aa)
        zh = eye_z + np.interp(aa, [90.0, 140.0, 180.0], list(hinge))
        NB = 36
        cen = -180.0 + 5.0 + 10.0 * np.arange(NB)
        rh_b, ph_b, L_b = np.full(NB, np.nan), np.full(NB, np.nan), np.full(NB, np.nan)
        ib = ((a + 180.0) // 10.0).astype(int) % NB
        for b in range(NB):
            if smooth(frm, frm + 45.0, abs(cen[b])) <= 0:
                continue
            zb = eye_z + float(np.interp(abs(cen[b]), [90.0, 140.0, 180.0], list(hinge)))
            m = ib == b
            near = m & (np.abs(Q[:, 2] - zb) < 0.01) & (r < 0.2)
            if near.sum() < 3:
                continue
            rh = float(np.median(r[near]))
            bel = m & (Q[:, 2] < zb) & (r > rh - 0.02)
            if bel.sum() < 3:
                continue
            d = np.hypot(r[bel] - rh, zb - Q[bel, 2])
            ph = np.arctan2(zb - Q[bel, 2], r[bel] - rh)
            far = d > 0.025
            rh_b[b] = rh
            ph_b[b] = float(np.median(ph[far])) if far.sum() >= 3 else float(np.median(ph))
            L_b[b] = float(np.percentile(d, 95))

        def fill(v):
            ok = ~np.isnan(v)
            if not ok.any():
                return v
            x = np.arange(NB)
            v = np.interp(x, np.concatenate([x[ok] - NB, x[ok], x[ok] + NB]), np.tile(v[ok], 3))
            for _ in range(2):
                v = 0.25 * np.roll(v, 1) + 0.5 * v + 0.25 * np.roll(v, -1)
            return v

        have = ~np.isnan(rh_b)
        rh_b, ph_b, L_b = fill(rh_b), fill(ph_b), fill(L_b)
        log("UNFOLD bins (angle, hinge r, droop deg, length):", [(int(cen[b]), round(float(rh_b[b]), 3), round(math.degrees(ph_b[b]), 1), round(float(L_b[b]), 3)) for b in range(NB) if have[b]])

        def at(v):
            x = (a + 180.0 - 5.0) / 10.0
            return np.interp(x, np.arange(-1, NB + 1), np.concatenate([[v[-1]], v, [v[0]]]))

        rh, ph, L = at(rh_b), at(ph_b), at(L_b)
        pt = math.radians(droop)
        mv = (wa > 0) & (Q[:, 2] < zh + 0.002) & (r > rh - 0.02)
        dr, dz = r - rh, Q[:, 2] - zh                 # (r, z) about the hinge; dz < 0 below it
        rot = np.maximum(ph - pt, 0.0) * wa             # turned up (outward) by this
        c, s = np.cos(rot), np.sin(rot)
        nr = c * dr - s * dz
        nz = s * dr + c * dz
        # drawn out along the new brim's direction (its thickness kept)
        u = np.stack([np.cos(pt * wa + ph * (1 - wa)), -np.sin(pt * wa + ph * (1 - wa))], 1)
        along = nr * u[:, 0] + nz * u[:, 1]
        k = 1.0 + (np.clip(length / np.maximum(L, 1e-3), 1.0, 1.8) - 1.0) * wa
        grow = np.where(along > 0, along * (k - 1.0), 0.0)
        nr = nr + grow * u[:, 0]
        nz = nz + grow * u[:, 1]
        # only below the hinge, eased in over its first centimetre so nothing tears at the band
        e = smooth(0.0, 0.01, -dz) * mv
        R = r + (rh + nr - r) * e
        Z = Q[:, 2] + (zh + nz - Q[:, 2]) * e
        out = Q.copy()
        sa, ca = np.sin(np.radians(a)), np.cos(np.radians(a))
        out[:, 0] = np.where(e > 0, ax[0] + R * sa, Q[:, 0])
        out[:, 1] = np.where(e > 0, ax[1] - R * ca, Q[:, 1])
        out[:, 2] = Z
        log("UNFOLD %d points moved; most %.3f m" % (int((e > 0).sum()), float(np.linalg.norm(out - Q, axis=1).max())))
        return out

    if "--keep-back-wall" not in sys.argv:
        _sk = MA[SKIN & (HEADW > 0.6) & (MA[:, 2] > EYE_Z + 0.04)]
        _ax = 0.5 * (_sk[:, :2].min(0) + _sk[:, :2].max(0))
        _hvi = np.nonzero(hv)[0]
        _new = unfold_back(P3[_hvi], _ax, EYE_Z, float(arg("--back-brim-from", "105")), float(arg("--back-brim-droop", "30")),
                           float(arg("--back-brim-len", "0.12")), tuple(float(x) for x in arg("--back-brim-hinge", "0.036,0.012,-0.004").split(",")),
                           log=lambda *a_: print("FIT back brim:", *a_))
        STATS["back_brim_moved"] = int((np.linalg.norm(_new - P3[_hvi], axis=1) > 1e-6).sum())
        P3[_hvi] = _new
PBASE[hv] = (P3[hv] - np.array([0.0, 0.0, HAT_DZ])) / HAT_S
for k in BD:
    BD[k][hv] = 0.0
STATS["used_verts"] = int(USED.sum())

if DEBUG:
    fme.vertices.foreach_set("co", P3.astype(np.float32).ravel())
    fme.update()
    debug_views("c_fitted")
    debug_views("d_head", box=(-0.3, 0.3, 1.25, 1.95), px=800)
    _keep_me = fme.copy()
    _bm = bmesh.new()
    _bm.from_mesh(_keep_me)
    _bm.faces.ensure_lookup_table()
    bmesh.ops.delete(_bm, geom=[_bm.faces[i] for i in np.nonzero(~KEEPF)[0]], context="FACES_ONLY")
    _bm.to_mesh(_keep_me)
    _bm.free()
    _full_me = FIT.data
    FIT.data = _keep_me
    fme = _keep_me
    debug_views("e_kept", views=("front", "left", "back"))
    debug_views("f_kept_head", box=(-0.3, 0.3, 1.25, 1.95), px=800, views=("front", "left", "back"))
    debug_views("g_kept_hands", box=(-0.45, 0.45, 0.70, 1.25), px=700, views=("front", "left", "right"))
    FIT.data = _full_me
    fme = _full_me

# ------------------------------------------------------------------ paint for the covered places: the cloth beside them
UVF = UVL.copy()
cover_loops = []
for fi, p in enumerate(fme.polygons):
    if COVER[fi]:
        cover_loops += list(p.loop_indices)
if cover_loops:
    ok_loops = np.array([l for fi, p in enumerate(fme.polygons) if KEEPF[fi] and not COVER[fi] for l in p.loop_indices])
    kd_l = kdtree.KDTree(len(ok_loops))
    for n_, l in enumerate(ok_loops):
        kd_l.insert(Vector(P2[LI[l]]), n_)
    kd_l.balance()
    # patches: covered faces joined by vertices
    cpar = {}

    def cfind(a):
        while cpar.setdefault(a, a) != a:
            a = cpar[a]
        return a
    vface = {}
    for fi in np.nonzero(COVER)[0]:
        for v in FV[fi]:
            if v in vface:
                ra, rb = cfind(fi), cfind(vface[v])
                if ra != rb:
                    cpar[ra] = rb
            else:
                vface[v] = fi
    patches = {}
    for fi in np.nonzero(COVER)[0]:
        patches.setdefault(cfind(fi), []).append(fi)
    rim_v = cv_in & cv_out
    ok_v = np.array([LI[l] for l in ok_loops])
    # the skirt put back beside his hands: one flat colour read as a dark blotch with no weave; it takes a swatch of
    # the sheet's own cloth of the rim's colour instead (a window of the picture with no seam or edge in it, laid on
    # the patch flat at the cloth's own scale); --hole-flat for the old
    _swatch = "--hole-flat" not in sys.argv
    if _swatch:
        _A3 = APX[..., :3].astype(np.float64)
        _ah, _aw = _A3.shape[:2]
        _AL = _A3 @ np.array([0.3, 0.59, 0.11])
        _AV = (_A3.sum(2) > 0.03).astype(np.float64)

        def _integ(x):
            return np.pad(np.cumsum(np.cumsum(x, 0), 1), ((1, 0), (1, 0)))

        _IA = [_integ(_A3[..., k]) for k in range(3)]
        _IL, _IL2, _IV = _integ(_AL), _integ(_AL * _AL), _integ(_AV)

        def _box(I, S, ys, xs):
            return I[ys + S, xs + S] - I[ys, xs + S] - I[ys + S, xs] + I[ys, xs]
        _sw_used = []
        VF = [[] for _ in range(NVF)]
        for _fi, _f in enumerate(FV):
            for _v in _f:
                VF[_v].append(_fi)
    for root, fis in patches.items():
        pv = np.unique(np.concatenate([FV[fi] for fi in fis]))
        rl = ok_loops[np.isin(ok_v, pv[rim_v[pv]])]
        # behind his head too: the patch where the figure's hair lay on its mantle, painted one flat colour, read in
        # Unreal as a dark brown board with the mantle's ragged edge round it, between his hair's locks (--nape-flat)
        _behind_p = FC[fis, 1].mean() > HEAD_AX[1] - 0.03 and FC[fis, 2].mean() > CHIN - 0.45 and "--nape-flat" not in sys.argv
        if _swatch and len(rl) and (HOLEF[fis].mean() > 0.5 or _behind_p):
            _tgt = np.median(VCA[LI[rl]], axis=0)
            _flat = float(arg("--swatch-flat", "0.6"))
            if _behind_p:
                # the rim there is half the figure's pale hair: the mantle is the darker half
                _lr = VCA[LI[rl]] @ np.array([0.3, 0.59, 0.11])
                # (the darker half's middle read in Unreal as a paler, flatter grey than the mantle round it: --nape-tone-pct)
                _tgt = np.median(VCA[LI[rl[_lr <= np.percentile(_lr, float(arg("--nape-tone-pct", "25")))]]], axis=0)
                # flatter (at 0.6 the window had brown bands across it), and the mantle's ragged edge round the patch, still
                # carrying the paint of the shadows between the figure's hair strands (dark shards), painted with it too
                _flat = float(arg("--nape-swatch-flat", "1.0"))
                _gr = set(int(f) for f in fis)
                for _ in range(int(arg("--nape-paint-rings", "2"))):
                    _add = set()
                    for f in _gr:
                        for nb in FNB[f]:
                            nb = int(nb)
                            if nb not in _gr and KEEPF[nb] and not COVER[nb] and LAB[nb] != OHAT and \
                                    FC[nb, 1] > HEAD_AX[1] - 0.03 and FC[nb, 2] > CHIN - 0.45:
                                _add.add(nb)
                    _gr |= _add
                fis = sorted(_gr)
                pv = np.unique(np.concatenate([FV[fi] for fi in fis]))
                if "--nape-tone-rim" not in sys.argv:
                    # the colour of the mantle ROUND the patch (4-12 cm out), not of its rim, which still carries the
                    # figure's brown hair shadows: from the rim's darkest quarter the patch read light brown beside his hair
                    _kd = kdtree.KDTree(len(fis))
                    for i_, f_ in enumerate(fis):
                        _kd.insert(Vector(FC[f_]), i_)
                    _kd.balance()
                    _lo, _hi = [float(x) for x in arg("--nape-tone-ring", "0.04,0.12").split(",")]
                    _gs = set(fis)
                    _cand = np.nonzero(KEEPF & ~COVER & (LAB != OHAT) & (FC[:, 1] > HEAD_AX[1] - 0.03) &
                                       (np.abs(FC[:, 2] - FC[fis, 2].mean()) < 0.35))[0]
                    _rf2 = [int(f_) for f_ in _cand if int(f_) not in _gs and _lo <= _kd.find(Vector(FC[f_]))[2] <= _hi]
                    if len(_rf2) > 20:
                        _rl2 = np.array([l for f_ in _rf2 for l in fme.polygons[f_].loop_indices])
                        _tgt = np.median(VCA[LI[_rl2]], axis=0)
            # the cloth's scale round the patch: 3D area over picture area of the kept faces at its rim
            _rf = [fi for fi in set(int(f) for v in pv[rim_v[pv]] for f in VF[v]) if KEEPF[fi] and not COVER[fi]]
            _a3 = _auv = 0.0
            for fi in _rf:
                _pl = fme.polygons[fi]
                _u = UVL[list(_pl.loop_indices)] * np.array([_aw, _ah])
                _q = P2[list(_pl.vertices)]
                for k in range(1, len(_u) - 1):
                    _a3 += 0.5 * np.linalg.norm(np.cross(_q[k] - _q[0], _q[k + 1] - _q[0]))
                    _auv += 0.5 * abs(np.cross(_u[k] - _u[0], _u[k + 1] - _u[0]))
            _mpp = math.sqrt(_a3 / max(_auv, 1e-9)) if _auv > 0 else 0.002
            _q = P2[pv]
            _c = _q.mean(0)
            _ev = np.linalg.eigh(np.cov((_q - _c).T))[1]
            _xy = (_q - _c) @ _ev[:, [2, 1]]
            _S = int(min(max(np.ptp(_xy, axis=0).max() / _mpp + 8, 16), 400))
            if _behind_p and _S > int(arg("--nape-swatch-px", "110")):
                # no flat window of the mantle that big (a 230 px one had a band of another island across it): a smaller
                # one, the cloth's weave stretched over the patch (behind his hair)
                _S2 = int(arg("--nape-swatch-px", "110"))
                _mpp = _mpp * (_S - 8) / float(_S2 - 8)
                _S = _S2
            _st = 6
            ys, xs = np.meshgrid(np.arange(0, _ah - _S - 1, _st), np.arange(0, _aw - _S - 1, _st), indexing="ij")
            n_ = float(_S * _S)
            _ok = _box(_IV, _S, ys, xs) >= n_ - 0.5
            _mc = np.stack([_box(I, _S, ys, xs) / n_ for I in _IA], -1)
            _ml = _box(_IL, _S, ys, xs) / n_
            _sd = np.sqrt(np.maximum(_box(_IL2, _S, ys, xs) / n_ - _ml ** 2, 0))
            _score = np.linalg.norm(_mc - _tgt, axis=-1) + _flat * _sd
            _score[~_ok] = 1e9
            _k = int(np.argmin(_score))
            if _score.flat[_k] < 1e8:
                _y0, _x0 = ys.flat[_k], xs.flat[_k]
                _cen = np.array([_x0 + _S / 2.0, _y0 + _S / 2.0])
                _uvv = (_cen + _xy / _mpp) / np.array([_aw, _ah])
                _vmap = {int(v): _uvv[i] for i, v in enumerate(pv)}
                for fi in fis:
                    for l in fme.polygons[fi].loop_indices:
                        UVF[l] = _vmap[int(LI[l])]
                _sw_used.append((len(fis), _S, round(float(_mpp) * 1000, 2), round(float(_score.flat[_k]), 3)))
                continue
        if len(rl) == 0:
            for fi in fis:
                for l in fme.polygons[fi].loop_indices:
                    co_, n_, d = kd_l.find(Vector(P2[LI[l]]))
                    UVF[l] = UVL[ok_loops[n_]]
            continue
        cols = VCA[LI[rl]]
        if FC[fis, 1].mean() > HEAD_AX[1] - 0.03 and FC[fis, 2].mean() > CHIN - 0.45:
            # behind the head (where the figure's hair lay on its mantle): the rim is half hair; the mantle is the
            # darker half (painted from the whole rim the patch showed as a pale square at his nape)
            lum_ = cols @ np.array([0.3, 0.59, 0.11])
            cols = cols[lum_ <= np.median(lum_)]
            rl = rl[lum_ <= np.median(lum_)]
        med = np.median(cols, axis=0)
        pick = rl[int(np.argmin(np.linalg.norm(cols - med, axis=1)))]
        _nape = None
        if FC[fis, 1].mean() > HEAD_AX[1] - 0.03 and FC[fis, 2].mean() > CHIN - 0.45:
            # above the neck's foot behind his head the patch stands up under the back brim, a flat grey board seen
            # from the side: the brim's shadow, the darkest of the mantle round it
            _lu = cols @ np.array([0.3, 0.59, 0.11])
            _dk = rl[_lu <= np.percentile(_lu, float(arg("--nape-pct", "12")))]
            _nape = _dk[int(np.argmin(np.abs(VCA[LI[_dk]] @ np.array([0.3, 0.59, 0.11]) - np.median(VCA[LI[_dk]] @ np.array([0.3, 0.59, 0.11])))))]
        for fi in fis:
            _p = _nape if (_nape is not None and FC[fi, 2] > CHIN - float(arg("--nape-below-chin", "0.06"))) else pick
            for l in fme.polygons[fi].loop_indices:
                UVF[l] = UVL[_p]
    STATS["cover_patches"] = len(patches)
    if _swatch:
        STATS["hole_swatches"] = _sw_used
        print("FIT patches by the hands and behind the neck painted with swatches (faces, px, mm/px, score):", _sw_used)
# the hat's insides (the drooping back brim's underside, the wall behind his neck) were painted from the sheet with the
# pale hair that hangs below them: a grey board under the back brim in Unreal; they take the felt's dark underside
_rad = FC[:, :2] - HEAD_AX[:2]
_rad /= np.maximum(np.linalg.norm(_rad, axis=1, keepdims=True), 1e-6)
_inw = ((FN[:, 0] * _rad[:, 0] + FN[:, 1] * _rad[:, 1]) < float(arg("--hat-inside-dot", "-0.2"))) | (FN[:, 2] < -0.3)
_ins = (LAB == OHAT) & _inw & (FC[:, 2] < EYE_Z + float(arg("--hat-inside-top", "0.05")))
_ins &= ~COVER
if _ins.any() and "--keep-hat-inside" not in sys.argv:
    _il = np.array([l for fi in np.nonzero(_ins)[0] for l in fme.polygons[fi].loop_indices])
    _lum = VCA[LI[_il]] @ np.array([0.3, 0.59, 0.11])
    _dark = _il[_lum <= np.percentile(_lum, float(arg("--hat-inside-pct", "25")))]
    _pick = _dark[int(np.argmin(np.abs(VCA[LI[_dark]] @ np.array([0.3, 0.59, 0.11]) - np.median(VCA[LI[_dark]] @ np.array([0.3, 0.59, 0.11])))))]
    _pale = _ins.copy()
    for fi in np.nonzero(_ins)[0]:
        if FCOL[fi] @ np.array([0.3, 0.59, 0.11]) <= np.percentile(_lum, 50):
            _pale[fi] = False
            continue
        for l in fme.polygons[fi].loop_indices:
            UVF[l] = UVL[_pick]
    STATS["hat_inside_repainted"] = int(_pale.sum())
    print("FIT hat inside: %d faces, %d pale ones repainted with lum %.3f" % (int(_ins.sum()), int(_pale.sum()), float(VCA[LI[_pick]] @ np.array([0.3, 0.59, 0.11]))))
fme.uv_layers.active.data.foreach_set("uv", UVF.astype(np.float32).ravel())

# the hat's paint, levelled round his head: the sheet shows the felt as light from behind and the sides as from the
# front (linear 0.12 in all four panels), but the projection left the crown's back and sides far darker (in Unreal a
# black hood from behind). A copy of the picture (--albedo-out) gets the outer hat texels raised, side by side, to the
# front's level; the shared picture's other texels are untouched
if arg("--albedo-out", "") and ALBEDO:
    _h, _w = APX.shape[:2]
    _srgb = APX[:, :, :3].astype(np.float64)
    _lin = np.where(_srgb <= 0.04045, _srgb / 12.92, ((_srgb + 0.055) / 1.055) ** 2.4)
    _hf = np.nonzero((LAB == OHAT) & ~_inw)[0]
    _uvs = [UVF[list(fme.polygons[fi].loop_indices)] % 1.0 for fi in _hf]
    _area = np.array([abs(np.cross(u[1] - u[0], u[2] - u[0])) * 0.5 if len(u) >= 3 else 0.0 for u in _uvs])
    _ok = _area > 1e-9
    _hf = _hf[_ok]
    _uvs = [u for u, k in zip(_uvs, _ok) if k]
    _cen = np.array([u.mean(0) for u in _uvs])
    _fl = (_lin[np.minimum((_cen[:, 1] * _h).astype(int), _h - 1), np.minimum((_cen[:, 0] * _w).astype(int), _w - 1)]
           @ np.array([0.2126, 0.7152, 0.0722]))
    _ang = np.degrees(np.arctan2(FC[_hf, 0] - HEAD_AX[0], -(FC[_hf, 1] - HEAD_AX[1])))
    _front = np.median(_fl[np.abs(_ang) < float(arg("--hat-level-front", "40"))])
    _nb = 18
    _bins = ((_ang + 180.0) / 360.0 * _nb).astype(int) % _nb
    _med = np.array([np.median(_fl[_bins == b]) if (_bins == b).sum() >= 10 else np.nan for b in range(_nb)])
    _okb = ~np.isnan(_med)
    _xb = np.arange(_nb)
    _med = np.interp(_xb, np.concatenate([_xb[_okb] - _nb, _xb[_okb], _xb[_okb] + _nb]), np.tile(_med[_okb], 3))
    _gb = np.clip(_front / np.maximum(_med, 1e-4), 1.0, float(arg("--hat-level-max", "3.0")))
    _gb = (np.roll(_gb, 1) + 2 * _gb + np.roll(_gb, -1)) / 4.0
    # per corner, by its point's angle round his head, then evened over the hat (near the tip the angle swings from
    # face to face: one gain per face left lighter patches with hard edges there); each texel blends its face's corners
    _hv = np.zeros(NVF, bool)
    for fi in np.nonzero(LAB == OHAT)[0]:
        _hv[FV[fi]] = True
    _va = np.degrees(np.arctan2(P2[:, 0] - HEAD_AX[0], -(P2[:, 1] - HEAD_AX[1])))
    _t = (_va + 180.0) / 360.0 * _nb - 0.5
    _i0 = np.floor(_t).astype(int) % _nb
    _fr = _t - np.floor(_t)
    GV = _gb[_i0] * (1 - _fr) + _gb[(_i0 + 1) % _nb] * _fr
    _he_ = EV[_hv[EV[:, 0]] & _hv[EV[:, 1]]]
    for _ in range(int(arg("--hat-level-even", "40"))):
        _s = np.zeros(NVF)
        _c = np.zeros(NVF)
        np.add.at(_s, _he_[:, 0], GV[_he_[:, 1]])
        np.add.at(_s, _he_[:, 1], GV[_he_[:, 0]])
        np.add.at(_c, _he_[:, 0], 1)
        np.add.at(_c, _he_[:, 1], 1)
        _m = _hv & (_c > 0)
        GV[_m] = 0.5 * GV[_m] + 0.5 * _s[_m] / _c[_m]
    G = np.ones((_h, _w))
    HM = np.zeros((_h, _w), bool)
    for fi, u in zip(_hf, _uvs):
        px_ = u * np.array([_w, _h])
        gv = GV[list(fme.polygons[fi].vertices)]
        for k in range(1, len(px_) - 1):
            tri = np.array([px_[0], px_[k], px_[k + 1]])
            g3 = np.array([gv[0], gv[k], gv[k + 1]])
            x0, y0 = np.floor(tri.min(0)).astype(int)
            x1, y1 = np.ceil(tri.max(0)).astype(int)
            x0, y0 = max(x0, 0), max(y0, 0)
            x1, y1 = min(x1, _w - 1), min(y1, _h - 1)
            if x1 < x0 or y1 < y0:
                continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            a_, b_, c_ = tri
            den = (b_[1] - c_[1]) * (a_[0] - c_[0]) + (c_[0] - b_[0]) * (a_[1] - c_[1])
            if abs(den) < 1e-12:
                continue
            l1 = ((b_[1] - c_[1]) * (gx - c_[0]) + (c_[0] - b_[0]) * (gy - c_[1])) / den
            l2 = ((c_[1] - a_[1]) * (gx - c_[0]) + (a_[0] - c_[0]) * (gy - c_[1])) / den
            l3 = 1 - l1 - l2
            inside = (l1 >= -0.02) & (l2 >= -0.02) & (l3 >= -0.02)
            val = np.clip(l1, 0, 1) * g3[0] + np.clip(l2, 0, 1) * g3[1] + np.clip(l3, 0, 1) * g3[2]
            val = val / np.maximum(np.clip(l1, 0, 1) + np.clip(l2, 0, 1) + np.clip(l3, 0, 1), 1e-9)
            sub = G[y0:y1 + 1, x0:x1 + 1]
            sub[inside] = np.maximum(sub[inside], val[inside])
            HM[y0:y1 + 1, x0:x1 + 1] |= inside
    # the islands' padding (mipmaps read it): grown a few texels
    for _ in range(int(arg("--hat-level-pad", "4"))):
        G2 = G.copy()
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            G2 = np.maximum(G2, np.roll(np.roll(G, dy, 0), dx, 1))
        G = G2
        HM = HM | np.roll(HM, 1, 0) | np.roll(HM, -1, 0) | np.roll(HM, 1, 1) | np.roll(HM, -1, 1)
    # the felt's light and dark: the sheet's photo light is painted in (bright ridges, black creases) and over Unreal's
    # own light the hat read as crumpled foil; its luminance is drawn towards the front level (power --hat-contrast)
    _k = float(arg("--hat-contrast", "0.4"))
    if _k != 1.0:
        _Lh = (_lin @ np.array([0.2126, 0.7152, 0.0722])) * G
        _c = np.power(np.maximum(_Lh, 1e-4) / max(_front, 1e-4), _k - 1.0)
        G = np.where(HM, G * _c, G)
        STATS["hat_contrast"] = _k
    # the brim's underside and the crown's inside: in the brim's own shadow they read pitch black round his face (the
    # sheet's are dark grey felt); their texels, and the dark felt texel the pale insides were moved to, are lifted by
    # --hat-inside-gain
    _inf = np.nonzero((LAB == OHAT) & _inw)[0]
    _inl = []
    for fi in _inf:
        _u = UVF[list(fme.polygons[fi].loop_indices)] % 1.0
        _c = _u.mean(0)
        _inl.append(_lin[min(int(_c[1] * _h), _h - 1), min(int(_c[0] * _w), _w - 1)] @ np.array([0.2126, 0.7152, 0.0722]))
    _inm = float(np.median(_inl)) if _inl else 1.0
    # each dark texel up to --hat-inside-level of the outer felt's front level, never above it and never darker (the
    # repainted insides were 1.5 % albedo: black in any light; one gain for all made the pale ones white)
    _tgt = float(arg("--hat-inside-level", "0.8")) * _front
    _LL = _lin @ np.array([0.2126, 0.7152, 0.0722])
    _GI = np.clip(_tgt / np.maximum(_LL, 1e-4), 1.0, float(arg("--hat-inside-max", "30")))
    STATS["hat_inside_target"] = round(_tgt, 4)
    print("FIT hat inside paint: median lum %.4f, dark texels raised to %.4f" % (_inm, _tgt))
    for fi in _inf:
        _u = UVF[list(fme.polygons[fi].loop_indices)] % 1.0
        if np.ptp(_u[:, 0]) + np.ptp(_u[:, 1]) <= 1e-7:
            x_, y_ = int(_u[0, 0] * _w), int(_u[0, 1] * _h)
            _b = (slice(max(y_ - 3, 0), y_ + 4), slice(max(x_ - 3, 0), x_ + 4))
            G[_b] = np.maximum(G[_b], _GI[_b])
            continue
        px_ = _u * np.array([_w, _h])
        for k in range(1, len(px_) - 1):
            tri = np.array([px_[0], px_[k], px_[k + 1]])
            x0, y0 = np.floor(tri.min(0)).astype(int)
            x1, y1 = np.ceil(tri.max(0)).astype(int)
            x0, y0 = max(x0 - 1, 0), max(y0 - 1, 0)
            x1, y1 = min(x1 + 1, _w - 1), min(y1 + 1, _h - 1)
            if x1 < x0 or y1 < y0:
                continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            a_, b_, c_ = tri
            den = (b_[1] - c_[1]) * (a_[0] - c_[0]) + (c_[0] - b_[0]) * (a_[1] - c_[1])
            if abs(den) < 1e-12:
                continue
            l1 = ((b_[1] - c_[1]) * (gx - c_[0]) + (c_[0] - b_[0]) * (gy - c_[1])) / den
            l2 = ((c_[1] - a_[1]) * (gx - c_[0]) + (a_[0] - c_[0]) * (gy - c_[1])) / den
            inside = (l1 >= -0.05) & (l2 >= -0.05) & (1 - l1 - l2 >= -0.05)
            sub = G[y0:y1 + 1, x0:x1 + 1]
            sub[inside] = np.maximum(sub[inside], _GI[y0:y1 + 1, x0:x1 + 1][inside])
    _new = np.clip(_lin * G[:, :, None], 0, 1)
    # skin-coloured texels on the hat (the figure's forehead painted onto the band's front: a peach spot over his brow
    # in Unreal) take the felt's own colour
    if "--keep-hat-skin" not in sys.argv:
        _sr = np.where(_new <= 0.0031308, _new * 12.92, 1.055 * _new ** (1 / 2.4) - 0.055)
        _mx, _mn = _sr.max(2), _sr.min(2)
        _skinish = HM & (_sr[..., 0] - _sr[..., 2] > 0.10) & ((_mx - _mn) / np.maximum(_mx, 1e-6) > 0.28) & (_mx > float(arg("--hat-skin-min", "0.5"))) & \
            (_sr[..., 0] >= _sr[..., 1])
        if _skinish.any():
            _felt = np.median(_new[HM & ~_skinish], axis=0)
            _new[_skinish] = _felt
        STATS["hat_skin_texels"] = int(_skinish.sum())
        print("FIT hat: %d skin-coloured texels repainted as felt" % int(_skinish.sum()))
    # the figure's pale curls painted onto the hood's back below its hair (the sheet's hair lay on it): hidden under our
    # long hair before, a pale curl on the dark hood once the hair ends between the shoulder blades. Pale grey blobs
    # there (not the thin stitches: an opening of --hood-pale-open texels) take the hood's own colour
    # (--keep-hood-hair for the old)
    if "--keep-hood-hair" not in sys.argv:
        _bf = np.nonzero((LAB == MANTLE) & (FC[:, 1] > HEAD_AX[1] + 0.03) & (np.abs(FC[:, 0] - HEAD_AX[0]) < 0.28)
                         & (FC[:, 2] > CHIN - float(arg("--hood-pale-reach", "0.45"))) & (FC[:, 2] < CHIN + 0.05))[0]
        BM_ = np.zeros((_h, _w), bool)
        BMC = np.zeros((_h, _w), bool)       # where the figure's curls hung (down to about his hair's V): thin strands too
        _creach = float(arg("--hood-curl-reach", "0.24"))
        for fi in _bf:
            _curl = FC[fi, 2] > CHIN - _creach and abs(FC[fi, 0] - HEAD_AX[0]) < float(arg("--hood-curl-halfw", "0.17"))
            px_ = (UVF[list(fme.polygons[fi].loop_indices)] % 1.0) * np.array([_w, _h])
            for k in range(1, len(px_) - 1):
                tri = np.array([px_[0], px_[k], px_[k + 1]])
                x0, y0 = np.floor(tri.min(0)).astype(int)
                x1, y1 = np.ceil(tri.max(0)).astype(int)
                x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, _w - 1), min(y1, _h - 1)
                if x1 < x0 or y1 < y0:
                    continue
                gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
                a_, b_, c_ = tri
                den = (b_[1] - c_[1]) * (a_[0] - c_[0]) + (c_[0] - b_[0]) * (a_[1] - c_[1])
                if abs(den) < 1e-12:
                    continue
                l1 = ((b_[1] - c_[1]) * (gx - c_[0]) + (c_[0] - b_[0]) * (gy - c_[1])) / den
                l2 = ((c_[1] - a_[1]) * (gx - c_[0]) + (a_[0] - c_[0]) * (gy - c_[1])) / den
                _in = (l1 >= -0.02) & (l2 >= -0.02) & (1 - l1 - l2 >= -0.02)
                BM_[y0:y1 + 1, x0:x1 + 1] |= _in
                if _curl:
                    BMC[y0:y1 + 1, x0:x1 + 1] |= _in
        if BM_.any():
            _Lm = _new @ np.array([0.2126, 0.7152, 0.0722])
            _mx, _mn = _new.max(2), _new.min(2)
            _sat = (_mx - _mn) / np.maximum(_mx, 1e-6)
            _med = float(np.median(_Lm[BM_]))
            _pale = BM_ & (_Lm > float(arg("--hood-pale-k", "2.2")) * _med) & (_sat < 0.35)

            def _er(m):
                return m & np.roll(m, 1, 0) & np.roll(m, -1, 0) & np.roll(m, 1, 1) & np.roll(m, -1, 1)

            def _di(m):
                return m | np.roll(m, 1, 0) | np.roll(m, -1, 0) | np.roll(m, 1, 1) | np.roll(m, -1, 1)
            _o = _pale.copy()
            _no = int(arg("--hood-pale-open", "3"))
            for _ in range(_no):
                _o = _er(_o)
            for _ in range(_no + 3):
                _o = _di(_o)
            _o &= BM_
            if "--hood-curls-thick" not in sys.argv:
                # the thin painted strands too, where the figure's curls hung (opened by 3 texels they were all left: pale
                # curls round his hair's point in Unreal; over the whole back the mantle's own speckle went too, in blotches)
                _t = _pale & BMC
                for _ in range(int(arg("--hood-curl-open", "1"))):
                    _t = _er(_t)
                for _ in range(int(arg("--hood-curl-open", "1")) + 2):
                    _t = _di(_t)
                _o |= _t & BMC
            if _o.any():
                _dark = BM_ & ~_di(_di(_pale)) & (_Lm <= np.percentile(_Lm[BM_], 60))
                _hood = np.median(_new[_dark], axis=0) if _dark.any() else np.median(_new[BM_], axis=0)
                if "--hood-pale-flat" in sys.argv:
                    _gr = np.clip(_Lm / max(float(np.median(_Lm[_o])), 1e-4), 0.75, 1.25) ** 0.5
                    _new[_o] = _hood[None] * _gr[_o][:, None]
                else:
                    # filled from the darker mantle round each texel (a box blur, twice, of the texels kept), not one flat
                    # colour (flat squares on the speckled cloth)
                    _ys, _xs = np.nonzero(_o)
                    _r = int(arg("--hood-fill-r", "9"))
                    y0_, y1_ = max(_ys.min() - 4 * _r, 0), min(_ys.max() + 4 * _r + 1, _h)
                    x0_, x1_ = max(_xs.min() - 4 * _r, 0), min(_xs.max() + 4 * _r + 1, _w)
                    _keep = (BM_ & ~_di(_di(_pale)))[y0_:y1_, x0_:x1_].astype(np.float64)
                    _sub = _new[y0_:y1_, x0_:x1_]

                    def _box(a):
                        for ax_ in (0, 1):
                            c_ = np.cumsum(np.pad(a, [(_r + 1, _r) if i == ax_ else (0, 0) for i in range(a.ndim)], mode="edge"), axis=ax_)
                            a = (np.take(c_, np.arange(2 * _r + 1, c_.shape[ax_]), axis=ax_) -
                                 np.take(c_, np.arange(0, c_.shape[ax_] - 2 * _r - 1), axis=ax_)) / (2 * _r + 1)
                        return a
                    _num = _box(_box(_sub * _keep[..., None]))
                    _den = _box(_box(_keep))[..., None]
                    _fill = np.where(_den > 1e-3, _num / np.maximum(_den, 1e-6), _hood[None, None])
                    _om = _o[y0_:y1_, x0_:x1_]
                    _sub[_om] = _fill[_om]
                    _new[y0_:y1_, x0_:x1_] = _sub
            STATS["hood_pale_texels"] = int(_o.sum())
            print("FIT hood: %d pale texels (the figure's curls) repainted as hood (median lum %.3f)" % (int(_o.sum()), _med))
    _new = np.where(_new <= 0.0031308, _new * 12.92, 1.055 * _new ** (1 / 2.4) - 0.055)
    _out = np.concatenate([_new, APX[:, :, 3:4]], 2).astype(np.float32)
    _oi = bpy.data.images.new("albedo_levelled", _w, _h, alpha=True)
    _oi.pixels.foreach_set(_out.ravel())
    _oi.filepath_raw = os.path.abspath(arg("--albedo-out", ""))
    _oi.file_format = "PNG"
    _oi.save()
    STATS["hat_level_gain_by_angle"] = np.round(_gb, 2).tolist()
    print("FIT hat paint levelled: front lum %.3f; gain by angle from the back: %s; %d texels raised -> %s" % (
        _front, np.round(_gb, 2).tolist(), int((G > 1.001).sum()), arg("--albedo-out", "")))
    if DEBUG:
        # the finished paint on the kept pieces as worn (what Unreal draws), by the hands and behind the head
        _uvw = (UVF % 1.0) * np.array([_w, _h])
        _cl = _out[np.minimum(_uvw[:, 1].astype(int), _h - 1), np.minimum(_uvw[:, 0].astype(int), _w - 1), :3]
        _vf = np.zeros((NVF, 3))
        np.add.at(_vf, LI, _cl)
        _vf /= np.maximum(np.bincount(LI, minlength=NVF), 1)[:, None]
        fme.vertices.foreach_set("co", P3.astype(np.float32).ravel())
        fme.update()
        _keep_me = fme.copy()
        _bm = bmesh.new()
        _bm.from_mesh(_keep_me)
        _bm.faces.ensure_lookup_table()
        bmesh.ops.delete(_bm, geom=[_bm.faces[i] for i in np.nonzero(~KEEPF)[0]], context="FACES_ONLY")
        _bm.to_mesh(_keep_me)
        _bm.free()
        _full_me = FIT.data
        FIT.data = _keep_me
        fme = _keep_me
        bpy.context.scene.display.shading.show_backface_culling = True
        debug_views("i_final_hands", cols=_vf, box=(-0.45, 0.45, 0.70, 1.25), px=900, views=("front", "left", "right"))
        debug_views("i_final_head", cols=_vf, box=(-0.3, 0.3, 1.25, 1.95), px=800, views=("back", "left"))
        _hcol = _vf.copy()
        _hcol[np.bincount(np.concatenate([FV[fi] for fi in np.nonzero(HOLEF & COVER)[0]]) if (HOLEF & COVER).any() else np.zeros(0, int), minlength=NVF) > 0] = [1.0, 0.0, 1.0]
        debug_views("i_final_hands_holes", cols=_hcol, box=(-0.45, 0.45, 0.70, 1.25), px=900, views=("front",))
        bpy.context.scene.display.shading.show_backface_culling = False
        FIT.data = _full_me
        fme = _full_me

# ------------------------------------------------------------------ the lining beside his hands
# his own hip and thigh skin round where the figure's hand was, lifted off it by up to --lining-off (less where the robe
# is nearer, so it never shows through the skirt), skinned with his body's own weights and morphs and painted with a
# swatch of the sheet's robe cloth: seen only through the gap the figure's hand left in the skirt
LINING = None
# and behind his neck: the figure's hair, fused to its mantle there, was cut away with the faces round it (they hung from
# the brim as a board, and as strips and flaps either side of his neck) and left a hole in the mantle's back about a
# third of his shoulders wide, through which the inside of the front collar showed as dark brown shards between the hair
# locks. --nape-lining lines his own upper back and nape under it the same way (tried: it lined only his nape, two flaps
# above the collar; the 'hole' was the patch below painted one flat dark colour, now a swatch of the mantle)
NAPE_SEED = np.zeros(0, int)
if "--nape-lining" in sys.argv:
    NAPE_SEED = np.nonzero((LAB == CUT) & (FC[:, 1] > HEAD_AX[1] + 0.01) & (FC[:, 2] < CHIN - float(arg("--nape-lining-top", "0.02"))) &
                           (FC[:, 2] > CHIN - float(arg("--nape-lining-depth", "0.32"))) & (np.abs(FC[:, 0] - HEAD_AX[0]) < 0.24))[0]
if (len(HOLE_CUT) or len(NAPE_SEED)) and "--no-lining" not in sys.argv:
    _hc = FC[HOLE_CUT] if len(HOLE_CUT) else np.full((1, 3), 99.0)
    _hk2 = kdtree.KDTree(len(_hc))
    for i, c in enumerate(_hc):
        _hk2.insert(Vector(c), i)
    _hk2.balance()
    _nc = FC[NAPE_SEED] if len(NAPE_SEED) else np.full((1, 3), 99.0)
    _hk4 = kdtree.KDTree(len(_nc))
    for i, c in enumerate(_nc):
        _hk4.insert(Vector(c), i)
    _hk4.balance()
    _nreach = float(arg("--nape-lining-reach", "0.07"))

    def _is_nape(c):
        return len(NAPE_SEED) and c[1] > HEAD_AX[1] - 0.01 and c[2] < CHIN - 0.03 and _hk4.find(Vector(c))[2] < _nreach
    _reach = float(arg("--lining-reach", "0.10"))
    # and round his own hands: the skirt cut where his hand lies on it (within --hand-gap) left holes there too, his
    # dark trousers showing as black shards beside his left hand (--lining-hand-reach 0 for none)
    _hreach2 = float(arg("--lining-hand-reach", "0.13"))
    _hsk2 = np.nonzero(SKIN & (HANDW > 0.5))[0]
    _hk3 = kdtree.KDTree(max(len(_hsk2), 1))
    for i in _hsk2:
        _hk3.insert(Vector(POSED[i]), int(i))
    _hk3.balance()
    _lp = [p_ for p_ in _trunk_polys if _hk2.find(Vector(POSED[p_].mean(0)))[2] < _reach
           or (_hreach2 > 0 and len(_hsk2) and _hk3.find(Vector(POSED[p_].mean(0)))[2] < _hreach2)
           or _is_nape(POSED[p_].mean(0))]
    _lp_nape = np.array([bool(_is_nape(POSED[p_].mean(0))) for p_ in _lp])
    if _lp:
        _lv = np.unique(np.concatenate([np.array(p_) for p_ in _lp]))
        _lmap = {int(v): j for j, v in enumerate(_lv)}

        def _vn(Pts):
            n_ = np.zeros((len(_lv), 3))
            for p_ in _lp:
                q = Pts[p_]
                fn = np.zeros(3)
                for k in range(1, len(q) - 1):
                    fn += np.cross(q[k] - q[0], q[k + 1] - q[0])
                for v in p_:
                    n_[_lmap[int(v)]] += fn
            return n_ / np.maximum(np.linalg.norm(n_, axis=1, keepdims=True), 1e-9)
        _nP, _nB = _vn(POSED), _vn(MA)
        _rcode = [c_ for c_, n_ in PIECE.items() if n_ == "Robes"]
        _rf = [FV[fi] for fi in np.nonzero(KEEPF & np.isin(LAB, _rcode))[0]]
        _RB = BVHTree.FromPolygons([Vector(c) for c in P3], _rf)
        # the lining stands where the skirt would: its stand-off off his skin is the robe's own where a ray along his
        # skin's normal meets the robe, carried over the gap from the nearest such points, then evened (a lining at a
        # fixed 2 cm lay deep inside the A-line skirt, and the robe's inside showed round it)
        _off_max = float(arg("--lining-off", "0.09"))
        _hitd = np.full(len(_lv), np.nan)
        for j, v in enumerate(_lv):
            o_ = POSED[v] + _nP[j] * 0.002
            hit = _RB.ray_cast(Vector(o_), Vector(_nP[j]), 0.25)
            if hit[0] is not None and hit[3] < _off_max + 0.03:
                _hitd[j] = max(0.004, hit[3] - float(arg("--lining-under", "0.012")))
        _hj = np.nonzero(~np.isnan(_hitd))[0]
        _off = np.full(len(_lv), 0.022)
        if len(_hj):
            _hkd = kdtree.KDTree(len(_hj))
            for i, j in enumerate(_hj):
                _hkd.insert(Vector(POSED[_lv[j]]), i)
            _hkd.balance()
            for j in range(len(_lv)):
                if not np.isnan(_hitd[j]):
                    _off[j] = _hitd[j]
                    continue
                nn = _hkd.find_n(Vector(POSED[_lv[j]]), 8)
                ww = np.array([1.0 / max(d_, 0.005) ** 2 for _, _, d_ in nn])
                _off[j] = float((ww * np.array([_hitd[_hj[i]] for _, i, _ in nn])).sum() / ww.sum())
        _ladj = [set() for _ in range(len(_lv))]
        for p_ in _lp:
            q = [_lmap[int(v)] for v in p_]
            for k in range(len(q)):
                _ladj[q[k]].add(q[k - 1])
                _ladj[q[k - 1]].add(q[k])
        _ladj = [np.array(sorted(a_), int) for a_ in _ladj]
        for _ in range(int(arg("--lining-even", "12"))):
            _off = 0.5 * _off + 0.5 * np.array([_off[a_].mean() if len(a_) else _off[j] for j, a_ in enumerate(_ladj)])
        # never above the robe where the robe is (evened, it came through the skirt's folds in strips)
        _hm = ~np.isnan(_hitd)
        _off[_hm] = np.minimum(_off[_hm], _hitd[_hm])
        _off = np.clip(_off, 0.004, _off_max)
        _w = W[_lv].copy()
        _o6 = np.argsort(-_w, axis=1)
        _w[np.arange(len(_lv))[:, None], _o6[:, 6:]] = 0.0
        _w /= np.maximum(_w.sum(1, keepdims=True), 1e-9)
        LINING = {"faces": [[_lmap[int(v)] for v in p_] for p_ in _lp],
                  "posed": POSED[_lv] + _nP * _off[:, None],
                  "pbase": CO[_lv] + _nB * _off[:, None],
                  "w": _w,
                  "bd": {k: DELTA[k][_lv] for k in BD},
                  "uv": np.zeros((len(_lv), 2))}
        # the swatch: a window of the sheet's cloth with no seam or edge, of the colour of the skirt round the gap
        _near_robe = np.array([fi for fi in np.nonzero(KEEPF & np.isin(LAB, _rcode))[0]
                               if _hk2.find(Vector(FC[fi]))[2] < 0.06], int)
        _tgt = np.median(VCA[np.concatenate([FV[fi] for fi in _near_robe])], axis=0) if len(_near_robe) else np.median(VCA, axis=0)
        _A3 = APX[..., :3].astype(np.float64)
        _ah, _aw = _A3.shape[:2]
        _AL = _A3 @ np.array([0.3, 0.59, 0.11])

        def _integ(x):
            return np.pad(np.cumsum(np.cumsum(x, 0), 1), ((1, 0), (1, 0)))

        def _box(I, S_, ys_, xs_):
            return I[ys_ + S_, xs_ + S_] - I[ys_, xs_ + S_] - I[ys_ + S_, xs_] + I[ys_, xs_]
        _IA = [_integ(_A3[..., k]) for k in range(3)]
        _IL, _IL2, _IV = _integ(_AL), _integ(_AL * _AL), _integ((_A3.sum(2) > 0.03).astype(np.float64))
        # the cloth's scale: 3D area over picture area of the robe faces round the gap
        _a3 = _auv = 0.0
        for fi in _near_robe:
            _pl = fme.polygons[fi]
            _u = UVL[list(_pl.loop_indices)] * np.array([_aw, _ah])
            _q = P3[list(_pl.vertices)]
            for k in range(1, len(_u) - 1):
                _a3 += 0.5 * np.linalg.norm(np.cross(_q[k] - _q[0], _q[k + 1] - _q[0]))
                _auv += 0.5 * abs(np.cross(_u[k] - _u[0], _u[k + 1] - _u[0]))
        _mpp = math.sqrt(_a3 / _auv) if _auv > 0 else 0.0012
        _nv = np.zeros(len(_lv), bool)
        for p_, isn in zip(_lp, _lp_nape):
            if isn:
                _nv[[_lmap[int(v)] for v in p_]] = True
        _near_mantle = np.array([fi for fi in np.nonzero(KEEPF & np.isin(LAB, _rcode))[0]
                                 if _hk4.find(Vector(FC[fi]))[2] < 0.08], int) if len(NAPE_SEED) else np.zeros(0, int)
        _tgt_n = np.median(VCA[np.concatenate([FV[fi] for fi in _near_mantle])], axis=0) if len(_near_mantle) else _tgt
        _tgt_h = _tgt
        for sgn, grp in ((-1.0, 0), (1.0, 0), (0.0, 1)):
            _tgt = _tgt_n if grp else _tgt_h
            _sel = np.nonzero(_nv)[0] if grp else np.nonzero((np.sign(LINING["posed"][:, 0]) == sgn) & ~_nv)[0]
            if len(_sel) < 3:
                continue
            _q = LINING["posed"][_sel]
            _c = _q.mean(0)
            _ev = np.linalg.eigh(np.cov((_q - _c).T))[1]
            _xy = (_q - _c) @ _ev[:, [2, 1]]
            _S = int(min(max(np.ptp(_xy, axis=0).max() / _mpp + 8, 16), 600))
            ys, xs = np.meshgrid(np.arange(0, _ah - _S - 1, 6), np.arange(0, _aw - _S - 1, 6), indexing="ij")
            n_ = float(_S * _S)
            _ok = _box(_IV, _S, ys, xs) >= n_ - 0.5
            _mc = np.stack([_box(I, _S, ys, xs) / n_ for I in _IA], -1)
            _ml = _box(_IL, _S, ys, xs) / n_
            _sd = np.sqrt(np.maximum(_box(_IL2, _S, ys, xs) / n_ - _ml ** 2, 0))
            _score = np.linalg.norm(_mc - _tgt, axis=-1) + float(arg("--swatch-flat", "0.6")) * _sd
            _score[~_ok] = 1e9
            _k = int(np.argmin(_score))
            _cen = np.array([xs.flat[_k] + _S / 2.0, ys.flat[_k] + _S / 2.0])
            LINING["uv"][_sel] = (_cen + _xy / _mpp) / np.array([_aw, _ah])
        STATS["lining"] = {"faces": len(_lp), "verts": int(len(_lv)), "off_median": round(float(np.median(_off)), 4),
                           "mm_per_px": round(_mpp * 1000, 2), "nape_faces": int(_lp_nape.sum()), "nape_seed": int(len(NAPE_SEED))}
        print("FIT lining behind the neck: %d faces (round %d cut faces of the mantle's back)" % (int(_lp_nape.sum()), len(NAPE_SEED)))
        print("FIT lining beside the hands: %d faces of his hip and thigh, lifted %.3f (median), swatch at %.2f mm/px" % (
            len(_lp), float(np.median(_off)), _mpp * 1000))

# ------------------------------------------------------------------ the hood rolled behind his neck
# the sheet's hood lies bunched behind his neck up to the hat's brim and his hair falls over it. The generated mantle's
# hood was fused with the figure's hair and the back brim and is cut away (above), so the mantle's top stood at the
# collar a hand below the brim: from the side his bare neck showed with a gap behind it, from behind his neck showed
# beside the hair's V. A roll of mantle cloth is laid round the back of his neck from inside the collar to just under
# the brim: two-sided (Unreal draws one side), with folds, skinned like the collar, painted with a swatch of the mantle
# (--no-hood-roll for none; --roll-* below)
ROLL = None
if "--no-hood-roll" not in sys.argv and "Robes" in WANT:
    _rc = [c_ for c_, n_ in PIECE.items() if n_ == "Robes"]
    _rv = np.nonzero(np.isin(VPIECE, _rc))[0]
    _hv = np.nonzero(VPIECE == OHAT)[0]
    _RP = PB[_rv]                                                   # the mantle in the bind pose, his sliders on
    _HP = PBASE[_hv] * HAT_S + np.array([0.0, 0.0, HAT_DZ])        # the hat as seated on him
    _nm = SKIN & (np.abs(MA[:, 0]) < 0.08) & (np.abs(MA[:, 2] - CHIN) < 0.012)
    _ay = float(MA[_nm, 1].mean())                                  # his neck's upright axis (x 0, y _ay)
    _SB = BVHTree.FromPolygons([Vector(c) for c in MA], SKIN_POLYS)

    def _ang(P):
        return np.arctan2(P[:, 0], P[:, 1] - _ay)                   # 0 = straight behind him
    _aR, _dR = _ang(_RP), np.hypot(_RP[:, 0], _RP[:, 1] - _ay)
    _aH, _dH = _ang(_HP), np.hypot(_HP[:, 0], _HP[:, 1] - _ay)

    def _skin_out(z, th):
        # the outermost skin (neck, shoulders) from the axis in this direction: a ray from outside inwards
        dv = np.array([math.sin(th), math.cos(th), 0.0])
        o = np.array([0.0, _ay, z]) + dv * 0.5
        hit = _SB.ray_cast(Vector(o), Vector(-dv), 0.5)
        return 0.5 - hit[3] if hit[0] is not None else 0.0
    # (to 105 degrees, tapered over the last 28, its ends stood at the brim beside his ears and the locks from his temples
    # ran along their tops, out level beside his face; the sheet's hood edge comes down from behind the ear)
    _span = math.radians(float(arg("--roll-span", "95")))
    _ths = np.radians(np.arange(-math.degrees(_span), math.degrees(_span) + 0.01, float(arg("--roll-step", "3"))))
    _nt = len(_ths)
    _rz, _rd, _hz = np.full(_nt, np.nan), np.full(_nt, np.nan), np.full(_nt, np.nan)
    for i, th in enumerate(_ths):
        sr = (np.abs(np.angle(np.exp(1j * (_aR - th)))) < math.radians(5)) & (_dR < 0.32) & (_RP[:, 2] > CHIN - 0.17) & (_RP[:, 2] < EYE_Z)
        if sr.any():
            k = int(np.argmax(_RP[sr, 2]))
            _rz[i], _rd[i] = _RP[sr, 2][k], _dR[sr][k]
    _ok = ~np.isnan(_rz)
    _rz = np.interp(np.arange(_nt), np.nonzero(_ok)[0], _rz[_ok])
    _rd = np.interp(np.arange(_nt), np.nonzero(_ok)[0], _rd[_ok])

    def _even1(v, rounds):
        for _ in range(rounds):
            v = np.concatenate([[v[0]], 0.25 * v[:-2] + 0.5 * v[1:-1] + 0.25 * v[2:], [v[-1]]])
        return v
    # the mantle's top is ragged (teeth where the figure's hair was cut): its outline taken through a running median
    _rz = _even1(np.array([np.median(_rz[max(0, i - 2):i + 3]) for i in range(_nt)]), 4)
    _rd = _even1(np.array([np.median(_rd[max(0, i - 2):i + 3]) for i in range(_nt)]), 4)
    # the mantle's outer surface round his back, column by column and height by height (the most outward cloth there)
    _zg = np.arange(CHIN - 0.32, EYE_Z, 0.01)
    _env = np.full((_nt, len(_zg)), np.nan)
    for i, th in enumerate(_ths):
        sc_ = (np.abs(np.angle(np.exp(1j * (_aR - th)))) < math.radians(5)) & (_dR < 0.40)
        if not sc_.any():
            continue
        zz, dd = _RP[sc_, 2], _dR[sc_]
        for h, zq in enumerate(_zg):
            m_ = np.abs(zz - zq) < 0.012
            if m_.any():
                _env[i, h] = dd[m_].max()
    for i in range(_nt):
        ok_ = ~np.isnan(_env[i])
        _env[i] = np.interp(_zg, _zg[ok_], _env[i, ok_]) if ok_.any() else 0.0
    _env = np.array([np.median(_env[max(0, i - 2):i + 3], axis=0) for i in range(_nt)])
    for _ in range(3):
        _env[1:-1] = 0.5 * _env[1:-1] + 0.25 * (_env[:-2] + _env[2:])

    def _env_at(i, z):
        return float(np.interp(z, _zg, _env[i]))
    # its bottom lies OVER the mantle (tucked inside it, the hair laid on the roll met the collar's edge as a 4 cm step
    # and looped out 10-15 cm behind his back), lower in the middle like the sheet's hood, which hangs to his shoulder
    # blades there (and covers the mantle's ragged V)
    _drop = float(arg("--roll-drop", "0.10"))
    _dw = np.clip(1.0 - np.abs(_ths) / math.radians(float(arg("--roll-drop-span", "60"))), 0, 1)
    _dw = _dw * _dw * (3 - 2 * _dw)
    _zb = _rz - float(arg("--roll-tuck", "0.04")) - _drop * _dw
    _over = float(arg("--roll-over", "0.008"))
    _db = np.array([_env_at(i, _zb[i]) + _over for i in range(_nt)])
    # off the skin under the brim (his hair lies between). At 0.03 the roll hugged his neck under the brim and bulged out
    # level below it, and the back hair laid over it ran out level behind him before it fell (a bar of hair from the side);
    # the sheet's hood stands nearly upright under the brim's back with the hair hanging over it: 0.06
    _gap_top = float(arg("--roll-top-gap", "0.06"))
    _zt, _dt = np.zeros(_nt), np.zeros(_nt)
    for i, th in enumerate(_ths):
        sh = (np.abs(np.angle(np.exp(1j * (_aH - th)))) < math.radians(6)) & (_dH < 0.30)
        z0 = float(_HP[sh, 2].min()) if sh.any() else _rz[i] + 0.08
        d0 = _skin_out(z0 - 0.015, th) + _gap_top
        sh2 = sh & (_dH > d0 - 0.04) & (_dH < d0 + 0.08)
        z1 = float(_HP[sh2, 2].min()) if sh2.any() else z0
        _zt[i] = min(z0, z1) - float(arg("--roll-under-brim", "0.015"))
        _dt[i] = _skin_out(_zt[i], th) + _gap_top
    _zt, _dt = _even1(_zt, 3), _even1(_dt, 3)
    # towards his shoulders' fronts the roll comes down into the collar
    _ta = np.clip((_span - np.abs(_ths)) / math.radians(float(arg("--roll-taper", "45"))), 0, 1)
    _ta = _ta * _ta * (3 - 2 * _ta)
    _zt = np.maximum(_zb + (_zt - _zb) * _ta, _zb + 0.01)
    _dt = _db + (_dt - _db) * np.maximum(_ta, 0.05)
    _ns = int(arg("--roll-rows", "14"))
    _ss = np.linspace(0, 1, _ns)
    _bul = float(arg("--roll-bulge", "0.022"))
    _fa = float(arg("--roll-folds", "0.009"))
    _gap_s = float(arg("--roll-skin-gap", "0.018"))
    _dref = float(np.median(_db))
    _P = np.zeros((_nt, _ns, 3))
    _rng = np.random.default_rng(int(arg("--roll-seed", "5")))
    _ph = _rng.uniform(0, 2 * math.pi, 3)
    for i, th in enumerate(_ths):
        dv = np.array([math.sin(th), math.cos(th), 0.0])
        arc = _dref * th
        for j, s in enumerate(_ss):
            z = _zb[i] + (_zt[i] - _zb[i]) * s
            d = _db[i] + (_dt[i] - _db[i]) * s + _bul * math.sin(math.pi * s) ** 0.8 * _ta[i]
            a = _fa * (1 - s) + 0.35 * _fa
            d += a * (0.6 * math.sin(2 * math.pi * arc / 0.075 + _ph[0] + 1.5 * s) + 0.4 * math.sin(2 * math.pi * arc / 0.043 + _ph[1] - 2.0 * s))
            if z < _rz[i] + 0.02:
                d = max(d, _env_at(i, z) + _over * 0.9)              # over the mantle where they overlap
            d = max(d, _skin_out(z, th) + _gap_s)
            _P[i, j] = np.array([0.0, _ay, z]) + dv * d
    # faces, wound to face away from his neck; an inner layer a few mm in, wound the other way
    _thick = float(arg("--roll-thick", "0.004"))
    _Pin = _P.copy()
    for i, th in enumerate(_ths):
        _Pin[i, :, :2] -= np.array([math.sin(th), math.cos(th)]) * _thick
    _pts = np.concatenate([_P.reshape(-1, 3), _Pin.reshape(-1, 3)])
    _no = _nt * _ns

    def _vid(i, j, inner=False):
        return i * _ns + j + (_no if inner else 0)
    _faces = []
    for i in range(_nt - 1):
        for j in range(_ns - 1):
            q = [_vid(i, j), _vid(i + 1, j), _vid(i + 1, j + 1), _vid(i, j + 1)]
            _faces.append(q)
    _q = _pts[_faces[len(_faces) // 2]]
    _fn = np.cross(_q[1] - _q[0], _q[3] - _q[0])
    _mid = _q.mean(0)
    _out = np.array([_mid[0], _mid[1] - _ay, 0.0])
    if float(_fn @ _out) < 0:
        _faces = [q[::-1] for q in _faces]
    _faces += [[v + _no for v in q[::-1]] for q in list(_faces)]
    # skinned like the skin under it (the head's share to the neck: a hood does not turn with the head), the bottom
    # row blended into the collar's own weights, evened over the grid
    _hb = [b for b in ("head", "neck_02") if b in BONES]
    _nb1 = BONES.index("neck_01") if "neck_01" in BONES else None
    _near = np.array([KD_BIND.find(Vector(p))[1] for p in _pts])
    _w = W[_near].copy()
    if _nb1 is not None:
        for b in _hb:
            _w[:, _nb1] += _w[:, BONES.index(b)]
            _w[:, BONES.index(b)] = 0.0
    _KR = kdtree.KDTree(len(_rv))
    for i, v in enumerate(_rv):
        _KR.insert(Vector(PB[v]), i)
    _KR.balance()
    _wr = WV[_rv[np.array([_KR.find(Vector(p))[1] for p in _pts])]]
    _sv = np.tile(np.repeat(_ss[None, :], _nt, 0).reshape(-1), 2)
    _bl = ((1 - _sv) ** 2)[:, None]
    _w = _w * (1 - _bl) + _wr * _bl
    _g = _w.reshape(2, _nt, _ns, -1)
    for _ in range(int(arg("--roll-weight-rounds", "6"))):
        _g2 = _g.copy()
        _g2[:, 1:-1] = 0.5 * _g[:, 1:-1] + 0.25 * (_g[:, :-2] + _g[:, 2:])
        _g2[:, :, 1:-1] = 0.5 * _g2[:, :, 1:-1] + 0.25 * (_g2[:, :, :-2] + _g2[:, :, 2:])
        _g = _g2
    _g[1] = _g[0]                                                    # both layers move as one
    _w = _g.reshape(-1, _w.shape[1])
    _o6 = np.argsort(-_w, axis=1)
    _w[np.arange(len(_w))[:, None], _o6[:, 6:]] = 0.0
    _w /= np.maximum(_w.sum(1, keepdims=True), 1e-9)
    _ds = np.linalg.norm(_pts - MA[_near], axis=1)
    _fall = 1.0 - 0.5 * smooth(0.08, 0.30, _ds)
    _bd = {k: DELTA[k][_near] * _fall[:, None] for k in BD}
    _pbase = _pts - sum((ASH.get(k, 0.0) * _bd[k] for k in _bd), np.zeros_like(_pts))
    # the swatch: a strip of the sheet's mantle the colour of the mantle round his neck, as flat as can be, as tall as
    # the roll; along the roll it is laid back and forth (mirrored at whole columns) so no seam shows
    _nearm = np.nonzero(KEEPF & np.isin(LAB, _rc) & (FC[:, 2] > CHIN - 0.16) & (FC[:, 1] > _ay) & (np.abs(FC[:, 0]) < 0.25))[0]
    # its tone: the darker side of the mantle round his neck (it slopes up to the light; the median read pale grey in
    # Unreal beside the mantle's painted folds); --roll-tone-pct a,b: the band of the mantle's colours by brightness
    _vc = VCA[np.concatenate([FV[fi] for fi in _nearm])] if len(_nearm) else VCA
    _vl = _vc @ np.array([0.3, 0.59, 0.11])
    _pa, _pb = [float(x) for x in arg("--roll-tone-pct", "15,35").split(",")]
    _band = (_vl >= np.percentile(_vl, _pa)) & (_vl <= np.percentile(_vl, _pb))
    _tgt = _vc[_band].mean(0) if _band.any() else np.median(_vc, axis=0)
    _A3 = APX[..., :3].astype(np.float64)
    _ah, _aw = _A3.shape[:2]
    _AL = _A3 @ np.array([0.3, 0.59, 0.11])
    _a3 = _auv = 0.0
    for fi in _nearm[:400]:
        _pl = fme.polygons[fi]
        _u = UVL[list(_pl.loop_indices)] * np.array([_aw, _ah])
        _q3 = P3[list(_pl.vertices)]
        for k in range(1, len(_u) - 1):
            _a3 += 0.5 * np.linalg.norm(np.cross(_q3[k] - _q3[0], _q3[k + 1] - _q3[0]))
            _auv += 0.5 * abs(np.cross(_u[k] - _u[0], _u[k + 1] - _u[0]))
    _mpp = math.sqrt(_a3 / _auv) if _auv > 0 else 0.0012
    _vlen = np.zeros((_nt, _ns))
    _vlen[:, 1:] = np.cumsum(np.linalg.norm(np.diff(_P, axis=1), axis=2), axis=1)
    _vmax = float(_vlen.max())

    def _integ(x):
        return np.pad(np.cumsum(np.cumsum(x, 0), 1), ((1, 0), (1, 0)))
    # the window must lie inside one island of the mantle's own cloth (a window across an island's edge brought its
    # padding and a lit brown band onto the roll): the mantle's faces drawn into a mask, eroded a few pixels
    _M = np.zeros((_ah, _aw))
    for fi in np.nonzero(KEEPF & (LAB == MANTLE))[0]:
        _pl = fme.polygons[fi]
        _u = UVL[list(_pl.loop_indices)] * np.array([_aw, _ah])
        for k in range(1, len(_u) - 1):
            a_, b_, c_ = _u[0], _u[k], _u[k + 1]
            x0_, y0_ = np.floor(np.minimum(np.minimum(a_, b_), c_)).astype(int)
            x1_, y1_ = np.ceil(np.maximum(np.maximum(a_, b_), c_)).astype(int)
            x0_, y0_, x1_, y1_ = max(x0_, 0), max(y0_, 0), min(x1_, _aw - 1), min(y1_, _ah - 1)
            if x1_ < x0_ or y1_ < y0_:
                continue
            gx, gy = np.meshgrid(np.arange(x0_, x1_ + 1) + 0.5, np.arange(y0_, y1_ + 1) + 0.5)
            den = (b_[1] - c_[1]) * (a_[0] - c_[0]) + (c_[0] - b_[0]) * (a_[1] - c_[1])
            if abs(den) < 1e-12:
                continue
            l1 = ((b_[1] - c_[1]) * (gx - c_[0]) + (c_[0] - b_[0]) * (gy - c_[1])) / den
            l2 = ((c_[1] - a_[1]) * (gx - c_[0]) + (a_[0] - c_[0]) * (gy - c_[1])) / den
            ins = (l1 >= -1e-3) & (l2 >= -1e-3) & (1 - l1 - l2 >= -1e-3)
            _M[y0_:y1_ + 1, x0_:x1_ + 1][ins] = 1.0
    _er = int(arg("--roll-swatch-erode", "4"))
    _IM = _integ(_M)
    _k2 = 2 * _er + 1
    _Me = np.zeros_like(_M)
    _Me[_er:_ah - _er, _er:_aw - _er] = (_IM[_k2:, _k2:] - _IM[:-_k2, _k2:] - _IM[_k2:, :-_k2] + _IM[:-_k2, :-_k2]) >= _k2 * _k2 - 0.5
    _IMe = _integ(_Me)
    _IAk = [_integ(_A3[..., k]) for k in range(3)]
    _IL, _IL2 = _integ(_AL), _integ(_AL * _AL)
    _best = None
    for _sc in [float(x) for x in arg("--roll-swatch-scales", "1.0,1.3,1.7,2.2").split(",")]:
        _mpp_s = _mpp * _sc                                          # metres per pixel on the roll (larger = coarser weave)
        _colpx = _dref * (_ths[1] - _ths[0]) / _mpp_s
        _Sh = int(_vmax / _mpp_s) + 2
        _ncol = max(4, int(round(float(arg("--roll-swatch-px", "170")) / _sc / _colpx)))
        _Sw = int(_ncol * _colpx) + 2
        if _Sh >= _ah - 2 or _Sw >= _aw - 2:
            continue

        def _rbox(I, ys_, xs_):
            return I[ys_ + _Sh, xs_ + _Sw] - I[ys_, xs_ + _Sw] - I[ys_ + _Sh, xs_] + I[ys_, xs_]
        ys, xs = np.meshgrid(np.arange(0, _ah - _Sh - 1, 3), np.arange(0, _aw - _Sw - 1, 3), indexing="ij")
        _n2 = float(_Sh * _Sw)
        _okw = _rbox(_IMe, ys, xs) >= float(arg("--roll-swatch-inside", "0.985")) * _n2
        if not _okw.any():
            continue
        _mc = np.stack([_rbox(I, ys, xs) / _n2 for I in _IAk], -1)
        _ml = _rbox(_IL, ys, xs) / _n2
        _sd = np.sqrt(np.maximum(_rbox(_IL2, ys, xs) / _n2 - _ml ** 2, 0))
        _score = np.linalg.norm(_mc - _tgt, axis=-1) + float(arg("--roll-swatch-flat", "1.2")) * _sd + 0.01 * (_sc - 1)
        _score[~_okw] = 1e9
        _k = int(np.argmin(_score))
        if _best is None or _score.flat[_k] < _best[0]:
            _best = (float(_score.flat[_k]), _sc, xs.flat[_k] + 1, ys.flat[_k] + 1, _Sw, _Sh, _colpx, _ncol, _mpp_s)
    if _best is None:                                                # no island big enough: the old, unmasked choice
        _best = (9.0, 1.0, 4, 4, 64, int(_vmax / _mpp) + 2, _dref * (_ths[1] - _ths[0]) / _mpp, 8, _mpp)
    _sbest, _sc, _x0, _y0, _Sw, _Sh, _colpx, _ncol, _mpp_s = _best
    _uv = np.zeros((_no, 2))
    for i in range(_nt):
        c = i % (2 * _ncol)
        c = c if c <= _ncol else 2 * _ncol - c                      # back and forth
        for j in range(_ns):
            _uv[i * _ns + j] = ((_x0 + c * _colpx) / _aw, (_y0 + _vlen[i, j] / _mpp_s) / _ah)
    _uv = np.concatenate([_uv, _uv])
    ROLL = {"faces": _faces, "posed": skin(_pts, _w, MPOSE)[0], "pbase": _pbase, "w": _w, "bd": _bd, "uv": _uv}
    STATS["hood_roll"] = {"columns": int(_nt), "rows": _ns, "faces": len(_faces), "axis_y": round(_ay, 4),
                          "collar_z_mid": round(float(_rz[_nt // 2]), 4), "top_z_mid": round(float(_zt[_nt // 2]), 4),
                          "bottom_d_mid": round(float(_db[_nt // 2]), 4), "top_d_mid": round(float(_dt[_nt // 2]), 4), "tone": [round(float(c), 3) for c in _tgt],
                          "swatch": [int(_x0), int(_y0), int(_Sw), int(_Sh)], "swatch_scale": _sc, "swatch_score": round(_sbest, 4), "mm_per_px": round(_mpp_s * 1000, 2)}
    print("FIT hood roll behind his neck: %d faces; behind him from the collar (z %.3f, %.3f out) to under the brim (z %.3f, %.3f out); swatch %s" % (
        len(_faces), _zb[_nt // 2], _db[_nt // 2], _zt[_nt // 2], _dt[_nt // 2], STATS["hood_roll"]["swatch"]))
    if LINING is None:
        LINING = {"faces": [], "posed": np.zeros((0, 3)), "pbase": np.zeros((0, 3)), "w": np.zeros((0, NB)),
                  "bd": {k: np.zeros((0, 3)) for k in BD}, "uv": np.zeros((0, 2))}
    _off = len(LINING["pbase"])
    LINING["faces"] = list(LINING["faces"]) + [[v + _off for v in q] for q in _faces]
    for key in ("posed", "pbase", "w", "uv"):
        LINING[key] = np.concatenate([LINING[key], ROLL[key]])
    LINING["bd"] = {k: np.concatenate([LINING["bd"][k], ROLL["bd"][k]]) for k in LINING["bd"]}

# ------------------------------------------------------------------ pieces
if not OUT:
    print("FIT no --out: nothing written")
    raise SystemExit(0)
os.makedirs(OUT, exist_ok=True)
src = fme.attributes.new("src", "INT", "POINT")
src.data.foreach_set("value", np.arange(NVF, dtype=np.int32))
fme.vertices.foreach_set("co", PBASE.astype(np.float32).ravel())
fme.update()
mat = bpy.data.materials.get("M_Painted") or bpy.data.materials.new("M_Painted")
written = []
# the pieces go out with the skeleton at REST: Unreal finds no usable bind pose in Blender's FBX and binds the skin to
# the skeleton as it stands in the file ("rebind using the time zero pose"); left in the fitting pose, the robes came
# in bound to it and, posed again, their sleeves stood out like wings
_fit_pose = {pb.name: pb.matrix_basis.copy() for pb in ARM.pose.bones}
_fit_units = bpy.context.scene.unit_settings.scale_length
for pb in ARM.pose.bones:
    pb.matrix_basis = Matrix()
bpy.context.view_layer.update()
for code, pname in PIECE.items():
    if pname not in WANT:
        continue
    faces = np.nonzero((LAB == code) & KEEPF)[0]
    if len(faces) == 0:
        print("FIT piece", pname, "is empty")
        continue
    nm = "SKM_%s_%s" % (NAME, pname)
    me2 = fme.copy()
    me2.name = nm
    bm = bmesh.new()
    bm.from_mesh(me2)
    bm.faces.ensure_lookup_table()
    keep = set(int(f) for f in faces)
    # the skirt put back beside his hands is the figure's hand mesh laid flat: the half of it that faced the robe (the
    # palm side) still faced into his leg, and Unreal draws one side only, so it showed as black holes (his dark legs
    # behind) beside both hands. Every put-back face is turned to face away from his body as worn (--keep-hole-winding)
    if "--keep-hole-winding" not in sys.argv:
        _turn = []
        for f_ in bm.faces:
            fi = f_.index
            if fi not in keep or not (HOLEF[fi] and COVER[fi]):
                continue
            _q = P3[FV[fi]]
            _n = np.zeros(3)
            for k in range(1, len(_q) - 1):
                _n += np.cross(_q[k] - _q[0], _q[k + 1] - _q[0])
            _c = _q.mean(0)
            loc, nrm, _fi, dist = POSED_BVH.find_nearest(Vector(_c), 0.5)
            if loc is None:
                continue
            _out = _c - np.array(loc)
            if np.linalg.norm(_out) < 1e-5:
                _out = np.array(nrm)
            if float(_n @ _out) < 0:
                _turn.append(f_)
        if _turn:
            bmesh.ops.reverse_faces(bm, faces=_turn)
        STATS.setdefault("hole_faces_turned", {})[pname] = len(_turn)
        print("FIT %s: %d put-back faces by the hands turned to face out" % (pname, len(_turn)))
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.index not in keep], context="FACES")
    loose = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=loose, context="VERTS")
    # small holes in the hat (faces of the figure's forehead or hair cut out of its band: his forehead showed through as
    # a peach spot): filled, each new face wound like its neighbours and given its corners' UVs (--keep-hat-holes)
    if pname == "OHat" and "--keep-hat-holes" not in sys.argv:
        _res = bmesh.ops.holes_fill(bm, edges=[e for e in bm.edges if e.is_boundary], sides=int(arg("--hat-hole-sides", "16")))
        _nf = set(_res["faces"])
        _uvl = bm.loops.layers.uv.active
        for f_ in _nf:
            _flip = False
            for l_ in f_.loops:
                for l2 in l_.edge.link_loops:
                    if l2.face is not f_ and l2.face not in _nf:
                        _flip = l2.vert is l_.vert          # the same direction along a shared edge: wound the wrong way
                        break
                else:
                    continue
                break
            if _flip:
                bmesh.ops.reverse_faces(bm, faces=[f_])
            if _uvl is not None:
                for l_ in f_.loops:
                    for l2 in l_.vert.link_loops:
                        if l2.face not in _nf:
                            l_[_uvl].uv = l2[_uvl].uv
                            break
        STATS["hat_holes_filled"] = len(_nf)
        print("FIT hat: %d small holes filled" % len(_nf))
    if pname == "Robes" and LINING is not None:
        _srcl = bm.verts.layers.int.get("src")
        _uvl2 = bm.loops.layers.uv.active
        _nv = []
        for j, co in enumerate(LINING["pbase"]):
            v_ = bm.verts.new(Vector(co))
            v_[_srcl] = -1 - j
            _nv.append(v_)
        for fl in LINING["faces"]:
            try:
                f_ = bm.faces.new([_nv[j] for j in fl])
            except ValueError:
                continue
            if _uvl2 is not None:
                for l_, j in zip(f_.loops, fl):
                    l_[_uvl2].uv = Vector(LINING["uv"][j])
    bm.to_mesh(me2)
    bm.free()
    for a in [a.name for a in me2.color_attributes]:
        me2.color_attributes.remove(me2.color_attributes[a])
    me2.materials.clear()
    me2.materials.append(mat)
    for poly in me2.polygons:
        poly.material_index = 0
        poly.use_smooth = True
    sv = np.empty(len(me2.vertices), np.int32)
    me2.attributes["src"].data.foreach_get("value", sv)
    me2.attributes.remove(me2.attributes["src"])
    ob = bpy.data.objects.new(nm, me2)
    bpy.context.scene.collection.objects.link(ob)
    _lin = sv < 0
    _svc = np.where(_lin, 0, sv)
    w = WV[_svc].copy()
    if _lin.any():
        w[_lin] = LINING["w"][-1 - sv[_lin]]
    if arg("--dump-posed", ""):
        os.makedirs(arg("--dump-posed", ""), exist_ok=True)
        np.savez(os.path.join(arg("--dump-posed", ""), nm + "_posed.npz"), p3=np.where(_lin[:, None], LINING["posed"][np.maximum(-1 - sv, 0)] if LINING is not None else 0.0, P3[_svc]),
                 pbase=np.where(_lin[:, None], LINING["pbase"][np.maximum(-1 - sv, 0)] if LINING is not None else 0.0, PBASE[_svc]), src=sv,
                 hole=np.isin(sv, np.unique(np.concatenate([FV[fi] for fi in np.nonzero(HOLEF & COVER)[0]])) if (HOLEF & COVER).any() else np.zeros(0, int)),
                 ash=np.array([ASH.get(k, 0.0) for k in BD]), keys=np.array(list(BD)))
    for bi, bn in enumerate(BONES):
        idx = np.nonzero(w[:, bi] > 1e-4)[0]
        if len(idx):
            vg = ob.vertex_groups.new(name=bn)
            for i in idx:
                vg.add([int(i)], float(w[i, bi]), "REPLACE")
    ob.shape_key_add(name="Basis")
    names = []
    base = PBASE[_svc].copy()
    if _lin.any():
        base[_lin] = LINING["pbase"][-1 - sv[_lin]]
    for k in BD:
        Dk = BD[k][_svc].copy()
        if _lin.any():
            Dk[_lin] = LINING["bd"][k][-1 - sv[_lin]]
        if np.abs(Dk).max() < 1e-5:
            continue
        kb = ob.shape_key_add(name=k)
        kb.value = 0.0
        kb.data.foreach_set("co", (base + Dk).astype(np.float32).ravel())
        names.append(k)
    ob.parent = ARM
    mod = ob.modifiers.new("Armature", "ARMATURE")
    mod.object = ARM
    written.append(ob)
    STATS.setdefault("pieces", {})[pname] = {"verts": len(sv), "faces": len(me2.polygons), "morphs": names}
    print("FIT piece %s: %d verts, %d faces, morphs %s" % (nm, len(sv), len(me2.polygons), names))
FIT.hide_set(True)
FIT.hide_render = True
for o in bpy.data.objects:
    if o.name.startswith("dbg_"):
        bpy.data.objects.remove(o, do_unlink=True)
fbx_cm.to_centimetres(ARM, written)
for ob in written:
    fbx_cm.export(ARM, ob, OUT)
# the pose the outfit was fitted in: the lookdev's stills stand him in it (A_WW_<Name>Pose)
# (the bones' places in the pose are lengths: scaled with the armature when it went to centimetres)
_k = _fit_units / bpy.context.scene.unit_settings.scale_length
for pb in ARM.pose.bones:
    m_ = _fit_pose[pb.name].copy()
    m_.translation = m_.translation * _k
    pb.matrix_basis = m_
bpy.context.view_layer.update()
POSE_OUT = arg("--pose-out")
if POSE_OUT:
    os.makedirs(POSE_OUT, exist_ok=True)
    ARM.animation_data_create()
    act = bpy.data.actions.new("A_WW_%sPose" % NAME)
    ARM.animation_data.action = act
    _pg["key_all"](1)
    _pg["key_all"](2)
    sc_ = bpy.context.scene
    sc_.frame_start, sc_.frame_end = 1, 2
    bpy.ops.object.select_all(action="DESELECT")
    ARM.select_set(True)
    if written:
        written[-1].select_set(True)          # a skinned mesh gives the file a true bind pose (without one Unreal reads the pose as the rest)
    bpy.context.view_layer.objects.active = ARM
    bpy.ops.export_scene.fbx(filepath=os.path.join(POSE_OUT, "A_WW_%sPose.fbx" % NAME), use_selection=True, object_types={"ARMATURE", "MESH"},
                             add_leaf_bones=False, bake_anim=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
                             bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0, apply_unit_scale=True,
                             global_scale=1.0, armature_nodetype="NULL")
    print("FIT pose written", os.path.join(POSE_OUT, "A_WW_%sPose.fbx" % NAME))
STATS["outfit"] = OUTFIT
STATS["albedo"] = ALBEDO
json.dump(STATS, open(os.path.join(OUT, "%s_outfit_fit.json" % NAME.lower()), "w"), indent=1, default=float)
print("FIT_DONE", len(written))
