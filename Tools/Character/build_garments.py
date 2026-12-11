"""Arcane Realms: build the wardrobe around the realistic human (Tools/Character/build_human.py).

    blender -b SourceAssets/Character/human_build.blend -P Tools/Character/build_garments.py -- --out SourceAssets/Character/Garments [--only Robe,Cloak]

Each garment is a skeletal mesh on the mannequin skeleton with:
  * the body's shape morphs (Feminine, Heavy, Muscular ...) so it follows any body the player makes;
  * its own morphs, named as in Core/WWTextiles.h (Length, SleeveWidth, HoodUp, BrimWidth ...): every measurement a
    tailor can change is a morph target, so a design needs no new mesh;
  * UV0 in metres (fabric weave and all-over motifs tile by real size);
  * vertex colour = distance to its edges / 0.25 m (R hem, G cuffs, B collar or hood edge or hat band, A front
    opening): the cloth material draws trim and embroidered bands from it;
  * one material slot, M_Cloth (two-sided; the back face shows the lining colour).

Fitted parts are the body's own skin pushed out along its normals (exact weights and morphs); loose parts (skirts,
bell sleeves, collars, hoods, cloaks, hats) are generated surfaces bridged onto them.
No outside meshes are used: everything is made here, so there is nothing to license.
"""
import heapq
import json
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector, kdtree

ARGV = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []


def arg(name, default=None):
    return ARGV[ARGV.index(name) + 1] if name in ARGV else default


OUT = arg("--out")
ONLY = set(arg("--only", "").split(",")) - {""}
os.makedirs(os.path.join(OUT, "Textures"), exist_ok=True)

ARM = bpy.data.objects["root"]
BODY = bpy.data.objects["SKM_Human_Body"]
BONES = [b.name for b in ARM.data.bones]
BI = {n: i for i, n in enumerate(BONES)}
NB = len(BONES)
J = {b.name: np.array(ARM.matrix_world @ b.head_local) for b in ARM.data.bones}
BODY_MORPHS = ["Feminine", "Older", "Younger", "Heavy", "Slim", "Muscular", "Soft", "LongLimbed", "Bust"]
assert np.allclose(np.array(BODY.matrix_world), np.eye(4), atol=1e-5), "body must be at the origin"

me = BODY.data
NV = len(me.vertices)
CO = np.array([v.co[:] for v in me.vertices])
W = np.zeros((NV, NB))
GN = [g.name for g in BODY.vertex_groups]
for v in me.vertices:
    for g in v.groups:
        W[v.index, BI[GN[g.group]]] = g.weight
DELTA = {}
for k in BODY_MORPHS:
    kb = me.shape_keys.key_blocks.get(k)
    if kb:
        a = np.empty(NV * 3, np.float32)
        kb.data.foreach_get("co", a)
        DELTA[k] = a.reshape(-1, 3) - CO
SKIN = np.zeros(NV, bool)
for p in me.polygons:
    if p.material_index == 0:
        SKIN[list(p.vertices)] = True


def bsum(Wm, pred):
    idx = [i for i, n in enumerate(BONES) if pred(n)]
    return Wm[:, idx].sum(1)


FINGER = ("thumb", "index", "middle", "ring", "pinky")
is_arm = lambda n: any(k in n for k in ("upperarm", "lowerarm", "hand") + FINGER)
is_leg = lambda n: any(k in n for k in ("thigh", "calf", "foot", "ball"))
ARMW = bsum(W, is_arm)
HANDW = bsum(W, lambda n: n.startswith("hand") or any(k in n for k in FINGER))
LEGW = bsum(W, is_leg)
FOOTW = bsum(W, lambda n: n.startswith("foot") or n.startswith("ball"))
HEADW = bsum(W, lambda n: n in ("head", "neck_02"))

# skin vertex kd-trees for loose parts
def kd(mask):
    idx = np.nonzero(mask)[0]
    t = kdtree.KDTree(len(idx))
    for n, i in enumerate(idx):
        t.insert(CO[i], int(i))
    t.balance()
    return t


KD_TRUNK = kd(SKIN & (ARMW < 0.5) & (HEADW < 0.5))
KD_ALL = kd(SKIN)


def smooth(e0, e1, x):
    t = np.clip((np.asarray(x, float) - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def unit(v):
    v = np.asarray(v, float)
    return v / max(np.linalg.norm(v), 1e-9)


# ------------------------------------------------------------------ body cross-sections
def hull2d(pts):
    pts = sorted(set(map(tuple, np.round(pts, 5))))
    if len(pts) < 3:
        return np.array(pts)

    def cross(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    lo, hi = [], []
    for p in pts:
        while len(lo) >= 2 and cross(lo[-2], lo[-1], p) <= 0:
            lo.pop()
        lo.append(p)
    for p in reversed(pts):
        while len(hi) >= 2 and cross(hi[-2], hi[-1], p) <= 0:
            hi.pop()
        hi.append(p)
    return np.array(lo[:-1] + hi[:-1])


def ray_radius(poly, c, ang):
    """Distance from c along direction (sin a, -cos a) (a = 0 front) to the polygon."""
    d = np.array([math.sin(ang), -math.cos(ang)])
    best = 0.0
    n = len(poly)
    for i in range(n):
        p, q = poly[i] - c, poly[(i + 1) % n] - c
        e = q - p
        den = d[0] * e[1] - d[1] * e[0]
        if abs(den) < 1e-12:
            continue
        t = (p[0] * e[1] - p[1] * e[0]) / den
        s = (p[0] * d[1] - p[1] * d[0]) / den
        if t > 0 and -1e-6 <= s <= 1 + 1e-6:
            best = max(best, t)
    return best


CENTER = np.array([0.0, float(J["pelvis"][1])])
_hull_cache = {}


def trunk_radius(z, ang, with_arms=False):
    """Radius of the body (hull, arms excluded unless asked) at height z in direction ang (0 = front, + = left)."""
    key = (round(z, 2), with_arms)
    if key not in _hull_cache:
        m = SKIN & (np.abs(CO[:, 2] - key[0]) < 0.012) & (HEADW < 0.5)
        if not with_arms:
            m &= ARMW < 0.4
        else:
            m &= HANDW < 0.3
        pts = CO[m][:, :2]
        _hull_cache[key] = hull2d(pts) if len(pts) >= 3 else None
    poly = _hull_cache[key]
    if poly is None or len(poly) < 3:
        return 0.05
    return ray_radius(poly, CENTER, ang)


def angle_of(p, c=CENTER):
    return math.atan2(p[0] - c[0], -(p[1] - c[1]))   # 0 front (-Y), +pi/2 left (+X)


# ------------------------------------------------------------------ garment accumulator
class Garment(object):
    def __init__(self, name, slot):
        self.name, self.slot = name, slot
        self.co, self.w, self.frame = [], [], []
        self.d = {k: [] for k in BODY_MORPHS}
        self.gm = {}                     # garment morph -> list of delta arrays (filled per block)
        self.faces = []
        self.tags = {"hem": set(), "cuff": set(), "collar": set(), "front": set(), "seam": set()}
        self.n = 0

    def add(self, co, w, d=None, frame="trunk", gm=None):
        co = np.asarray(co, float).reshape(-1, 3)
        n = len(co)
        self.co.append(co)
        self.w.append(np.asarray(w, float).reshape(n, NB))
        for k in BODY_MORPHS:
            self.d[k].append(np.zeros((n, 3)) if d is None or k not in d else np.asarray(d[k], float).reshape(n, 3))
        for k in set(self.gm) | set(gm or {}):
            if k not in self.gm:
                self.gm[k] = [np.zeros((len(c), 3)) for c in self.co[:-1]]
            self.gm[k].append(np.asarray(gm[k], float).reshape(n, 3) if gm and k in gm else np.zeros((n, 3)))
        self.frame += [frame] * n if isinstance(frame, str) else list(frame)
        base = self.n
        self.n += n
        return np.arange(base, base + n)

    def arrays(self):
        co = np.concatenate(self.co)
        w = np.concatenate(self.w)
        d = {k: np.concatenate(v) for k, v in self.d.items()}
        gm = {k: np.concatenate(v) for k, v in self.gm.items()}
        return co, w, d, gm


def morph_of_nearest(points, tree=KD_ALL):
    """Body-morph deltas and weights of the nearest skin vertex for each point."""
    idx = np.array([tree.find(Vector(p))[1] for p in points])
    return idx, {k: DELTA[k][idx] for k in BODY_MORPHS}


def grid_faces(rows, cols, idx, closed):
    """Quads between consecutive rows of an index grid (rows x cols)."""
    f = []
    cmax = cols if closed else cols - 1
    for r in range(rows - 1):
        for c in range(cmax):
            c2 = (c + 1) % cols
            f.append([idx[r][c], idx[r + 1][c], idx[r + 1][c2], idx[r][c2]])
    return f


# ------------------------------------------------------------------ shells cut from the body
def shell(g, keep, cuts, offset, frame_fn):
    """Adds the body's skin where keep[v] (all corners), cut by planes, pushed out along the normal.
    cuts: (point, normal, restrict(pos, armw_l, armw_r) or None): geometry on the normal's side is removed.
    offset(pos, w) -> metres. Returns (indices in g, boundary loops as lists of g indices)."""
    bm = bmesh.new()
    bm.from_mesh(me)
    deform = bm.verts.layers.deform.active
    shapes = {k: bm.verts.layers.shape.get(k) for k in BODY_MORPHS}
    bm.verts.ensure_lookup_table()
    drop = [f for f in bm.faces if f.material_index != 0 or not all(keep[v.index] for v in f.verts)]
    bmesh.ops.delete(bm, geom=drop, context="FACES_ONLY")
    loose = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=loose, context="VERTS")
    loose_e = [e for e in bm.edges if not e.link_faces]
    bmesh.ops.delete(bm, geom=loose_e, context="EDGES")

    def wvec(v):
        out = np.zeros(NB)
        for gi, wt in v[deform].items():
            out[BI[GN[gi]]] = wt
        return out

    left = [BI[n] for n in BONES if is_arm(n) and n.endswith("_l")]
    right = [BI[n] for n in BONES if is_arm(n) and n.endswith("_r")]
    for pc, pn, restrict in cuts:
        if restrict is None:
            geom = list(bm.verts) + list(bm.edges) + list(bm.faces)
        else:
            ok = set()
            for v in bm.verts:
                wv = wvec(v)
                if restrict(np.array(v.co), wv[left].sum(), wv[right].sum()):
                    ok.add(v)
            fs = [f for f in bm.faces if all(v in ok for v in f.verts)]
            es = {e for f in fs for e in f.edges}
            geom = list(ok) + list(es) + fs
        bmesh.ops.bisect_plane(bm, geom=geom, dist=1e-6, plane_co=Vector(pc), plane_no=Vector(unit(pn)), clear_outer=True)
        loose = [v for v in bm.verts if not v.link_faces]
        bmesh.ops.delete(bm, geom=loose, context="VERTS")
    # keep only the biggest connected pieces (drop crumbs a cut may leave)
    bm.verts.ensure_lookup_table()
    bm.normal_update()
    vs = list(bm.verts)
    vi = {v: i for i, v in enumerate(vs)}
    co = np.array([v.co[:] for v in vs])
    nrm = np.array([v.normal[:] for v in vs])
    wts = np.array([wvec(v) for v in vs])
    s = wts.sum(1, keepdims=True)
    wts = wts / np.maximum(s, 1e-9)
    dd = {k: (np.array([v[shapes[k]][:] for v in vs]) - co) if shapes[k] else np.zeros_like(co) for k in BODY_MORPHS}
    off = np.array([offset(co[i], wts[i]) for i in range(len(vs))])
    co = co + nrm * off[:, None]
    faces = [[vi[v] for v in f.verts] for f in bm.faces]
    # boundary loops
    bnd = {}
    for e in bm.edges:
        if len(e.link_faces) == 1:
            a, b = vi[e.verts[0]], vi[e.verts[1]]
            bnd.setdefault(a, []).append(b)
            bnd.setdefault(b, []).append(a)
    loops, seen = [], set()
    for start in list(bnd):
        if start in seen:
            continue
        loop, prev, cur = [start], None, start
        seen.add(start)
        while True:
            nxt = [x for x in bnd[cur] if x != prev and (x not in seen or (x == start and len(loop) > 2))]
            if not nxt or nxt[0] == start:
                break
            prev, cur = cur, nxt[0]
            loop.append(cur)
            seen.add(cur)
        if len(loop) > 4:
            loops.append(loop)
    bm.free()
    frames = [frame_fn(co[i], wts[i]) for i in range(len(co))]
    idx = g.add(co, wts, dd, frames)
    g.faces += [[idx[i] for i in f] for f in faces]
    return idx, [[int(idx[i]) for i in L] for L in loops]


def neck_cut(drop=0.0):
    a = np.array([0.0, -0.075, 1.475 - drop])
    b = np.array([0.0, 0.065, 1.535])
    d = b - a
    n = np.array([0.0, -d[2], d[1]])
    return (a, n, None)


def elbow_cut(side, along=0.0):
    s = "_l" if side == "l" else "_r"
    sh, el, wr = J["upperarm" + s], J["lowerarm" + s], J["hand" + s]
    if along <= 0:
        return (el, unit(el - sh), (lambda p, l, r, side=side: (l if side == "l" else r) > 0.3))
    p = el + (wr - el) * along
    return (p, unit(wr - el), (lambda p_, l, r, side=side: (l if side == "l" else r) > 0.3))


def wrist_cut(side):
    s = "_l" if side == "l" else "_r"
    el, wr = J["lowerarm" + s], J["hand" + s]
    return (wr - (wr - el) * 0.04, unit(wr - el), (lambda p, l, r, side=side: (l if side == "l" else r) > 0.3))


def trunk_frame(p, w):
    if bsum(w[None], lambda n: is_arm(n) and n.endswith("_l"))[0] > 0.5:
        return "arm_l"
    if bsum(w[None], lambda n: is_arm(n) and n.endswith("_r"))[0] > 0.5:
        return "arm_r"
    return "trunk"


def find_loop(loops, co_all, near, exclude=()):
    best, bd = None, 1e9
    for L in loops:
        if any(L is e for e in exclude):
            continue
        c = co_all[L].mean(0)
        dist = np.linalg.norm(c - near)
        if dist < bd:
            best, bd = L, dist
    return best


def sort_loop_by_angle(L, co_all, c=CENTER):
    """Rotate/reverse a loop so it starts at the back and runs front-ward through the left side."""
    ang = np.array([angle_of(co_all[i], c) for i in L])
    start = int(np.argmax(np.abs(ang)))
    L = L[start:] + L[:start]
    ang = np.roll(ang, -start)
    return L


# ------------------------------------------------------------------ loose parts
def weights_trunk_skirt(p, x_side_share=0.32):
    """A skirt below the hips: mostly the pelvis, a share of the thigh on its side so it swings with the stride."""
    w = np.zeros(NB)
    side = smooth(-0.06, 0.06, p[0])
    share = x_side_share * (0.4 + 0.6 * abs(2 * side - 1))
    w[BI["pelvis"]] = 1.0 - share
    w[BI["thigh_l"]] = share * side
    w[BI["thigh_r"]] = share * (1 - side)
    return w


def skirt(g, top_loop, hem_z0, hem_z1, fullness0, fullness1, ease, rings=22, folds=11, fold_amp=0.012, gm_names=("Length", "Fullness"), drape=False):
    """A skirt from a loop round the waist or hips down to the hem. Morphs: Length (hem_z0 -> hem_z1), Fullness.
    drape: the cloth falls from the widest point above it (hips, bust) instead of following the legs in."""
    co, w, d, gm = g.arrays()
    L = sort_loop_by_angle(list(top_loop), co)
    P0 = co[L]
    ang0 = np.array([angle_of(p) for p in P0])
    # The cut leaves small zigzags in the loop; rings below it get evenly spaced, steadily turning angles.
    steps = (np.diff(np.r_[ang0, ang0[0]]) + math.pi) % (2 * math.pi) - math.pi
    turn = -1.0 if (steps < 0).sum() > (steps > 0).sum() else 1.0
    seg = np.linalg.norm(np.roll(P0, -1, 0) - P0, axis=1)
    cum = np.r_[0.0, np.cumsum(seg)[:-1]] / seg.sum()
    ang = ang0[0] + turn * 2 * math.pi * cum
    W0 = w[L]
    z0 = P0[:, 2]

    def shape(hz, full):
        R = np.zeros((rings, len(L), 3))
        widest = np.zeros(len(L))
        for r in range(rings):
            t = r / (rings - 1)
            for j in range(len(L)):
                z = z0[j] + (hz - z0[j]) * t
                a = ang[j]
                r0 = np.hypot(P0[j, 0] - CENTER[0], P0[j, 1] - CENTER[1])
                body = trunk_radius(min(z, z0[j]), a)
                if drape:
                    widest[j] = body = max(body, widest[j])
                body += ease + 0.025 * smooth(0.0, 0.4, t)
                flare = (0.02 + 0.24 * full) * t ** 1.25 * (1.0 + 0.25 * math.cos(a) ** 2)
                fold = (fold_amp * 0.6 + 0.016 * full) * smooth(0.1, 0.8, t) * (0.5 + 0.5 * math.sin(folds * a + 1.3 * math.sin(3 * a))) * (0.75 + 0.25 * math.sin(4 * a + 2.0))
                rad = max(r0 * (1 - smooth(0, 0.2, t)), body) + flare + fold
                rad = r0 + (rad - r0) * smooth(0.0, 0.12, t) if r == 0 else rad
                R[r, j] = [CENTER[0] + math.sin(a) * rad, CENTER[1] - math.cos(a) * rad, z]
            if r == 0:
                R[r] = P0
        return R
    base = shape(hem_z0, fullness0)
    morphs = {gm_names[0]: shape(hem_z1, fullness0) - base, gm_names[1]: shape(hem_z0, fullness1) - base}
    new = base[1:].reshape(-1, 3)
    near, dd = morph_of_nearest(new, KD_TRUNK)
    ww = np.zeros((len(new), NB))
    for i, p in enumerate(new):
        r = i // len(L) + 1
        t = r / (rings - 1)
        a = smooth(0.0, 0.35, t)
        ww[i] = W0[i % len(L)] * (1 - a) + weights_trunk_skirt(p) * a
    # the hem of a long skirt barely follows body shape below the knee
    idx = g.add(new, ww, dd, "trunk", {k: v[1:].reshape(-1, 3) for k, v in morphs.items()})
    grid = [L] + [list(idx[r * len(L):(r + 1) * len(L)]) for r in range(rings - 1)]
    g.faces += grid_faces(rings, len(L), grid, True)
    g.tags["hem"] |= set(int(i) for i in grid[-1])
    return grid


def sleeve(g, loop, side, end0, end1, bell0, bell1, ease, rings=16, names=("SleeveLength", "SleeveWidth"), fitted_taper=0.74, trail=None):
    """Sleeve from the elbow loop toward the wrist. end = share of elbow->wrist; bell = extra width at the end (m).
    trail = (base, morph) metres the underside hangs below the arm at the end (an elven trailing sleeve); morph "Trail"."""
    s = "_l" if side == "l" else "_r"
    E, H = J["lowerarm" + s], J["hand" + s]
    ax = unit(H - E)
    length = np.linalg.norm(H - E)
    co, w, d, gm = g.arrays()
    L = list(loop)
    P0 = co[L]
    W0 = w[L]
    down = np.array([0, 0, -1.0])
    down = unit(down - ax * np.dot(down, ax))

    Lc = P0.mean(0)

    def shape(end, bell, tr=0.0):
        R = np.zeros((rings, len(L), 3))
        for r in range(rings):
            t = r / (rings - 1)
            sdist = end * length * t
            c = Lc + ax * sdist
            b = bell * smooth(0.15, 1.0, t) ** 1.4
            for j in range(len(L)):
                o = P0[j] - Lc
                o = o - ax * np.dot(o, ax)
                rr = np.linalg.norm(o)
                dirn = o / max(rr, 1e-9)
                fit = rr * (1 + (fitted_taper - 1) * min(sdist / length, 1.0)) + ease * smooth(0, 0.3, t)
                hang = max(np.dot(dirn, down), -0.3)
                target = c + dirn * (fit + b * (0.55 + 0.45 * hang)) + down * b * 0.5
                if tr > 0.0:
                    # the underside falls straight down in a long point, the upper side stays on the arm
                    under = max(np.dot(dirn, down), 0.0) ** 2.2
                    target = target + np.array([0.0, 0.0, -1.0]) * tr * smooth(0.2, 1.0, t) ** 1.7 * under
                follow = P0[j] + ax * sdist
                R[r, j] = follow + (target - follow) * smooth(0.0, 0.45, t)
            if r == 0:
                R[r] = P0
        if trail:
            # a straight sleeve on a bent arm: keep the back of the elbow inside the cloth
            R[1:] = push_out(R[1:].reshape(-1, 3), 0.012).reshape(rings - 1, len(L), 3)
        return R
    tr0 = trail[0] if trail else 0.0
    base = shape(end0, bell0, tr0)
    morphs = {names[0]: shape(end1, bell0, tr0) - base}
    if names[1]:
        morphs[names[1]] = shape(end0, bell1, tr0) - base
    if trail:
        morphs["Trail"] = shape(end0, bell0, trail[1]) - base
    new = base[1:].reshape(-1, 3)
    near, dd = morph_of_nearest(new)
    ww = np.zeros((len(new), NB))
    lw = np.zeros(NB)
    lw[BI["lowerarm" + s]] = 0.7
    lw[BI["lowerarm_twist_01" + s]] = 0.3 if ("lowerarm_twist_01" + s) in BI else 0.0
    lw /= lw.sum()
    for i in range(len(new)):
        t = (i // len(L) + 1) / (rings - 1)
        a = smooth(0.0, 0.4, t)
        ww[i] = W0[i % len(L)] * (1 - a) + lw * a
    idx = g.add(new, ww, dd, "arm" + s, {k: v[1:].reshape(-1, 3) for k, v in morphs.items()})
    grid = [L] + [list(idx[r * len(L):(r + 1) * len(L)]) for r in range(rings - 1)]
    g.faces += grid_faces(rings, len(L), grid, True)
    g.tags["cuff"] |= set(int(i) for i in grid[-1])
    return grid


def collar(g, loop, h0, h1, rings=4, flare=0.012, name="Collar"):
    co, w, d, gm = g.arrays()
    L = sort_loop_by_angle(list(loop), co)
    P0, W0 = co[L], w[L]
    c = P0.mean(0)

    def shape(h):
        R = np.zeros((rings, len(L), 3))
        for r in range(rings):
            t = r / (rings - 1)
            for j in range(len(L)):
                o = P0[j] - c
                o[2] = 0
                R[r, j] = P0[j] + unit(o) * flare * t + np.array([0, 0, h * t])
        return R
    base = shape(h0)
    morph = shape(h1) - base
    new = base[1:].reshape(-1, 3)
    idx = g.add(new, np.tile(W0, (rings - 1, 1)), {k: np.tile(d[k][L], (rings - 1, 1)) for k in BODY_MORPHS}, "trunk",
                {name: morph[1:].reshape(-1, 3)})
    grid = [L] + [list(idx[r * len(L):(r + 1) * len(L)]) for r in range(rings - 1)]
    g.faces += grid_faces(rings, len(L), grid, True)
    g.tags["collar"] |= set(int(i) for i in grid[-1])
    return grid


def hood(g, size0=0.0, size1=1.0, nu=28, nv=14):
    """A hood lying down on the back (base) with a HoodUp morph that raises it round the head, and HoodSize."""
    C = np.array([0.0, 0.012, 1.655])
    nape = np.array([0.0, 0.085, 1.505])

    def up_shape(size):
        P = np.zeros((nv, nu, 3))
        rx, ry, rz = 0.128 + 0.03 * size, 0.150 + 0.04 * size, 0.165 + 0.035 * size
        for i in range(nv):
            v = i / (nv - 1)
            el = math.radians(-50 + 140 * v)       # -50 below the jaw .. 90 over the top
            for j in range(nu):
                u = j / (nu - 1)
                az = math.radians(-138 + 276 * u)    # from the back: 0 = back (+Y)
                x = rx * math.sin(az) * math.cos(el)
                y = ry * math.cos(az) * math.cos(el)
                z = rz * math.sin(el)
                p = C + np.array([x, y, z])
                # the point at the back of the crown
                tip = smooth(0.55, 1.0, v) * smooth(0.6, 1.0, math.cos(az)) * (0.07 + 0.06 * size)
                p += np.array([0, 0.9, 0.35]) * tip
                # the face opening drawn slightly forward, the bottom spread on the shoulders
                edge = smooth(0.75, 1.0, abs(2 * u - 1))
                p += np.array([0, -0.018, 0]) * edge
                low = smooth(0.35, 0.0, v)
                p[0] *= 1 + 0.55 * low
                p[1] = p[1] + (0.03 * low if math.cos(az) > 0 else -0.01 * low)
                P[i, j] = p
        return P

    def down_shape(size):
        """The hood lowered: a soft flap lying on the upper back, its opening edges resting on the shoulders."""
        P = np.zeros((nv, nu, 3))
        for i in range(nv):
            v = i / (nv - 1)
            for j in range(nu):
                u = j / (nu - 1)
                az = math.radians(-138 + 276 * u)
                phi = az * (0.62 - 0.22 * smooth(0.2, 1.0, v))        # spread round the neck, narrowing down the back
                dz = (0.30 + 0.05 * size) * smooth(0.05, 1.0, v) * (0.35 + 0.65 * math.cos(az * 0.5) ** 2)
                rad = 0.095 + 0.05 * smooth(0.0, 0.3, v) + 0.02 * size
                p = np.array([math.sin(phi) * rad * (1 + 0.6 * smooth(0.1, 0.7, v)), nape[1] - 0.06 + math.cos(phi) * rad, 1.50 - dz])
                p[1] += 0.012 * math.sin(v * math.pi) * (1 + size)          # a little body to the folded cloth
                P[i, j] = p
        return P
    base = down_shape(size0)
    up = up_shape(size0)
    big = down_shape(size1)
    flat = base.reshape(-1, 3)
    # keep the lying hood off the back and shoulders
    flat = push_out(flat, 0.03)
    base = flat.reshape(base.shape)
    upf = push_out(up.reshape(-1, 3), 0.025).reshape(up.shape)
    near, dd = morph_of_nearest(flat, KD_TRUNK)
    w = np.zeros((len(flat), NB))
    for i in range(len(flat)):
        v = (i // nu) / (nv - 1)
        w[i, BI["spine_05"]] = 1.0 - 0.6 * smooth(0.1, 0.5, v)
        w[i, BI["neck_01"]] = 0.6 * smooth(0.1, 0.5, v)
    idx = g.add(flat, w, dd, "head", {"HoodUp": (upf - base).reshape(-1, 3), "HoodSize": (big - base).reshape(-1, 3) * 0.6})
    grid = [list(idx[r * nu:(r + 1) * nu]) for r in range(nv)]
    g.faces += grid_faces(nv, nu, grid, False)
    g.tags["collar"] |= set(int(grid[r][0]) for r in range(nv)) | set(int(grid[r][-1]) for r in range(nv))
    return grid


_bvh = None


def push_out(points, gap):
    """Moves points that are inside the body or closer than gap to its skin out along the skin normal."""
    global _bvh
    if _bvh is None:
        from mathutils.bvhtree import BVHTree
        polys = [list(p.vertices) for p in me.polygons if p.material_index == 0]
        _bvh = BVHTree.FromPolygons([Vector(c) for c in CO], polys)
    out = np.array(points, float)
    for i, p in enumerate(out):
        loc, nrm, fi, dist = _bvh.find_nearest(Vector(p))
        if loc is None:
            continue
        side = np.dot(p - np.array(loc), np.array(nrm))
        if side < gap:
            out[i] = np.array(loc) + np.array(nrm) * gap
    return out


def hat(g, h0, h1, w0, w1, nu=48):
    """A pointed hat: brim and cone as one lathe, rigid on the head. Morphs Height, BrimWidth, Droop, Crumple, BrimTilt."""
    zb = 1.716
    C = np.array([0.0, -0.004, zb])
    m = SKIN & (HEADW > 0.5) & (np.abs(CO[:, 2] - zb) < 0.012)
    poly = hull2d(CO[m][:, :2])
    cxy = np.array([0.0, poly[:, 1].mean()])
    rb = np.array([ray_radius(poly, cxy, 2 * math.pi * j / nu) + 0.024 for j in range(nu)])
    nb_rows, nc_rows = 6, 18

    def shape(H, Wb, droop=0.0, crumple=0.0, tilt=0.0):
        rows = []
        for k in range(nb_rows):
            t = 1 - k / (nb_rows - 1)            # 1 at the brim edge, 0 at the band
            row = []
            for j in range(nu):
                a = 2 * math.pi * j / nu
                r = rb[j] + Wb * t
                z = zb - 0.012 * t * t - 0.02 * crumple * t * math.sin(3 * a + 0.5) * t + tilt * 0.06 * t * max(0.0, math.cos(a)) ** 1.5
                row.append([cxy[0] + math.sin(a) * r, cxy[1] - math.cos(a) * r, z])
            rows.append(row)
        for k in range(1, nc_rows):
            t = k / (nc_rows - 1)
            row = []
            for j in range(nu):
                a = 2 * math.pi * j / nu
                r = rb[j] * (1 - t) ** 1.25 * (1 + 0.07 * crumple * math.sin(t * math.pi * 5) * (1 - t))
                y_off = droop * H * 0.55 * t ** 2.4 + crumple * 0.03 * math.sin(t * 7.0) * t
                x_off = crumple * 0.025 * math.sin(t * 5.0 + 1.0) * t
                z = zb + H * t - droop * H * 0.38 * t ** 3.2
                row.append([cxy[0] + math.sin(a) * r + x_off, cxy[1] - math.cos(a) * r + y_off, z])
            rows.append(row)
        return np.array(rows)
    base = shape(h0, w0)
    morphs = {"Height": shape(h1, w0) - base, "BrimWidth": shape(h0, w1) - base, "Droop": shape(h0, w0, droop=1.0) - base,
              "Crumple": shape(h0, w0, crumple=1.0) - base, "BrimTilt": shape(h0, w0, tilt=1.0) - base}
    rows = len(base)
    flat = base.reshape(-1, 3)
    w = np.zeros((len(flat), NB))
    w[:, BI["head"]] = 1.0
    idx = g.add(flat, w, None, "head", {k: v.reshape(-1, 3) for k, v in morphs.items()})
    grid = [list(idx[r * nu:(r + 1) * nu]) for r in range(rows)]
    g.faces += grid_faces(rows, nu, grid, True)
    tip = g.add(base[-1].mean(0)[None] + np.array([[0, 0, 0.004]]), w[:1], None, "head",
                {k: v[-1].mean(0)[None] for k, v in morphs.items()})
    for j in range(nu):
        g.faces.append([grid[-1][j], grid[-1][(j + 1) % nu], int(tip[0])])
    g.tags["hem"] |= set(int(i) for i in grid[0])
    g.tags["collar"] |= set(int(i) for i in grid[nb_rows - 1])
    return grid


def cloak(g, len0, len1, full0, full1, rings=26, nu=44):
    """A cloak from the shoulders, open at the front. Morphs Length, Fullness, Capelet."""
    z_top, z_sh = 1.505, 1.395

    def shape(hz, full, cap=0.0):
        P = np.zeros((rings, nu, 3))
        hz = hz + (1.13 - hz) * cap
        for r in range(rings):
            t = r / (rings - 1)
            if t < 0.18:
                z = z_top + (z_sh - z_top) * (t / 0.18)
            else:
                z = z_sh + (hz - z_sh) * ((t - 0.18) / 0.82)
            span = math.radians(150) - math.radians(80) * smooth(0.12, 0.34, t) * (1 - 0.6 * cap)
            for j in range(nu):
                u = j / (nu - 1)
                a = math.pi + (u * 2 - 1) * span          # pi = back
                with_arms = z > 1.30
                body = trunk_radius(max(z, 0.04), a, with_arms) if z > 1.0 else max(trunk_radius(max(z, 0.04), a), trunk_radius(1.0, a))
                flare = (0.03 + 0.2 * full) * smooth(0.25, 1.0, t) ** 1.2
                fold = (0.01 + 0.025 * full) * smooth(0.3, 0.8, t) * (0.5 + 0.5 * math.sin(9 * a))
                rad = body + 0.04 + 0.02 * smooth(0.0, 0.2, t) + flare + fold
                P[r, j] = [CENTER[0] + math.sin(a) * rad, CENTER[1] - math.cos(a) * rad, z]
        return P
    base = shape(len0, full0)
    morphs = {"Length": shape(len1, full0) - base, "Fullness": shape(len0, full1) - base, "Capelet": shape(len0, full0, 1.0) - base}
    flat = base.reshape(-1, 3)
    near, dd = morph_of_nearest(flat, KD_TRUNK)
    w = np.zeros((len(flat), NB))
    spine = [("spine_05", 1.42), ("spine_04", 1.22), ("spine_03", 1.13), ("spine_01", 1.0), ("pelvis", 0.9)]
    for i, p in enumerate(flat):
        z = p[2]
        if z > 1.40:
            side = smooth(-0.08, 0.08, p[0])
            w[i, BI["spine_05"]] = 0.6
            w[i, BI["clavicle_l"]] = 0.4 * side
            w[i, BI["clavicle_r"]] = 0.4 * (1 - side)
            continue
        tot = 0
        for n, zz in spine:
            k = max(0.0, 1 - abs(z - zz) / 0.18)
            w[i, BI[n]] += k
            tot += k
        if tot == 0:
            w[i] = weights_trunk_skirt(p, 0.22)
        else:
            w[i] /= tot
            low = smooth(0.95, 0.6, z)
            w[i] = w[i] * (1 - low) + weights_trunk_skirt(p, 0.22) * low
    idx = g.add(flat, w, dd, "trunk", {k: v.reshape(-1, 3) for k, v in morphs.items()})
    grid = [list(idx[r * nu:(r + 1) * nu]) for r in range(rings)]
    g.faces += grid_faces(rings, nu, grid, False)
    g.tags["hem"] |= set(int(i) for i in grid[-1])
    g.tags["collar"] |= set(int(i) for i in grid[0])
    g.tags["front"] |= set(int(grid[r][0]) for r in range(rings)) | set(int(grid[r][-1]) for r in range(rings))
    return grid


# ------------------------------------------------------------------ garments
def keep_torso_arms(z_low, hands=False):
    k = SKIN & (HEADW < 0.5) & (CO[:, 2] > z_low - 0.06)
    if not hands:
        k &= HANDW < 0.3
    return k


def robe_like(name, slot, ease, waist_z, hem, full, sleeve_end, bell, collar_h=None, with_hood=False, open_front=False):
    g = Garment(name, slot)
    keep = keep_torso_arms(waist_z) & (LEGW < 0.5)
    cuts = [neck_cut(), elbow_cut("l"), elbow_cut("r"), (np.array([0, 0, waist_z]), np.array([0, 0, -1.0]), None)]
    off = lambda p, w: ease
    idx, loops = shell(g, keep, cuts, off, trunk_frame)
    co = g.arrays()[0]
    waist = find_loop(loops, co, np.array([0, CENTER[1], waist_z]))
    neck = find_loop(loops, co, np.array([0, 0, 1.51]), exclude=[waist])
    el_l = find_loop(loops, co, J["lowerarm_l"], exclude=[waist, neck])
    el_r = find_loop(loops, co, J["lowerarm_r"], exclude=[waist, neck, el_l])
    skirt(g, waist, hem[0], hem[1], full[0], full[1], ease)
    sleeve(g, el_l, "l", sleeve_end[0], sleeve_end[1], bell[0], bell[1], ease)
    sleeve(g, el_r, "r", sleeve_end[0], sleeve_end[1], bell[0], bell[1], ease)
    if collar_h:
        collar(g, neck, collar_h[0], collar_h[1])
    else:
        g.tags["collar"] |= set(neck)
    if with_hood:
        hood(g)
    return g


def tunic(name="Tunic"):
    g = Garment(name, "Body")
    ease = 0.012
    keep = keep_torso_arms(0.95) & (LEGW < 0.5)
    cuts = [neck_cut(0.01), elbow_cut("l"), elbow_cut("r"), (np.array([0, 0, 0.95]), np.array([0, 0, -1.0]), None)]
    idx, loops = shell(g, keep, cuts, lambda p, w: ease, trunk_frame)
    co = g.arrays()[0]
    hip = find_loop(loops, co, np.array([0, CENTER[1], 0.95]))
    neck = find_loop(loops, co, np.array([0, 0, 1.50]), exclude=[hip])
    el_l = find_loop(loops, co, J["lowerarm_l"], exclude=[hip, neck])
    el_r = find_loop(loops, co, J["lowerarm_r"], exclude=[hip, neck, el_l])
    skirt(g, hip, 0.80, 0.42, 0.05, 0.5, ease, rings=12, folds=9, fold_amp=0.005)
    sleeve(g, el_l, "l", 0.08, 0.95, 0.0, 0.0, ease, rings=10, names=("SleeveLength", None), fitted_taper=0.70)
    sleeve(g, el_r, "r", 0.08, 0.95, 0.0, 0.0, ease, rings=10, names=("SleeveLength", None), fitted_taper=0.70)
    g.tags["collar"] |= set(neck)
    return g


def elven_gown():
    """Elven gown: a fitted bodice with a scooped neck, a seam under the bust, a skirt that falls from it to the floor,
    and sleeves close on the upper arm that open into long points hanging below the wrists."""
    g = Garment("ElvenGown", "Body")
    ease = 0.005
    seam_z = 1.23
    keep = keep_torso_arms(seam_z) & (LEGW < 0.5)
    # the seam is level with the elbows: cut the body only, the arms end at the elbow cuts
    cuts = [neck_cut(0.045), elbow_cut("l"), elbow_cut("r"),
            (np.array([0, 0, seam_z]), np.array([0, 0, -1.0]), (lambda p, l, r: l < 0.3 and r < 0.3))]
    idx, loops = shell(g, keep, cuts, lambda p, w: ease, trunk_frame)
    co = g.arrays()[0]
    seam = find_loop(loops, co, np.array([0, CENTER[1], seam_z]))
    neck = find_loop(loops, co, np.array([0, 0, 1.49]), exclude=[seam])
    el_l = find_loop(loops, co, J["lowerarm_l"], exclude=[seam, neck])
    el_r = find_loop(loops, co, J["lowerarm_r"], exclude=[seam, neck, el_l])
    skirt(g, seam, 0.42, 0.015, 0.22, 0.8, 0.008, rings=30, folds=15, fold_amp=0.010, drape=True)
    for side, loop in (("l", el_l), ("r", el_r)):
        sleeve(g, loop, side, 0.85, 1.2, 0.03, 0.10, 0.016, rings=22, fitted_taper=1.0, trail=(0.12, 0.62))
    g.tags["collar"] |= set(neck)
    g.tags["seam"] |= set(seam)
    return g


def trousers():
    g = Garment("Trousers", "Legs")
    keep = SKIN & (LEGW + bsum(W, lambda n: n in ("pelvis", "spine_01")) > 0.5) & (CO[:, 2] < 1.08) & (FOOTW < 0.5) & (ARMW < 0.2)
    cuts = [(np.array([0, 0, 1.02]), np.array([0, 0, 1.0]), None), (np.array([0, 0, 0.11]), np.array([0, 0, -1.0]), None)]
    idx, loops = shell(g, keep, cuts, lambda p, w: 0.008, lambda p, w: "trunk")
    co, w, d, gm = g.arrays()
    # Width: loose legs below the knee (and a little above)
    n = len(co)
    nrm = np.zeros((n, 3))
    for i in range(n):
        o = co[i, :2] - np.array([0.11 if co[i, 0] > 0 else -0.11, CENTER[1]])
        nrm[i, :2] = unit(o)
    widen = (0.045 * smooth(0.85, 0.35, co[:, 2]))[:, None] * nrm
    g.gm["Width"] = [widen]
    for L in loops:
        if co[L, 2].mean() < 0.3:
            g.tags["hem"] |= set(L)
        else:
            g.tags["collar"] |= set(L)
    return g


def boots():
    g = Garment("Boots", "Feet")
    keep = SKIN & (LEGW > 0.5) & (CO[:, 2] < 0.46)
    cuts = [(np.array([0, 0, 0.40]), np.array([0, 0, 1.0]), None)]

    def off(p, w):
        return 0.016 + 0.006 * smooth(0.03, 0.0, p[2])
    idx, loops = shell(g, keep, cuts, off, lambda p, w: "trunk")
    co = g.arrays()[0]
    for L in loops:
        g.tags["hem"] |= set(L)
    # Cuff: the top flares and rolls a little; Height: the top comes down to the ankle
    n = len(co)
    cuff = np.zeros((n, 3))
    height = np.zeros((n, 3))
    for i in range(n):
        o = co[i, :2] - np.array([0.13 if co[i, 0] > 0 else -0.13, 0.0])
        cuff[i, :2] = unit(o) * 0.018 * smooth(0.33, 0.40, co[i, 2])
    g.gm["Cuff"] = [cuff]
    return g


def band(name, slot, z0, z1, gap, frame="trunk"):
    g = Garment(name, slot)
    keep = SKIN & (ARMW < 0.3) & (CO[:, 2] > z0 - 0.04) & (CO[:, 2] < z1 + 0.04) & (HANDW < 0.1)
    cuts = [(np.array([0, 0, z1]), np.array([0, 0, 1.0]), None), (np.array([0, 0, z0]), np.array([0, 0, -1.0]), None)]
    idx, loops = shell(g, keep, cuts, lambda p, w: gap, lambda p, w: frame)
    co = g.arrays()[0]
    for L in loops:
        g.tags["hem" if co[L, 2].mean() < (z0 + z1) / 2 else "collar"] |= set(L)
    return g


def waistcoat():
    g = Garment("Waistcoat", "Body")
    keep = SKIN & (ARMW < 0.35) & (HEADW < 0.5) & (CO[:, 2] > 0.93) & (LEGW < 0.5)
    cuts = [neck_cut(0.06), (np.array([0, 0, 0.97]), np.array([0, 0, -1.0]), None)]
    shell(g, keep, cuts, lambda p, w: 0.02, lambda p, w: "trunk")
    co = g.arrays()[0]
    g.tags["hem"] |= set(np.nonzero(co[:, 2] < 0.99)[0].tolist())
    return g


def build_all():
    out = {}

    def want(n):
        return not ONLY or n in ONLY
    if want("Robe"):
        out["Robe"] = robe_like("Robe", "Outer", 0.026, 1.0, (0.50, 0.05), (0.15, 0.9), (0.5, 1.15), (0.06, 0.30), collar_h=(0.008, 0.07))
    if want("TravelRobe"):
        out["TravelRobe"] = robe_like("TravelRobe", "Outer", 0.026, 1.0, (0.55, 0.12), (0.1, 0.7), (0.55, 1.1), (0.03, 0.22), with_hood=True)
    if want("Dress"):
        out["Dress"] = robe_like("Dress", "Body", 0.014, 1.04, (0.55, 0.05), (0.2, 1.0), (0.5, 1.15), (0.0, 0.28))
    if want("ElvenGown"):
        out["ElvenGown"] = elven_gown()
    if want("Tunic"):
        out["Tunic"] = tunic()
    if want("Trousers"):
        out["Trousers"] = trousers()
    if want("Boots"):
        out["Boots"] = boots()
    if want("Belt"):
        out["Belt"] = band("Belt", "Waist", 0.985, 1.045, 0.038)
    if want("Waistcoat"):
        out["Waistcoat"] = waistcoat()
    if want("Cloak"):
        g = Garment("Cloak", "Cloak")
        cloak(g, 0.72, 0.07, 0.1, 0.8)
        hood(g)
        out["Cloak"] = g
    if want("PointedHat"):
        g = Garment("PointedHat", "Head")
        hat(g, 0.26, 0.50, 0.07, 0.24)
        out["PointedHat"] = g
    if want("WideBrimHat"):
        g = Garment("WideBrimHat", "Head")
        hat(g, 0.19, 0.40, 0.15, 0.32)
        out["WideBrimHat"] = g
    return out


# ------------------------------------------------------------------ write meshes
def distances(co, faces, seeds):
    n = len(co)
    adj = [dict() for _ in range(n)]
    for f in faces:
        for a, b in zip(f, f[1:] + f[:1]):
            dlen = float(np.linalg.norm(co[a] - co[b]))
            adj[a][b] = dlen
            adj[b][a] = dlen
    dist = np.full(n, 9.0)
    h = []
    for s in seeds:
        dist[s] = 0.0
        h.append((0.0, s))
    heapq.heapify(h)
    while h:
        dcur, v = heapq.heappop(h)
        if dcur > dist[v] or dcur > 0.6:
            continue
        for u, l in adj[v].items():
            nd = dcur + l
            if nd < dist[u]:
                dist[u] = nd
                heapq.heappush(h, (nd, u))
    return dist


FRAME_AX = {}
for s in ("l", "r"):
    sh = J["upperarm_" + s]
    FRAME_AX["arm_" + s] = (sh, unit(J["hand_" + s] - sh))


def uv_of(p, frame):
    if frame == "trunk":
        a = angle_of(p)
        return a * 0.17, p[2]
    if frame == "head":
        c = np.array([0.0, 0.0, 1.66])
        a = math.atan2(p[0], -p[1])
        return a * 0.12, p[2]
    o, ax = FRAME_AX[frame]
    q = p - o
    along = np.dot(q, ax)
    perp = q - ax * along
    ref = unit(np.cross(ax, [0, 0, 1.0]))
    ref2 = np.cross(ax, ref)
    a = math.atan2(np.dot(perp, ref), np.dot(perp, ref2))
    return a * 0.05, -along


def write(g):
    co, w, d, gm = g.arrays()
    n = len(co)
    faces = [list(map(int, f)) for f in g.faces]
    # orientation: each connected piece faces away from the body
    parent = list(range(n))

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a
    for f in faces:
        for v in f[1:]:
            ra, rb = find(f[0]), find(v)
            if ra != rb:
                parent[ra] = rb
    piece = np.array([find(i) for i in range(n)])
    w = w / np.maximum(w.sum(1, keepdims=True), 1e-9)
    mesh = bpy.data.meshes.new("SKM_Garment_" + g.name)
    mesh.from_pydata([tuple(v) for v in co], [], faces)
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.faces.ensure_lookup_table()
    score = {}
    for f in bm.faces:
        c = f.calc_center_median()
        if _bvh is None:
            push_out(np.zeros((1, 3)), 0.0)
        loc, nrm, fi, dist = _bvh.find_nearest(c)
        out = np.array(c) - np.array(loc) if loc is not None else np.zeros(3)
        if np.linalg.norm(out) < 1e-6:
            out = np.array(c) - np.array([0, 0, c.z])
        key = piece[f.verts[0].index]
        score[key] = score.get(key, 0.0) + float(np.dot(np.array(f.normal), unit(out)))
    flip = [f for f in bm.faces if score.get(piece[f.verts[0].index], 0.0) < 0]
    bmesh.ops.reverse_faces(bm, faces=flip)
    bm.to_mesh(mesh)
    bm.free()
    uvl = mesh.uv_layers.new(name="UVMap")
    for p in mesh.polygons:
        p.use_smooth = True
        first = None
        for l in p.loop_indices:
            vi = mesh.loops[l].vertex_index
            fr = g.frame[mesh.polygons[p.index].vertices[0]]
            u, v = uv_of(co[vi], fr)
            per = 2 * math.pi * (0.17 if fr == "trunk" else 0.12 if fr == "head" else 0.05)
            if first is None:
                first = u
            else:
                while u - first > per / 2:
                    u -= per
                while first - u > per / 2:
                    u += per
            uvl.data[l].uv = (u, v)
    # edge distances -> vertex colour
    col = np.ones((n, 4))
    for ch, tag in enumerate(("hem", "cuff", "collar", "front")):
        seeds = sorted(g.tags[tag])
        if seeds:
            col[:, ch] = np.clip(distances(co, faces, seeds) / 0.25, 0, 1)
    # a second UV set carries the distance to an inner seam (the gown's under-bust line); 1 = far from any
    seamd = np.ones(n)
    if g.tags["seam"]:
        seamd = np.clip(distances(co, faces, sorted(g.tags["seam"])) / 0.25, 0, 1)
    uv2 = mesh.uv_layers.new(name="Seam")
    for p in mesh.polygons:
        for l in p.loop_indices:
            uv2.data[l].uv = (float(seamd[mesh.loops[l].vertex_index]), 0.0)
    attr = mesh.color_attributes.new("Col", "BYTE_COLOR", "POINT")
    for i in range(n):
        attr.data[i].color = tuple(float(x) for x in col[i])
    mat = bpy.data.materials.get("M_Cloth") or bpy.data.materials.new("M_Cloth")
    mesh.materials.append(mat)
    ob = bpy.data.objects.new(mesh.name, mesh)
    bpy.context.scene.collection.objects.link(ob)
    for bi, bn in enumerate(BONES):
        idx = np.nonzero(w[:, bi] > 1e-4)[0]
        if len(idx):
            vg = ob.vertex_groups.new(name=bn)
            for i in idx:
                vg.add([int(i)], float(w[i, bi]), "REPLACE")
    ob.shape_key_add(name="Basis")
    names = []
    for k in BODY_MORPHS + sorted(gm):
        D = d[k] if k in d else gm[k]
        if np.abs(D).max() < 1e-5:
            continue
        kb = ob.shape_key_add(name=k)
        kb.value = 0.0
        kb.data.foreach_set("co", (co + D).astype(np.float32).ravel())
        names.append(k)
    ob.parent = ARM
    mod = ob.modifiers.new("Armature", "ARMATURE")
    mod.object = ARM
    return ob, names


# ------------------------------------------------------------------ weave textures (made here, no outside images)
def weave_textures():
    size = 512

    def save(name, rgb):
        img = bpy.data.images.new(name, size, size, alpha=False)
        px = np.ones((size, size, 4), np.float32)
        px[:, :, :3] = rgb
        img.pixels.foreach_set(px[::-1].ravel())
        img.filepath_raw = os.path.join(OUT, "Textures", name + ".png")
        img.file_format = "PNG"
        img.save()

    def to_normal(h, strength):
        gy, gx = np.gradient(h)
        nx, ny = -gx * strength, gy * strength
        nz = np.ones_like(h)
        l = np.sqrt(nx * nx + ny * ny + nz * nz)
        return np.stack([nx / l * 0.5 + 0.5, ny / l * 0.5 + 0.5, nz / l * 0.5 + 0.5], -1)

    rng = np.random.default_rng(7)
    y, x = np.mgrid[0:size, 0:size] / size
    weaves = {"Plain": [[1, 0], [0, 1]], "Twill": [[1, 1, 0, 0], [0, 1, 1, 0], [0, 0, 1, 1], [1, 0, 0, 1]],
              "Satin": [[1 if (c * 2) % 5 == r else 0 for c in range(5)] for r in range(5)]}
    threads = 40
    jitter_u = rng.normal(0, 1, size)
    for name, pat in weaves.items():
        k = len(pat)
        cells = threads - threads % k
        gx, gy = x * cells, y * cells
        ci, cj = np.floor(gx).astype(int), np.floor(gy).astype(int)
        a, b = gx - ci, gy - cj
        up = np.array(pat)[cj % k, ci % k] == 1
        if name == "Satin":
            up = ~up
        pw = np.sqrt(np.clip(1 - (2 * a - 1) ** 2, 0, 1))
        pf = np.sqrt(np.clip(1 - (2 * b - 1) ** 2, 0, 1))
        h = np.where(up, 0.55 + 0.45 * pw * (0.85 + 0.15 * np.sin(b * math.pi)), 0.55 + 0.45 * pf * (0.85 + 0.15 * np.sin(a * math.pi)))
        h += 0.04 * np.sin(gy * 0.37 + np.sin(gx * 0.11) * 3)
        slub = np.interp(np.arange(size), np.arange(size), np.convolve(jitter_u, np.ones(9) / 9, "same"))
        h += 0.03 * slub[None, :]
        save("T_Weave_" + name + "_N", to_normal(h, 6.0))
        save("T_Weave_" + name + "_H", np.repeat(np.clip(h, 0, 1)[:, :, None], 3, -1))
    # felt (hats) and leather
    noise = rng.normal(0, 1, (size, size))
    for blur in (3, 9):
        ker = np.ones(blur) / blur
        noise = np.apply_along_axis(lambda r: np.convolve(np.concatenate([r[-blur:], r, r[:blur]]), ker, "same")[blur:-blur], 1, noise)
        noise = np.apply_along_axis(lambda r: np.convolve(np.concatenate([r[-blur:], r, r[:blur]]), ker, "same")[blur:-blur], 0, noise)
    h = (noise - noise.min()) / (noise.max() - noise.min())
    save("T_Weave_Felt_N", to_normal(h, 3.0))
    save("T_Weave_Felt_H", np.repeat(h[:, :, None], 3, -1))
    pts = rng.random((180, 2))
    cell = np.full((size, size), 9.0)
    for p in pts:
        for ox in (-1, 0, 1):
            for oy in (-1, 0, 1):
                cell = np.minimum(cell, np.hypot(x - p[0] - ox, y - p[1] - oy))
    hl = np.clip(cell * 12, 0, 1) ** 0.5 + 0.15 * h
    save("T_Weave_Leather_N", to_normal(hl, 2.5))
    save("T_Weave_Leather_H", np.repeat(np.clip(hl, 0, 1)[:, :, None], 3, -1))


# ------------------------------------------------------------------ main
garments = build_all()
manifest = {"garments": {}, "body_morphs": BODY_MORPHS, "textures": []}
written = {name: write(g) for name, g in garments.items()}
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fbx_cm
fbx_cm.to_centimetres(ARM, [ob for ob, _ in written.values()])
for name, g in garments.items():
    ob, names = written[name]
    fbx_cm.export(ARM, ob, OUT, colors_type="LINEAR")
    manifest["garments"][name] = {"asset": ob.name, "slot": g.slot, "morphs": names, "vertices": len(ob.data.vertices),
                                  "triangles": sum(len(p.vertices) - 2 for p in ob.data.polygons)}
    print("GARMENT", name, len(ob.data.vertices), names)
if not ONLY:
    weave_textures()
manifest["textures"] = sorted(f for f in os.listdir(os.path.join(OUT, "Textures")))
mp = os.path.join(OUT, "garment_manifest.json")
if ONLY and os.path.exists(mp):
    old = json.load(open(mp))
    old["garments"].update(manifest["garments"])
    manifest["garments"] = old["garments"]
json.dump(manifest, open(mp, "w"), indent=1)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "garments_build.blend"))
print("GARMENTS_DONE", len(garments))
