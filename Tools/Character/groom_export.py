"""Arcane Realms: strand hair (an Unreal groom) from a wizard's hair and beard cards.

    blender -b -P Tools/Character/groom_export.py -- <strands.npz> <out_dir> [--name Ashroad] [--density 1.0]

build_ashroad.py saves the line, sideways direction, width and kind of every card it makes (ashroad_strands.npz,
in his own body's space, metres, bind pose). Here each card becomes a lock of real strands: spread across the card's
width and a little in depth, gathered towards the lock's middle at the tip (clumping), each with its own length, slight
frizz and stray hairs. Written as Alembic curves in centimetres (GR_<Name>_Hair.abc, GR_<Name>_Beard.abc, without the
braid, bead and tassel ends, which stay meshes), for Unreal's Alembic groom importer. The groom rides on the head bone
(the lookdev attaches it rigidly; positions are already where his head is in the bind pose).

Kinds (as on the cards): 0 dense lock, 1 lock, 2 wisp, 3 stray.
"""
import math
import os
import sys

import bpy
import numpy as np

argv = sys.argv[sys.argv.index("--") + 1:]
SRC, OUT = argv[0], argv[1]


def arg(n, d=None):
    return argv[argv.index(n) + 1] if n in argv else d


NAME = arg("--name", "Ashroad")
DENS = float(arg("--density", "1.0"))
rng = np.random.default_rng(int(arg("--seed", "11")))
os.makedirs(OUT, exist_ok=True)
Z = np.load(SRC)
names, kinds, lens = Z["names"], Z["kind"], Z["lens"]
P, SD, WD = Z["pts"], Z["side"], Z["widths"]
starts = np.concatenate([[0], np.cumsum(lens)[:-1]])


def resample(pts, m):
    seg = np.linalg.norm(np.diff(pts, axis=0), axis=1)
    s = np.concatenate([[0], np.cumsum(seg)])
    ss = np.linspace(0, s[-1], m)
    return np.stack([np.interp(ss, s, pts[:, k]) for k in range(3)], 1), s[-1]


def smooth_noise(n, k, scale):
    """n samples of a smooth random curve (k control points), amplitude ~scale."""
    c = rng.normal(0, scale, (k, 3))
    t = np.linspace(0, k - 1, n)
    return np.stack([np.interp(t, np.arange(k), c[:, j]) for j in range(3)], 1)


def strands_of(part):
    out_pts, out_rad = [], []
    for ci in np.nonzero(names == part)[0]:
        a, n = starts[ci], lens[ci]
        pts, side, wid, kind = P[a:a + n], SD[a:a + n], WD[a:a + n], kinds[ci]
        if n < 3:
            continue
        tan = np.gradient(pts, axis=0)
        tan /= np.maximum(np.linalg.norm(tan, axis=1, keepdims=True), 1e-9)
        nrm = np.cross(side, tan)
        nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-9)
        per_cm = {0: 22.0, 1: 18.0, 2: 10.0, 3: 5.0}[int(kind)] * DENS
        count = max(2, int(round(float(wid.mean()) * 100.0 * per_cm)))
        length = float(np.sum(np.linalg.norm(np.diff(pts, axis=0), axis=1)))
        m = max(6, min(40, int(length / 0.008)))
        t = np.linspace(0, 1, n)
        clump = {0: 0.55, 1: 0.65, 2: 0.75, 3: 0.3}[int(kind)]
        for s_ in range(count):
            u = rng.uniform(-0.5, 0.5)
            dpt = rng.normal(0, 0.22)
            keep = rng.uniform(0.72, 1.0) if kind < 3 else rng.uniform(0.5, 1.0)
            # across the card, gathered towards the middle at the tip
            gather = 1.0 - clump * np.clip((t - 0.35) / 0.65, 0, 1) ** 1.4
            off = side * (u * wid * gather)[:, None] + nrm * (dpt * wid * 0.35 * gather)[:, None]
            q = pts + off
            # frizz: each hair wanders a little off its lock, more towards the tip
            fr = smooth_noise(n, max(3, n // 6), 0.0012 + 0.0016 * (kind >= 2)) * (0.3 + t[:, None])
            q = q + fr
            if rng.random() < 0.035:                      # a stray hair standing off the lock
                q = q + nrm * (rng.uniform(0.002, 0.008) * t ** 1.5)[:, None]
            cut = max(3, int(round(n * keep)))
            q, L = resample(q[:cut], max(5, int(m * keep)))
            out_pts.append(q)
            k_ = len(q)
            tt = np.linspace(0, 1, k_)
            out_rad.append(0.000040 * (1.0 - 0.75 * tt ** 1.5))
    return out_pts, out_rad


def write(part, label):
    pts, rad = strands_of(part)
    if not pts:
        print("GROOM", label, "no strands")
        return
    cv = bpy.data.hair_curves.new(label)
    cv.add_curves([len(p) for p in pts])
    cv.set_types(type="POLY")                             # linear: the Alembic groom importer chokes on Catmull-Rom knots
    allp = np.concatenate(pts) * 100.0                     # centimetres
    allr = np.concatenate(rad) * 100.0
    cv.attributes["position"].data.foreach_set("vector", allp.astype(np.float32).ravel())
    r = cv.attributes.get("radius") or cv.attributes.new("radius", "FLOAT", "POINT")
    r.data.foreach_set("value", allr.astype(np.float32))
    ob = bpy.data.objects.new(label, cv)
    bpy.context.scene.collection.objects.link(ob)
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    path = os.path.join(OUT, label + ".abc")
    bpy.ops.wm.alembic_export(filepath=path, selected=True, start=1, end=1)
    print("GROOM", label, len(pts), "strands", len(allp), "points ->", path, os.path.getsize(path) // 1024, "KB")
    bpy.data.objects.remove(ob, do_unlink=True)


bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.scale_length = 0.01
write("SKM_%s_Hair" % NAME, "GR_%s_Hair" % NAME)
write("SKM_%s_Beard" % NAME, "GR_%s_Beard" % NAME)
