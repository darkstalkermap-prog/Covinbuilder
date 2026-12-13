"""Arcane Realms: import the wizards' own pieces (Tools/Character/build_ashroad.py) and build their materials.

    /Game/ArcaneRealms/Characters/Wizards/Textures/    T_HairCards, T_HairBraid (colour), T_Rag, T_Patch (masks)
    /Game/ArcaneRealms/Characters/Wizards/<Wizard>/    SKM_<Wizard>_<Part> on SK_Mannequin, with the body's morphs
    /Game/ArcaneRealms/Materials/Character/            M_WW_HairCard, M_WW_ClothWorn + MI_<Wizard>_<Slot>

M_WW_HairCard: strand cards with the hair shading model; the strand map's alpha cuts the card (dithered, so the
temporal anti-aliasing softens the cut), its brightness shades HairColor, darker at the root (UV v 0 = root).

M_WW_ClothWorn: the wardrobe's cloth (same parameter names as M_WW_Cloth, so a worn garment's dynamic instance can
copy its overrides across) plus wear:
    Ragged (m): the hem is torn away up to this far, in pointed tongues (T_Rag along U, one tile = RagTile m);
                RagFront switches the front opening's edges on too. Holes: small moth holes over the cloth.
    PatchAmount / PatchColor / PatchTile / Seed: sewn-on patches (T_Patch; a patch shows when its own random value
                is below PatchAmount), stitched round with StitchColor, a darker darned edge round each.
    Dirt / DirtColor / DirtHeight: road dirt rising from the hem.
Each wizard's pieces get material instances that carry his colours, so they can be swapped one by one.

    UnrealEditor-Cmd.exe <project> -run=pythonscript -script=ww_wizards.py
"""
import os

import unreal

import ww_import_assets as base
import ww_character as wc

ROOT = wc.ROOT + "/Wizards"
TEX = ROOT + "/Textures"
WEAVE = wc.GARMENTS + "/Textures"
_eal = unreal.EditorAssetLibrary
_mel = unreal.MaterialEditingLibrary
_MP = unreal.MaterialProperty


def _note(text):
    unreal.log("ArcaneRealms wizards: " + text)


def _custom(index):
    names = [n for n in dir(_MP) if "CUSTOM" in n and n.endswith(str(index))]
    return getattr(_MP, names[0]) if names else None


# ------------------------------------------------------------------ hair cards
def build_hair_card_material(cards, replace=False):
    mat = wc._new_material("M_WW_HairCard", replace)
    if mat is None:
        return _eal.load_asset(wc.MATS + "/M_WW_HairCard")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("two_sided", True)
    hair_model = getattr(unreal.MaterialShadingModel, "MSM_HAIR", None)
    use_hair = hair_model is not None and os.environ.get("WW_HAIR_MODEL", "hair") == "hair"
    if use_hair:
        mat.set_editor_property("shading_model", hair_model)
    _note("hair cards shading: " + ("hair" if use_hair else "default lit"))
    base._try_set(mat, "opacity_mask_clip_value", 0.5)
    g = base._Graph(mat)
    S = lambda n, v: wc._scalar(g, n, v)
    uv = g.node(unreal.MaterialExpressionTextureCoordinate)
    t = wc._tex_param(g, "HairTexture", cards, base._COLOR, uv)
    lum = g.node(unreal.MaterialExpressionDesaturation)
    g.link(t, "RGB", lum, "")
    # strand brightness: the map's own shading, lifted so grey hair stays grey, darker towards the root
    shade = g.add(g.mul(lum, S("Brightness", 0.9)), S("Lift", 0.35))
    root = g.lerp(S("RootDark", 0.55), 1.0, g.sat(g.div(g.mask(uv, "g"), S("RootLength", 0.18))))
    col = g.mul(g.mul(shade, root), wc._vector(g, "HairColor", (0.42, 0.41, 0.40)))
    _mel.connect_material_property(col, "", _MP.MP_BASE_COLOR)
    # cut: alpha raised a little (thin strands survive the mip chain), dithered against the clip value
    alpha = g.sat(g.mul(t, S("AlphaGain", 1.1), "A"))
    mask = alpha
    if os.environ.get("WW_HAIR_DITHER", "0") == "1" and hasattr(unreal, "MaterialExpressionDitherTemporalAA"):
        dither = g.node(unreal.MaterialExpressionDitherTemporalAA)
        linked = False
        for pin in ("AlphaThreshold", "Alpha Threshold", "Alpha"):
            if _mel.connect_material_expressions(alpha, "", dither, pin):
                linked = True
                _note("dither linked by pin " + pin)
                break
        if linked:
            mask = dither
        else:
            _note("dither pin not found: plain alpha cut")
    _mel.connect_material_property(mask, "", _MP.MP_OPACITY_MASK)
    _mel.connect_material_property(S("Roughness", 0.5), "", _MP.MP_ROUGHNESS)
    _mel.connect_material_property(S("Specular", 0.4), "", _MP.MP_SPECULAR)
    if use_hair:
        _mel.connect_material_property(S("Scatter", 0.55), "", _MP.MP_METALLIC)      # the hair model reads Scatter here
        tangent = g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0, 1, 0, 1))
        _mel.connect_material_property(tangent, "", _MP.MP_NORMAL)                  # ... and the strand's tangent here
    occl = g.lerp(S("RootOcclusion", 0.6), 1.0, g.sat(g.div(g.mask(uv, "g"), 0.3)))
    _mel.connect_material_property(occl, "", _MP.MP_AMBIENT_OCCLUSION)
    wc._finish(mat)
    return mat


# ------------------------------------------------------------------ worn cloth
def build_worn_cloth_material(normal, height, rag, patch, replace=False):
    mat = wc._new_material("M_WW_ClothWorn", replace)
    if mat is None:
        return _eal.load_asset(wc.MATS + "/M_WW_ClothWorn")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLOTH)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("two_sided", True)
    base._try_set(mat, "opacity_mask_clip_value", 0.5)
    g = base._Graph(mat)
    S = lambda n, v: wc._scalar(g, n, v)
    V = lambda n, c: wc._vector(g, n, c)
    uv = g.node(unreal.MaterialExpressionTextureCoordinate)
    weave_uv = g.mul(uv, S("WeaveScale", 3.0))
    wn = wc._tex_param(g, "WeaveNormal", normal, base._NORMAL, weave_uv)
    wh = wc._tex_param(g, "WeaveHeight", height, base._MASKS, weave_uv)
    vc = g.node(unreal.MaterialExpressionVertexColor)
    d_hem = g.mul(vc, 0.25, "R")
    d_front = g.mul(vc, 0.25, "A")

    # trim along the edges (same switches as M_WW_Cloth; the wizard's own pieces leave it off)
    def edge_distance(prefix):
        parts = []
        for ch, name in (("R", "Hem"), ("G", "Cuff"), ("B", "Collar"), ("A", "Front")):
            off = g.mul(g.sub(1.0, S(prefix + name, 1.0 if name != "Front" else 0.0)), 40.0)
            parts.append(g.add(g.mul(vc, 0.25, ch), off))
        m1 = g.node(unreal.MaterialExpressionMin)
        g.link(parts[0], "", m1, "A"); g.link(parts[1], "", m1, "B")
        m2 = g.node(unreal.MaterialExpressionMin)
        g.link(parts[2], "", m2, "A"); g.link(parts[3], "", m2, "B")
        m = g.node(unreal.MaterialExpressionMin)
        g.link(m1, "", m, "A"); g.link(m2, "", m, "B")
        return m
    trim = g.sat(g.mul(g.sub(S("TrimWidth", 0.0), edge_distance("Trim")), 600.0))

    # patches
    seed = S("Seed", 0.0)
    puv = g.add(g.div(uv, S("PatchTile", 1.5)), g.append(g.mul(seed, 0.371), g.mul(seed, 0.619)))
    pt = wc._tex_param(g, "PatchTexture", patch, base._MASKS, puv)
    pick = g.sat(g.mul(g.sub(S("PatchAmount", 0.0), g.mul(pt, 1.0, "B")), 60.0))
    on = g.mul(pick, g.mul(pt, 1.0, "R"))
    stitch = g.mul(pick, g.mul(pt, 1.0, "G"))
    darn = g.mul(pick, g.mul(pt, 1.0, "A"))
    side = g.sat(g.node(unreal.MaterialExpressionTwoSidedSign))
    col = g.lerp(V("LiningColor", (0.30, 0.28, 0.25)), V("MainColor", (0.10, 0.10, 0.10)), side)
    col = g.mul(col, g.sub(1.0, g.mul(darn, 0.25)))
    pcol = g.mul(V("PatchColor", (0.22, 0.145, 0.075)), g.add(0.8, g.mul(pt, 0.4, "B")))
    col = g.lerp(col, pcol, g.mul(on, side))
    col = g.lerp(col, V("StitchColor", (0.26, 0.21, 0.14)), g.mul(g.mul(stitch, side), 0.8))
    col = g.lerp(col, V("TrimColor", (0.55, 0.12, 0.10)), trim)
    # road dirt rising from the hem, broken up by the weave
    dirt = g.mul(S("Dirt", 0.0), g.sat(g.sub(1.0, g.div(d_hem, S("DirtHeight", 0.35)))))
    dirt = g.mul(dirt, g.lerp(0.55, 1.0, wh, "", "", "R"))
    col = g.lerp(col, V("DirtColor", (0.16, 0.12, 0.08)), dirt)
    shade = g.lerp(0.74, 1.0, wh, "", "", "R")
    col = g.mul(col, shade)
    _mel.connect_material_property(col, "", _MP.MP_BASE_COLOR)
    rough = g.lerp(S("Roughness", 0.85), 0.95, dirt)
    _mel.connect_material_property(rough, "", _MP.MP_ROUGHNESS)
    flat = g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0, 0, 1, 1))
    nrm = g.lerp(flat, wn, S("NormalStrength", 0.7), "", "RGB")
    _mel.connect_material_property(nrm, "", _MP.MP_NORMAL)
    _mel.connect_material_property(g.mul(col, S("FuzzTint", 1.35)), "", _MP.MP_SUBSURFACE_COLOR)
    c0 = _custom(0)
    if c0 is not None:
        _mel.connect_material_property(S("Fuzz", 0.45), "", c0)

    # torn hem: the cloth is gone where it lies closer to the hem than the tear profile allows
    ruv = g.append(g.div(g.mask(uv, "r"), S("RagTile", 0.6)), g.mul(d_hem, 4.0))
    rt = wc._tex_param(g, "RagTexture", rag, base._MASKS, ruv)
    d_edge = g.node(unreal.MaterialExpressionMin)
    g.link(d_hem, "", d_edge, "A")
    g.link(g.add(d_front, g.mul(g.sub(1.0, S("RagFront", 0.0)), 40.0)), "", d_edge, "B")
    tear = g.mul(S("Ragged", 0.0), g.mul(rt, 1.0, "R"))
    fibres = g.mul(g.mul(rt, 1.0, "G"), g.mul(S("Ragged", 0.0), 0.12))
    keep = g.sub(g.sub(d_edge, tear), fibres)
    holes = g.mul(g.mul(rt, 1.0, "B"), g.mul(S("Holes", 0.0), 0.01))
    keep = g.sub(keep, holes)
    _mel.connect_material_property(g.sat(g.add(g.mul(keep, 800.0), 0.5)), "", _MP.MP_OPACITY_MASK)
    wc._finish(mat)
    return mat


# ------------------------------------------------------------------ painted pieces (fitted from a reference sheet)
def build_painted_material(albedo, detail, fibre, replace=False):
    """M_WW_Painted: a piece painted from the reference sheet (Tools/Character/fit_outfit.py): its own colour picture,
    a detail normal made from that picture's light and dark (folds, seams, patch edges, stitches), and a fine wool-fibre
    normal tiled over it for close views. Cloth shading with fuzz, like the wardrobe's cloth."""
    mat = wc._new_material("M_WW_Painted", replace)
    if mat is None:
        return _eal.load_asset(wc.MATS + "/M_WW_Painted")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLOTH)
    mat.set_editor_property("two_sided", True)
    g = base._Graph(mat)
    S = lambda n, v: wc._scalar(g, n, v)
    V = lambda n, c: wc._vector(g, n, c)
    uv = g.node(unreal.MaterialExpressionTextureCoordinate)
    a = wc._tex_param(g, "Albedo", albedo, base._COLOR, uv)
    col = g.mul(g.mul(a, 1.0, "RGB"), V("Tint", (1.0, 1.0, 1.0)))
    lum = g.node(unreal.MaterialExpressionDesaturation)
    g.link(col, "", lum, "")
    col = g.lerp(lum, col, S("Saturation", 1.0))
    col = g.mul(col, S("Brightness", 1.0))
    _mel.connect_material_property(col, "", _MP.MP_BASE_COLOR)
    _mel.connect_material_property(S("Roughness", 0.92), "", _MP.MP_ROUGHNESS)
    _mel.connect_material_property(S("Specular", 0.35), "", _MP.MP_SPECULAR)
    # normals: the picture's own relief, then the wool fibre over it (whiteout blend)
    dn = wc._tex_param(g, "DetailNormal", detail, base._NORMAL, uv)
    fn = wc._tex_param(g, "FibreNormal", fibre, base._NORMAL, g.mul(uv, S("FibreTile", 48.0)))
    flat = g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0, 0, 1, 1))
    d = g.lerp(flat, dn, S("DetailStrength", 0.8), "", "RGB")
    f = g.lerp(flat, fn, S("FibreStrength", 0.45), "", "RGB")
    xy = g.add(g.mask(d, "rg"), g.mask(f, "rg"))
    z = g.mul(g.mask(d, "b"), g.mask(f, "b"))
    nrm = g.node(unreal.MaterialExpressionNormalize)
    g.link(g.append(xy, z), "", nrm, "")
    _mel.connect_material_property(nrm, "", _MP.MP_NORMAL)
    _mel.connect_material_property(g.mul(col, S("FuzzTint", 1.4)), "", _MP.MP_SUBSURFACE_COLOR)
    c0 = _custom(0)
    if c0 is not None:
        _mel.connect_material_property(S("Fuzz", 0.55), "", c0)
    wc._finish(mat)
    return mat


# ------------------------------------------------------------------ Ashroad
ASHROAD_SLOTS = {
    # mesh part: {slot prefix: (instance name, parent kind, settings)}
    "Hair": {"M_Hair": ("MI_Ashroad_Hair", "hair", {"v": {"HairColor": (0.47, 0.43, 0.39)}})},
    "Beard": {"M_Beard": ("MI_Ashroad_Beard", "hair", {"v": {"HairColor": (0.66, 0.61, 0.55)}, "s": {"RootDark": 0.7}}),
              "M_Braid": ("MI_Ashroad_Braid", "braid", {"v": {"HairColor": (0.46, 0.42, 0.38)}, "s": {"RootDark": 1.0, "RootOcclusion": 1.0}}),
              "M_Wood": ("MI_Ashroad_Wood", "cloth", {"weave": "Leather", "v": {"MainColor": (0.16, 0.075, 0.03), "LiningColor": (0.16, 0.075, 0.03)},
                                                     "s": {"Roughness": 0.45, "Fuzz": 0.0, "WeaveScale": 8.0}})},
    "Braid": None,     # the beard's braid and bead alone (filled in below from "Beard")
    "Hat": {"M_Felt": ("MI_Ashroad_Felt", "cloth", {"weave": "Felt", "v": {"MainColor": (0.105, 0.100, 0.094), "LiningColor": (0.07, 0.068, 0.064)},
                                                    "s": {"PatchAmount": 0.35, "Seed": 5.0, "PatchTile": 1.0, "Fuzz": 0.7, "Roughness": 0.92, "Dirt": 0.2,
                                                          "Ragged": 0.016, "RagTile": 0.45, "DirtHeight": 0.05,
                                                          "WeaveScale": 9.0, "NormalStrength": 0.45}}),
            "M_Leather": ("MI_Ashroad_Cord", "cloth", {"weave": "Leather", "v": {"MainColor": (0.12, 0.06, 0.026), "LiningColor": (0.12, 0.06, 0.026)},
                                                       "s": {"Roughness": 0.6, "Fuzz": 0.1, "WeaveScale": 6.0}})},
    "Cloak": {"M_Cloth": ("MI_Ashroad_Cloak", "cloth", {"weave": "Twill", "v": {"MainColor": (0.072, 0.070, 0.066), "LiningColor": (0.055, 0.053, 0.05)},
                                                        "s": {"Ragged": 0.07, "RagTile": 1.3, "PatchAmount": 0.45, "Seed": 11.0, "Dirt": 0.5, "Fuzz": 0.7,
                                                              "WeaveScale": 11.0, "NormalStrength": 0.5}})},
    "Cowl": {"M_Cloth": ("MI_Ashroad_Cowl", "cloth", {"weave": "Twill", "v": {"MainColor": (0.080, 0.078, 0.074), "LiningColor": (0.06, 0.058, 0.055)},
                                                      "s": {"Ragged": 0.035, "RagTile": 1.0, "PatchAmount": 0.35, "Seed": 17.0, "Dirt": 0.1, "Fuzz": 0.7,
                                                            "WeaveScale": 11.0, "NormalStrength": 0.5}})},
    "Gear": {"M_Leather": ("MI_Ashroad_Leather", "cloth", {"weave": "Leather", "v": {"MainColor": (0.13, 0.065, 0.028), "LiningColor": (0.10, 0.05, 0.022)},
                                                           "s": {"Roughness": 0.55, "Fuzz": 0.1, "WeaveScale": 6.0, "Dirt": 0.2}}),
             "M_Cloth": ("MI_Ashroad_Bag", "cloth", {"weave": "Plain", "v": {"MainColor": (0.16, 0.14, 0.11), "LiningColor": (0.14, 0.12, 0.10)},
                                                     "s": {"Fuzz": 0.5, "Dirt": 0.3}}),
             "M_Scarf": ("MI_Ashroad_Scarf", "cloth", {"weave": "Plain", "v": {"MainColor": (0.36, 0.35, 0.33), "LiningColor": (0.33, 0.32, 0.30)},
                                                       "s": {"Ragged": 0.06, "Fuzz": 0.5, "Dirt": 0.35, "DirtHeight": 0.2}})},
}

ASHROAD_SLOTS["Braid"] = {k: v for k, v in ASHROAD_SLOTS["Beard"].items() if k != "M_Beard"}


def _weave(name):
    n = _eal.load_asset("{}/T_Weave_{}_N".format(WEAVE, name))
    h = _eal.load_asset("{}/T_Weave_{}_H".format(WEAVE, name))
    return n, h


def import_wizard(wizard, slots, parents, replace=False):
    folder = wc._source("Character", "Wizards", wizard)
    dest = "{}/{}".format(ROOT, wizard)
    if not os.path.isdir(folder):
        _note("no source folder for " + wizard)
        return False
    made = 0
    for part, slotmap in slots.items():
        fbx = os.path.join(folder, "SKM_{}_{}.fbx".format(wizard, part))
        if not os.path.exists(fbx):
            _note("missing " + fbx)
            continue
        mesh = wc._import_skeletal(fbx, dest, replace)
        if not mesh:
            continue
        assign = {}
        for prefix, (mi_name, kind, st) in slotmap.items():
            tex = {}
            if "weave" in st:
                n, h = _weave(st["weave"])
                if n and h:
                    tex = {"WeaveNormal": n, "WeaveHeight": h}
            if kind == "braid":
                tex["HairTexture"] = parents["braid_tex"]
            mi = wc._instance(mi_name, parents["cloth" if kind == "cloth" else "hair"], tex, st.get("v"), st.get("s"), replace=replace)
            assign[prefix] = mi
        wc._assign(mesh, assign)
        made += 1
    _note("{}: {} parts".format(wizard, made))
    return made > 0


def import_body(wizard, replace=False):
    """The wizard's own copy of the human body (Tools/Character/build_ashroad_body.py), SKM_<W>_Body: the human's
    material instances by slot name (skin, eyes, lashes; it has no card brows)."""
    fbx = os.path.join(wc._source("Character", "Wizards", wizard), "SKM_{}_Body.fbx".format(wizard))
    if not os.path.exists(fbx):
        return False
    mesh = wc._import_skeletal(fbx, "{}/{}".format(ROOT, wizard), replace)
    if not mesh:
        return False
    mis = {slot: _eal.load_asset("{}/{}".format(wc.MATS, name)) for slot, name in
           (("M_Skin", "MI_WW_Skin"), ("M_Eyes", "MI_WW_Eye"), ("M_Brows", "MI_WW_Brows"), ("M_Lashes", "MI_WW_Lashes"))}
    wc._assign(mesh, mis)
    # his own skin and eye pictures (Tools/Character/face_paint.py, eye_tint.py): the lookdev puts them on the body
    tdir = wc._source("Character", "Wizards", wizard, "Textures")
    for stem in ("T_{}_Skin_D".format(wizard), "T_{}_Eye_D".format(wizard)):
        png = os.path.join(tdir, stem + ".png")
        if os.path.exists(png):
            wc._import_texture(png, "{}/{}".format(ROOT, wizard), srgb=True, replace=replace)
    npng = os.path.join(tdir, "T_{}_Skin_N.png".format(wizard))
    if os.path.exists(npng):
        wc._import_texture(npng, "{}/{}".format(ROOT, wizard), normal=True, replace=replace)
    _note("{}: own body".format(wizard))
    return True


def build_hair_strands_material(replace=False):
    """M_WW_HairStrands: strand hair (grooms). HairColor, lighter and greyer at random per strand (the groom's seed),
    from RootDark at the root to TipLight at the tip."""
    mat = wc._new_material("M_WW_HairStrands", replace)
    if mat is None:
        return _eal.load_asset(wc.MATS + "/M_WW_HairStrands")
    hair_model = getattr(unreal.MaterialShadingModel, "MSM_HAIR", None)
    if hair_model is not None:
        mat.set_editor_property("shading_model", hair_model)
    base._try_set(mat, "used_with_hair_strands", True)
    g = base._Graph(mat)
    S = lambda n, v: wc._scalar(g, n, v)
    col = wc._vector(g, "HairColor", (0.42, 0.40, 0.37))
    attr_cls = getattr(unreal, "MaterialExpressionHairAttributes", None)
    if attr_cls is not None:
        ha = g.node(attr_cls)
        # per-strand seed: some strands lighter (silver), some darker; the root a touch darker
        try:
            # (a narrower spread than 0.72..1.35: hair by hair it read as salt-and-pepper frizz, not locks)
            vary = g.lerp(S("Darker", 0.84), S("Lighter", 1.18), ha, "", "", "Seed")
            root = g.lerp(S("RootDark", 0.8), S("TipLight", 1.0), ha, "", "", "U")
            col = g.mul(g.mul(col, vary), root)
        except Exception as e:
            _note("hair attributes not linked: " + str(e))
    _mel.connect_material_property(col, "", _MP.MP_BASE_COLOR)
    _mel.connect_material_property(S("Roughness", 0.45), "", _MP.MP_ROUGHNESS)
    _mel.connect_material_property(S("Specular", 0.5), "", _MP.MP_SPECULAR)
    _mel.connect_material_property(S("Scatter", 0.65), "", _MP.MP_METALLIC)   # the hair model reads Metallic as scatter
    # light the strands give back of their own colour (0: none): strand hair here gets no light bounced off the skin, so
    # in the nose's shade a pale moustache went charcoal-blue where real grey hair stays a warm grey (set per groom)
    _mel.connect_material_property(g.mul(col, S("Ambient", 0.0)), "", _MP.MP_EMISSIVE_COLOR)
    _mel.recompile_material(mat)
    _eal.save_loaded_asset(mat)
    return mat


def import_groom(abc, destination, replace=True):
    """A strand groom written by Tools/Character/groom_export.py (Alembic, centimetres)."""
    name = os.path.splitext(os.path.basename(abc))[0]
    target = "{}/{}".format(destination, name)
    if _eal.does_asset_exist(target) and not replace:
        return _eal.load_asset(target)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", abc)
    task.set_editor_property("destination_path", destination)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    opt_cls = getattr(unreal, "GroomImportOptions", None)
    if opt_cls is not None:
        opts = opt_cls()
        conv = opts.get_editor_property("conversion_settings")
        # Blender writes Alembic Y-up and right-handed: turned upright and mirrored like the FBX importer does
        rot = os.environ.get("WW_GROOM_ROT", "90,0,0")
        if rot:
            r = [float(x) for x in rot.split(",")]
            conv.set_editor_property("rotation", unreal.Vector(r[0], r[1], r[2]))
        sc = os.environ.get("WW_GROOM_SCALE", "1,-1,1")
        if sc:
            r = [float(x) for x in sc.split(",")]
            conv.set_editor_property("scale", unreal.Vector(r[0], r[1], r[2]))
        opts.set_editor_property("conversion_settings", conv)
        _note("groom conversion rotation {} scale {}".format(conv.get_editor_property("rotation"), conv.get_editor_property("scale")))
        task.set_editor_property("options", opts)
    wc._tools.import_asset_tasks([task])
    g = _eal.load_asset(target)
    _note(("imported groom " + name) if g else ("FAILED to import groom " + abc))
    return g


OUTFIT_PIECES = ("OHat", "Robes", "Mantle", "Robe", "OGear", "OBoots")


def import_outfit(wizard, fibre, settings=None, replace=True):
    """The outfit generated from the wizard's sheet and fitted by Tools/Character/fit_outfit.py: pieces SKM_<W>_<piece>
    sharing one painted picture (Textures/T_<W>_Outfit_D.png, sRGB) and its detail normal (T_<W>_Outfit_N.png)."""
    folder = wc._source("Character", "Wizards", wizard)
    tdir = os.path.join(folder, "Textures")
    dest = "{}/{}".format(ROOT, wizard)
    dpng = os.path.join(tdir, "T_{}_Outfit_D.png".format(wizard))
    npng = os.path.join(tdir, "T_{}_Outfit_N.png".format(wizard))
    if not os.path.exists(dpng):
        _note("no outfit picture for " + wizard)
        return 0
    tex_d = wc._import_texture(dpng, dest, srgb=True, replace=replace)
    tex_n = wc._import_texture(npng, dest, normal=True, replace=replace) if os.path.exists(npng) else None
    mat = build_painted_material(tex_d, tex_n, fibre, replace)
    st = settings or {}
    tex = {"Albedo": tex_d}
    if tex_n:
        tex["DetailNormal"] = tex_n
    if fibre:
        tex["FibreNormal"] = fibre
    mi = wc._instance("MI_{}_Outfit".format(wizard), mat, tex, st.get("v"), st.get("s"), replace=replace)
    made = 0
    for piece in OUTFIT_PIECES:
        fbx = os.path.join(folder, "SKM_{}_{}.fbx".format(wizard, piece))
        if not os.path.exists(fbx):
            continue
        mesh = wc._import_skeletal(fbx, dest, replace)
        if mesh:
            # a piece may have its own look ("pieces": {"OHat": {"s": {...}}}): the same picture, other settings
            own = (st.get("pieces") or {}).get(piece)
            pmi = mi
            if own:
                pmi = wc._instance("MI_{}_Outfit_{}".format(wizard, piece), mat, tex, dict(st.get("v") or {}, **(own.get("v") or {})),
                                   dict(st.get("s") or {}, **(own.get("s") or {})), replace=replace)
            wc._assign(mesh, {"M_Painted": pmi})
            made += 1
    _note("{} outfit: {} pieces".format(wizard, made))
    return made


def import_grooms(wizard, replace=True):
    folder = wc._source("Character", "Wizards", wizard)
    dest = "{}/{}".format(ROOT, wizard)
    if not os.path.isdir(folder):
        return
    for f in sorted(os.listdir(folder)):
        if f.lower().endswith(".abc") and f.startswith("GR_"):
            import_groom(os.path.join(folder, f), dest, replace)


def bind_groom(wizard, groom_name, points=600):
    """The long hair bound to the wizard's own body (GB_<W>_<part>), RBF-interpolated: on the head bone alone his lengths
    swung out behind the hood whenever the head turned against his shoulders (a level bar of hair behind his neck in the
    walk); bound, each point follows the skin near it, the roots the scalp and the lengths his back. UE samples only the
    scalp unless the binding transfers from another mesh, so a copy of the body (SKM_<W>_BodyBind, the same vertices) is
    the source: its samples then spread over the whole skin (farthest points, `points` of them). WW_GROOM_BIND=0 skips."""
    if os.environ.get("WW_GROOM_BIND", "1") == "0":
        return None
    dest = "{}/{}".format(ROOT, wizard)
    groom = _eal.load_asset("{}/{}".format(dest, groom_name))
    body = _eal.load_asset("{}/SKM_{}_Body".format(dest, wizard))
    if not groom or not body:
        _note("no binding for {}: groom or body missing".format(groom_name))
        return None
    src_path = "{}/SKM_{}_BodyBind".format(dest, wizard)
    if _eal.does_asset_exist(src_path):
        _eal.delete_asset(src_path)
    src = _eal.duplicate_asset("{}/SKM_{}_Body".format(dest, wizard), src_path)
    if src:
        _eal.save_loaded_asset(src)
    groom.set_editor_property("enable_global_interpolation", True)
    _eal.save_loaded_asset(groom)
    # samples on the skin only (not eyes, lashes): the skin's material slot
    skin = 0
    for i, m in enumerate(body.get_editor_property("materials")):
        if "skin" in str(m.get_editor_property("material_slot_name")).lower():
            skin = i
            break
    path = "{}/GB_{}".format(dest, groom_name[3:] if groom_name.startswith("GR_") else groom_name)
    if _eal.does_asset_exist(path):
        _eal.delete_asset(path)
    lib = unreal.GroomLibrary
    b = lib.create_new_groom_binding_asset_with_path(path, groom, body, int(os.environ.get("WW_GROOM_BIND_POINTS", points)), src, skin)
    if b:
        _eal.save_loaded_asset(b)
    _note(("bound {} to {} ({} RBF points, skin slot {})".format(groom_name, body.get_name(), points, skin)) if b
          else ("FAILED to bind " + groom_name))
    return b


POSES = ROOT + "/Poses"


def import_pose(fbx, replace=False):
    """A still pose written by Tools/Character/build_poses.py, as an animation on SK_Mannequin."""
    name = os.path.splitext(os.path.basename(fbx))[0]
    target = "{}/{}".format(POSES, name)
    if _eal.does_asset_exist(target) and not replace:
        return _eal.load_asset(target)
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", False)
    ui.set_editor_property("import_animations", True)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("create_physics_asset", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
    ui.set_editor_property("skeleton", _eal.load_asset(wc.SKELETON))
    an = ui.get_editor_property("anim_sequence_import_data")
    base._try_set(an, "animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    base._try_set(an, "import_bone_tracks", True)
    base._try_set(an, "remove_redundant_keys", False)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", fbx)
    task.set_editor_property("destination_path", POSES)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    wc._tools.import_asset_tasks([task])
    seq = _eal.load_asset(target)
    _note(("imported pose " + name) if seq else ("FAILED to import pose " + fbx))
    return seq


def import_poses(replace=True):
    pdir = wc._source("Character", "Poses")
    if os.path.isdir(pdir):
        for f in sorted(os.listdir(pdir)):
            if f.lower().endswith(".fbx"):
                import_pose(os.path.join(pdir, f), replace)


def run(replace=False):
    import_poses(replace)
    tdir = wc._source("Character", "Wizards", "Textures")
    tex = {}
    for f in sorted(os.listdir(tdir)):
        stem = os.path.splitext(f)[0]
        tex[stem] = wc._import_texture(os.path.join(tdir, f), TEX, srgb=stem.startswith("T_Hair"), replace=replace)
    hair = build_hair_card_material(tex["T_HairCards"], replace)
    n, h = _weave("Twill")
    if not n:
        n, h = _weave("Plain")
    cloth = build_worn_cloth_material(n, h, tex["T_Rag"], tex["T_Patch"], replace)
    parents = {"hair": hair, "cloth": cloth, "braid_tex": tex["T_HairBraid"]}
    import_wizard("Ashroad", ASHROAD_SLOTS, parents, replace)
    import_body("Ashroad", replace)
    build_hair_strands_material(replace)
    import_grooms("Ashroad", replace)
    bind_groom("Ashroad", "GR_Ashroad_Hair")
    # the picture is the sheet's paint with its shading in it: lifted and cooled to the sheet's charcoal and light grey
    # under the lookdev light (its key turning with the camera, as the sheet's panels were lit); measured against the
    # backdrop, the sheet's hat is 0.78 of it and its cloak 0.27
    import_outfit("Ashroad", n, {"s": {"FibreTile": 40.0, "DetailStrength": 1.0, "FibreStrength": 0.25,
                                       "Brightness": 1.6, "Saturation": 0.75},
                                 "v": {"Tint": (0.93, 1.0, 1.06)},
                                 "pieces": {"OHat": {"s": {"Brightness": 0.8, "Saturation": 0.6, "Fuzz": 0.25, "FuzzTint": 0.9, "Specular": 0.1, "Roughness": 1.0, "FibreStrength": 0.6}}}}, replace)


if __name__ == "__main__":
    run(replace=True)
