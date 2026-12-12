"""Arcane Realms: Ashroad's own copy of the game's human body (Tools/Character/build_human.py).

    blender -b SourceAssets/Character/human_build.blend -P Tools/Character/build_ashroad_body.py -- --out SourceAssets/Character/Wizards/Ashroad
        [--no-face] [--no-hand-fix] [--face <json>] [--shots <dir>]

Writes
  <out>/ashroad_body.blend   the build file with his body: every morph the game's body has, the macro morphs mended at
                             the hands, and one more morph, AshroadFace. Run fit_outfit.py and build_ashroad.py on THIS
                             file (they add AshroadFace = 1 to his sliders when the body has it).
  <out>/SKM_Ashroad_Body.fbx the same body for Unreal (centimetres, on the mannequin skeleton), without the card
                             eyebrows (his brows are strands, in the beard groom).

Why his own body
  1. The game's macro morphs (Older, Feminine, Younger, and less so LongLimbed, Heavy, Muscular) tear the skin at the
     knuckles: their deltas jump between the hand and the finger roots (edges stretched up to 13 times; each macro was
     made from a whole MakeHuman body conformed to the mannequin's joints on its own). On him (Older 1.0) every finger
     root showed a ring of torn skin, at rest and in every pose. Here each such delta is mended over the hand: for every
     hand, finger and forearm bone an affine map is fitted to the delta on the skin that bone carries, and each vertex
     takes the blend of those maps by its own skin weights (smooth wherever the weights are). Off the hand the deltas
     are kept as they were.
  2. The game's face sliders cannot reach the portrait (portraits_ashroad_ivory_vigil.png). AshroadFace adds finer
     MakeHuman targets (brow ridge forward, open eyes under heavier lids, a shorter, broader-tipped nose, the mouth higher
     with its corners down, hollow temples, deeper laugh lines, a narrower head with lean cheeks; the eyes as open as the portrait's, about 0.15 of their
     spacing, under hooded lids), and takes back two of his sliders (NoseLong, EyesSmall),
     so his slider values stay what the game's character code sets.
The MakeHuman targets (CC0) are read from MPFB's own data folder and mapped onto the body exactly (the head is the
MakeHuman head scaled by build_human's factor; checked against HeadOval and NoseLong: no error).
"""
import gzip
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fbx_cm  # noqa: E402

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []


def arg(name, default=None):
    return argv[argv.index(name) + 1] if name in argv else default


OUT = arg("--out", os.path.join(os.path.dirname(os.path.dirname(HERE)), "SourceAssets", "Character", "Wizards", "Ashroad"))
SHOTS = arg("--shots")
os.makedirs(OUT, exist_ok=True)
TARGETS = arg("--targets", os.path.join(os.environ.get("APPDATA", ""), "Blender Foundation", "Blender", "5.3", "extensions",
                                        "blender_org", "mpfb", "data", "targets"))
MH_SCALE = 0.1029            # MakeHuman target units -> the body's metres (build_human's factor; measured)

# his face beyond the sliders (MakeHuman target: weight), measured against the portrait at the same eye spacing
FACE = {
    "nose/nose-scale-vert-decr": 0.6, "nose/nose-trans-up": 0.3, "nose/nose-point-width-incr": 0.25,
    "nose/nose-volume-incr": 0.15, "nose/nose-flaring-incr": 0.1,
    "mouth/mouth-trans-up": 0.8, "chin/chin-height-decr": 0.3, "mouth/mouth-angles-down": 0.3,
    "eyes/l-eye-height2-incr": 0.2, "eyes/r-eye-height2-incr": 0.2,
    "eyes/l-eye-eyefold-down": 0.7, "eyes/r-eye-eyefold-down": 0.7, "eyes/l-eye-push1-in": 0.3, "eyes/r-eye-push1-in": 0.3,
    "eyebrows/eyebrows-trans-forward": 0.5, "forehead/forehead-trans-forward": 0.2, "forehead/forehead-temple-decr": 0.5,
    "mouth/mouth-laugh-lines-in": 0.8,
    "head/head-scale-horiz-decr": 0.3, "cheek/l-cheek-volume-decr": 0.6, "cheek/r-cheek-volume-decr": 0.6,
}
# his sliders taken back inside AshroadFace (morph: weight to remove)
TAKE_BACK = {"NoseLong": 0.35, "EyesSmall": 0.1}
if arg("--face"):
    FACE = json.load(open(arg("--face")))
MEND = ["Older", "Feminine", "Younger", "LongLimbed", "Heavy", "Muscular", "Slim", "Soft", "Bust"]

ARM = bpy.data.objects["root"]
ob = bpy.data.objects["SKM_Human_Body"]
me = ob.data
NV = len(me.vertices)
BONES = [b.name for b in ARM.data.bones]
BI = {n: i for i, n in enumerate(BONES)}
co = np.empty(NV * 3, np.float32)
me.shape_keys.key_blocks["Basis"].data.foreach_get("co", co)
CO = co.reshape(-1, 3).astype(float)
W = np.zeros((NV, len(BONES)))
gname = {g.index: g.name for g in ob.vertex_groups}
for v in me.vertices:
    for g in v.groups:
        n = gname[g.group]
        if n in BI:
            W[v.index, BI[n]] = g.weight
W /= np.maximum(W.sum(1, keepdims=True), 1e-9)
SKIN = np.zeros(NV, bool)
for p in me.polygons:
    if p.material_index == 0:
        SKIN[list(p.vertices)] = True
EDGES = np.array([e.vertices[:] for e in me.edges])
STATS = {}


def key_delta(name):
    k = np.empty(NV * 3, np.float32)
    me.shape_keys.key_blocks[name].data.foreach_get("co", k)
    return k.reshape(-1, 3).astype(float) - CO


def set_key(name, D):
    kb = me.shape_keys.key_blocks.get(name) or ob.shape_key_add(name=name, from_mix=False)
    kb.value = 0.0
    kb.data.foreach_set("co", (CO + D).astype(np.float32).ravel())


def hand_stretch(D, mask):
    e = EDGES[mask[EDGES[:, 0]] & mask[EDGES[:, 1]]]
    l0 = np.linalg.norm(CO[e[:, 0]] - CO[e[:, 1]], axis=1)
    l1 = np.linalg.norm(CO[e[:, 0]] + D[e[:, 0]] - CO[e[:, 1]] - D[e[:, 1]], axis=1)
    return float((l1 / np.maximum(l0, 1e-9)).max())


# ------------------------------------------------------------------ 1. the macro morphs mended over each hand
FINGERS = ("thumb", "index", "middle", "ring", "pinky")
for sd in ("l", "r"):
    pass


def hand_bones(sd):
    return [b for b in BONES if b.endswith("_" + sd) and (b.startswith("hand") or b.startswith("lowerarm") or
                                                           any(b.startswith(f) for f in FINGERS))]


def affine_fit(P, Q):
    """Least-squares affine map (3 x 4) taking points P onto Q."""
    A = np.concatenate([P, np.ones((len(P), 1))], 1)
    X, *_ = np.linalg.lstsq(A, Q, rcond=None)
    return X.T


if "--no-hand-fix" not in sys.argv:
    parent = {b.name: (b.parent.name if b.parent else None) for b in ARM.data.bones}
    for m in MEND:
        if m not in me.shape_keys.key_blocks:
            continue
        D = key_delta(m)
        D2 = D.copy()
        before, after = [], []
        for sd in ("l", "r"):
            hb = hand_bones(sd)
            hbi = [BI[b] for b in hb]
            region = SKIN & (W[:, hbi].sum(1) > 1e-4)
            # the hand proper (where the tears are) and the forearm it blends into
            handw = W[:, [BI[b] for b in hb if not b.startswith("lowerarm")]].sum(1)
            fits = {}
            if "--per-bone" not in sys.argv:
                # one affine map for the whole hand (palm and fingers): the skin weights switch hard between hand and
                # finger, so maps fitted per bone still left a step at every knuckle
                hm_ = region & (handw > 0.6)
                Xh = affine_fit(CO[hm_], CO[hm_] + D[hm_])
                for b in hb:
                    if not b.startswith("lowerarm"):
                        fits[b] = Xh
            for b in (hb if "--per-bone" in sys.argv else [b for b in hb if b.startswith("lowerarm")]):
                i = BI[b]
                core = region & (W[:, i] > 0.6)
                if core.sum() < 8:
                    core = region & (W[:, i] > 0.3)
                if core.sum() < 8:
                    continue
                fits[b] = affine_fit(CO[core], CO[core] + D[core])
            for b in hb:                       # bones that carry no skin (metacarpals): their parent's map
                p = b
                while p not in fits and p is not None:
                    p = parent.get(p)
                if p is not None and b not in fits:
                    fits[b] = fits[p]
            idx = np.nonzero(region)[0]
            Ph = np.concatenate([CO[idx], np.ones((len(idx), 1))], 1)
            acc = np.zeros((len(idx), 3))
            wsum = np.zeros(len(idx))
            for b, X in fits.items():
                w_ = W[idx, BI[b]]
                acc += w_[:, None] * (Ph @ X.T - CO[idx])
                wsum += w_
            new = acc / np.maximum(wsum, 1e-9)[:, None]
            # all of it on the hand, fading back to the original delta up the forearm
            k = np.clip(handw[idx] * 3.0, 0.0, 1.0)
            D2[idx] = D[idx] * (1 - k[:, None]) + new * k[:, None]
            hm = np.zeros(NV, bool)
            hm[idx] = True
            before.append(hand_stretch(D, hm & (handw > 0.05)))
            after.append(hand_stretch(D2, hm & (handw > 0.05)))
        set_key(m, D2)
        STATS["mended_" + m] = {"stretch_before": round(max(before), 2), "stretch_after": round(max(after), 2)}
        print("BODY mended %s at the hands: largest edge stretch %.2f -> %.2f" % (m, max(before), max(after)))


# ------------------------------------------------------------------ 2. AshroadFace
def target(rel):
    d = np.zeros((NV, 3))
    path = os.path.join(TARGETS, rel + ".target.gz")
    for line in gzip.open(path, "rt"):
        p = line.split()
        if len(p) == 4 and p[0].isdigit() and int(p[0]) < NV:
            d[int(p[0])] = [float(p[1]), float(p[2]), float(p[3])]
    return MH_SCALE * np.stack([d[:, 0], -d[:, 2], d[:, 1]], 1)


if "--no-face" not in sys.argv:
    DF = np.zeros((NV, 3))
    for rel, w in FACE.items():
        DF += w * target(rel)
    for k, w in TAKE_BACK.items():
        DF -= w * key_delta(k)
    # the eyes, brows and lashes are separate pieces merged into the body: MakeHuman targets move only the skin's
    # vertices (indices below 13380), so the pieces follow the skin round them (each takes the move of its nearest skin)
    skin_idx = np.nonzero(SKIN)[0]
    from mathutils import kdtree
    kd = kdtree.KDTree(len(skin_idx))
    for i in skin_idx:
        kd.insert(Vector(CO[i]), int(i))
    kd.balance()
    moved = 0
    for i in np.nonzero(~SKIN)[0]:
        found = kd.find_n(Vector(CO[i]), 6)
        ws = np.array([1.0 / max(d_, 1e-4) for (_, _, d_) in found])
        DF[i] = (ws[:, None] * DF[[j for (_, j, _) in found]]).sum(0) / ws.sum()
        moved += 1
    # but the eyeballs move as one piece each (their centre's move), or they would bend
    eyes = sorted(set(i for p in me.polygons if p.material_index == 1 for i in p.vertices))
    eyes = np.array(eyes)
    for sgn in (1, -1):
        e = eyes[(CO[eyes, 0] * sgn) > 0]
        DF[e] = DF[e].mean(0)
    set_key("AshroadFace", DF)
    STATS["face_targets"] = len(FACE)
    STATS["face_moved_max_cm"] = round(float(np.linalg.norm(DF, axis=1).max()) * 100, 2)
    print("BODY AshroadFace: %d targets, largest move %.2f cm" % (len(FACE), STATS["face_moved_max_cm"]))

bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "ashroad_body.blend"))
json.dump(STATS, open(os.path.join(OUT, "ashroad_body.json"), "w"), indent=1)

# ------------------------------------------------------------------ 3. the FBX for Unreal (no card brows)
import bmesh  # noqa: E402
brows = [i for i, m in enumerate(me.materials) if m and "Brow" in m.name]
ob.name = "SKM_Ashroad_Body"
me.name = "SKM_Ashroad_Body"
if brows and "--keep-brows" not in sys.argv:
    bpy.context.view_layer.objects.active = ob
    bm = bmesh.new()
    bm.from_mesh(me)
    dead = [f for f in bm.faces if f.material_index in brows]
    bmesh.ops.delete(bm, geom=dead, context="FACES")
    loose = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=loose, context="VERTS")
    bm.to_mesh(me)
    bm.free()
    print("BODY card brows left out of the FBX: %d faces" % len(dead))
others = [o for o in bpy.data.objects if o.type == "MESH" and o is not ob]
for o in others:
    bpy.data.objects.remove(o, do_unlink=True)
fbx_cm.to_centimetres(ARM, [ob])
fbx_cm.export(ARM, ob, OUT)
print("BODY written", os.path.join(OUT, "SKM_Ashroad_Body.fbx"))
