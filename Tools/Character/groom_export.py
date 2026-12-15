"""Arcane Realms: strand hair (an Unreal groom) from a wizard's hair and beard cards.

    blender -b -P Tools/Character/groom_export.py -- <strands.npz> <out_dir> [--name Ashroad] [--density 1.0]

build_ashroad.py saves the line, sideways direction, width and kind of every card it makes (ashroad_strands.npz,
in his own body's space, metres, bind pose). Here each card becomes a lock of real strands: spread across the card's
width and a little in depth, gathered towards the lock's middle at the tip (clumping), each with its own length, slight
frizz and stray hairs. Written as Alembic curves in centimetres (GR_<Name>_Hair.abc, GR_<Name>_Beard.abc, without the
braid, bead and tassel ends, which stay meshes; GR_<Name>_Moustache when the moustache's cards are named apart;
GR_<Name>_Brows: the beard's cards rooted above --brows-above metres, the brows, a groom of their own so the game can
hide his beard for another without taking his brows; --brows-in-beard keeps them in the beard), for Unreal's
Alembic groom importer. The groom rides on the head bone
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


# the head hair's locks crisper than the beard's (the sheet's hair hangs in clean S-waved locks; with the beard's frizz
# and a gather only near the tip it read as a frizzy mass from behind): --hair-frizz scales its frizz, --hair-gather-from
# is where along the lock its hairs start drawing together, --hair-pt-step / --hair-pt-max sample it finer (3.5 cm waves)
HAIR_FRIZZ = float(arg("--hair-frizz", "0.45"))
HAIR_GATHER_FROM = float(arg("--hair-gather-from", "0.04"))
HAIR_GATHER_LEN = float(arg("--hair-gather-len", "0.18"))
HAIR_CLUMP = float(arg("--hair-clump", "0.68"))
# the locks down his back thinner and sparser still (from behind, hundreds of full locks crossing to the V's point
# matted into a fleece; the sheet shows separate ropes with the hood dark between them)
# (at half density in every lock they still crossed ten deep and read as fleece, and each rope of 38 hairs was half
# see-through): only --hair-back-keep of the back locks are drawn, each fuller (--hair-back-density of the front's
# hairs per cm), round in section and its hairs a little thicker (--hair-back-radius, metres)
HAIR_BACK_KEEP = float(arg("--hair-back-keep", "0.35"))
HAIR_BACK_DENS = float(arg("--hair-back-density", "1.25"))
HAIR_BACK_CLUMP = float(arg("--hair-back-clump", "0.80"))
HAIR_BACK_RAD = float(arg("--hair-back-radius", "0.00006"))
# and calmer: from behind, frizz and strays on every lock made a cotton-wool mass in Unreal (the sheet's locks are clean)
HAIR_BACK_FRIZZ = float(arg("--hair-back-frizz", "0.2"))
HAIR_BACK_STRAY = float(arg("--hair-back-stray", "0.01"))
HAIR_PT_STEP = float(arg("--hair-pt-step", "0.004"))
HAIR_PT_MAX = int(arg("--hair-pt-max", "140"))


def strands_of(part):
    out_pts, out_rad = [], []
    is_hair = part.endswith("_Hair")
    # a moustache is combed and short: less frizz and few strays (strays stood up out of its top edge as fuzz)
    is_mous = part.endswith("_Moustache")
    # (at 0.55 frizz its hairs were straight and parallel, a push-broom: the portrait's are wiry)
    mous_frizz = float(arg("--mous-frizz", "1.0")) if is_mous else 1.0
    mous_stray = float(arg("--mous-stray", "0.015")) if is_mous else 0.035
    # its hairs gather into locks from a third of the way down (the portrait: wavy grey locks with dark gaps between them;
    # loose hairs (0.45) read as a flat brush of felt)
    mous_clump = float(arg("--mous-clump", "1.3")) if is_mous else 1.0
    # hairs started at random points a little way down their card: every hair of a card began on one level line, and the
    # moustache's top edge (and the beard's under the lower lip) was a fence of roots; their own random stream
    trim_rng = np.random.default_rng(11)
    trim_mous = float(arg("--mous-root-trim", "0.0012")) if is_mous else 0.0
    mous_taper = float(arg("--mous-root-taper", "0.25"))
    lip_zone = [float(v) for v in arg("--lip-zone", "1.519,1.552,0.05").split(",")]
    trim_lip = float(arg("--lip-root-trim", "0.006")) if part.endswith("_Beard") else 0.0
    out_card = []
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
        wmean = float(wid.mean())
        if part.endswith("_Beard") and "--beard-point-mean" not in argv:
            # its width averaged along its length, not over its points: a card whose root turn was cut into 2 mm steps has
            # many narrow points by the root, and averaged by point it got 8 % fewer hairs (the beard by the mouth thinned)
            sl = np.linalg.norm(np.diff(pts, axis=0), axis=1)
            if sl.sum() > 0:
                wmean = float(np.sum(0.5 * (wid[1:] + wid[:-1]) * sl) / sl.sum())
        count = max(2, int(round(wmean * 100.0 * per_cm)))
        length = float(np.sum(np.linalg.norm(np.diff(pts, axis=0), axis=1)))
        crisp = is_hair and "--hair-old" not in argv
        backlock = crisp and pts[-1, 1] > 0.05 and pts[-1, 2] < 1.52
        if backlock:
            if (ci * 0.6180339887) % 1.0 >= HAIR_BACK_KEEP:
                continue
            count = max(2, int(round(count * HAIR_BACK_DENS)))
        m = max(6, min(HAIR_PT_MAX, int(length / HAIR_PT_STEP))) if crisp else max(6, min(40, int(length / 0.008)))
        if not crisp and "--short-old" not in argv:
            m = max(m, min(16, int(length / 0.0025)))     # short hairs (moustache, brows) a point every 2.5 mm: 6 points bent them in corners
        t = np.linspace(0, 1, n)
        clump = {0: 0.55, 1: 0.65, 2: 0.75, 3: 0.3}[int(kind)]
        trim = trim_mous
        if trim_lip > 0 and abs(pts[0, 0]) < lip_zone[2] and lip_zone[0] < pts[0, 2] < lip_zone[1] and pts[0, 1] < -0.09:
            trim = trim_lip
        for s_ in range(count):
            u = rng.uniform(-0.5, 0.5)
            dpt = rng.normal(0, 0.22)
            keep = rng.uniform(0.72, 1.0) if kind < 3 else rng.uniform(0.5, 1.0)
            if crisp:
                # a lock keeps its body: most hairs run nearly its whole length, a few end early
                keep = rng.uniform(0.85, 1.0) if (kind < 3 and rng.random() < 0.8) else keep
                # drawn into a rope a third of the card wide within the first fifth of its length (the sheet's locks are
                # about a centimetre thick, their waves as deep: a gather only towards the tip left a fleece)
                g0 = HAIR_GATHER_FROM
                cl_ = (HAIR_BACK_CLUMP if backlock else HAIR_CLUMP) if kind < 2 else clump
                gather = 1.0 - cl_ * np.clip((t - g0) / HAIR_GATHER_LEN, 0, 1) ** 0.8
            else:
                # across the card, gathered towards the middle at the tip
                g_from = 0.2 if is_mous else 0.35
                gather = 1.0 - min(0.92, clump * mous_clump) * np.clip((t - g_from) / (1 - g_from), 0, 1) ** (1.0 if is_mous else 1.4)
            if backlock:
                dpt = rng.normal(0, 0.29)                 # as deep as wide: a rope, not a ribbon
            off = side * (u * wid * gather)[:, None] + nrm * (dpt * wid * (1.0 if backlock else 0.35) * gather)[:, None]
            q = pts + off
            # frizz: each hair wanders a little off its lock, more towards the tip
            fr = smooth_noise(n, max(3, int(length / 0.08)) if crisp else max(3, n // 6), 0.0012 + 0.0016 * (kind >= 2)) * (0.3 + t[:, None])
            if crisp:
                fr = fr * ((HAIR_BACK_FRIZZ if backlock else HAIR_FRIZZ) if kind < 2 else 0.8)
            q = q + fr * mous_frizz
            if rng.random() < (HAIR_BACK_STRAY if backlock else mous_stray):     # a stray hair standing off the lock
                q = q + nrm * (rng.uniform(0.002, 0.008) * t ** 1.5)[:, None]
            if is_mous and "--mous-rise" not in argv:
                # a moustache hair hangs from its root: spread across its card's width (a card running sideways stands its
                # width up the lip) and frizzed, a few rose 1 to 2 mm toward the nostrils, a fringe of bristles standing up
                q[:, 2] = np.minimum.accumulate(q[:, 2])
            cut = max(3, int(round(n * keep)))
            if trim > 0 and trim_rng.random() < 0.8:
                qf, Lf = resample(q[:cut], max(12, 4 * int(m * keep)))
                cl = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(qf, axis=0), axis=1))])
                k0 = int(np.searchsorted(cl, trim_rng.uniform(0, trim) * min(1.0, Lf / 0.02)))
                q = qf[min(k0, len(qf) - 4):]
                cut = len(q)
            q, L = resample(q[:cut], max(5, int(m * keep)))
            out_pts.append(q)
            k_ = len(q)
            tt = np.linspace(0, 1, k_)
            rad = (HAIR_BACK_RAD if backlock else 0.000040) * (1.0 - 0.75 * tt ** 1.5)
            if is_mous and mous_taper > 0:
                # a moustache hair grows thin out of the skin: at full width from its first point, the top edge's hairs
                # ended in a row of blunt upright bristle tips under the nose
                rad = rad * (0.2 + 0.8 * np.clip(tt / mous_taper, 0, 1) ** 0.7)
            out_rad.append(rad)
            out_card.append(ci)
    return out_pts, out_rad, out_card


def write(part, label):
    pts, rad, _ = strands_of(part)
    write_curves(label, pts, rad)


def write_curves(label, pts, rad):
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
if "--brows-in-beard" in argv:
    write("SKM_%s_Beard" % NAME, "GR_%s_Beard" % NAME)
else:
    # the brows are made in the same pass as the beard (the same random numbers: the beard's hairs come out as before)
    # and sorted by their card's root: the beard grows no higher than the nose, the brows above the eyes
    above = float(arg("--brows-above", "1.60"))
    pts, rad, card = strands_of("SKM_%s_Beard" % NAME)
    brow = [P[starts[c], 2] > above for c in card]
    write_curves("GR_%s_Beard" % NAME, [p for p, b in zip(pts, brow) if not b], [r for r, b in zip(rad, brow) if not b])
    write_curves("GR_%s_Brows" % NAME, [p for p, b in zip(pts, brow) if b], [r for r, b in zip(rad, brow) if b])
write("SKM_%s_Moustache" % NAME, "GR_%s_Moustache" % NAME)     # Ashroad's moustache: its own groom, its own colour
