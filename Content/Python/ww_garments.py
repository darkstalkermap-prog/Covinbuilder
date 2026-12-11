"""Arcane Realms: import the wardrobe (Tools/Character/build_garments.py) and build the cloth material.

    /Game/ArcaneRealms/Characters/Garments/            SKM_Garment_<Name> (skeleton SK_Mannequin, morphs, vertex colour)
    /Game/ArcaneRealms/Characters/Garments/Textures/   T_Weave_<Plain|Twill|Satin|Felt|Leather>_<N|H>
    /Game/ArcaneRealms/Materials/Character/M_WW_Cloth  + MI_WW_Cloth

M_WW_Cloth draws everything a design can say about a piece of cloth from parameters, so the game makes one dynamic
instance per worn garment and sets them from its WWTextiles::FGarment:
    MainColor, LiningColor (inside), WeaveNormal/WeaveHeight + WeaveScale (threads), Roughness, Fuzz (velvet/wool nap),
    MotifTexture (16x16 mask) + MotifAllOver/MotifScale/MotifColor (figured weave, brocade, all-over embroidery),
    TrimWidth/TrimColor/TrimMetal + Trim{Hem,Cuff,Collar,Front} (bands of trim along the chosen edges),
    BandWidth/BandColor/BandMetal + Band{Hem,Cuff,Collar,Front} (embroidered motif border next to the trim),
    SecondColor/ColourShift (colour-changing dyes), Glow/GlowColor (luminous fibres and dyes).
Edge distances come from the mesh's vertex colour (R hem, G cuffs, B collar/hood/band, A front opening; x 0.25 m);
an inner seam (Trim/Band + Seam, off by default) from the second UV set's U (x 0.25 m).
"""
import json
import os

import unreal

import ww_import_assets as base
import ww_character as wc

DEST = wc.GARMENTS
TEX = DEST + "/Textures"
_eal = unreal.EditorAssetLibrary
_mel = unreal.MaterialEditingLibrary
_MP = unreal.MaterialProperty


def _note(text):
    unreal.log("ArcaneRealms garments: " + text)


def build_cloth_material(normal, height, motif, replace=False):
    mat = wc._new_material("M_WW_Cloth", replace)
    if mat is None:
        return _eal.load_asset(wc.MATS + "/M_WW_Cloth")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLOTH)
    mat.set_editor_property("two_sided", True)
    g = base._Graph(mat)
    S = lambda n, v: wc._scalar(g, n, v)
    V = lambda n, c: wc._vector(g, n, c)
    uv = g.node(unreal.MaterialExpressionTextureCoordinate)
    weave_uv = g.mul(uv, S("WeaveScale", 3.0))
    wn = wc._tex_param(g, "WeaveNormal", normal, base._NORMAL, weave_uv)
    wh = wc._tex_param(g, "WeaveHeight", height, base._MASKS, weave_uv)
    vc = g.node(unreal.MaterialExpressionVertexColor)
    uv1 = g.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=1)

    def edge_distance(prefix):
        """Distance (m) to the nearest edge whose switch (prefix + Hem/Cuff/Collar/Front) is on."""
        parts = []
        for ch, name in (("R", "Hem"), ("G", "Cuff"), ("B", "Collar"), ("A", "Front")):
            off = g.mul(g.sub(1.0, S(prefix + name, 1.0 if name != "Front" else 0.0)), 40.0)
            parts.append(g.add(g.mul(vc, 0.25, ch), off))
        m1 = g.node(unreal.MaterialExpressionMin)
        g.link(parts[0], "", m1, "A"); g.link(parts[1], "", m1, "B")
        m2 = g.node(unreal.MaterialExpressionMin)
        g.link(parts[2], "", m2, "A"); g.link(parts[3], "", m2, "B")
        m3 = g.node(unreal.MaterialExpressionMin)
        g.link(m1, "", m3, "A"); g.link(m2, "", m3, "B")
        # Seam: a line inside the cloth (the gown's under-bust seam), its distance in the second UV set; off by default
        seam = g.add(g.mul(g.mask(uv1, "r"), 0.25), g.mul(g.sub(1.0, S(prefix + "Seam", 0.0)), 40.0))
        m = g.node(unreal.MaterialExpressionMin)
        g.link(m3, "", m, "A"); g.link(seam, "", m, "B")
        return m
    d_trim = edge_distance("Trim")
    d_band = edge_distance("Band")
    trim_w = S("TrimWidth", 0.0)
    trim = g.sat(g.mul(g.sub(trim_w, d_trim), 600.0))
    band_w = S("BandWidth", 0.0)
    band_y = g.div(g.sub(d_band, trim_w), g.add(band_w, 0.0001))
    band_in = g.mul(g.sat(g.mul(band_y, 300.0)), g.sat(g.mul(g.sub(1.0, band_y), 300.0)))
    band_in = g.mul(band_in, g.sat(g.mul(band_w, 10000.0)))
    band_uv = g.append(g.div(g.mask(uv, "r"), g.add(band_w, 0.0001)), band_y)
    band_motif = wc._tex_param(g, "MotifTexture", motif, base._MASKS, band_uv)
    band = g.mul(band_in, band_motif, "", "R")
    all_uv = g.div(uv, S("MotifScale", 0.12))
    all_motif = g.node(unreal.MaterialExpressionTextureSampleParameter2D)
    all_motif.set_editor_property("parameter_name", "MotifTexture")
    all_motif.set_editor_property("texture", motif)
    all_motif.set_editor_property("sampler_type", base._MASKS)
    g.link(all_uv, "", all_motif, "UVs")
    allover = g.mul(all_motif, S("MotifAllOver", 0.0), "R")

    side = g.sat(g.node(unreal.MaterialExpressionTwoSidedSign))
    col = g.lerp(V("LiningColor", (0.55, 0.50, 0.42)), V("MainColor", (0.12, 0.16, 0.34)), side)
    col = g.lerp(col, V("MotifColor", (0.75, 0.62, 0.30)), allover)
    col = g.lerp(col, V("BandColor", (0.80, 0.66, 0.32)), band)
    col = g.lerp(col, V("TrimColor", (0.55, 0.12, 0.10)), trim)
    shade = g.lerp(0.72, 1.0, wh, "", "", "R")
    fres = g.node(unreal.MaterialExpressionFresnel)
    col = g.lerp(col, V("SecondColor", (0.6, 0.1, 0.1)), g.mul(S("ColourShift", 0.0), fres))
    col = g.mul(col, shade)
    _mel.connect_material_property(col, "", _MP.MP_BASE_COLOR)
    metal = g.sat(g.add(g.mul(trim, S("TrimMetal", 0.0)), g.mul(band, S("BandMetal", 0.0))))
    _mel.connect_material_property(metal, "", _MP.MP_METALLIC)
    rough = g.lerp(S("Roughness", 0.82), 0.32, metal)
    _mel.connect_material_property(rough, "", _MP.MP_ROUGHNESS)
    flat = g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0, 0, 1, 1))
    nrm = g.lerp(flat, wn, S("NormalStrength", 0.7), "", "RGB")
    _mel.connect_material_property(nrm, "", _MP.MP_NORMAL)
    _mel.connect_material_property(g.mul(col, S("FuzzTint", 1.35)), "", _MP.MP_SUBSURFACE_COLOR)
    custom = [n for n in dir(_MP) if "CUSTOM" in n and n.endswith("0")]
    if custom:   # the Cloth amount (how much nap); not exposed to Python in every engine version
        _mel.connect_material_property(S("Fuzz", 0.45), "", getattr(_MP, custom[0]))
    _mel.connect_material_property(g.mul(V("GlowColor", (0.55, 0.75, 1.0)), S("Glow", 0.0)), "", _MP.MP_EMISSIVE_COLOR)
    wc._finish(mat)
    return mat


def run(replace=False):
    folder = wc._source("Character", "Garments")
    mp = os.path.join(folder, "garment_manifest.json")
    if not os.path.exists(mp):
        _note("no garment manifest; run Tools/Character/build_garments.py first")
        return False
    man = json.load(open(mp, encoding="utf-8"))
    tex = {}
    tdir = os.path.join(folder, "Textures")
    for f in sorted(os.listdir(tdir)):
        stem = os.path.splitext(f)[0]
        tex[stem] = wc._import_texture(os.path.join(tdir, f), TEX, normal=stem.endswith("_N"), srgb=False, replace=replace)
    motif = tex["T_Weave_Plain_H"]
    mat = build_cloth_material(tex["T_Weave_Plain_N"], tex["T_Weave_Plain_H"], motif, replace)
    mi = wc._instance("MI_WW_Cloth", mat, replace=replace)
    for name, info in man["garments"].items():
        mesh = wc._import_skeletal(os.path.join(folder, info["asset"] + ".fbx"), DEST, replace)
        if mesh:
            wc._assign(mesh, {"M_Cloth": mi})
    _note("{} garments".format(len(man["garments"])))
    return True


if __name__ == "__main__":
    run(replace=True)
