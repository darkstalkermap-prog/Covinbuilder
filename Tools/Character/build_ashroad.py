"""Arcane Realms: Ashroad's own pieces, on the game's human (Tools/Character/build_human.py).

    blender -b SourceAssets/Character/human_build.blend -P Tools/Character/build_ashroad.py -- --out SourceAssets/Character/Wizards/Ashroad [--only Hair,Beard,Hat,Cowl,Gear]

Writes skeletal meshes on the mannequin skeleton (FBX in centimetres, like the wardrobe):
  SKM_Ashroad_Hair   long wavy hair as strand cards (slot M_Hair)
  SKM_Ashroad_Beard  long beard, moustache, one three-strand braid, a wooden bead and its tassel
                     (slots M_Beard, M_Braid, M_Wood)
  SKM_Ashroad_Hat    crooked felt hat: wide floppy brim, cone bent back, two turns of braided cord with a knot and
                     hanging ends (slots M_Felt, M_Leather); rigid on the head, made for the base head and set on the
                     wearer's head the way the game sets its hats (UWWDresserComponent::FitHeadwear)
  SKM_Ashroad_Cowl   the lowered hood bunched round neck and shoulders, open at the front, pointed down the back
                     (slot M_Cloth; vertex colour edge distances like every garment)
  SKM_Ashroad_Gear   leather pouch at the left hip, drawstring bag at the right front, a grey strip hanging from the
                     belt (slots M_Leather, M_Cloth, M_Scarf)

Hair and beard are shaped on the face Ashroad wears in the game (his slider values, ASH below) and carry every body
and face morph of the human, taken from the skin at each strand's root: on Ashroad they land where they were made,
on another face they follow it. The others follow the body morphs like the wardrobe does.

The garment helpers (body sections, weights, push-out, writer) are build_garments.py's own, read from that file.
No outside meshes or images: everything is generated here or by Tools/Character/wizard_textures.py.
"""
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector, kdtree
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
_src = open(os.path.join(HERE, "build_garments.py"), encoding="utf-8").read()
exec(compile(_src.split("# ------------------------------------------------------------------ main")[0], "build_garments.py", "exec"))
sys.path.insert(0, HERE)
import fbx_cm  # noqa: E402

rng = np.random.default_rng(int(arg("--seed", "7")))
WANT = set(arg("--only", "Hair,Beard,Hat,Cloak,Cowl,Gear").split(","))

# ------------------------------------------------------------------ every morph of the body, and Ashroad's face
ALLK = [k.name for k in me.shape_keys.key_blocks if k.name != "Basis"]
DALL = {}
for k in ALLK:
    a = np.empty(NV * 3, np.float32)
    me.shape_keys.key_blocks[k].data.foreach_get("co", a)
    DALL[k] = a.reshape(-1, 3) - CO
# His sliders (Source/ArcaneRealms/Lookdev/WWLookdev.cpp, DressAshroad) as morph weights.
ASH = {"Older": 1.0, "Slim": 0.45, "Soft": 0.15, "LongLimbed": 0.25, "FaceAged": 1.0, "HeadSquare": 0.15, "HeadOval": 0.5,
       "NoseNarrow": 0.1, "NoseLong": 0.35, "NoseHump": 0.3, "ChinProminent": 0.15, "JawNarrow": 0.1, "CheekBones": 0.5,
       "CheeksHollow": 0.55, "EyesSmall": 0.1, "BrowsLow": 0.1, "LipsThin": 0.45, "EarsLarge": 0.15}
# his own body (Tools/Character/build_ashroad_body.py, run this tool on ashroad_body.blend) has one more morph: the
# portrait's face beyond the sliders
if "AshroadFace" in me.shape_keys.key_blocks and "--no-ashroad-face" not in sys.argv:
    ASH["AshroadFace"] = 1.0
MA = CO.copy()
for k, wgt in ASH.items():
    MA += wgt * DALL[k]
SKIN_POLYS = [list(p.vertices) for p in me.polygons if p.material_index == 0]
BVH_SKIN = BVHTree.FromPolygons([Vector(c) for c in MA], SKIN_POLYS)
HEADONLY = W[:, BI["head"]]


def kd_of(coords, mask):
    idx = np.nonzero(mask)[0]
    t = kdtree.KDTree(len(idx))
    for i in idx:
        t.insert(coords[i], int(i))
    t.balance()
    return t


KDA_SKIN = kd_of(MA, SKIN)
KDA_TRUNK = kd_of(MA, SKIN & (HEADW < 0.5) & (HANDW < 0.2))


def nearest_idx(tree, p):
    return tree.find(Vector(p))[1]


def ash_delta_sum(D):
    """Where Ashroad's morph weights move a point carrying the deltas D (dict morph -> n x 3)."""
    s = 0.0
    for k, wgt in ASH.items():
        if k in D:
            s = s + wgt * D[k]
    return s


# ------------------------------------------------------------------ landmarks of his face
EYEV = sorted(set(i for p in me.polygons if p.material_index == 1 for i in p.vertices))
EYE_Z = float(MA[EYEV, 2].mean())
EYE_X = float(np.abs(MA[EYEV, 0]).mean())
mid = SKIN & (np.abs(MA[:, 0]) < 0.012)
cand = np.nonzero(mid & (MA[:, 2] < EYE_Z - 0.01) & (MA[:, 2] > EYE_Z - 0.09))[0]
NOSE = MA[cand[np.argmin(MA[cand, 1])]]
NOSE_Z = float(NOSE[2])


def front_y(z, x=0.0, halfw=0.007):
    m = SKIN & (np.abs(MA[:, 0] - x) < halfw) & (np.abs(MA[:, 2] - z) < 0.004)
    return float(MA[m, 1].min()) if m.any() else 0.0


CHIN_Z = NOSE_Z - 0.03
z = NOSE_Z - 0.03
while z > NOSE_Z - 0.14:
    if front_y(z) > -0.105:
        break
    CHIN_Z = z
    z -= 0.002
NOSE_BASE = NOSE_Z - 0.012
MOUTH_Z = NOSE_BASE - (NOSE_BASE - CHIN_Z) / 3.0


def mouth_slit():
    """The mouth's slit on the midline: the deepest notch of the profile between the two lips (the third of the way
    from nose to chin was 6 mm under it on his own face, and the moustache left the upper lip bare)."""
    def fy(zq):
        m = SKIN & (np.abs(MA[:, 0]) < 0.004) & (np.abs(MA[:, 2] - zq) < 0.002)
        return float(MA[m, 1].min()) if m.any() else None
    zs = np.arange(NOSE_Z - 0.055, NOSE_Z - 0.012, 0.0005)
    pr = [fy(zq) for zq in zs]
    ok = np.array([v is not None for v in pr])
    zs, pr = zs[ok], np.array([v for v in pr if v is not None])
    if len(zs) < 10:
        return None
    hi = zs > NOSE_Z - 0.035
    up_i = int(np.argmin(np.where(hi, pr, 9.0)))
    lo_i = int(np.argmin(np.where(zs < NOSE_Z - 0.030, pr, 9.0)))
    a, b = min(lo_i, up_i), max(lo_i, up_i)
    if b - a < 2:
        return None
    return float(zs[a + int(np.argmax(pr[a:b + 1]))])


if "--old-mouth" not in sys.argv:
    _slit = mouth_slit()
    if _slit is not None:
        MOUTH_Z = _slit
MOUTH_Y = front_y(MOUTH_Z)
TOP_Z = float(MA[SKIN, 2].max())
HAT_Z = 1.716 * 0.997 - 0.0293            # the hat band on his head (FitHeadwear: drop 3.46 cm, scale 0.997)
HAT_TILT = math.radians(7.0)              # pushed back on his head: the brim's front clears the eyes
print("ASHROAD landmarks: eyes z %.3f x %.3f, nose tip %s, chin %.3f, mouth %.3f y %.3f, top %.3f, hat band %.3f"
      % (EYE_Z, EYE_X, np.round(NOSE, 3), CHIN_Z, MOUTH_Z, MOUTH_Y, TOP_Z, HAT_Z))
HEAD_C = np.array([0.0, (front_y(EYE_Z) + float(MA[SKIN & (np.abs(MA[:, 2] - EYE_Z) < 0.01), 1].max())) / 2, EYE_Z + 0.01])


def band_z(y):
    """Height of the hat band on his head at depth y (the tilted hat: higher over the brow, lower at the nape)."""
    return HAT_Z - math.tan(HAT_TILT) * (y - HEAD_C[1])


# ------------------------------------------------------------------ collision (Ashroad space)
class Surface(object):
    """A collision surface: closed (skin, pushes from anywhere inside) or open (cloth, pushes only over its faces)."""

    def __init__(self, co, faces, open_surface):
        self.bvh = BVHTree.FromPolygons([Vector(c) for c in co], faces)
        self.open = open_surface

    def push(self, p, clr, maxd=0.3):
        loc, nrm, fi, d = self.bvh.find_nearest(Vector(p), maxd)
        if loc is None:
            return p
        loc, nrm = np.array(loc), np.array(nrm)
        v = p - loc
        side = float(np.dot(v, nrm))
        if side >= clr:
            return p
        if self.open:
            if d > 1e-5 and abs(np.dot(v, nrm)) / d < 0.55:
                return p                       # beside the cloth's edge, not over it
            if side < -0.06:
                return p                       # well behind: under the cloth, not ours to move
        return loc + nrm * clr


SKIN_S = Surface(MA, SKIN_POLYS, False)
COWL_S = None
COWL_CO, COWL_F = None, None                               # the cloth the hair collides with (for the beard's collar)


def orient_out_base(co, faces):
    """Faces turned away from the base body (build_garments' push-out tree)."""
    if _bvh is None:
        push_out(np.zeros((1, 3)), 0.0)
    out = []
    for f in faces:
        c = co[f].mean(0)
        nrm = np.cross(co[f[1]] - co[f[0]], co[f[2]] - co[f[0]])
        loc, n2, fi, dist = _bvh.find_nearest(Vector(c))
        o = c - np.array(loc) if loc is not None else c - np.array([0, 0, c[2]])
        out.append(f if np.dot(nrm, o) >= 0 else f[::-1])
    return out


def push_surface(points, surf, clr):
    return np.array([surf.push(np.asarray(p, float), clr) for p in points])


def worn_garment(g, params):
    """A wardrobe garment (made again by build_garments.py's own builder) as Ashroad wears it: its morphs at his
    design's values and his body morphs, in Ashroad space, faces turned away from the body."""
    co, w, d, gm = g.arrays()
    total = np.zeros_like(co)
    for k, wgt in params.items():
        if k in gm:
            total += wgt * gm[k]
    for k in BODY_MORPHS:
        if k in ASH:
            total += ASH[k] * d[k]
    co = co + total
    return co, orient_out(co, [list(map(int, f)) for f in g.faces])


def orient_out(co, faces):
    out = []
    for f in faces:
        c = co[f].mean(0)
        nrm = np.cross(co[f[1]] - co[f[0]], co[f[2]] - co[f[0]])
        loc, n2, fi, dist = BVH_SKIN.find_nearest(Vector(c))
        o = c - np.array(loc) if loc is not None else c - np.array([0, 0, c[2]])
        out.append(f if np.dot(nrm, o) >= 0 else f[::-1])
    return out


ROBE_PARAMS = {"Length": 0.34, "SleeveWidth": 0.12, "SleeveLength": 0.62, "Fullness": 0.6, "Collar": 0.08}
_robe_g = robe_like("Robe", "Outer", 0.026, 1.0, (0.50, 0.05), (0.15, 0.9), (0.5, 1.15), (0.06, 0.30), collar_h=(0.008, 0.07))
_rco, _rf = worn_garment(_robe_g, ROBE_PARAMS)
ROBE_S = Surface(_rco, _rf, True)
_bco, _bw, _bd, _bgm = _robe_g.arrays()
_bco = _bco + sum(v * _bgm[k] for k, v in ROBE_PARAMS.items() if k in _bgm)
_robe_faces = orient_out_base(_bco, [list(map(int, f)) for f in _robe_g.faces])
ROBE_BASE = Surface(_bco, _robe_faces, True)
print("robe for collision:", len(_rco), "vertices, chest front y at z 1.35: %.3f" % float(_rco[(np.abs(_rco[:, 0]) < 0.03) & (np.abs(_rco[:, 2] - 1.35) < 0.02), 1].min()))


def face_clear(p, sx):
    """Keeps hair out of the face: in front of the temples and between brow and jaw, it goes to the face's side."""
    z0, z1 = CHIN_Z - 0.03, HAT_Z + 0.01
    if z0 < p[2] < z1 and p[1] < HEAD_C[1] - 0.025:
        half = 0.083 + 0.01 * smooth(EYE_Z, CHIN_Z, p[2])
        if abs(p[0]) < half:
            s = sx if abs(p[0]) < 0.01 else (1.0 if p[0] > 0 else -1.0)
            p = p.copy()
            p[0] = s * half
    return p


NEW_HAT = None          # the sheet outfit's hat (--sheet-outfit): hair stays under it
FOOT = None             # its crown's foot, by angle round the head (36 bins from the back, as fit_outfit counts)


def band_at(q):
    """Height below which hair shows (the hat band, or the sheet hat's crown foot at this angle)."""
    if FOOT is None:
        return band_z(q[1])
    a = math.atan2(q[0] - HEAD_C[0], -(q[1] - HEAD_C[1]))
    return float(FOOT[int((a + math.pi) / (2 * math.pi) * 36) % 36])


def brim_hold(q, r0, hold):
    """Beside his face and ears a lock hangs from the crown's foot: no further from his head's axis than its root plus
    hold[1] at the foot, the limit loosening by hold[2] per metre it falls below hold[0] under the foot (pressed between
    the top of his ear and the sheet hat's low, sloping brim, 60 locks ran out along the brim's underside to its edge,
    20-28 cm from his head: level strands beside his face from three-quarter and a tail behind the brim from the side)."""
    if FOOT is None or hold[1] <= 0 or q[1] > HEAD_C[1] + 0.04 or q[2] < CHIN_Z - 0.05:
        return q
    lim = r0 + hold[1] + hold[2] * max(0.0, band_at(q) - hold[0] - q[2])
    r = math.hypot(q[0] - HEAD_C[0], q[1] - HEAD_C[1])
    if r <= lim:
        return q
    q = q.copy()
    q[0] = HEAD_C[0] + (q[0] - HEAD_C[0]) * lim / r
    q[1] = HEAD_C[1] + (q[1] - HEAD_C[1]) * lim / r
    q = SKIN_S.push(q, 0.004)
    if COWL_S is not None:
        q = COWL_S.push(q, 0.006)
    return q


def collide(p, clr_skin, clr_cowl):
    p = SKIN_S.push(p, clr_skin)
    p = ROBE_S.push(p, clr_cowl * 0.8)
    if COWL_S is not None:
        p = COWL_S.push(p, clr_cowl)
    if NEW_HAT is not None:
        p = NEW_HAT.push(p, 0.006)
    return p


def raycast_front(x, z, surf_list):
    """Front-most y of the given surfaces at (x, z), looking along +Y from the front."""
    best = 0.2
    for s in surf_list:
        loc, nrm, fi, d = s.bvh.ray_cast(Vector((x, -0.6, z)), Vector((0, 1, 0)), 1.2)
        if loc is not None:
            best = min(best, loc[1])
    return best


def push_forward(p, clr):
    """Off the skin by moving straight forward (-y), not to the nearest skin: over the lips' slit the nearest skin is
    the lower lip's top or the slit's walls, and a push along their normals threw a hair's tip up or sideways."""
    p = np.array(p, float)
    for _ in range(6):
        loc, nrm, fi, d = SKIN_S.bvh.find_nearest(Vector(p), 0.3)
        if loc is None:
            return p
        side = float(np.dot(p - np.array(loc), np.array(nrm)))
        if side >= clr:
            return p
        p[1] -= (clr - side) + 0.0002
    return p


def smooth_clear(pts, rounds, clr, forward=False):
    """Smooth a short strand (its ends kept) and push it back off the skin, a few times: the push moves a point to the
    nearest skin, which across a crease flips side to side; each round's smoothing takes out what the push put in."""
    pts = np.array(pts, float)
    cl = np.broadcast_to(np.asarray(clr, float), (len(pts),))      # one clearance, or one per point
    for _ in range(rounds):
        q = pts.copy()
        q[1:-1] = 0.25 * pts[:-2] + 0.5 * pts[1:-1] + 0.25 * pts[2:]
        for k in range(1, len(q)):
            q[k] = push_forward(q[k], cl[k]) if forward else SKIN_S.push(q[k], cl[k])
        pts = q
    q = pts.copy()
    q[1:-1] = 0.25 * pts[:-2] + 0.5 * pts[1:-1] + 0.25 * pts[2:]
    for k in range(1, len(q)):
        loc, nrm, fi, d = SKIN_S.bvh.find_nearest(Vector(q[k]), 0.3)
        if loc is not None and float(np.dot(q[k] - np.array(loc), np.array(nrm))) < cl[k] * 0.5:
            q[k] = pts[k]                                  # the last smoothing only where it stays clear of the skin
    return q


def skin_front_y(x, z):
    """Front-most y of his skin at (x, z) (None off the face): a root further back than it is inside the mouth."""
    loc, nrm, fi, d = BVH_SKIN.ray_cast(Vector((x, -0.6, z)), Vector((0, 1, 0)), 1.2)
    return None if loc is None else float(loc[1])


# ------------------------------------------------------------------ meshes
class Part(object):
    """Vertices, faces with a material each, per-vertex UVs, weights, morph deltas and vertex colours."""

    def __init__(self, name, mats):
        self.name, self.mats = name, list(mats)
        self.V, self.UV, self.W, self.C = [], [], [], []
        self.D = {k: [] for k in ALLK}
        self.F, self.FM = [], []
        self.n = 0

    def add(self, co, uv, w, d=None, col=None):
        co = np.asarray(co, float).reshape(-1, 3)
        n = len(co)
        self.V.append(co)
        self.UV.append(np.asarray(uv, float).reshape(n, 2))
        self.W.append(np.asarray(w, float).reshape(n, NB))
        self.C.append(np.ones((n, 4)) if col is None else np.asarray(col, float).reshape(n, 4))
        for k in ALLK:
            self.D[k].append(np.zeros((n, 3)) if d is None or k not in d else np.asarray(d[k], float).reshape(n, 3))
        base = self.n
        self.n += n
        return np.arange(base, base + n)

    def face(self, f, mat):
        self.F.append([int(i) for i in f])
        self.FM.append(self.mats.index(mat))

    def write(self, ash_shaped):
        V = np.concatenate(self.V)
        UV = np.concatenate(self.UV)
        Wt = np.concatenate(self.W)
        Wt = Wt / np.maximum(Wt.sum(1, keepdims=True), 1e-9)
        Cc = np.concatenate(self.C)
        D = {k: np.concatenate(v) for k, v in self.D.items()}
        if ash_shaped:
            V = V - ash_delta_sum(D)          # made on his face: the base mesh is where his morphs start from
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata([tuple(v) for v in V], [], self.F)
        uvl = mesh.uv_layers.new(name="UVMap")
        for p in mesh.polygons:
            p.use_smooth = True
            p.material_index = self.FM[p.index]
            for l in p.loop_indices:
                vi = mesh.loops[l].vertex_index
                uvl.data[l].uv = (float(UV[vi, 0]), float(UV[vi, 1]))
        attr = mesh.color_attributes.new("Col", "BYTE_COLOR", "POINT")
        for i in range(len(V)):
            attr.data[i].color = tuple(float(x) for x in np.clip(Cc[i], 0, 1))
        for mn in self.mats:
            mesh.materials.append(bpy.data.materials.get(mn) or bpy.data.materials.new(mn))
        ob = bpy.data.objects.new(self.name, mesh)
        bpy.context.scene.collection.objects.link(ob)
        for bi, bn in enumerate(BONES):
            idx = np.nonzero(Wt[:, bi] > 1e-4)[0]
            if len(idx):
                vg = ob.vertex_groups.new(name=bn)
                for i in idx:
                    vg.add([int(i)], float(Wt[i, bi]), "REPLACE")
        ob.shape_key_add(name="Basis")
        names = []
        for k in ALLK:
            if np.abs(D[k]).max() < 1e-5:
                continue
            kb = ob.shape_key_add(name=k)
            kb.value = 0.0
            kb.data.foreach_set("co", (V + D[k]).astype(np.float32).ravel())
            names.append(k)
        ob.parent = ARM
        mod = ob.modifiers.new("Armature", "ARMATURE")
        mod.object = ARM
        print("PART", self.name, "vertices", len(V), "faces", len(self.F), "morphs", len(names))
        return ob


def bone_w(**kv):
    w = np.zeros(NB)
    for k, v in kv.items():
        w[BI[k]] = v
    return w


# ------------------------------------------------------------------ strand cards
CARD_COLS = 4
STRANDS = []          # every card's line, for strand hair (Tools/Character/groom_export.py)


LOCKS_DEBUG = []


def card(part, mat, pts, out, widths, kind, wts, dels, twist=0.0, strand_name=None):
    """One card along a strand: pts (n,3), out (n,3) the way the card faces, widths (n,), weights (n,NB), deltas.
    strand_name: the strand groom it goes to (groom_export.py), when not the part's own (the moustache: its own colour)."""
    n = len(pts)
    tan = np.gradient(pts, axis=0)
    tan /= np.maximum(np.linalg.norm(tan, axis=1, keepdims=True), 1e-9)
    side = np.cross(tan, out)
    side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-9)
    if twist:
        c, s = math.cos(twist), math.sin(twist)
        fwd = np.cross(side, tan)
        side = side * c + fwd * s
    STRANDS.append((strand_name or part.name, np.array(pts, float), np.array(side, float), np.array(widths, float), int(kind)))
    t = np.linspace(0.0, 1.0, n)
    u0 = (kind + 0.04) / CARD_COLS
    u1 = (kind + 0.96) / CARD_COLS
    co = np.concatenate([pts - side * widths[:, None] / 2, pts + side * widths[:, None] / 2])
    uv = np.concatenate([np.stack([np.full(n, u0), 1 - t], 1), np.stack([np.full(n, u1), 1 - t], 1)])
    w = np.concatenate([wts, wts])
    d = {k: np.concatenate([v, v]) for k, v in dels.items()}
    idx = part.add(co, uv, w, d)
    L, R = idx[:n], idx[n:]
    for i in range(n - 1):
        f = [L[i], R[i], R[i + 1], L[i + 1]]
        nrm = np.cross(co[n + i] - co[i], co[i + 1] - co[i])
        if np.dot(nrm, out[i]) < 0:
            f = f[::-1]
        part.face(f, mat)


def resample(pts, step):
    seg = np.linalg.norm(np.diff(pts, axis=0), axis=1)
    s = np.concatenate([[0], np.cumsum(seg)])
    m = max(3, int(round(s[-1] / step)) + 1)
    ss = np.linspace(0, s[-1], m)
    return np.stack([np.interp(ss, s, pts[:, k]) for k in range(3)], 1), s[-1]


def median_run(a, w):
    """Running median of the rows of a (n x 3) over a window of w, the first two rows kept."""
    h = w // 2
    out = a.copy()
    for k in range(2, len(a)):
        out[k] = np.median(a[max(2, k - h):k + h + 1], axis=0)
    return out


def drape_dir(pts):
    """Level directions out from the head's axis to push hair along: behind his neck mostly backwards (straight out
    from the axis, the locks beside his neck went out sideways over the collar and the mass spread to his shoulders;
    --hair-drape-side is the share of the sideways part kept there), beside it straight out (squeezed to backwards
    there, points beside his ears were pushed forwards and the locks fell over his shoulders)."""
    ax = np.array([HEAD_C[0], HEAD_C[1] + 0.02])
    d2 = pts[:, :2] - ax
    wb = np.clip(d2[:, 1] / 0.06, 0.0, 1.0)
    d2[:, 0] *= 1.0 - (1.0 - float(arg("--hair-drape-side", "0.3"))) * wb
    d2 = d2 / np.maximum(np.linalg.norm(d2, axis=1, keepdims=True), 1e-9)
    return np.concatenate([d2, np.zeros((len(pts), 1))], 1)


def push_out_point(q, clear):
    """One point moved straight out from the head's axis (mostly backwards, as drape_out) until clear(q) leaves it be:
    laid onto the nearest point of skin or cloth instead, points slid along the mantle collar's edge and gathered at
    its corners, and the locks ran level along the collar into one knot."""
    d = drape_dir(q[None, :])[0]
    t = 0.0
    for _ in range(4):
        q0 = q + d * t
        mv = clear(q0) - q0
        m = float(np.linalg.norm(mv))
        if m < 0.0005:
            break
        t += max(m, float(np.dot(mv, d)))
    return q + d * t


def drape_out(pts, wr, clear, sig):
    """Points moved straight out from the head's axis (level, away from it) by a smooth amount that clears skin and
    cloth: how far each point must go out is found point by point (clear(k, q) -> q laid off skin and cloth), then
    spread by a running maximum and evened with a Gaussian of sig points, so a lock passes over the mantle's collar
    in one curve. wr (0..1 per point) is how much of it to apply; the rest of the point is left where it was."""
    n_ = len(pts)
    dirs = drape_dir(pts)
    t = np.zeros(n_)
    for k in range(n_):
        if wr[k] <= 0:
            continue
        for _ in range(3):
            q0 = pts[k] + dirs[k] * t[k]
            mv = clear(k, q0) - q0
            m = float(np.linalg.norm(mv))
            if m < 0.0005:
                break
            t[k] += max(m, float(np.dot(mv, dirs[k])))
    if not t.any():
        return pts
    w = int(math.ceil(3 * sig))
    tm = np.array([t[max(0, k - w):k + w + 1].max() for k in range(n_)])
    g = np.exp(-0.5 * (np.arange(-w, w + 1) / sig) ** 2)
    g /= g.sum()
    ts = np.convolve(np.pad(tm, (w, w), mode="edge"), g, "valid")
    return pts + dirs * (ts * wr)[:, None]


def settle_in(pts, wr, clear, reach, sig):
    """The other way: points moved IN towards the head's axis as far as skin and cloth let them (up to reach), the
    lock's weight laying it on the mantle below the collar (falling straight from the collar's rim, the locks hung in
    the air a hand's breadth behind his back and read from the side as a fan). How far each point may go is found
    point by point, then a running minimum and a Gaussian of sig points keep the lock from dipping into the cloth."""
    n_ = len(pts)
    dirs = -drape_dir(pts)
    s_ = np.zeros(n_)

    def free(k, q):
        return float(np.linalg.norm(clear(k, q) - q)) < 0.001

    for k in range(n_):
        if wr[k] <= 0:
            continue
        if free(k, pts[k] + dirs[k] * reach):
            s_[k] = reach
            continue
        lo, hi = 0.0, reach
        for _ in range(6):
            mid = 0.5 * (lo + hi)
            if free(k, pts[k] + dirs[k] * mid):
                lo = mid
            else:
                hi = mid
        s_[k] = lo
    if not s_.any():
        return pts
    w = int(math.ceil(3 * sig))
    sm = np.array([s_[max(0, k - w):k + w + 1].min() for k in range(n_)])
    g = np.exp(-0.5 * (np.arange(-w, w + 1) / sig) ** 2)
    g /= g.sum()
    ss = np.minimum(np.convolve(np.pad(sm, (w, w), mode="edge"), g, "valid"), s_)
    return pts + dirs * (ss * wr)[:, None]


BACK_RIM_Z = None
RIM_X = RIM_Y = None
FRONT_DROPPED = [0]                    # locks left out: they ran out in front of his face
EMERGE_DROPPED = [0]                   # locks left out: they came out from under the hat far from his head
AIR_DROPPED = [0]                      # locks left out: they ran out sideways in the air above his chin
LAY_STATS = [0, 0]                     # back-lock points laid on the mantle, of them behind the cloth's nearest face


def cap_behind_rim(pts, wr, target, sig):
    """Between the hat's brim and the collar's rim no back lock stands further back than the rim's outer edge (at its
    x) plus target: drawn out by the drape over the rim, the outer locks stood 6-8 cm past it, beyond the brim's edge
    too, and read from the side as a ponytail; the sheet's hang under the brim. Pulled straight forward, the pull
    evened along the lock (a Gaussian of sig points)."""
    n_ = len(pts)
    d = np.zeros(n_)
    lim = np.interp(pts[:, 0], RIM_X, RIM_Y) + target
    ex = np.maximum(pts[:, 1] - lim, 0.0) * wr
    if not ex.any():
        return pts
    w = int(math.ceil(3 * sig))
    em = np.array([ex[max(0, k - w):k + w + 1].max() for k in range(n_)])
    g = np.exp(-0.5 * (np.arange(-w, w + 1) / sig) ** 2)
    g /= g.sum()
    es = np.maximum(np.convolve(np.pad(em, (w, w), mode="edge"), g, "valid"), ex)
    out = pts.copy()
    out[:, 1] -= es
    return out


def lay_on_mantle(pts, wr, target, sig, level_above=None):
    """Back locks laid ON the mantle below the collar's rim: each point's height off the cloth (along the cloth's
    normal) is cut to target by moving it level, in towards the head's axis (the lock stays in its own upright
    plane: moved along the cloth's normals the locks slid sideways into the mantle's centre-back groove and knotted
    at the V's point), the move evened along the lock (a Gaussian of sig points: the waves keep their shape).
    Laid off it by drape_out alone, the outer layers hung 6-7 cm behind his back and read from the side as a
    ponytail standing out behind his neck."""
    n_ = len(pts)
    dirs = drape_dir(pts)
    m = np.zeros(n_)
    for k in range(n_):
        if wr[k] <= 0:
            continue
        loc, nrm, fi, dist = COWL_S.bvh.find_nearest(Vector(pts[k]), 0.25)
        if loc is None:
            continue
        loc, nrm = np.array(loc), np.array(nrm)
        side = float(np.dot(pts[k] - loc, nrm))
        if side > target:
            m[k] = min((side - target) / max(float(np.dot(dirs[k], nrm)), 0.35), 0.08) * wr[k]
    if not m.any():
        return pts
    w = int(math.ceil(3 * sig))
    g = np.exp(-0.5 * (np.arange(-w, w + 1) / sig) ** 2)
    g /= g.sum()
    ms = np.convolve(np.pad(m, (w, w), mode="edge"), g, "valid")
    return pts - dirs * ms[:, None]


def relax(pts, it=2, k=0.35):
    p = pts.copy()
    for _ in range(it):
        p[1:-1] = p[1:-1] * (1 - k) + (p[:-2] + p[2:]) * (k / 2)
        p[-1] = p[-1] * (1 - k / 2) + p[-2] * (k / 2)
    return p


def sample_skin(test, count, gen=None):
    """Random points on the skin (Ashroad space) where test(centre, normal) holds: (points, normals, vertex ids).
    gen: a random generator of its own (the shared one by default)."""
    g = rng if gen is None else gen
    tris = []
    for f in SKIN_POLYS:
        for j in range(1, len(f) - 1):
            tris.append((f[0], f[j], f[j + 1]))
    tris = np.array(tris)
    a, b, c = MA[tris[:, 0]], MA[tris[:, 1]], MA[tris[:, 2]]
    cen = (a + b + c) / 3
    nrm = np.cross(b - a, c - a)
    area = np.linalg.norm(nrm, axis=1) / 2
    nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-12)
    keep = np.array([test(cen[i], nrm[i]) for i in range(len(tris))])
    ti = np.nonzero(keep)[0]
    pr = area[ti] / area[ti].sum()
    pick = g.choice(ti, size=count, p=pr)
    r1, r2 = g.random(count), g.random(count)
    sq = np.sqrt(r1)
    bary = np.stack([1 - sq, sq * (1 - r2), sq * r2], 1)
    pts = bary[:, :1] * a[pick] + bary[:, 1:2] * b[pick] + bary[:, 2:] * c[pick]
    vid = tris[pick, np.argmax(bary, 1)]
    return pts, nrm[pick], vid


def lock_phase(p, cell=0.025):
    """Neighbouring strands wave together: a phase from the root's cell."""
    q = np.floor(np.asarray(p) / cell).astype(int)
    h = (q[0] * 73856093) ^ (q[1] * 19349663) ^ (q[2] * 83492791)
    return (h % 1000) / 1000.0 * 2 * math.pi


def weights_hanging(p, root_vid, b):
    """Head at the root, the trunk's skin weights where the strand lies on the body (b 0..1)."""
    near = nearest_idx(KDA_TRUNK, p)
    w = bone_w(head=1.0) * (1 - b) + W[near] * b
    d = {k: DALL[k][root_vid] * (1 - b) + DALL[k][near] * b for k in ALLK}
    return w, d


# ------------------------------------------------------------------ cloak and cowl (base body space)
# The wardrobe's cloak is cut round the arms as they are in the bind pose (out at 35 degrees); hanging from the spine,
# its shoulders then stand out like boards once the arms drop in the idle and walk. Ashroad's cloak and cowl are cut
# round the body with the arms hanging (about 10 degrees out), and hang from spine and collarbones only.
ARM_DROP = math.radians(7.0)


def rot_between(a, b):
    a, b = unit(a), unit(b)
    v = np.cross(a, b)
    sn, c = float(np.linalg.norm(v)), float(np.dot(a, b))
    if sn < 1e-9:
        return np.eye(3)
    k = v / sn
    K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
    return np.eye(3) + K * sn + K @ K * (1 - c)


def pose_arms(co, w, drop=None):
    """co posed with both arms hanging (drop from the vertical), by the weights w (linear blend, arm bones only)."""
    drop = ARM_DROP if drop is None else drop
    out = np.array(co, float).copy()
    for sd, sx in (("l", 1.0), ("r", -1.0)):
        S, E = J["upperarm_" + sd], J["lowerarm_" + sd]
        cur = unit(E - S)
        want = unit(np.array([sx * math.sin(drop), cur[1], -math.cos(drop)]))
        R = rot_between(cur, want)
        ws = bsum(w, lambda n, sd=sd: is_arm(n) and n.endswith("_" + sd))
        out += ws[:, None] * (((co - S) @ R.T + S) - co)
    return out


IDLE = pose_arms(CO, W)
_skin_polys = [list(p.vertices) for p in me.polygons if p.material_index == 0]
IDLE_BVH = BVHTree.FromPolygons([Vector(c) for c in IDLE], _skin_polys)


_trunk_polys = [f for f in _skin_polys if ARMW[f].max() < 0.35]
IDLE_TRUNK_BVH = BVHTree.FromPolygons([Vector(c) for c in IDLE], _trunk_polys)


def push_idle(points, gap, bvh=None):
    """push_out against the body with its arms hanging (the cloth is cut for the idle, not the bind pose)."""
    bvh = IDLE_BVH if bvh is None else bvh
    out = np.array(points, float)
    for i, p in enumerate(out):
        loc, nrm, fi, dist = bvh.find_nearest(Vector(p))
        if loc is None:
            continue
        if np.dot(p - np.array(loc), np.array(nrm)) < gap:
            out[i] = np.array(loc) + np.array(nrm) * gap
    return out


_idle_cache = {}
_trunk_cache = {}


def trunk_radius_idle(z, a):
    """Radius of the trunk alone (no arms: they hang outside his cloak), legs below the hips taken as the hips."""
    key = round(max(z, 0.92), 2)
    if key not in _trunk_cache:
        m = SKIN & (np.abs(IDLE[:, 2] - key) < 0.012) & (HEADW < 0.5) & (ARMW < 0.35)
        pts = IDLE[m][:, :2]
        _trunk_cache[key] = hull2d(pts) if len(pts) >= 3 else None
    poly = _trunk_cache[key]
    if poly is None or len(poly) < 3:
        return 0.15
    return ray_radius(poly, CENTER, a)


def idle_radius(z, a):
    """Radius from the body's middle at height z, angle a (0 front, + left), of the body with its arms hanging."""
    key = round(z, 2)
    if key not in _idle_cache:
        m = SKIN & (np.abs(IDLE[:, 2] - key) < 0.012) & (HEADW < 0.5) & (HANDW < 0.5)
        pts = IDLE[m][:, :2]
        _idle_cache[key] = hull2d(pts) if len(pts) >= 3 else None
    poly = _idle_cache[key]
    if poly is None or len(poly) < 3:
        return 0.08
    return ray_radius(poly, CENTER, a)


def drape_weights(points):
    """Spine and collarbones by height, the legs' skirt weights below the hips: no arm bones."""
    w = np.zeros((len(points), NB))
    spine = [("spine_05", 1.42), ("spine_04", 1.22), ("spine_03", 1.13), ("spine_01", 1.0), ("pelvis", 0.9)]
    for i, p in enumerate(points):
        zz = p[2]
        side = smooth(-0.10, 0.10, p[0])
        if zz > 1.36:
            top = smooth(1.46, 1.53, zz)
            sh = smooth(0.06, 0.22, abs(p[0]))
            w[i, BI["neck_01"]] = 0.35 * top
            w[i, BI["spine_05"]] = (1 - top * 0.35) * (1 - 0.45 * sh)
            w[i, BI["clavicle_l"]] = (1 - top * 0.35) * 0.45 * sh * side
            w[i, BI["clavicle_r"]] = (1 - top * 0.35) * 0.45 * sh * (1 - side)
            continue
        tot = 0.0
        for n_, z0 in spine:
            k = max(0.0, 1 - abs(zz - z0) / 0.18)
            w[i, BI[n_]] += k
            tot += k
        if tot == 0:
            w[i] = weights_trunk_skirt(p, 0.22)
        else:
            w[i] /= tot
            low = smooth(0.95, 0.6, zz)
            w[i] = w[i] * (1 - low) + weights_trunk_skirt(p, 0.22) * low
        # behind the legs and below the knee the trailing calf carries the cloth up with it (else it passes through)
        behind = smooth(CENTER[1] - 0.02, CENTER[1] + 0.10, p[1])
        kc = 0.42 * smooth(0.72, 0.38, zz) * behind
        if kc > 0:
            sd = smooth(-0.12, 0.12, p[0])
            w[i] *= 1 - kc
            w[i, BI["calf_l"]] += kc * sd
            w[i, BI["calf_r"]] += kc * (1 - sd)
        if zz > 1.30:   # blend into the collarbone share above
            k = smooth(1.30, 1.36, zz)
            sh = smooth(0.06, 0.22, abs(p[0]))
            up = np.zeros(NB)
            up[BI["spine_05"]] = 1 - 0.45 * sh
            up[BI["clavicle_l"]] = 0.45 * sh * side
            up[BI["clavicle_r"]] = 0.45 * sh * (1 - side)
            w[i] = w[i] * (1 - k) + up * k
    return w


def smooth_ring(vals, k=2):
    """Even out a closed ring of radii (circular box filter, k each side)."""
    out = vals.copy()
    n = len(vals)
    for _ in range(2):
        acc = np.zeros(n)
        for d in range(-k, k + 1):
            acc += np.roll(out, d)
        out = acc / (2 * k + 1)
    return out


_robe_idle = {}


def robe_idle(trunk_only=False):
    """The robe with its sleeves hanging, as a collision surface (trunk_only: without the sleeves)."""
    if trunk_only not in _robe_idle:
        bw = _bw / np.maximum(_bw.sum(1, keepdims=True), 1e-9)
        pco = pose_arms(_bco, bw)
        faces = _robe_faces
        if trunk_only:
            aw = bsum(bw, is_arm)
            faces = [f for f in _robe_faces if aw[f].max() < 0.3]
        _robe_idle[trunk_only] = Surface(pco, faces, True)
    return _robe_idle[trunk_only]


def build_cloak():
    """His cloak: a sleeveless over-gown from the shoulders to mid-shin, the arms outside it (as on the sheet), open in
    front, close at the sides where the hands hang, full behind."""
    g = Garment("Cloak", "Cloak")
    rings, nu = 30, 72
    z_top, z_sh, hem = 1.505, 1.40, 0.24
    rngc = np.random.default_rng(23)
    ph = rngc.uniform(0, 2 * math.pi, 4)
    P = np.zeros((rings, nu, 3))
    for r in range(rings):
        t = r / (rings - 1)
        z = z_top + (z_sh - z_top) * (t / 0.16) if t < 0.16 else z_sh + (hem - z_sh) * ((t - 0.16) / 0.84)
        span = math.radians(152) - math.radians(14) * smooth(0.1, 0.55, t)
        aa = np.array([math.pi + (u * 2 - 1) * span for u in np.linspace(0, 1, nu)])
        aa = (aa + math.pi) % (2 * math.pi) - math.pi
        body = smooth_ring(np.array([trunk_radius_idle(z, x) for x in aa]), 2)
        back = smooth(0.35 * math.pi, 0.9 * math.pi, np.abs(aa))
        front = smooth(0.42 * math.pi, 0.2 * math.pi, np.abs(aa))
        flare = smooth(0.2, 1.0, t) ** 1.3 * (0.13 * back + 0.06 * front + 0.012)
        foldk = 0.35 + 0.65 * np.maximum(back, front)
        fold = (0.028 * smooth(0.25, 0.8, t) * (0.5 + 0.5 * np.sin(9 * aa + ph[0] + 0.6 * t)) + 0.010 * smooth(0.3, 1, t) * np.sin(17 * aa + ph[1])) * foldk
        rad = body + 0.030 + 0.012 * smooth(0.0, 0.2, t) + flare + fold
        P[r] = np.stack([CENTER[0] + np.sin(aa) * rad, CENTER[1] - np.cos(aa) * rad, np.full(nu, z)], 1)
    flat = P.reshape(-1, 3)
    flat = push_idle(flat, 0.03, IDLE_TRUNK_BVH)
    flat = push_surface(flat, robe_idle(True), 0.018)
    near, dd = morph_of_nearest(flat, KD_TRUNK)
    w = drape_weights(flat)
    idx = g.add(flat, w, dd, "trunk")
    grid = [list(idx[r * nu:(r + 1) * nu]) for r in range(rings)]
    g.faces += grid_faces(rings, nu, grid, False)
    g.tags["hem"] |= set(int(i) for i in grid[-1])
    g.tags["collar"] |= set(int(i) for i in grid[0])
    g.tags["front"] |= set(int(grid[r][0]) for r in range(rings)) | set(int(grid[r][-1]) for r in range(rings))
    return g


def build_cowl():
    """The lowered hood bunched round the neck, over the shoulders to the upper arm, open in front, pointed behind."""
    g = Garment("Cowl", "Neck")
    rings, nu = 46, 72
    rngc = np.random.default_rng(11)
    ph = rngc.uniform(0, 2 * math.pi, 6)

    def edge(v):
        return 0.05 + 0.20 * smooth(0.05, 0.6, v)          # half-gap at the front (rad): the drapes nearly meet

    def z_top(a):
        return 1.462 + 0.078 * smooth(0.08 * math.pi, 0.55 * math.pi, abs(a))    # low on the chest in front, up the nape behind

    def z_hem(a):
        aa = abs(a)
        side = math.exp(-((aa - 0.5 * math.pi) / 0.32) ** 2)                 # over the upper arm
        z = 1.235 + 0.055 * side                                           # chest 1.235, mid upper arm 1.29
        z -= 0.20 * smooth(0.66 * math.pi, math.pi, aa) ** 1.6             # the hood's point down the back
        z += 0.012 * math.sin(7 * a + 0.8) + 0.008 * math.sin(13 * a + 2.1)
        return z

    P = np.zeros((rings, nu, 3))
    for r in range(rings):
        v = r / (rings - 1)
        e = edge(v)
        aa = np.array([e + (2 * math.pi - 2 * e) * u for u in np.linspace(0, 1, nu)])
        aa = (aa + math.pi) % (2 * math.pi) - math.pi
        zt = np.array([z_top(x) for x in aa])
        zh = np.array([z_hem(x) for x in aa])
        f = v ** 1.35
        zz = zt + (zh - zt) * f
        body = np.array([idle_radius(max(z_, 0.9), x) for z_, x in zip(zz, aa)])
        # the neck: from the neck's own radius up top to the shoulders' below, no step
        body = smooth_ring(body, 3)
        clr = 0.040 + 0.018 * smooth(0.05, 0.5, v)
        frontk = 0.35 + 0.65 * smooth(0.12 * math.pi, 0.5 * math.pi, np.abs(aa))
        roll = 0.05 * (1 - smooth(0.0, 0.16, v)) * (0.8 + 0.2 * np.sin(5 * aa + ph[0])) * frontk
        amp = (0.008 + 0.022 * smooth(0.08, 1.0, v)) * (0.7 + 0.3 * np.sin(3 * aa + ph[4]))
        folds = amp * (0.5 + 0.5 * np.sin(11 * aa + ph[1] + 3.0 * v * np.sign(aa)))
        folds += 0.5 * amp * (0.5 + 0.5 * np.sin(19 * aa + ph[2] - 2.5 * v))
        bunch = 0.012 * (1 - smooth(0.0, 0.25, v)) * math.sin(40 * v + ph[3]) * (0.5 + 0.5 * np.sin(3 * aa))
        rad = body + clr + roll + folds + bunch
        P[r] = np.stack([CENTER[0] + np.sin(aa) * rad, CENTER[1] - np.cos(aa) * rad, zz], 1)
    flat = P.reshape(-1, 3)
    flat = push_idle(flat, 0.05)
    flat = push_surface(flat, robe_idle(), 0.03)
    if CLOAK_BASE is not None:
        flat = push_surface(flat, CLOAK_BASE, 0.018)
    near, dd = morph_of_nearest(flat, KD_TRUNK)
    w = drape_weights(flat)
    idx = g.add(flat, w, dd, "trunk")
    gidx = [list(idx[r * nu:(r + 1) * nu]) for r in range(rings)]
    g.faces += grid_faces(rings, nu, gidx, False)
    g.tags["hem"] |= set(int(i) for i in gidx[-1])
    g.tags["collar"] |= set(int(i) for i in gidx[0])
    g.tags["front"] |= set(int(gidx[r][0]) for r in range(rings)) | set(int(gidx[r][-1]) for r in range(rings))
    return g, dd


def cowl_in_ash(g, dd):
    co, w, d, gm = g.arrays()
    for k in BODY_MORPHS:
        if k in ASH:
            co = co + ASH[k] * d[k]
    return co, orient_out(co, [list(map(int, f)) for f in g.faces])


# ------------------------------------------------------------------ hair
def build_hair():
    part = Part("SKM_Ashroad_Hair", ["M_Hair"])

    NAPE = "--hair-high-nape" not in sys.argv

    def region(c, n):
        d = c - HEAD_C
        az = abs(math.degrees(math.atan2(d[0], -d[1])))
        # behind, the hairline runs down onto the neck (rooted only on the skull, the strands left his nape bare
        # between the hat's back and the hanging mass)
        if HEADONLY[nearest_idx(KDA_SKIN, c)] < (np.interp(az, [0, 120, 150, 180], [0.6, 0.6, 0.35, 0.3]) if NAPE else 0.6):
            return False
        el = math.degrees(math.asin(np.clip(d[2] / max(np.linalg.norm(d), 1e-9), -1, 1)))
        el_min = np.interp(az, [0, 40, 62, 85, 110, 140, 180], [34, 26, 14, 18, -8, -22, -30] if not NAPE else [34, 26, 14, 18, -8, -32, -46])
        if el < el_min:
            return False
        if abs(c[0]) > 0.079 and c[2] < EYE_Z + 0.05 and abs(c[1] - HEAD_C[1] - 0.03) < 0.045:
            return False                                   # the ear
        return True

    N = int(arg("--hair", "860"))
    roots, normals, vids = sample_skin(region, N)
    # the sheet's hair behind: from under the back brim a mass about a head and a half wide, narrowing to a point of
    # ringlets between the shoulder blades (from 0.55 m strands combed straight down it hung to mid-back as a curtain
    # wider than his shoulders' tops). Back strands stop on a V (lowest in the middle) and gather in as they fall
    # (--hair-old-back for the old)
    VBACK = "--hair-old-back" not in sys.argv
    V_LOW = EYE_Z - float(arg("--hair-v-low", "0.29"))          # the point's tip, below the eyes
    V_RISE = float(arg("--hair-v-rise", "0.09"))                # how much higher the mass ends 12 cm to each side
    step = 0.013
    made = 0
    for i in range(N):
        p0, n0, vid = roots[i], normals[i], vids[i]
        d = p0 - HEAD_C
        az = math.degrees(math.atan2(d[0], -d[1]))
        side_sign = 1.0 if p0[0] >= 0 else -1.0
        front_group = abs(az) < 72 and rng.random() < 0.35      # some front locks fall onto the chest
        if VBACK and not front_group:
            # and most of those rooted behind the ears, inside the mantle's collar (down his back they rode out over the
            # collar's rim and hung over his shoulders, or ran level across his back to the middle; in the sheet the
            # hair beside his neck falls in front of his shoulders): --hair-side-front <up to degrees>,<share>
            _sf = [float(x) for x in arg("--hair-side-front", "125,0.7").split(",")]
            if 72 <= abs(az) < _sf[0] and (i * 0.7548776662) % 1.0 < _sf[1]:
                front_group = True
        layer = rng.random() ** 0.75
        L = (np.interp(abs(az), [0, 60, 100, 180], [0.40, 0.44, 0.50, 0.55]) + rng.normal(0, 0.035)) * (0.92 + 0.12 * layer)
        r = rng.random()
        dense = 0.85 - 0.55 * layer                    # the outer layer is wisps and strays
        kind = (1 if r < dense * 0.6 else 0) if r < dense else (2 if r < dense + (1 - dense) * 0.75 else 3)
        if VBACK and kind == 3 and rng.random() < 0.6:
            kind = 2                                   # fewer strays: from behind they stood off the mass as flyaways
        _zn = rng.normal(0, 0.015)
        z_stop = V_LOW + V_RISE * (abs(p0[0]) / 0.12) ** 1.6 + _zn
        width = {0: rng.uniform(0.028, 0.042), 1: rng.uniform(0.028, 0.044), 2: rng.uniform(0.016, 0.026), 3: rng.uniform(0.012, 0.018)}[kind]
        crown = np.array([0.0, HEAD_C[1] + 0.02, TOP_Z + 0.01])
        away = p0 - crown
        away[2] = 0
        # combed outward from the crown, then falling (at 0.6 out, with little gravity on the first 10 cm, the side
        # locks shot out sideways under the brim and fell from there: wings over his shoulders)
        comb = unit(away) * float(arg("--hair-comb-out", "0.3")) + np.array([0, 0, -1.0])
        if abs(az) < 70:      # the front: parted and swept back over the temples, never down over the face
            comb = np.array([side_sign * 1.0, 0.9 * smooth(70, 20, abs(az)), -0.35])
        comb = comb - n0 * np.dot(comb, n0)
        dirn = unit(n0 * 0.25 + unit(comb))
        pts = [p0 + n0 * 0.002]
        trav = 0.0
        _r0 = math.hypot(p0[0] - HEAD_C[0], p0[1] - HEAD_C[1])
        _bh = [float(x) for x in arg("--hair-brim-hold", "0.03,0.04,1.0").split(",")]       # see brim_hold
        while trav < L:
            q0 = pts[-1]
            g_ = (0.3 + 0.7 * smooth(0.0, 0.10, trav)) if "--hair-two-locks" in sys.argv else (0.55 + 0.45 * smooth(0.0, 0.08, trav))
            steer = np.zeros(3)
            if q0[2] < EYE_Z - 0.01:
                # drawn in from just below the brim (from 10 cm below the eyes the side locks had already slid out
                # over the hood fold: wings over his shoulders; the sheet's hang inside the hood)
                hug = smooth(EYE_Z - float(arg("--hair-hug-from", "0.02" if VBACK else "0.03")), EYE_Z - float(arg("--hair-hug-to", "0.12" if VBACK else "0.18")), q0[2])
                if front_group:
                    # forward and out only once below the brim (--hair-front-steer a,b: none above a below the eyes, full
                    # from b; steered from just under the eyes, the locks ran out along the underside of the sheet hat's
                    # sloping brim to its edge and stood out level beside his face, 20 cm out at cheek height)
                    _fsa, _fsb = [float(x) for x in arg("--hair-front-steer", "0.01,0.011").split(",")]
                    _fs = smooth(EYE_Z - _fsa, EYE_Z - _fsb, q0[2])
                    steer = np.array([side_sign * (0.25 * _fs - 0.45 * hug), -0.45 * _fs, 0.0])
                else:
                    # down his back in one mass, not fanned over the shoulders
                    if "--hair-two-locks" in sys.argv:
                        tx = side_sign * (0.035 + 0.06 * layer + 0.03 * abs(math.sin(math.radians(az))))
                    else:
                        # each strand aims at where its root sits across his back (all aimed off the middle, the
                        # mass parted into two locks and his neck showed between them; the sheet's is one mass)
                        # (0.75 of the root's x fanned it across both shoulders; the sheet's mass is about a head wide)
                        tx = float(arg("--hair-gather", "0.5")) * p0[0] + side_sign * (0.01 + 0.04 * layer) * abs(math.sin(math.radians(az)))
                        if VBACK:      # narrowing as it falls, to the V's point
                            # (drawn in to 0.35 of the root's x at the point, the locks crossed each other to make the V, a tangle from
                            # behind; the sheet's hang nearly straight and the V comes from their lengths)
                            _vn = [float(x) for x in arg("--hair-v-narrow", "0.7,0.9").split(",")]
                            tx *= float(np.interp(q0[2], [V_LOW - 0.02, EYE_Z - 0.15, EYE_Z - 0.03], [_vn[0], _vn[1], 1.0]))
                    steer = np.array([0.05 * side_sign * (1 - hug) + (tx - q0[0]) * (10.0 if VBACK else 6.0) * hug, 0.60, 0.0])
                    if VBACK and "--hair-steer-free" not in sys.argv:
                        # never more than about 30 degrees off the fall (pulled in at full strength once below the hug's
                        # end, the locks rooted behind the ears ran level across his back at the collar's height, a band
                        # of hair crossing the mass; the sheet's fall nearly straight)
                        _cap = float(arg("--hair-steer-cap", "1.2"))
                        steer[0] = max(-_cap, min(_cap, steer[0]))
            dirn = unit(dirn * 0.72 + np.array([0, 0, -1.0]) * g_ * 0.45 + steer * 0.22)
            q = q0 + dirn * step
            hz = band_at(q)
            under_hat = smooth(hz - 0.035, hz + 0.005, q[2])
            off = (0.003 + 0.012 * layer) * under_hat + (0.006 + 0.034 * layer * smooth(hz, hz - 0.12, q[2])) * (1 - under_hat)
            if VBACK and not front_group and q[2] < EYE_Z - 0.04 and "--hair-back-snap" not in sys.argv:
                q = push_out_point(q, lambda qq, off=off, layer=layer, side_sign=side_sign:
                                   collide(face_clear(qq, side_sign), off, 0.008 + 0.022 * layer))
            else:
                q = collide(face_clear(q, side_sign), off, 0.008 + 0.022 * layer)
            q = brim_hold(q, _r0, _bh)
            dirn = unit(q - q0) if np.linalg.norm(q - q0) > 1e-6 else dirn
            pts.append(q)
            trav += step
            if VBACK and not front_group and q[1] > HEAD_C[1] + 0.04 and q[2] < z_stop and trav > 0.12:
                break                                  # down his back: ends on the V
            if VBACK and not front_group and "--hair-v-by-root" not in sys.argv and trav > 0.12 and abs(q[0]) > abs(p0[0]) and \
                    q[2] < V_LOW + V_RISE * (abs(q[0]) / 0.12) ** 1.6 + _zn:
                # the V by where the lock IS, not only where it grew: locks from the temples swept back round the head and
                # pushed out over the collar's rim hung down outside it, over his shoulders (the sheet's side views show
                # hair only under the brim and inside the cowl)
                break
        pts = np.array(pts)
        if VBACK and not front_group:
            # gathered in to the V behind his neck: as they fall over the mantle's collar the strands were pushed out
            # sideways (at 15 cm below the brim the mass was 36 cm wide; the sheet's about 22, narrowing to its point)
            # (--hair-squeeze: the factor at 18 / 11 / 3 cm below the eyes and at the point; with 0.55 / 0.72 / 1.0 the mass
            # hugged the skull, 16 cm wide under the brim where the sheet's is about 27: --hair-puff stands the upper
            # back hair off the skull sideways, full from 6 to 10 cm below the eyes, gone by 20)
            _sq = [float(x) for x in arg("--hair-squeeze", "0.68,0.86,1.0,0.7").split(",")]
            _puff = float(arg("--hair-puff", "0.035"))
            for k in range(1, len(pts)):
                q = pts[k]
                f_ = float(np.interp(q[2], [V_LOW, EYE_Z - 0.18, EYE_Z - 0.11, EYE_Z - 0.03], [_sq[3], _sq[0], _sq[1], _sq[2]]))
                wy = smooth(HEAD_C[1] - 0.01, HEAD_C[1] + 0.06, q[1])
                pf = _puff * smooth(EYE_Z - 0.01, EYE_Z - 0.06, q[2]) * (1.0 - smooth(EYE_Z - 0.10, EYE_Z - 0.20, q[2])) * \
                    min(abs(q[0] - HEAD_C[0]) / 0.07, 1.0) * wy
                if wy <= 0 or (f_ >= 1.0 and pf <= 0):
                    continue
                q = q.copy()
                q[0] = HEAD_C[0] + (q[0] - HEAD_C[0]) * (1.0 - (1.0 - f_) * wy) + math.copysign(pf, q[0] - HEAD_C[0])
                hz = band_at(q)
                under_hat = smooth(hz - 0.035, hz + 0.005, q[2])
                off = (0.003 + 0.012 * layer) * under_hat + (0.006 + 0.034 * layer * smooth(hz, hz - 0.12, q[2])) * (1 - under_hat)
                pts[k] = collide(face_clear(q, side_sign), off, 0.008 + 0.022 * layer)
        pts = relax(pts, 3)
        if VBACK and not front_group and "--hair-back-crumple" not in sys.argv:
            # below the brim the lock's path is evened out (grown step by step and pushed off the mantle's collar at
            # every step, the locks down his back crumpled into a tangle at the collar and read as fleece; the sheet's
            # hang as clean ropes), then laid off the skin and cloth again
            _sm = relax(pts, int(arg("--hair-back-relax", "40")))
            _wr = smooth(EYE_Z - 0.06, EYE_Z - 0.16, pts[:, 2])
            pts = pts + (_sm - pts) * _wr[:, None]
            def _clear1(k, q, layer=layer, side_sign=side_sign):
                hz = band_at(q)
                under_hat = smooth(hz - 0.035, hz + 0.005, q[2])
                off = (0.003 + 0.012 * layer) * under_hat + (0.006 + 0.034 * layer * smooth(hz, hz - 0.12, q[2])) * (1 - under_hat)
                return collide(face_clear(q, side_sign), off, 0.008 + 0.022 * layer)
            if "--hair-back-snap" in sys.argv:
                # (the old way: each point laid off the collar on its own, its push the median of its neighbours'; points
                # snapped to the collar's edge one by one bunched there, and with the waves on top 328 of 440 back locks
                # tied a small loop at the collar's height, 1.46-1.50 m: a tangled band across his back)
                _pre2 = pts.copy()
                for k in range(1, len(pts)):
                    if _wr[k] <= 0:
                        continue
                    pts[k] = _clear1(k, pts[k])
                if "--hair-back-jumps" not in sys.argv:
                    pts = _pre2 + median_run(pts - _pre2, int(arg("--hair-push-run", "9")))
            else:
                pts = drape_out(pts, _wr, _clear1, float(arg("--hair-drape-sig", "0.025")) / step)
                if "--hair-settle" in sys.argv:
                    # below the collar's rim the lock lies on the mantle (--hair-settle <reach m>)
                    _ws = smooth(EYE_Z - float(arg("--hair-settle-from", "0.14")), EYE_Z - float(arg("--hair-settle-to", "0.22")), pts[:, 2])
                    pts = settle_in(pts, _ws, _clear1, float(arg("--hair-settle", "0.06")), float(arg("--hair-settle-sig", "0.02")) / step)
        pts, length = resample(pts, step)
        # the sheet's waves are about 3.5 cm long: the strand is sampled finer before they go in (--hair-wave-step)
        if VBACK and "--hair-old-waves" not in sys.argv:
            pts, length = resample(pts, float(arg("--hair-wave-step", "0.0045")))
        n = len(pts)
        s = np.linspace(0, length, n)
        # waves: locks wave together
        # down his back each lock in its own step (in step with its neighbours the locks made a corrugated sheet that
        # read as fleece from behind; the sheet's locks are separate ropes); --hair-back-coherent for the old
        if VBACK and not front_group and "--hair-back-own-phase" not in sys.argv and "--hair-back-coherent" not in sys.argv:
            # locks in step with the others rooted in the same 3 cm cell (a clump), out of step with the next clump (each
            # lock in its own step, the overlapping waves crossed into a net from behind: --hair-back-own-phase)
            phi = lock_phase(p0, float(arg("--hair-back-phase-cell", "0.03"))) + rng.normal(0, 0.25)
        elif VBACK and not front_group and "--hair-back-coherent" not in sys.argv:
            phi = rng.uniform(0.0, 2 * math.pi)
        else:
            phi = lock_phase(p0) + rng.normal(0, 0.35)
        if "--hair-straight" in sys.argv:
            lam = rng.uniform(0.11, 0.16)
            amp = rng.uniform(0.004, 0.009) * smooth(0.06, 0.22, s)
        else:
            # the sheet's hair is wavy, the waves growing towards the ends, which curl (nearly straight before)
            if VBACK and "--hair-old-waves" not in sys.argv:
                # the sheet's locks: crisp S-waves about 3.5 cm long and under a centimetre deep, deeper at the ends.
                # Wavelength and depth are the LOCK's (from its root cell), the phase runs along the strand from its
                # root: strands of one lock with their own wavelengths drifted out of step and the hair read as frizz
                _lh = lock_phase(p0) / (2 * math.pi)
                lam0 = float(arg("--hair-lam", "0.062")) * (1.0 + 0.30 * ((_lh * 7.77) % 1.0)) * rng.uniform(0.98, 1.02)
                amp0 = float(arg("--hair-amp", "0.0042")) * (1.0 + 0.45 * ((_lh * 3.33) % 1.0))
                e_ = smooth(length - 0.16, length - 0.02, s)
                lam = lam0 * (1.0 - 0.2 * smooth(0.10, 0.30, s))
                # (3.2 cm waves read as tight corkscrew curls in the close view from behind; seen from behind, below the
                # collar the sheet's locks wave about every 4.3 cm in height, 0.6-0.7 cm to each side, and curl only a little
                # more at the ends; 5.5 cm and 6.5 mm gave 3.8 cm and 1 cm there, springs: --hair-lam, --hair-amp, --hair-end-curl)
                amp = amp0 * smooth(0.03, 0.10, s) * (1.0 + float(arg("--hair-end-curl", "0.3")) * e_)
                _ph = 2 * math.pi * np.concatenate([[0.0], np.cumsum(np.diff(s) / lam[1:])])
            elif VBACK:
                # by the strand's own end (cut on the V, the old absolute ranges left the shorter ones straight); deeper
                # and tighter: the sheet's locks are S-waves a lock's width deep, ending in ringlets
                e_ = smooth(length - 0.22, length - 0.02, s)
                lam = rng.uniform(0.055, 0.075) * (1.0 - 0.3 * e_)
                amp = rng.uniform(0.010, 0.016) * smooth(0.04, 0.14, s) * (1.0 + 0.7 * e_)
            else:
                lam = rng.uniform(0.065, 0.095) * (1.0 - 0.25 * smooth(0.25, 0.5, s))
                amp = rng.uniform(0.008, 0.014) * smooth(0.05, 0.20, s) * (1.0 + 0.6 * smooth(0.28, 0.48, s))
        tan = np.gradient(pts, axis=0)
        tan /= np.maximum(np.linalg.norm(tan, axis=1, keepdims=True), 1e-9)
        out = np.zeros_like(pts)
        for k in range(n):
            ax = np.array([0.0, HEAD_C[1] + 0.02, pts[k, 2]]) if pts[k, 2] < EYE_Z else HEAD_C
            out[k] = unit(pts[k] - ax)
        side = np.cross(tan, out)
        side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-9)
        if VBACK and not front_group and "--hair-old-side" not in sys.argv:
            # down his back: the wave's sideways direction is level and round the head, made square to the lock (as
            # tan x out it flipped wherever the lock ran out over the mantle's collar, tan along out, and the waves tied a
            # loop there in 328 of 440 back locks)
            _sh = np.stack([out[:, 1], -out[:, 0], np.zeros(n)], 1)      # (the same way round as tan x out)
            _sh /= np.maximum(np.linalg.norm(_sh, axis=1, keepdims=True), 1e-9)
            _sh = _sh - tan * np.sum(_sh * tan, axis=1, keepdims=True)
            side = _sh / np.maximum(np.linalg.norm(_sh, axis=1, keepdims=True), 1e-9)
            out = np.cross(side, tan)
            out /= np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)
        _arg = (_ph if (VBACK and "--hair-old-waves" not in sys.argv and "--hair-straight" not in sys.argv) else 2 * math.pi * s / lam) + phi
        pts = pts + side * (amp * np.sin(_arg))[:, None] + out * (float(arg("--hair-wave-depth", "0.15")) * amp * np.cos(_arg))[:, None]
        _pre = pts.copy()
        _drape = VBACK and not front_group and "--hair-back-snap" not in sys.argv and "--hair-back-crumple" not in sys.argv

        def _clear2(k, q, layer=layer, side_sign=side_sign):
            hz = band_at(q)
            under_hat = smooth(hz - 0.035, hz + 0.005, q[2])
            off = (0.003 + 0.012 * layer) * under_hat + (0.005 + 0.03 * layer * smooth(hz, hz - 0.12, q[2])) * (1 - under_hat)
            return collide(face_clear(q, side_sign), off, 0.006 + 0.02 * layer)
        if _drape:
            # down his back the waved lock is laid off skin and cloth as a whole (see drape_out); from the brim to just
            # under the eyes, where it hugs the skull, point by point as before
            _wr2 = smooth(EYE_Z - 0.02, EYE_Z - 0.08, pts[:, 2])
            _wr2[:2] = 0.0
            _pre_u = pts.copy()
            for k in range(2, n):
                if _wr2[k] < 1.0:
                    q = _clear2(k, pts[k])
                    pts[k] = pts[k] + (q - pts[k]) * (1.0 - _wr2[k])
            if "--hair-back-jumps" not in sys.argv:
                # (single points there thrown 2-6 cm over the brim's edge drew straight hairs across the mass)
                pts = _pre_u + median_run(pts - _pre_u, int(arg("--hair-push-run", "9")))
            pts = drape_out(pts, _wr2, _clear2, float(arg("--hair-drape-sig", "0.025")) / float(arg("--hair-wave-step", "0.0045")))
            if BACK_RIM_Z is not None and "--hair-float" not in sys.argv:
                # below the collar's rim, onto the mantle (--hair-lay <m off the cloth for the inner layer>,
                # --hair-lay-layer <more for the outer>, --hair-lay-ramp <m below the rim to full>; --hair-float: off)
                _rz = BACK_RIM_Z - float(arg("--hair-lay-below", "0.005"))
                # (from --hair-lay-up above the rim: the drape carried the locks 5-8 cm out past the rim's edge and the lay
                # then folded them back in under it, a bulge across his back at the collar)
                _wl = smooth(_rz + float(arg("--hair-lay-up", "0.035")), _rz - float(arg("--hair-lay-ramp", "0.025")), pts[:, 2]) * \
                    (pts[:, 1] > HEAD_C[1]).astype(float)
                _tg = float(arg("--hair-lay", "0.008")) + float(arg("--hair-lay-layer", "0.014")) * layer
                if RIM_Y is not None and "--hair-no-rim-cap" not in sys.argv:
                    # (--hair-rim-cap-up: how far above the rim; --hair-no-rim-cap: off)
                    _wc = smooth(_rz + float(arg("--hair-rim-cap-up", "0.12")), _rz + 0.08, pts[:, 2]) * \
                        smooth(_rz - 0.005, _rz + 0.01, pts[:, 2]) * (pts[:, 1] > HEAD_C[1]).astype(float)
                    pts = cap_behind_rim(pts, _wc, _tg + 0.006, float(arg("--hair-lay-sig", "0.012")) / float(arg("--hair-wave-step", "0.0045")))
                _dbg = os.environ.get("HAIR_LAY_DEBUG") and rng.random() < 0.03
                if _dbg:
                    def _sides(pp):
                        r_ = []
                        for k in range(0, n, 6):
                            if _wl[k] >= 1:
                                loc, nrm, fi, dist = COWL_S.bvh.find_nearest(Vector(pp[k]), 0.25)
                                r_.append(round(float(np.dot(pp[k] - np.array(loc), np.array(nrm))), 3) if loc is not None else None)
                        return r_
                    _b4 = _sides(pts)
                for _ in range(int(arg("--hair-lay-passes", "2"))):
                    pts = lay_on_mantle(pts, _wl, _tg, float(arg("--hair-lay-sig", "0.012")) / float(arg("--hair-wave-step", "0.0045")))
                if _dbg:
                    print("LAYDBG target %.3f before %s after %s" % (_tg, _b4, _sides(pts)))
                # (skin only: pushed off the cloth again, points tucked in under the collar's slightly overhanging rim
                # were thrown up over its top, a small up-going kink in 14 of 361 back locks)
                # points the lay took through the cloth (6 % of them) come back out level, as the drape moves them
                pts = drape_out(pts, _wl, lambda k_, q_: COWL_S.push(q_, 0.003),
                                float(arg("--hair-lay-out-sig", "0.008")) / float(arg("--hair-wave-step", "0.0045")))
                for k in range(2, n):
                    if _wl[k] > 0:
                        pts[k] = SKIN_S.push(pts[k], 0.004)
                        loc, nrm, fi, dist = COWL_S.bvh.find_nearest(Vector(pts[k]), 0.05)
                        LAY_STATS[0] += 1
                        if loc is not None and float(np.dot(pts[k] - np.array(loc), np.array(nrm))) < 0.0:
                            LAY_STATS[1] += 1
                if _dbg:
                    print("LAYDBG pushed %s" % (_sides(pts),))
        else:
            for k in range(2, n):
                pts[k] = _clear2(k, pts[k])
        if VBACK and not front_group and not _drape and "--hair-back-jumps" not in sys.argv:
            # the push off skin and cloth follows the lock: a point pushed out alone (to the far side of the brim or the
            # collar) jumped 4-10 cm off its neighbours and drew long straight hairs across the mass; its push is the
            # median of its neighbours' (a lock pushed out along a stretch keeps that push)
            pts = _pre + median_run(pts - _pre, int(arg("--hair-push-run", "9")))
        # (the shaping after the growth above moved the side locks out along the brim again: held once more)
        for k in range(1, len(pts)):
            pts[k] = brim_hold(pts[k], _r0, _bh)
        widths = width * (0.55 + 0.45 * smooth(0.0, 0.12, s))
        # under the hat nothing shows: the card starts where the strand comes out below the band
        below = np.array([q[2] < band_at(q) - 0.006 for q in pts])
        if below.sum() < 4:
            continue
        k0 = int(np.argmax(below))
        if k0 > 0:
            pts, widths, s = pts[k0 - 1:], np.maximum(widths[k0 - 1:], width * 0.9), s[k0 - 1:]
            n = len(pts)
            out = out[k0 - 1:]
        # a lock that first shows far out from his head ran along the underside of the hat's brim to its edge and curled
        # off it: loops 15 cm out in the air beside his face (--hair-emerge-max <m from the head's axis>, 0 for no limit;
        # 0.175 also took the locks that frame his face at the temples: 87 locks against 10)
        # a lock that runs out in front of his face at face height (under the brim's front, from the hairline): a wisp
        # in front of his nose in the side view (--hair-front-max <m in front of the nose tip>, 0 for no limit)
        _fm = float(arg("--hair-front-max", "0.035"))
        if _fm > 0 and np.any((pts[:, 1] < NOSE[1] - _fm) & (pts[:, 2] > CHIN_Z) & (pts[:, 2] < HAT_Z)):
            FRONT_DROPPED[0] += 1
            continue
        _em = float(arg("--hair-emerge-max", "0.21"))
        if _em > 0 and math.hypot(pts[0][0] - HEAD_C[0], pts[0][1] - HEAD_C[1]) > _em and pts[0][2] > EYE_Z - 0.12:
            EMERGE_DROPPED[0] += 1
            continue
        # a lock that came out close to his head under the brim's side but then ran on, level, in the air above his chin
        # (a wisp 27 cm out beside his mouth in the front view, past the hair's mass at about 20 cm; --hair-air-max
        # <m sideways from the head's axis>, 0 for no limit)
        _am = float(arg("--hair-air-max", "0.235"))
        if _am > 0 and np.any((np.abs(pts[:, 0] - HEAD_C[0]) > _am) & (pts[:, 2] > CHIN_Z)):
            AIR_DROPPED[0] += 1
            rng.normal(0, 0.35)                # the card's twist, drawn all the same: the locks after it keep their random stream
            continue
        wts = np.zeros((n, NB))
        dels = {k: np.zeros((n, 3)) for k in ALLK}
        for k in range(n):
            b = smooth(EYE_Z - 0.06, EYE_Z - 0.22, pts[k, 2])
            wts[k], dk = weights_hanging(pts[k], vid, b)
            for m in ALLK:
                dels[m][k] = dk[m]
        card(part, "M_Hair", pts, out, widths, kind, wts, dels, twist=rng.normal(0, 0.35))
        LOCKS_DEBUG.append((len(STRANDS) - 1, az, float(front_group), p0[0], p0[1], p0[2]))
        made += 1
    print("hair strands", made)
    if EMERGE_DROPPED[0]:
        print("HAIR locks left out (out from under the brim more than %s m from his head's axis): %d" % (arg("--hair-emerge-max", "0.21"), EMERGE_DROPPED[0]))
    if AIR_DROPPED[0]:
        print("HAIR locks left out (out sideways in the air above his chin, more than %s m from his head's axis): %d" % (arg("--hair-air-max", "0.235"), AIR_DROPPED[0]))
    if FRONT_DROPPED[0]:
        print("HAIR locks left out (in front of his face, more than %s m before the nose tip): %d" % (arg("--hair-front-max", "0.035"), FRONT_DROPPED[0]))
    if LAY_STATS[0]:
        print("HAIR laid on the mantle: %d points, %d behind the cloth's nearest face" % tuple(LAY_STATS))
    if os.environ.get("HAIR_LOCKS_DEBUG"):
        # (card index, azimuth from the front, falls in front, root x y z) per lock: which roots make which lock
        np.save(os.environ["HAIR_LOCKS_DEBUG"], np.array(LOCKS_DEBUG))
    return part


# ------------------------------------------------------------------ beard, braid, bead
def build_beard():
    part = Part("SKM_Ashroad_Beard", ["M_Beard", "M_Braid", "M_Wood"])
    axis_y = HEAD_C[1] - 0.01

    def z_top(c):
        # the portrait: the beard climbs the cheeks from the moustache to the cheekbones, up to the nose tip's height
        az = abs(math.degrees(math.atan2(c[0], -(c[1] - axis_y))))
        return float(np.interp(az, [0, 12, 25, 50, 75, 98], [NOSE_BASE - 0.003, NOSE_BASE - 0.004, MOUTH_Z + 0.02, NOSE_Z - 0.008,
                                                            EYE_Z - 0.03, EYE_Z - 0.015]))

    def region(c, n):
        if c[2] > NOSE_BASE - 0.002 or c[2] < CHIN_Z - 0.045:
            return False
        h = HEADW[nearest_idx(KDA_SKIN, c)]
        if h < 0.5:
            return False
        az = abs(math.degrees(math.atan2(c[0], -(c[1] - axis_y))))
        if az > 98:
            return False
        if c[2] > z_top(c):
            return False
        if az > 70 and c[1] > HEAD_C[1] + 0.012:
            return False                                        # behind the sideburn: the ear
        # the lips stay bare; under the lower lip the beard starts at once (the portrait shows no chin)
        lip_h = 0.0105 if (c[2] > MOUTH_Z or "--old-beard" in sys.argv) else float(arg("--lip-low", "0.006"))
        lip = ((c[0] / 0.027) ** 2 + ((c[2] - MOUTH_Z) / lip_h) ** 2) < 1 and c[1] < MOUTH_Y + 0.03
        if lip:
            return False
        if c[2] < CHIN_Z - 0.01 and c[1] > -0.02:
            return False                                        # the throat behind the jaw
        return True

    N = int(arg("--beard", "900"))
    roots, normals, vids = sample_skin(region, N)

    def is_mous(c):
        return c[2] > MOUTH_Z + 0.005 and abs(c[0]) < 0.036 and c[1] < MOUTH_Y + 0.02

    # the portrait's moustache is thick and hangs over the upper lip and the mouth's corners: the upper lip is a small
    # patch of skin, so sampling by area gave it a few strands and the lip showed bare; it gets --moustache more
    NM = int(arg("--moustache", "220"))
    if NM > 0 and "--old-beard" not in sys.argv:
        _mr, _mn, _mv = sample_skin(lambda c, n: region(c, n) and is_mous(c), NM)
        roots, normals, vids = np.concatenate([roots, _mr]), np.concatenate([normals, _mn]), np.concatenate([vids, _mv])
        N = len(roots)
    # the chin under the lower lip too (it showed bare skin between the moustache's arms)
    NC = int(arg("--beard-chin", "200"))
    if NC > 0 and "--old-beard" not in sys.argv:
        _cr, _cn, _cv = sample_skin(lambda c, n: region(c, n) and abs(c[0]) < 0.045 and c[2] < MOUTH_Z - 0.004 and c[1] < MOUTH_Y + 0.03, NC)
        roots, normals, vids = np.concatenate([roots, _cr]), np.concatenate([normals, _cn]), np.concatenate([vids, _cv])
        N = len(roots)
    chin_vid = int(np.argmin(np.where(SKIN & (np.abs(MA[:, 0]) < 0.01) & (np.abs(MA[:, 2] - CHIN_Z) < 0.012), MA[:, 1], 9)))
    surfs = [SKIN_S, ROBE_S] + ([COWL_S] if COWL_S else [])
    BOTTOM = CHIN_Z - 0.19
    TOPJ = CHIN_Z + 0.004

    # The beard's hanging part is a shaped volume: a back surface on chin, throat, cowl and robe (it may not fall back
    # faster than it drops), a width and a depth by height. Each strand is a lane in it: across (u) and in depth (d).
    def halfw(zq):
        return float(np.interp(zq, [BOTTOM, BOTTOM + 0.05, CHIN_Z - 0.10, CHIN_Z - 0.03, CHIN_Z + 0.02], [0.012, 0.038, 0.062, 0.075, 0.080]))

    def thick(zq):
        return float(np.interp(zq, [BOTTOM, CHIN_Z - 0.13, CHIN_Z - 0.03, CHIN_Z + 0.02], [0.012, 0.036, 0.054, 0.036]))

    zs = np.arange(CHIN_Z + 0.03, BOTTOM - 0.04, -0.004)
    xs = np.linspace(-0.09, 0.09, 19)
    yb = np.array([[raycast_front(x_, z_, surfs) - 0.006 for x_ in xs] for z_ in zs])
    for i in range(1, len(zs)):
        yb[i] = np.minimum(yb[i], yb[i - 1] + 0.55 * 0.004)
    for _ in range(2):
        yb[:, 1:-1] = (yb[:, :-2] + yb[:, 2:] + yb[:, 1:-1] * 2) / 4

    def back_y(x_, z_):
        zi = np.clip((zs[0] - z_) / 0.004, 0, len(zs) - 1.001)
        i0 = int(zi)
        f = zi - i0
        row = yb[i0] * (1 - f) + yb[i0 + 1] * f
        return float(np.interp(x_, xs, row))

    def env(u, d, z_):
        x_ = u * halfw(z_)
        return np.array([x_, back_y(x_, z_) - d * thick(z_) - 0.002, z_])

    # in Unreal his chin and lips stand a few millimetres further out than this body: strands laid 3 mm off the
    # skin there vanished into the chin (bare skin under the lower lip); --beard-lift raises every strand that much
    LIFT = 0.0 if "--old-beard" in sys.argv else float(arg("--beard-lift", "0.008"))

    # the generated robe's collar stands in front of his chin's foot: the beard hangs over it, pushed out level from the
    # neck's axis (the middle of his neck 8 cm under the chin), never through its top edge
    _nk = SKIN & (np.abs(MA[:, 0]) < 0.03) & (np.abs(MA[:, 2] - (CHIN_Z - 0.08)) < 0.01)
    NECK_Y = 0.5 * (float(MA[_nk, 1].min()) + float(MA[_nk, 1].max())) if _nk.any() else 0.0
    COLLAR_CLR = float(arg("--collar-clear", "0.005"))
    # only the collar: the cloth below his chin and in front of his neck's middle (with the whole cowl, points by the lips
    # found the hood's side beside the cheek, and pushed along it never cleared it: strands folded back 5 cm)
    COLLAR_BVH = None
    if COWL_CO is not None:
        _cf = [f_ for f_ in COWL_F if COWL_CO[f_, 2].mean() < CHIN_Z + 0.02 and COWL_CO[f_, 1].mean() < NECK_Y
               and abs(COWL_CO[f_, 0].mean()) < 0.14]
        if _cf:
            COLLAR_BVH = BVHTree.FromPolygons([Vector(c) for c in COWL_CO], _cf)
            # its top edge by x: a point above it cannot be inside it (points 3 cm over the rim, nearest to it diagonally,
            # counted as behind the collar and were thrown 4 cm out)
            _cv = np.unique(np.concatenate([np.array(f_) for f_ in _cf]))
            _cx, _cz = COWL_CO[_cv, 0], COWL_CO[_cv, 2]
            COLLAR_XS = np.arange(-0.14, 0.1401, 0.005)
            COLLAR_TOP = np.array([_cz[np.abs(_cx - x_) < 0.006].max() if (np.abs(_cx - x_) < 0.006).any() else -9.0
                                   for x_ in COLLAR_XS])

    def collar_dir(q):
        v = np.array([q[0], q[1] - NECK_Y, 0.0])
        nv = float(np.linalg.norm(v))
        return v / nv if nv > 1e-6 else np.array([0.0, -1.0, 0.0])

    COLLAR_X = [float(v) for v in arg("--collar-x", "0.045,0.075").split(",")]

    def collar_front(q):
        return float(np.clip((COLLAR_X[1] - abs(q[0])) / max(COLLAR_X[1] - COLLAR_X[0], 1e-6), 0.0, 1.0))

    def collar_need(q):
        """How far q must move out from the neck's axis to stand COLLAR_CLR in front of the collar (0 when clear)."""
        if COLLAR_BVH is None or q[2] > float(np.interp(q[0], COLLAR_XS, COLLAR_TOP)) + 0.002:
            return 0.0
        dv, tot = collar_dir(q), 0.0
        p_ = np.array(q, float)
        for _ in range(8):
            loc, nrm, fi, dd = COLLAR_BVH.find_nearest(Vector(p_), 0.08)
            if loc is None:
                return tot
            v_ = p_ - np.array(loc)
            side = float(np.dot(v_, np.array(nrm)))
            if side >= COLLAR_CLR or side < -0.06:
                return tot                          # clear, or well under the cloth (not ours)
            if dd > 1e-5 and abs(side) / dd < 0.55:
                return tot                          # beside the cloth's edge, not over it
            if float(np.dot(dv, np.array(nrm))) < 0.3:
                return tot                          # out from the neck runs along this cloth: it would never clear it
            step = (COLLAR_CLR - side) + 0.0005
            p_ = p_ + dv * step
            tot += step
            if tot > 0.05:
                return 0.05
        return tot

    def face_walk(p0, n0, d, stop_z, max_len=0.12):
        """From the root down the skin (combed by gravity) until under the jaw or below stop_z."""
        pts = [p0 + n0 * 0.0015]
        dirn = np.array([0, 0, -1.0]) - n0 * np.dot([0, 0, -1.0], n0)
        dirn = unit(dirn + n0 * 0.3)
        trav = 0.0
        while trav < max_len:
            q0 = pts[-1]
            q = q0 + dirn * 0.006
            loc, nrm, fi, dist = BVH_SKIN.find_nearest(Vector(q), 0.2)
            # the beard stands further off the skin as it nears the jaw (it lay flat to the jaw line, then dropped
            # straight down from it: a ledge with a dark gap under it on each cheek)
            off = 0.003 + LIFT + 0.010 * d + (0.0 if "--old-beard" in sys.argv else
                                       float(arg("--beard-bulk", "0.014")) * smooth(MOUTH_Z + 0.01, CHIN_Z, float(q[2])))
            if loc is not None:
                nrm = np.array(nrm)
                if np.dot(q - np.array(loc), nrm) < off:
                    q = np.array(loc) + nrm * off
                if nrm[2] < -0.45 and q[2] < CHIN_Z + 0.02:
                    pts.append(q)
                    break                               # under the jaw: the strand leaves the face here
            g_ = np.array([0, 0, -1.0])
            dirn = unit(unit(q - q0) * 0.7 + g_ * 0.3)
            pts.append(q)
            trav += 0.006
            if q[2] < stop_z:
                break
        return np.array(pts)

    beard_pts = []
    made = 0
    NEW_MOUS = "--old-moustache" not in sys.argv and "--old-beard" not in sys.argv
    SKIP_INNER = "--keep-mouth-roots" not in sys.argv and "--old-beard" not in sys.argv
    old_mous = inner_left = moved_in = mous_moved = collar_moved = 0
    # where roots moved onto the chin land: their own random stream, so the beard and the brows keep theirs
    cr = np.random.default_rng(int(arg("--chin-seed", "43")))
    MOVE_MOUS = NEW_MOUS and "--drop-old-moustache" not in sys.argv

    def chin_root(xq, zq):
        """The skin straight in front at (xq, zq), if the beard may grow there (None if not)."""
        loc, nrm_, fi_, dd_ = BVH_SKIN.ray_cast(Vector((float(xq), -0.6, float(zq))), Vector((0, 1, 0)), 1.2)
        if loc is None or not region(np.array(loc), np.array(nrm_)):
            return None
        return np.array(loc, float), unit(np.array(nrm_, float))
    for i in range(N):
        p0, n0, vid = roots[i], normals[i], vids[i]
        d = rng.random() ** 0.8
        sx = 1.0 if p0[0] >= 0 else -1.0
        mous = is_mous(p0)
        # a root on the inner face of a lip (the skin's mouth is open a crack) grew strands up out of the mouth and over
        # the lower lip, hidden under the old moustache: left out like the old moustache (its random numbers drawn)
        # (down to 4.5 cm under the mouth: roots on the inside of the lower lip, its gums and the mouth's floor, 5 to 8 cm
        # behind the lips, grew up behind the lips and came out beside the nose as dark upright tufts; in the lowest
        # centimetre, near the chin's underside, only roots 2 cm or more behind the chin's front)
        if SKIP_INNER and abs(p0[0]) < 0.045 and MOUTH_Z - 0.045 < p0[2] < MOUTH_Z + 0.02:
            _fy = skin_front_y(float(p0[0]), float(p0[2]))
            inner = _fy is not None and p0[1] > _fy + (0.002 if p0[2] > MOUTH_Z - 0.035 else 0.02)
        else:
            inner = False
        if inner and "--skip-mouth-roots" not in sys.argv:
            # moved onto his chin instead, straight in front, scattered over the 2.6 cm under the lower lip (mapped by
            # height they made one straight row of roots under the lip, a picket fence): most of the --beard-chin roots
            # meant for the skin under the lower lip had landed on its inside, and with them left out the robe's collar
            # showed through the thinned beard below his chin as a jagged dark line
            # (fewer near the top: crowded under the lower lip they were a comb of upright bristles with a level top; the
            # portrait shows skin under the lip with a few hairs falling from it)
            got = chin_root(p0[0], MOUTH_Z - 0.0095 - 0.026 * cr.random() ** 0.75)
            if got is not None:
                p0, n0 = got
                vid = nearest_idx(KDA_SKIN, p0)
                inner = False
                moved_in += 1
        # the old moustache's strands hung down in front of the mouth into the beard's front lanes: they are what made
        # the beard full in profile in front of his lips and chin. Rooted on the chin under the lower lip instead (same
        # random numbers, same lanes), they make that front without hiding the mouth
        chin_from_mous = False
        if mous and MOVE_MOUS:
            got = chin_root(float(np.clip(p0[0] * 1.15 + cr.normal(0, 0.003), -0.04, 0.04)),
                            MOUTH_Z - 0.0085 - 0.020 * cr.random() ** 1.2)
            if got is not None:
                p0, n0 = got
                vid = nearest_idx(KDA_SKIN, p0)
                chin_from_mous = True
                mous_moved += 1
        # near the top edge on the cheeks the beard thins out and its locks narrow (wide locks rooted on one line
        # made square blocks with hard corners on his cheeks)
        edge = 1.0 if "--old-beard" in sys.argv else smooth(0.0, float(arg("--beard-feather", "0.018")), z_top(p0) - p0[2])
        if not mous and rng.random() > 0.25 + 0.75 * edge:
            continue
        if mous:
            # the portrait's moustache is a curtain over the whole upper lip and the slit: the middle hairs hang
            # straight down in front of the mouth, the outer ones sweep to its corners and on into the beard (all of
            # them going to the corners left the middle bare, the lips showing through a parting)
            a_ = 1.0 if "--mous-corners" in sys.argv else float(np.clip(abs(p0[0]) / 0.034, 0, 1)) ** 1.5
            cx = abs(p0[0]) * 1.1 + 0.003
            c1 = np.array([sx * (cx + (0.027 + 0.006 * rng.random() - cx) * a_), MOUTH_Y - 0.010 - 0.006 * d,
                           MOUTH_Z + 0.001 - (1 - a_) * rng.uniform(0.004, 0.009)])
            tt = np.linspace(0, 1, 10)[:, None]
            ctrl = p0 + n0 * 0.008 + np.array([sx * 0.008 * a_, 0, -0.004])
            head_part = (1 - tt) ** 2 * (p0 + n0 * 0.0015) + 2 * (1 - tt) * tt * ctrl + tt ** 2 * c1
            u = sx * (rng.uniform(0.32, 0.55) * a_ + abs(p0[0]) / 0.074 * (1 - a_))
            d = 0.85 + 0.15 * rng.random()
            z_end = CHIN_Z - rng.uniform(0.02, 0.08)
            kind = 2 if rng.random() < 0.55 else 1
            width = rng.uniform(0.010, 0.016)
            if chin_from_mous:
                # out in front of his chin from under the lower lip, then down into its front lane: the old moustache hung 1 to
                # 1.6 cm in front of the mouth and the chin and was the beard's front in profile (down the chin's skin instead, the
                # beard was a see-through veil from the side, and where the strands left the chin's underside they made a level
                # shelf across the beard with the robe's collar showing through under it)
                z0_ = float(p0[2])
                fys = [skin_front_y(float(p0[0]), zz) for zz in np.linspace(z0_ - 0.003, CHIN_Z - 0.004, 6)]
                fys = [f for f in fys if f is not None]
                front = (min(fys) if fys else float(p0[1])) - float(arg("--chin-front", "0.022")) - 0.012 * cr.random()
                c1 = np.array([float(p0[0]) * 1.08, front, z0_ - 0.010 - 0.006 * cr.random()])
                ctrl = np.array([float(p0[0]) * 1.03, float(p0[1]) - 0.011, z0_ - 0.002])
                tt = np.linspace(0, 1, 8)[:, None]
                head_part = (1 - tt) ** 2 * (p0 + n0 * 0.0015) + 2 * (1 - tt) * tt * ctrl + tt ** 2 * c1
                if "--chin-walk" in sys.argv:
                    head_part = face_walk(p0, n0, d, TOPJ)
        else:
            head_part = face_walk(p0, n0, d, TOPJ)
            u = float(np.clip(p0[0] / 0.074, -1, 1)) * 0.96 + rng.normal(0, 0.04)
            z_end = BOTTOM + 0.11 * abs(u) ** 1.6 + rng.uniform(0, 0.03) + (1 - d) * rng.uniform(0, 0.04)
            r = rng.random()
            dense = 0.88 - 0.5 * d                     # the front of the beard is wispy
            kind = (0 if r < dense * 0.5 else 1) if r < dense else (2 if r < dense + (1 - dense) * 0.8 else 3)
            width = rng.uniform(0.018, 0.030) if kind < 2 else rng.uniform(0.012, 0.02)
            width *= 0.35 + 0.65 * edge
        qe = head_part[-1]
        ze = float(qe[2])
        hang = []
        z_ = ze - 0.008
        while z_ > z_end:
            k = smooth(ze, ze - 0.045, z_)
            straight = qe + np.array([0, 0, z_ - ze])
            hang.append(straight * (1 - k) + env(u, d, z_) * k)
            z_ -= 0.008
        if len(hang) < 2:
            continue
        pts = np.concatenate([head_part, np.array(hang)])
        pts = relax(pts, 2, 0.3)
        pts, length = resample(pts, 0.009)
        # below his chin the front of the beard hangs, it does not tuck back in: following the shaped volume's front back
        # under its widest ring (4.5 cm under the chin) the front lanes made a ledge with a shadow under it, a level line
        # across the whole beard once the old moustache no longer hung over its middle (--beard-tuck for the old)
        if "--beard-tuck" not in sys.argv and d > 0.45:
            for k in range(1, len(pts)):
                if pts[k, 2] < CHIN_Z + 0.005:
                    lim = pts[k - 1, 1] + float(arg("--beard-tuck-max", "0.12")) * max(0.0, pts[k - 1, 2] - pts[k, 2])
                    if pts[k, 1] > lim:
                        pts[k, 1] = lim
        n = len(pts)
        s_ = np.linspace(0, length, n)
        phi = lock_phase(np.array([u * 0.1, d * 0.05, 0.0]), 0.012) + rng.normal(0, 0.6)
        lam = rng.uniform(0.07, 0.10)
        amp = rng.uniform(0.002, 0.005) * smooth(0.03, 0.10, s_)
        out = np.array([unit(np.array([q[0] * 1.6, -1.0, 0.0])) for q in pts])
        tan = np.gradient(pts, axis=0)
        tan /= np.maximum(np.linalg.norm(tan, axis=1, keepdims=True), 1e-9)
        side = np.cross(tan, out)
        side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-9)
        pts = pts + side * (amp * np.sin(2 * math.pi * s_ / lam + phi))[:, None]
        for k in range(1, n):
            pts[k] = SKIN_S.push(pts[k], 0.0025 + LIFT + 0.004 * d)
        # under the lower lip the nearest skin to a point pushed a centimetre out is the lip itself: pushed off it, the
        # strand rose from its root up over the lower lip (seen once the moustache stopped hiding the lip): no higher
        # than the point before it
        if SKIP_INNER and (chin_from_mous or not mous) and abs(p0[0]) < 0.05 and MOUTH_Z - 0.025 < p0[2] < MOUTH_Z + 0.006:
            for k in range(1, n):
                pts[k, 2] = min(pts[k, 2], pts[k - 1, 2] - 0.0003)
        # beside the mouth the push threw a strand's second point a centimetre sideways off the corner's crease and the
        # strand turned square down from there (kinks seen at the corners): its first points smoothed out
        if SKIP_INNER and abs(p0[0]) < 0.065 and MOUTH_Z - 0.05 < p0[2] < MOUTH_Z + 0.02 and "--beard-kinks" not in sys.argv:
            head_n = min(n, 7)
            pts[:head_n] = smooth_clear(pts[:head_n + 1], 3, 0.0025 + LIFT + 0.004 * d)[:head_n] if head_n < n else \
                smooth_clear(pts, 3, 0.0025 + LIFT + 0.004 * d)
            # a root deep in the mouth's corner crease leaves it sideways and then turns down: with 9 mm between points the
            # turn was one hard corner (a V where the beard crossed the moustache's end); its first corners cut, in 2 mm steps
            if n > 4:
                hp = pts[:4]
                for _ in range(2):
                    q_ = [hp[0]]
                    for a_, b_ in zip(hp[:-1], hp[1:]):
                        q_ += [0.75 * a_ + 0.25 * b_, 0.25 * a_ + 0.75 * b_]
                    q_.append(hp[-1])
                    hp = np.array(q_)
                # (cutting the corner may take it into the crease's wall: even steps, smoothed and pushed forward off it)
                hp, _ = resample(hp, 0.002)
                hp = smooth_clear(hp, 4, 0.0015, forward=True)
                pts = np.concatenate([hp, pts[4:]])
                n = len(pts)
                s_ = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))])
                length = float(s_[-1])
                out = np.array([unit(np.array([q[0] * 1.6, -1.0, 0.0])) for q in pts])
        # the generated robe's collar stands 3 cm in front of his chin at the chin's foot, and the hanging beard went in
        # through its top edge (the edge showed through the beard as a dark level line from cheek to cheek): pushed out in
        # front of it, and the 4 cm above eased forward to meet it, so the beard drapes over the collar (after the corner
        # smoothing above: draped first, the smoothing of a strand's first points bent it where they met the draped rest)
        if COWL_S is not None and "--beard-through-collar" not in sys.argv:
            if "--collar-snap" in sys.argv:            # (the first way: each point to the collar's nearest face; it threw
                first = None                           # points sideways at the collar's rim: a zig-zag band and a stray clump)
                for k in range(1, n):
                    q_ = COWL_S.push(pts[k], 0.005)
                    if float(np.linalg.norm(q_ - pts[k])) > 1e-6:
                        pts[k] = q_
                        first = k if first is None else first
                if first is not None:
                    collar_moved += 1
                    for k in range(n - 2, 0, -1):
                        if pts[k, 2] > pts[first, 2] + 0.04:
                            break
                        lim = pts[k + 1, 1] + 0.6 * max(0.0, pts[k, 2] - pts[k + 1, 2])
                        if pts[k, 1] > lim:
                            pts[k, 1] = lim
            else:
                # out from the neck's axis, level, by as much as each point needs, spread smoothly along the strand
                # (half a decay per point, up and down) so that it drapes over the collar's edge without a kink
                # (the front only: pushed out at the jaw's sides too, the side strands stood 2 to 4 cm out of the head
                # hair as a bright straight clump in profile; there the collar is under the hair)
                need = np.array([collar_need(pts[k]) * collar_front(pts[k]) for k in range(n)])
                need[0] = 0.0
                if need.max() > 1e-5:
                    collar_moved += 1
                    hit = np.nonzero(need > 1e-5)[0]
                    ztop = float(pts[hit[0], 2])
                    # down the strand it carries on (0.7 a point, 9 mm apart); up it fades fast (0.45) and not more than
                    # 2.5 cm above where the collar is first met: spread 4 cm up, it bent the strands by the mouth's corners
                    up_ok = np.clip((ztop + 0.025 - pts[:, 2]) / 0.010, 0, 1)
                    for _ in range(10):
                        sp = need.copy()
                        sp[1:] = np.maximum(sp[1:], 0.7 * need[:-1])
                        sp[:-1] = np.maximum(sp[:-1], 0.45 * need[1:] * up_ok[:-1])
                        need = sp
                    for _ in range(3):                  # its peak rounded (a tent of two decays bent the strand at the top)
                        sm = need.copy()
                        sm[1:-1] = (need[:-2] + 2 * need[1:-1] + need[2:]) / 4
                        need = np.maximum(sm, 0.0)
                    need[0] = 0.0
                    for k in range(1, n):
                        pts[k] = pts[k] + collar_dir(pts[k]) * need[k]
                        extra = collar_need(pts[k]) * collar_front(pts[k])     # what the rounding took off, put back
                        if extra > 0:
                            pts[k] = pts[k] + collar_dir(pts[k]) * extra
        s_ = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))])
        length = float(s_[-1])
        widths = width * (0.45 + 0.55 * smooth(0.0, 0.04, s_)) * (1 - 0.35 * smooth(0.6, 1.0, s_ / max(length, 1e-6)))
        wts = np.zeros((n, NB))
        dels = {k: np.zeros((n, 3)) for k in ALLK}
        for k in range(n):
            b = 0.5 * smooth(CHIN_Z - 0.04, CHIN_Z - 0.20, pts[k, 2])
            wts[k] = bone_w(head=1.0 - b, spine_05=b)
            near = nearest_idx(KDA_TRUNK, pts[k])
            b2 = 0.7 * smooth(CHIN_Z - 0.03, CHIN_Z - 0.17, pts[k, 2])
            for m in ALLK:
                dels[m][k] = DALL[m][vid] * (1 - b2) + DALL[m][near] * b2
        tw = rng.normal(0, 0.25)
        if mous and NEW_MOUS and not chin_from_mous:
            # the old moustache, a curtain from his mouth to under his chin, is left out (build_moustache below makes
            # the portrait's); its random numbers were drawn all the same: the beard and the brows keep their stream
            old_mous += 1
            continue
        if inner:
            inner_left += 1
            continue
        card(part, "M_Beard", pts, out, widths, kind, wts, dels, twist=tw)
        beard_pts.append(pts)
        made += 1
    print("beard strands made", made, "(old moustache: %d moved onto the chin, %d left out; rooted inside the mouth: %d moved onto "
          "the chin, %d left out; %d draped over the collar)" % (mous_moved, old_mous, moved_in, inner_left, collar_moved))
    allp = np.concatenate(beard_pts)

    # the braid: from the middle of the beard's front, three strands plaited down to the bead
    def beard_front(zq):
        m = (np.abs(allp[:, 0]) < 0.02) & (np.abs(allp[:, 2] - zq) < 0.012)
        return float(allp[m, 1].min()) if m.any() else raycast_front(0, zq, surfs) - 0.03
    ztop, zend = CHIN_Z - 0.105, CHIN_Z - 0.305
    nb = 120
    tt = np.linspace(0, 1, nb)
    zs = ztop + (zend - ztop) * tt
    ys = np.array([min(beard_front(z_) + 0.006, raycast_front(0, z_, surfs) - 0.012) for z_ in zs])
    ys = np.convolve(np.pad(ys, 6, mode="edge"), np.ones(13) / 13, "valid")
    axis = np.stack([np.zeros(nb) - 0.004, ys, zs], 1)
    length = float(np.sum(np.linalg.norm(np.diff(axis, axis=0), axis=1)))
    tube_r = 0.0052
    sides = 8
    period = 0.046
    for strand in range(3):
        ph0 = 2 * math.pi * strand / 3
        cen = np.zeros((nb, 3))
        for k in range(nb):
            th = 2 * math.pi * (tt[k] * length / period) + ph0
            taper = 1.0 - 0.28 * tt[k]
            cen[k] = axis[k] + np.array([0.0095 * taper * math.sin(th), -0.0042 * taper * math.sin(2 * th), 0.0])
        tan = np.gradient(cen, axis=0)
        tan /= np.linalg.norm(tan, axis=1, keepdims=True)
        ref = np.array([0.0, -1.0, 0.0])
        rows = []
        for k in range(nb):
            e1 = unit(np.cross(tan[k], ref))
            e2 = np.cross(tan[k], e1)
            rr = tube_r * (1.0 - 0.25 * tt[k])
            ring = [cen[k] + (e1 * math.cos(2 * math.pi * j / sides) + e2 * math.sin(2 * math.pi * j / sides)) * rr for j in range(sides + 1)]
            rows.append(ring)
        rows = np.array(rows)
        co = rows.reshape(-1, 3)
        uv = np.array([[j / sides, 1 - (k * length / (nb - 1)) / 0.08] for k in range(nb) for j in range(sides + 1)])
        b = 0.5
        wts = np.tile(bone_w(head=1 - b, spine_05=b), (len(co), 1))
        near = [nearest_idx(KDA_TRUNK, p) for p in co]
        dl = {m: DALL[m][chin_vid][None] * 0.3 + DALL[m][near] * 0.7 for m in ALLK}
        idx = part.add(co, uv, wts, dl).reshape(nb, sides + 1)
        for k in range(nb - 1):
            for j in range(sides):
                part.face([idx[k, j], idx[k, j + 1], idx[k + 1, j + 1], idx[k + 1, j]], "M_Braid")
    # a leather thong under the braid's end and the wooden bead below it
    bead_top = axis[-1] + np.array([0, 0, -0.002])
    bh, br = 0.024, 0.0108
    prof = []
    for k in range(13):
        t = k / 12
        rr = br * (0.62 + 0.38 * math.sin(math.pi * t) ** 0.6)
        prof.append((rr, -bh * t))
    prof = [(0.003, 0.0)] + prof + [(0.003, -bh)]
    segs = 20
    co, uv = [], []
    for k, (rr, dz) in enumerate(prof):
        for j in range(segs + 1):
            a = 2 * math.pi * j / segs
            co.append(bead_top + np.array([math.cos(a) * rr, math.sin(a) * rr, dz]))
            uv.append((j / segs * 0.08, 1 - k / (len(prof) - 1) * 0.03))
    co = np.array(co)
    wts = np.tile(bone_w(head=0.5, spine_05=0.5), (len(co), 1))
    near = [nearest_idx(KDA_TRUNK, p) for p in co]
    dl = {m: DALL[m][chin_vid][None] * 0.3 + DALL[m][near] * 0.7 for m in ALLK}
    idx = part.add(co, uv, wts, dl).reshape(len(prof), segs + 1)
    for k in range(len(prof) - 1):
        for j in range(segs):
            part.face([idx[k, j], idx[k + 1, j], idx[k + 1, j + 1], idx[k, j + 1]], "M_Wood")
    # the tassel: the braid's ends loose under the bead
    tbase = bead_top + np.array([0, 0, -bh + 0.002])
    for i in range(36):
        a = rng.uniform(0, 2 * math.pi)
        rr = rng.uniform(0.0, 0.004)
        p0 = tbase + np.array([math.cos(a) * rr, math.sin(a) * rr, 0])
        L = rng.uniform(0.045, 0.08)
        spread = rng.uniform(0.008, 0.02)
        tip = p0 + np.array([math.cos(a) * spread, math.sin(a) * spread - 0.003, -L])
        tt2 = np.linspace(0, 1, 9)[:, None]
        pts = p0 * (1 - tt2) + tip * tt2 + np.array([0, 0, 0.004]) * np.sin(np.pi * tt2)
        out = np.tile(unit(np.array([math.cos(a), math.sin(a) - 0.8, 0])), (len(pts), 1))
        widths = np.full(len(pts), rng.uniform(0.007, 0.011))
        wts = np.tile(bone_w(head=0.5, spine_05=0.5), (len(pts), 1))
        near = [nearest_idx(KDA_TRUNK, p) for p in pts]
        dl = {m: DALL[m][chin_vid][None] * 0.3 + DALL[m][near] * 0.7 for m in ALLK}
        card(part, "M_Beard", pts, out, widths, 2 if i % 3 else 1, wts, dl)
    print("beard strands", N, "braid length %.3f, bead at z %.3f" % (length, bead_top[2]))
    if "--no-brows" not in sys.argv:
        build_brows(part)
    if NEW_MOUS:
        build_moustache(part, z_top)
    return part


def build_moustache(part, z_top):
    """The portrait's moustache. The old one hung from his mouth to under his chin, a curtain over both lips, and left
    the upper lip bare under the nose (its roots began 8 mm under the nose). Here it grows on the whole upper lip,
    from just under the nose (and up beside the nose's wings) to the lip's edge, and is combed down over the upper
    lip so that its tips end on the mouth's line; the outer hairs sweep out past the mouth's corners and down into
    the beard. Thinner than the old one: it lies 1 to 6 mm off the skin (the old one stood 1 to 1.6 cm off) and ends
    at the mouth (the lower lip shows). Its own random stream (--moustache-seed)."""
    mr = np.random.default_rng(int(arg("--moustache-seed", "31")))

    def fy(zq):
        m = SKIN & (np.abs(MA[:, 0]) < 0.004) & (np.abs(MA[:, 2] - zq) < 0.0012)
        return float(MA[m, 1].min()) if m.any() else 9.0
    # under the nose: the highest point below the nose tip where the profile lies 8 mm behind the tip (the columella's foot)
    sub = NOSE_Z - 0.012
    for zq in np.arange(NOSE_Z - 0.002, MOUTH_Z + 0.008, -0.0005):
        if fy(zq) > NOSE[1] + 0.008:
            sub = float(zq)
            break
    SUB = float(arg("--mous-sub", "%.4f" % sub))
    LIP_UP = float(arg("--mous-lip-up", "0.0062"))        # the upper lip's red part above the mouth's line (the render: 6 mm)
    CORNER_X = float(arg("--mous-corner-x", "0.024"))      # the mouth's corners (the render: 2.3 to 2.45 cm out, 1 mm low)
    CORNER_Z = MOUTH_Z - 0.0012
    XMAX = float(arg("--mous-xmax", "0.036"))              # where the cheek's beard begins (the old moustache's edge)
    print("MOUSTACHE under the nose %.4f, lip's edge %.4f, mouth %.4f, corners %.3f" % (SUB, MOUTH_Z + LIP_UP, MOUTH_Z, CORNER_X))

    SIDE_DROP = float(arg("--mous-side-drop", "0.0012"))
    SIDE_FROM, SIDE_TO = (float(v) for v in arg("--mous-side-ramp", "0.004,0.014").split(","))
    ARCH = float(arg("--mous-arch", "0.30"))
    def top(c):
        # up to the nose in the middle (the philtrum), a little below the nostrils at the sides, as in the portrait: hairs
        # rooted right under the nostrils lay in the nose's shadow and read as dark stubble on the skin's own shade there
        ax = abs(c[0])
        # and down along the cheek folds beyond the nose's wings (level across, it was a trimmed hedge from cheek to cheek)
        t_ = SUB - 0.0008 - SIDE_DROP * float(smooth(SIDE_FROM, SIDE_TO, ax)) - ARCH * max(0.0, ax - 0.017)
        return t_ if ax < 0.019 else min(t_, z_top(c))

    def mregion(c, n):
        ax = abs(c[0])
        if ax > XMAX or c[1] > MOUTH_Y + 0.02 or n[1] > -0.2:
            return False                                   # off the front of the lip, or facing down into the nostrils
        if c[2] > top(c):
            return False
        lip = LIP_UP * math.sqrt(max(0.0, 1.0 - (ax / 0.027) ** 2))
        if c[2] < MOUTH_Z + max(0.005, lip):
            return False                                   # the red of the upper lip and the corners stay bare
        fy_ = skin_front_y(float(c[0]), float(c[2]))
        if fy_ is None or c[1] > fy_ + 0.002:
            return False                                   # the gums and the lip's inside, behind the lip
        return HEADW[nearest_idx(KDA_SKIN, c)] >= 0.5

    SWEEP = float(arg("--mous-sweep", "0.0045"))
    OUT0, OUT1 = (float(v) for v in arg("--mous-out", "1.08,0.18").split(","))
    TIP_LIE = float(arg("--mous-tip-lie", "0.6"))
    WISPS = float(arg("--mous-wisps", "0.14"))
    wr = np.random.default_rng(int(arg("--moustache-seed", "31")) + 7)
    # its roots lie on the skin and its hairs rise off it gently (rooted 1.2 mm off the skin and rising at once, the top
    # row's hairs and the starts of the root-trimmed ones floated in front of the lip: dark cut bristles standing up under
    # the nose); 1.6 to 3.8 mm off the lip at most (at 6.4 mm it stood out in profile nearly to the nose's tip)
    OLD_DEPTH = "--mous-old-depth" in sys.argv
    ROOT_OFF = 0.0012 if OLD_DEPTH else float(arg("--mous-root-off", "0.0004"))
    NM = int(arg("--mous-count", "330"))                  # (290: the skin showed pink between its locks)
    roots, normals, vids = sample_skin(mregion, NM, mr)
    # and more along its top edge, under the nose (spread by area alone, the top was a sparse fringe of roots there)
    # (100 in the top 4 mm: the edge under the nose a sparse fringe of single hairs; the portrait's moustache is dense right
    # up to the nostrils, its roots dark in the nose's shade; 160 in 4 mm, its top 3 mm still read as a few dark bristles)
    NT = int(arg("--mous-top-count", "300"))
    TB = float(arg("--mous-top-band", "0.0025"))
    if NT > 0:
        _r, _n, _v = sample_skin(lambda c, n: mregion(c, n) and c[2] > top(c) - TB, NT, mr)
        roots, normals, vids = np.concatenate([roots, _r]), np.concatenate([normals, _n]), np.concatenate([vids, _v])
        NM = len(roots)
    made = 0
    for i in range(NM):
        p0, n0, vid = roots[i], normals[i], vids[i]
        x0, z0 = float(p0[0]), float(p0[2])
        sx = 1.0 if x0 >= 0 else -1.0
        a = float(np.clip(abs(x0) / CORNER_X, 0, 1.5))
        w = float(smooth(0.5, 1.15, a))                     # how far past the corner it sweeps
        r1 = mr.random()
        d = mr.random()
        zc = MOUTH_Z + 0.002 - 0.0055 * r1                 # the middle hairs end on the mouth's line, unevenly
        # a few hang on over the lip line in wisps (all ending on it, the lower edge was a trimmed felt roll with a dark
        # line under its whole width; the portrait's breaks the lips' seam); their own random stream
        if wr.random() < WISPS:
            zc -= 0.0025 + 0.003 * wr.random()
        # the outer ones droop down beside the mouth's corners into the beard, 0.7 to 2.3 cm below them (the portrait;
        # swept out sideways they ended level at the corners, a trimmed bar)
        zs_ = CORNER_Z - 0.007 - 0.016 * r1
        zt = min(zc * (1 - w) + zs_ * w, z0 - 0.004)
        if a <= 1.0:
            # fanned out from a parting under the nose, as in the portrait (nearly straight down, the top hairs stood in a row
            # like a fence)
            # (the middle ones sweep out from the parting by --mous-sweep: the portrait's are combed down and out, ours
            # nearly straight down read as a brush)
            # (less right by the parting: swept out from there, they left a pink V down the middle of the lip)
            # (by 1.14 + 0.30 a out, the hairs by the corners swept round them: the corners and the whole lower lip showed in a
            # clean oval of hair; the portrait's hang over the corners)
            xt = sx * (abs(x0) * (OUT0 + OUT1 * a) + 0.0022 + SWEEP * (1 - w) * (0.3 + 0.7 * float(smooth(0.0, 0.007, abs(x0))))
                       + 0.0025 * w)
        else:
            xt = sx * (abs(x0) + 0.0015 + 0.003 * mr.random())
        # not combed straight: each lock a little its own way (by 1.8 mm its locks crossed at random, a fuzzy bar; the
        # portrait's are combed down and out together)
        xt += mr.normal(0, float(arg("--mous-jitter", "0.0010")))
        P0, P3 = np.array([x0, z0]), np.array([xt, zt])
        P1 = np.array([x0 + 0.25 * (xt - x0), z0 - 0.40 * (z0 - zt)])
        P2 = np.array([x0 + 0.95 * (xt - x0), zt + 0.30 * (z0 - zt)])
        tt = np.linspace(0, 1, 18)
        xz = ((1 - tt) ** 3)[:, None] * P0 + (3 * (1 - tt) ** 2 * tt)[:, None] * P1 + (3 * (1 - tt) * tt ** 2)[:, None] * P2 \
            + (tt ** 3)[:, None] * P3
        hits, nrms = [], []
        for k in range(len(tt)):
            loc, nrm, fi, dist = BVH_SKIN.ray_cast(Vector((xz[k, 0], -0.6, xz[k, 1])), Vector((0, 1, 0)), 1.2)
            if loc is None:
                break
            hits.append(np.array(loc))
            nrms.append(np.array(nrm))
        if len(hits) < len(tt):
            continue
        hits, nrms = np.array(hits), np.array(nrms)
        # a hair lies over the lip, it does not follow the mouth's notch: the front-most skin within 3.5 mm along it
        sl = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(xz, axis=0), axis=1))])
        yb = np.array([hits[np.abs(sl - sl[k]) < 0.0035, 1].min() for k in range(len(tt))])
        # smoothed along the hair (where it crossed the lips' seam the bed jumped and the tips kinked into Vs), never
        # behind the skin under it
        ybs = yb.copy()
        for _ in range(3):
            ybs[1:-1] = (ybs[:-2] + 2 * ybs[1:-1] + ybs[2:]) / 4
        yb = np.minimum(ybs, yb)
        # (2 to 6.5 mm off the lip: in profile at 1 to 4.4 mm it hardly showed in front of the lip, at 7.5 it jutted like a broom)
        if OLD_DEPTH:
            off = 0.0012 + (0.0022 + 0.0030 * d) * smooth(0.0, 0.5, tt)
        else:
            off = ROOT_OFF + (0.0012 + 0.0022 * d) * smooth(0.10, 0.55, tt)
            # its tips come down onto the lip (standing 1.6 to 3.8 mm off it to the tips, the shaded upper lip showed under them
            # as a black slot over the mouth, 4 times the portrait's thin lip line)
            off = off * (1.0 - TIP_LIE * smooth(0.70, 1.0, tt))
        nb = nrms * 0.6 + np.array([0.0, -1.0, 0.0]) * 0.4
        nb /= np.maximum(np.linalg.norm(nb, axis=1, keepdims=True), 1e-9)
        pts = np.stack([xz[:, 0], yb, xz[:, 1]], 1) + nb * off[:, None]
        pts[0] = p0 + n0 * ROOT_OFF
        pts = relax(pts, 2, 0.3)
        old_push = "--mous-old-push" in sys.argv
        # the clearance kept off the skin grows from the root's over the first quarter of the hair
        clr_t = (lambda q: np.full(len(q), 0.0010)) if OLD_DEPTH else \
            (lambda q: ROOT_OFF + (0.0010 - ROOT_OFF) * smooth(0.04, 0.25, np.linspace(0, 1, len(q))))
        cl0 = clr_t(pts)
        for k in range(1, len(pts)):
            pts[k] = SKIN_S.push(pts[k], cl0[k]) if old_push else push_forward(pts[k], cl0[k])
            if not old_push:
                pts[k, 2] = min(pts[k, 2], pts[k - 1, 2])     # a hair hangs: its tip never turns back up
        pts, length = resample(pts, 0.0015)
        n = len(pts)
        if n < 3:
            continue
        # over the lips' seam the nearest skin flips between upper lip, lower lip and the slit's walls, and the push
        # above threw neighbouring points opposite ways (hooks and Vs at the tips, 59 hairs turning more than 70 degrees
        # in 1.5 mm): smoothed and pushed again, a few times, only outward
        pts = smooth_clear(pts, 4, clr_t(pts), forward=not old_push)
        if not old_push:
            for k in range(1, len(pts)):
                pts[k, 2] = min(pts[k, 2], pts[k - 1, 2])
        s_ = np.linspace(0, 1, n)
        out = np.array([unit(np.array([q[0] * 1.6, -1.0, 0.0])) for q in pts])
        tan = np.gradient(pts, axis=0)
        tan /= np.maximum(np.linalg.norm(tan, axis=1, keepdims=True), 1e-9)
        side = np.cross(tan, out)
        side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-9)
        # wavy locks, not combed straight: a bow and a wave of its own, so that neighbouring locks cross (the portrait's
        # moustache is wavy grey locks with dark gaps between them, not a brush of parallel hairs)
        WV = float(arg("--mous-wave", "1.4"))             # (1.0: the locks read as straight needles)
        pts = pts + side * ((0.0013 * WV * mr.normal()) * np.sin(np.pi * s_)
                            + (0.0010 * WV * mr.normal()) * np.sin(2 * np.pi * s_ + mr.uniform(0, 6.283)))[:, None]
        kind = 1 if mr.random() < 0.7 else 2
        width = mr.uniform(0.004, 0.007)
        # its hairs spread over the card's width from the root, so that they grow from many roots, not from one point (a
        # card narrowed to a point at its root made a spike: a row of them read as dark fence posts along its top edge);
        # narrow at the root only where the card runs sideways, whose width then stands up the lip onto the nose's underside
        t0 = unit(pts[min(3, n - 1)] - pts[0])
        root = 0.3 + 0.7 * float(smooth(0.55, 0.85, abs(t0[2])))
        widths = width * (root + (1 - root) * smooth(0.0, 0.3, s_)) * (1 - 0.4 * smooth(0.6, 1.0, s_))
        wts = np.tile(bone_w(head=1.0), (n, 1))
        dels = {m: np.tile(DALL[m][vid], (n, 1)) for m in ALLK}
        # its strands a groom of their own (GR_Ashroad_Moustache): the portrait's moustache is a darker, warmer grey than
        # the beard (sRGB 136 / 113 / 101 against 155 / 134 / 122 under the lip); on cards it stays in the beard's mesh
        card(part, "M_Beard", pts, out, widths, kind, wts, dels, twist=mr.normal(0, 0.15),
             strand_name=None if "--mous-in-beard" in sys.argv else "SKM_Ashroad_Moustache")
        made += 1
    print("MOUSTACHE strands' cards", made)


def build_brows(part):
    """His eyebrows as strands (in the beard's groom, its grey): the portrait's are heavy and bushy, long wiry hairs
    standing off the brow ridge, combed outward, the inner hairs rising, the outer ones drooping over the lid. Rooted
    where the body's card brows lie (his own body leaves the cards out; on the game body they were thin dark lines)."""
    bi = [i for i, m in enumerate(me.materials) if m and "Brow" in m.name]
    BV = np.array(sorted(set(v for p_ in me.polygons if p_.material_index in bi for v in p_.vertices)))
    if not len(BV):
        print("brows: the body has no card brows to root them by")
        return
    per_side = int(arg("--brows", "320"))
    made = 0
    for sgn in (1.0, -1.0):
        bv = BV[MA[BV, 0] * sgn > 0]
        ax = np.abs(MA[bv, 0])
        x_in, x_out = float(np.percentile(ax, 2)), float(np.percentile(ax, 98))
        cz = np.polyfit(ax, MA[bv, 2], 2)
        # the portrait's brows: two arches with a gap over the nose, the peak about 60 % out, ending over the eye's outer
        # corner (long hairs combed straight outward from the card brows' end reached his temples: one bar across)
        old_b = "--old-brows" in sys.argv
        x0_c, x1_c = x_in, x_out
        if not old_b:
            x_in = x_in + float(arg("--brow-gap", "0.002"))
            x_out = x_in + (x_out - x_in) * float(arg("--brow-span", "0.88"))
        arch = 0.0 if old_b else float(arg("--brow-arch", "0.0025"))
        def z_c(a):
            t_ = (a - x_in) / max(x_out - x_in, 1e-6)
            return float(np.polyval(cz, min(max(a, x0_c), x1_c))) + arch * math.sin(math.pi * min(max(t_, 0.0), 1.0) ** 0.8) - arch * 0.3
        def half_h(a):
            t = (a - x_in) / max(x_out - x_in, 1e-6)
            return float(np.interp(t, [0.0, 0.25, 0.7, 1.0], [0.0065, 0.0075, 0.0055, 0.0035])) * float(arg("--brow-height", "1.0"))
        def test(c, n):
            a = c[0] * sgn
            if a < x_in - 0.002 or a > x_out + 0.005 or n[1] > -0.2 or c[1] > HEAD_C[1]:
                return False
            return abs(c[2] - z_c(a)) < half_h(a)
        roots, normals, vids = sample_skin(test, per_side)
        for r, n_, vid in zip(roots, normals, vids):
            a = r[0] * sgn
            t = float(np.clip((a - x_in) / max(x_out - x_in, 1e-6), 0, 1))
            lat = np.array([sgn, 0.0, 0.0])
            up = np.array([0.0, 0.0, 1.0])
            if old_b:
                d = lat * (0.25 + 0.75 * t) + up * (0.95 * (1 - t) ** 1.5) - up * (0.35 * t ** 2)
            else:
                d = lat * (0.25 + 0.55 * t) + up * (0.95 * (1 - t) ** 1.5) - up * (0.65 * t ** 2)
            d = d - n_ * np.dot(d, n_)
            d = unit(d)
            wiry = rng.random() < float(arg("--brow-wiry", "0.12"))
            L = rng.uniform(0.026, 0.042) if wiry else rng.uniform(0.010, 0.020)
            if not old_b:
                L *= 1.0 - 0.45 * t                      # the outer hairs shorter: they droop over the lid's corner
            lift = (0.55 if wiry else 0.32) * L
            k = 7 if wiry else 5
            tt = np.linspace(0, 1, k)[:, None]
            jit = rng.normal(0, 0.12, 3)
            dd = unit(d + jit - n_ * np.dot(jit, n_))
            pts = r[None] + dd[None] * (L * tt) + n_[None] * (lift * np.sin(np.pi * 0.5 * tt)) - up[None] * (0.35 * L * tt ** 2)
            pts[0] = r - n_ * 0.0008
            pts[1:] = push_surface(pts[1:], SKIN_S, 0.0012)
            out = np.tile(n_, (k, 1))
            widths = np.full(k, rng.uniform(0.0030, 0.0045))
            wts = np.tile(bone_w(head=1.0), (k, 1))
            dl = {m: np.tile(DALL[m][vid], (k, 1)) for m in ALLK}
            card(part, "M_Beard", pts, out, widths, 3 if wiry else 2, wts, dl)
            made += 1
    print("brows: %d strands' cards" % made)


# ------------------------------------------------------------------ hat (base head, rigid on the head)
def build_hat():
    part = Part("SKM_Ashroad_Hat", ["M_Felt", "M_Leather"])
    zb = 1.716
    nu = 72
    m = SKIN & (HEADW > 0.5) & (np.abs(CO[:, 2] - zb) < 0.012)
    poly = hull2d(CO[m][:, :2])
    cxy = np.array([0.0, poly[:, 1].mean()])
    rb = np.array([ray_radius(poly, cxy, 2 * math.pi * j / nu) + 0.026 for j in range(nu)])
    rmean = float(rb.mean())
    A = np.array([2 * math.pi * j / nu for j in range(nu)])
    head = bone_w(head=1.0)
    hr = np.random.default_rng(5)
    ph = hr.uniform(0, 2 * math.pi, 8)

    def ring_xy(a, r):
        return np.stack([cxy[0] + np.sin(a) * r, cxy[1] - np.cos(a) * r], 1)

    # --- brim: top from the band out, a rolled edge, underside back in
    Wb = 0.170 + 0.014 * np.sin(2 * A + ph[0]) + 0.008 * np.sin(5 * A + ph[1])
    Wb -= 0.016 * np.cos(A) ** 2 * (np.cos(A) > 0)               # a little shorter over the face
    front = np.clip(np.cos(A), 0, 1) ** 2
    droop = 0.078 - 0.045 * front + 0.008 * np.cos(2 * A)          # the sides and back sag; over the eyes it stays up
    wave = (0.026 * np.sin(3 * A + ph[2]) + 0.015 * np.sin(5 * A + ph[3]) + 0.007 * np.sin(9 * A + ph[4])) * (1 - 0.6 * front)
    nbr = 12
    top_rows = []
    for k in range(nbr):
        t = k / (nbr - 1)
        r = rb + Wb * t
        zz = zb + 0.004 - droop * t ** 1.5 + wave * t ** 2.2 - 0.004 * t
        xy = ring_xy(A, r)
        top_rows.append(np.column_stack([xy, zz]))
    edge_t = top_rows[-1]
    thick = 0.0075
    under_rows = []
    for k in range(nbr - 1, -1, -1):
        rw = top_rows[k].copy()
        rw[:, 2] -= thick
        # pulled in a hair at the edge so the rolled edge has a round
        under_rows.append(rw)
    brim_rows = top_rows + under_rows
    brim = np.array(brim_rows)
    nrows = len(brim_rows)
    co = brim.reshape(-1, 3)
    uv = []
    col = []
    for k in range(nrows):
        kk = k if k < nbr else (nrows - 1 - k)
        t = kk / (nbr - 1)
        for j in range(nu):
            r = rb[j] + Wb[j] * t
            uv.append((A[j] * r * (1.0 if j < nu else 1.0), r * (1 if k < nbr else -1)))
            col.append((np.clip((1 - t) * Wb[j] / 0.25, 0, 1), 1, 1, 1))
    idx = part.add(co, np.array(uv), np.tile(head, (len(co), 1)), None, np.array(col)).reshape(nrows, nu)
    for k in range(nrows - 1):
        for j in range(nu):
            j2 = (j + 1) % nu
            part.face([idx[k, j], idx[k, j2], idx[k + 1, j2], idx[k + 1, j]], "M_Felt")

    # --- crown: rings round a spine that rises, then bends back and a little to his right, the tip sagging
    Ls = 0.37
    K = 48
    bend_dir = unit(np.array([-0.32, 1.0, 0.0]))
    spine = [np.array([cxy[0], cxy[1], zb + 0.004])]
    tans = [np.array([0, 0, 1.0])]
    ds = Ls / (K - 1)
    for k in range(1, K):
        s = k / (K - 1)
        th = math.radians(108) * smooth(0.22, 1.0, s) ** 1.3 + math.radians(8) * s
        tdir = np.array([0, 0, 1.0]) * math.cos(th) + bend_dir * math.sin(th)
        spine.append(spine[-1] + tdir * ds)
        tans.append(tdir)
    spine, tans = np.array(spine), np.array(tans)
    rows = []
    for k in range(K):
        s = k / (K - 1)
        T = tans[k]
        # rotate the horizontal ring so it is square to the spine (bend in one plane: Rodrigues from +Z)
        axis = np.cross([0, 0, 1.0], T)
        sa = np.linalg.norm(axis)
        ca = float(np.dot([0, 0, 1.0], T))
        if sa < 1e-8:
            R = np.eye(3)
        else:
            ax = axis / sa
            Kx = np.array([[0, -ax[2], ax[1]], [ax[2], 0, -ax[0]], [-ax[1], ax[0], 0]])
            R = np.eye(3) + Kx * sa + Kx @ Kx * (1 - ca)
        base_r = rb * (1 - smooth(0.0, 0.35, s)) + rmean * smooth(0.0, 0.35, s)
        taper = (1 - s) ** 0.85 * (1 + 0.16 * math.sin(math.pi * min(1, s * 1.6)) * (1 - s))
        crumple = (0.015 * np.sin(4 * A + ph[5] + 7 * s) + 0.011 * np.sin(7 * A + ph[6] - 11 * s) + 0.006 * np.sin(11 * A + 3 * s)) * (1 - s) * smooth(0.02, 0.15, s)
        dent = -0.012 * smooth(0.25, 0.0, abs(s - 0.42) * 4) * (0.5 + 0.5 * np.cos(A - math.pi * 0.2))
        r = np.maximum(base_r * taper + crumple + dent * (1 - s), 0.0035)
        local = np.stack([np.sin(A) * r, -np.cos(A) * r, np.zeros(nu)], 1)
        rows.append(spine[k] + local @ R.T)
    rows = np.array(rows)
    co = rows.reshape(-1, 3)
    uv = [(A[j] * rmean, k * ds) for k in range(K) for j in range(nu)]
    idx = part.add(co, np.array(uv), np.tile(head, (len(co), 1))).reshape(K, nu)
    for k in range(K - 1):
        for j in range(nu):
            j2 = (j + 1) % nu
            part.face([idx[k, j], idx[k, j2], idx[k + 1, j2], idx[k + 1, j]], "M_Felt")
    tip = part.add((spine[-1] + tans[-1] * 0.004)[None], [(0, Ls)], head[None])[0]
    for j in range(nu):
        part.face([idx[-1, j], idx[-1, (j + 1) % nu], tip], "M_Felt")
    # the crown's foot joins the brim's band ring
    for j in range(nu):
        pass

    # --- cord: two turns of three-ply cord just above the brim, a knot behind on his left, two loose ends
    def crown_r(zq, a):
        k = int(np.clip((zq - zb) / ds, 0, K - 1))
        rr = np.linalg.norm(rows[k][:, :2] - spine[k][:2], axis=1)
        return float(np.interp(a % (2 * math.pi), np.append(A, 2 * math.pi), np.append(rr, rr[0])))

    rope_r = 0.0052
    nseg = 300
    knot_a = math.radians(150)
    path = []
    for i in range(nseg):
        t = i / (nseg - 1)
        a = knot_a + t * 4 * math.pi
        zc = zb + 0.010 + 0.014 * t
        rr = crown_r(zc, a) + rope_r * 0.8
        path.append([cxy[0] + math.sin(a) * rr, cxy[1] - math.cos(a) * rr, zc])
    path = np.array(path)

    def rope(path, radius, plies=3, twist=0.022, sides=10):
        tan = np.gradient(path, axis=0)
        tan /= np.maximum(np.linalg.norm(tan, axis=1, keepdims=True), 1e-9)
        s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))])
        ring_rows = []
        uvr = []
        ref = np.array([0, 0, 1.0])
        for k in range(len(path)):
            e1 = np.cross(tan[k], ref)
            if np.linalg.norm(e1) < 1e-6:
                e1 = np.cross(tan[k], [1.0, 0, 0])
            e1 = unit(e1)
            e2 = np.cross(tan[k], e1)
            row = []
            for j in range(sides + 1):
                phi = 2 * math.pi * j / sides
                rr = radius * (1 + 0.20 * math.cos(plies * phi - 2 * math.pi * s[k] / twist))
                row.append(path[k] + (e1 * math.cos(phi) + e2 * math.sin(phi)) * rr)
                uvr.append((j / sides * 0.03, s[k]))
            ring_rows.append(row)
        rr_ = np.array(ring_rows)
        ii = part.add(rr_.reshape(-1, 3), np.array(uvr), np.tile(head, (rr_.shape[0] * rr_.shape[1], 1))).reshape(rr_.shape[0], sides + 1)
        for k in range(rr_.shape[0] - 1):
            for j in range(sides):
                part.face([ii[k, j], ii[k + 1, j], ii[k + 1, j + 1], ii[k, j + 1]], "M_Leather")
        return ii
    rope(path, rope_r)
    # knot: a short tight loop over both turns
    kc = np.array([cxy[0] + math.sin(knot_a) * (crown_r(zb + 0.017, knot_a) + 0.008), cxy[1] - math.cos(knot_a) * (crown_r(zb + 0.017, knot_a) + 0.008), zb + 0.017])
    out_k = unit(np.array([math.sin(knot_a), -math.cos(knot_a), 0]))
    tang_k = unit(np.array([math.cos(knot_a), math.sin(knot_a), 0]))
    loop = np.array([kc + out_k * 0.004 * math.cos(2 * math.pi * t) + np.array([0, 0, 1.0]) * 0.016 * math.sin(2 * math.pi * t) + tang_k * 0.006 * (t - 0.5)
                     for t in np.linspace(0, 1, 40)])
    rope(loop, rope_r * 1.15)
    # two loose ends: over the brim and hanging past its edge
    for e, off in enumerate((-0.012, 0.012)):
        a = knot_a + off * 3
        jx = int(round(a / (2 * math.pi) * nu)) % nu
        pts = []
        for t in np.linspace(0, 1, 40):
            reach = t * (Wb[jx] + 0.02)
            kk = min(nbr - 1, reach / Wb[jx] * (nbr - 1))
            k0 = int(kk)
            k1 = min(nbr - 1, k0 + 1)
            f = kk - k0
            onb = top_rows[k0][jx] * (1 - f) + top_rows[k1][jx] * f
            if reach > Wb[jx]:
                over = reach - Wb[jx]
                onb = top_rows[-1][jx] + np.array([math.sin(a), -math.cos(a), 0]) * over * 0.3 + np.array([0, 0, -over * 3.2])
            if t < 0.08:
                onb = kc * (1 - t / 0.08) + onb * (t / 0.08)
            pts.append(onb + np.array([0, 0, rope_r * 1.1]) + tang_k * off * 0.4)
        pts = relax(np.array(pts), 3)
        rope(pts, rope_r * 0.85)
    # pushed back on his head, about the band's middle
    ct, st = math.cos(HAT_TILT), math.sin(HAT_TILT)
    yc, zc = float(cxy[1]), zb
    for i, V in enumerate(part.V):
        y, z = V[:, 1] - yc, V[:, 2] - zc
        V2 = V.copy()
        V2[:, 1] = yc + y * ct + z * st
        V2[:, 2] = zc + z * ct - y * st
        part.V[i] = V2
    return part


# ------------------------------------------------------------------ gear (base body space)
def build_gear():
    part = Part("SKM_Ashroad_Gear", ["M_Leather", "M_Cloth", "M_Scarf"])

    def morph_and_weights(points, hip_side):
        near, dd = morph_of_nearest(points, KD_TRUNK)
        w = np.array([weights_trunk_skirt(p, 0.22) for p in points])
        d = {k: dd[k] for k in BODY_MORPHS}
        return w, d

    def box(c, ex, ey, ez, frame, round_r=0.012, nu_=24, nv_=10, uvs=1.0):
        """A soft rounded box (a superellipsoid) centred at c in frame (x side, y out, z up)."""
        pts, uv = [], []
        for i in range(nv_ + 1):
            th = -math.pi / 2 + math.pi * i / nv_
            for j in range(nu_ + 1):
                ph_ = 2 * math.pi * j / nu_
                ct, st = math.cos(th), math.sin(th)
                cp, sp = math.cos(ph_), math.sin(ph_)
                e = 0.28
                fx = np.sign(ct * cp) * abs(ct * cp) ** e
                fy = np.sign(ct * sp) * abs(ct * sp) ** e
                fz = np.sign(st) * abs(st) ** e
                pts.append(c + frame[0] * fx * ex + frame[1] * fy * ey + frame[2] * fz * ez)
                uv.append((j / nu_ * (2 * (ex + ey)) * uvs, i / nv_ * 2 * ez * uvs))
        return np.array(pts), np.array(uv), nu_, nv_

    def grid_part(pts, uv, nu_, nv_, mat, w, d, col=None):
        pts = push_surface(pts, ROBE_BASE, 0.012)
        idx = part.add(pts, uv, w, d, col).reshape(nv_ + 1, nu_ + 1)
        for i in range(nv_):
            for j in range(nu_):
                part.face([idx[i, j], idx[i, j + 1], idx[i + 1, j + 1], idx[i + 1, j]], mat)

    # pouch at his left hip (+X), a little forward
    a = math.radians(42)
    zc = 0.90
    rad = trunk_radius(zc, a) + 0.075
    out = np.array([math.sin(a), -math.cos(a), 0.0])
    sidev = np.array([math.cos(a), math.sin(a), 0.0])
    c = np.array([CENTER[0], CENTER[1], 0]) + out * (rad + 0.028) + np.array([0, 0, zc])
    frame = (sidev, out, np.array([0, 0, 1.0]))
    pts, uv, nu_, nv_ = box(c, 0.072, 0.03, 0.068, frame)
    w, d = morph_and_weights(pts, 1)
    grid_part(pts, uv, nu_, nv_, "M_Leather", w, d)
    # its flap over the front and a strap up to the belt
    fl, fuv, fu, fv = box(c + out * 0.026 + np.array([0, 0, 0.032]), 0.075, 0.008, 0.042, frame)
    w, d = morph_and_weights(fl, 1)
    grid_part(fl, fuv, fu, fv, "M_Leather", w, d)
    st, suv, su, sv = box(c + out * 0.012 + np.array([0, 0, 0.11]), 0.016, 0.006, 0.05, frame)
    w, d = morph_and_weights(st, 1)
    grid_part(st, suv, su, sv, "M_Leather", w, d)

    # drawstring bag at his right front, hanging from a ring at the belt
    a = math.radians(-34)
    out = np.array([math.sin(a), -math.cos(a), 0.0])
    top = np.array([CENTER[0], CENTER[1], 0]) + out * (trunk_radius(0.97, a) + 0.085) + np.array([0, 0, 0.965])
    prof = [(0.008, 0.0), (0.012, -0.012), (0.02, -0.03), (0.040, -0.07), (0.048, -0.10), (0.050, -0.125), (0.044, -0.15), (0.028, -0.168), (0.006, -0.175)]
    segs = 22
    pts, uv = [], []
    for k, (rr, dz) in enumerate(prof):
        for j in range(segs + 1):
            ang = 2 * math.pi * j / segs
            wob = 1 + 0.08 * math.sin(5 * ang + k) * smooth(0.0, 0.05, -dz)
            pts.append(top + np.array([math.cos(ang) * rr * wob, math.sin(ang) * rr * wob * 0.8, dz]))
            uv.append((ang * 0.05, -dz))
    pts = np.array(pts)
    w, d = morph_and_weights(pts, -1)
    grid_part(pts, np.array(uv), segs, len(prof) - 1, "M_Cloth", w, d)
    # the cinched neck: a small leather tie
    tie_pts, tie_uv = [], []
    for k in range(3):
        for j in range(segs + 1):
            ang = 2 * math.pi * j / segs
            tie_pts.append(top + np.array([math.cos(ang) * 0.0135, math.sin(ang) * 0.011, -0.010 - 0.004 * k]))
            tie_uv.append((ang * 0.02, k * 0.004))
    w, d = morph_and_weights(np.array(tie_pts), -1)
    grid_part(np.array(tie_pts), np.array(tie_uv), segs, 2, "M_Leather", w, d)

    # a long strip of light grey cloth from the belt, left of the front, to the knee
    a0 = math.radians(14)
    n = 30
    pts, uv, col = [], [], []
    for k in range(n):
        t = k / (n - 1)
        zz = 1.0 - t * 0.47
        ang = a0 + 0.04 * math.sin(t * 3)
        rr = max(trunk_radius(max(zz, 0.6), ang), trunk_radius(0.9, ang)) + 0.075 + 0.04 * t
        cc = np.array([CENTER[0] + math.sin(ang) * rr, CENTER[1] - math.cos(ang) * rr, zz])
        sv = np.array([math.cos(ang), math.sin(ang), 0.0])
        tw = 0.25 * math.sin(t * 2.5)
        wdt = 0.085 * (1 - 0.2 * t)
        for s_ in (-0.5, 0.5):
            pts.append(cc + sv * s_ * wdt * math.cos(tw) + np.array([math.sin(ang), -math.cos(ang), 0]) * s_ * wdt * math.sin(tw))
            uv.append(((s_ + 0.5) * wdt, -t * 0.47))
            col.append((np.clip((1 - t) * 0.47 / 0.25, 0, 1), 1, 1, 1))
    pts = push_surface(np.array(pts), ROBE_BASE, 0.012)
    w, d = morph_and_weights(pts, 1)
    idx = part.add(pts, np.array(uv), w, d, np.array(col)).reshape(n, 2)
    for k in range(n - 1):
        part.face([idx[k, 0], idx[k, 1], idx[k + 1, 1], idx[k + 1, 0]], "M_Scarf")
    return part


# ------------------------------------------------------------------ build and write
written = []
CLOAK_BASE = None
cloak_g = build_cloak()
_cco, _cw, _cd, _cgm = cloak_g.arrays()
CLOAK_BASE = Surface(_cco, orient_out_base(_cco, [list(map(int, f)) for f in cloak_g.faces]), True)
if "Cloak" in WANT:
    ob, names = write(cloak_g)
    ob.name = "SKM_Ashroad_Cloak"
    ob.data.name = "SKM_Ashroad_Cloak"
    written.append(ob)
    print("PART SKM_Ashroad_Cloak vertices", len(ob.data.vertices), "morphs", names)
cowl_g, cowl_dd = build_cowl()
cco, cfaces = cowl_in_ash(cowl_g, cowl_dd)
COWL_S = Surface(cco, cfaces, True)
COWL_CO, COWL_F = np.array(cco, float), [list(f_) for f_ in cfaces]
if "--sheet-outfit" in sys.argv:
    # the outfit generated from his sheet (Tools/Character/fit_outfit.py) is what he wears now: hair and beard lie on
    # its mantle and stay under its hat (grown against the old cowl and robe, they fanned out over the shoulders and
    # came out through the new hat's drooping brim)
    def _load_piece(name, keyvals):
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"))
        new = set(bpy.data.objects) - before
        mo = [o for o in new if o.type == "MESH"][0]
        me_ = mo.data
        co_ = np.array([mo.matrix_world @ v.co for v in me_.vertices])
        if me_.shape_keys:
            kb = me_.shape_keys.key_blocks
            base_ = np.array([mo.matrix_world @ v.co for v in kb[0].data])
            for k, val in keyvals.items():
                if k in kb:
                    co_ = co_ + val * (np.array([mo.matrix_world @ v.co for v in kb[k].data]) - base_)
        faces_ = [list(pp.vertices) for pp in me_.polygons]
        for o in new:
            bpy.data.objects.remove(o, do_unlink=True)
        return co_, faces_
    _rco2, _rf2 = _load_piece("SKM_Ashroad_Robes", {k: ASH[k] for k in BODY_MORPHS if k in ASH})
    # split into triangles before each is turned away from the skin: orient_out reads a face's first three corners, and
    # a twisted quad at the hood roll's hem kept one half facing his neck; locks 4-8 cm beside the hem were then taken
    # for cloth-covered and draped out level behind him, 30 cm from his neck at the brim's height (a tail from the side)
    _rf2 = [[f[0], f[k], f[k + 1]] for f in _rf2 for k in range(1, len(f) - 1)]
    # and a face standing side-on to the skin (a fold's wall, a ragged tooth's edge: its normal square to the way out
    # from the skin) has no outside: a wall by the roll's hem at his left shoulder blade, facing his spine, threw the
    # locks beside it out behind him. Such faces are left out of the hair's collision only (--hair-cloth-wall <|cos|>)
    _rf2 = orient_out(_rco2, _rf2)
    _wall = float(arg("--hair-cloth-wall", "0.2"))
    if _wall > 0:
        _keep = []
        for f in _rf2:
            c = _rco2[f].mean(0)
            nrm = np.cross(_rco2[f[1]] - _rco2[f[0]], _rco2[f[2]] - _rco2[f[0]])
            loc = BVH_SKIN.find_nearest(Vector(c))[0]
            o_ = c - np.array(loc) if loc is not None else c - np.array([0, 0, c[2]])
            ln = float(np.linalg.norm(nrm) * np.linalg.norm(o_))
            if ln > 1e-12 and abs(float(np.dot(nrm, o_))) / ln >= _wall:
                _keep.append(f)
        print("SHEET OUTFIT: %d of %d cloth triangles stand side-on to the skin, left out of the hair's collision" % (len(_rf2) - len(_keep), len(_rf2)))
        _rf2 = _keep
    COWL_S = Surface(_rco2, _rf2, True)
    COWL_CO, COWL_F = np.array(_rco2, float), [list(f_) for f_ in _rf2]
    ROBE_S = COWL_S
    if "--dump-cowl" in sys.argv:                          # (for checks: the cloth the hair collides with, in Ashroad space)
        np.savez(arg("--dump-cowl", ""), co=np.array(_rco2), f=np.array([list(f_)[:3] for f_ in _rf2]))
    # the collar's rim behind his neck: below it the back locks lie on the mantle (lay_on_mantle)
    _rb = (_rco2[:, 1] > HEAD_C[1] + 0.04) & (np.abs(_rco2[:, 0] - HEAD_C[0]) < 0.08) & (_rco2[:, 2] < EYE_Z)
    BACK_RIM_Z = float(_rco2[_rb, 2].max()) if _rb.any() else None
    if BACK_RIM_Z is not None:
        # the rim's outer edge behind him, per 1 cm of x: how far back the cloth stands round the rim's height
        _rz_ = (_rco2[:, 2] > BACK_RIM_Z - 0.04) & (_rco2[:, 2] < BACK_RIM_Z + 0.06) & (_rco2[:, 1] > HEAD_C[1])
        RIM_X = np.arange(-0.25, 0.2501, 0.01)
        RIM_Y = np.array([_rco2[_rz_ & (np.abs(_rco2[:, 0] - x_) < 0.012), 1].max() if (_rz_ & (np.abs(_rco2[:, 0] - x_) < 0.012)).any()
                          else np.nan for x_ in RIM_X])
        _ok_ = ~np.isnan(RIM_Y)
        RIM_Y = np.interp(RIM_X, RIM_X[_ok_], RIM_Y[_ok_]) if _ok_.any() else None
    _hco, _hf = _load_piece("SKM_Ashroad_OHat", {})
    _hco = _hco * 0.997 + np.array([0.0, 0.0, -0.0293])      # worn as the lookdev and the game set hats (FitHeadwear)
    _below = np.array([HEAD_C[0], HEAD_C[1], HEAD_C[2] - 0.6])
    _hf2 = []
    for f in _hf:
        c = _hco[f].mean(0)
        nrm = np.cross(_hco[f[1]] - _hco[f[0]], _hco[f[2]] - _hco[f[0]])
        _hf2.append(f if np.dot(nrm, _below - c) >= 0 else f[::-1])     # faces look in and down: hair is kept on that side
    NEW_HAT = Surface(_hco, _hf2, True)
    _dh = np.linalg.norm(_hco[:, :2] - HEAD_C[:2], axis=1)
    _ang = np.arctan2(_hco[:, 0] - HEAD_C[0], -(_hco[:, 1] - HEAD_C[1]))
    _bin = ((_ang + math.pi) / (2 * math.pi) * 36).astype(int) % 36
    FOOT = np.full(36, np.nan)
    for b in range(36):
        m = (_bin == b) & (_dh < 0.14) & (_hco[:, 2] > EYE_Z - 0.10)
        if m.sum() >= 3:
            FOOT[b] = float(np.percentile(_hco[m, 2], 3))
    _ok = ~np.isnan(FOOT)
    _xb = np.arange(36)
    FOOT = np.interp(_xb, np.concatenate([_xb[_ok] - 36, _xb[_ok], _xb[_ok] + 36]), np.tile(FOOT[_ok], 3))
    print("SHEET OUTFIT: robes %d vertices, hat %d; hat crown foot %.3f .. %.3f; collar rim behind %s" % (len(_rco2), len(_hco), FOOT.min(), FOOT.max(), BACK_RIM_Z))
    if os.environ.get("HAIR_LOCKS_DEBUG"):
        np.savez(os.environ["HAIR_LOCKS_DEBUG"].replace(".npy", "_outfit.npz"), robes=_rco2, hat=_hco, skin=MA[SKIN])
if "Cowl" in WANT:
    ob, names = write(cowl_g)
    ob.name = "SKM_Ashroad_Cowl"
    ob.data.name = "SKM_Ashroad_Cowl"
    written.append(ob)
    print("PART SKM_Ashroad_Cowl vertices", len(ob.data.vertices), "morphs", names)
if "Hair" in WANT:
    written.append(build_hair().write(True))
if "Beard" in WANT:
    _bp = build_beard()
    written.append(_bp.write(True))
    # the braid, bead and its thong alone, for when the beard itself is strand hair (Tools/Character/groom_export.py)
    _keep = [i for i, m in enumerate(_bp.FM) if _bp.mats[m] != "M_Beard"]
    _used = sorted(set(v for i in _keep for v in _bp.F[i]))
    _map = {v: n for n, v in enumerate(_used)}
    _br = Part("SKM_Ashroad_Braid", _bp.mats)
    _u = np.array(_used)
    _br.add(np.concatenate(_bp.V)[_u], np.concatenate(_bp.UV)[_u], np.concatenate(_bp.W)[_u],
            {k: np.concatenate(v)[_u] for k, v in _bp.D.items()}, np.concatenate(_bp.C)[_u])
    for i in _keep:
        _br.face([_map[v] for v in _bp.F[i]], _bp.mats[_bp.FM[i]])
    written.append(_br.write(True))
if "Hat" in WANT:
    written.append(build_hat().write(False))
if "Gear" in WANT:
    written.append(build_gear().write(False))

os.makedirs(OUT, exist_ok=True)
fbx_cm.to_centimetres(ARM, written)
for ob in written:
    fbx_cm.export(ARM, ob, OUT, colors_type="LINEAR")
    print("EXPORTED", ob.name)
if STRANDS:
    np.savez_compressed(os.path.join(OUT, "ashroad_strands.npz"), names=np.array([x[0] for x in STRANDS]), kind=np.array([x[4] for x in STRANDS]),
                        lens=np.array([len(x[1]) for x in STRANDS]), pts=np.concatenate([x[1] for x in STRANDS]),
                        side=np.concatenate([x[2] for x in STRANDS]), widths=np.concatenate([x[3] for x in STRANDS]))
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "ashroad_build.blend"))
print("ASHROAD_DONE", len(written))
