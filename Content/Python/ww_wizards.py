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


# ------------------------------------------------------------------ Ashroad
ASHROAD_SLOTS = {
    # mesh part: {slot prefix: (instance name, parent kind, settings)}
    "Hair": {"M_Hair": ("MI_Ashroad_Hair", "hair", {"v": {"HairColor": (0.47, 0.43, 0.39)}})},
    "Beard": {"M_Beard": ("MI_Ashroad_Beard", "hair", {"v": {"HairColor": (0.66, 0.61, 0.55)}, "s": {"RootDark": 0.7}}),
              "M_Braid": ("MI_Ashroad_Braid", "braid", {"v": {"HairColor": (0.64, 0.59, 0.53)}, "s": {"RootDark": 1.0, "RootOcclusion": 1.0}}),
              "M_Wood": ("MI_Ashroad_Wood", "cloth", {"weave": "Leather", "v": {"MainColor": (0.16, 0.075, 0.03), "LiningColor": (0.16, 0.075, 0.03)},
                                                     "s": {"Roughness": 0.45, "Fuzz": 0.0, "WeaveScale": 8.0}})},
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


def run(replace=False):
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


if __name__ == "__main__":
    run(replace=True)
