"""Arcane Realms: import the realistic human and its wardrobe, and build their materials.

Reads SourceAssets/Character/character_manifest.json (written by Tools/Character/build_human.py) and
SourceAssets/Character/Garments/garment_manifest.json (Tools/Character/build_garments.py), imports each part as a
skeletal mesh on the Unreal mannequin's skeleton (SK_Mannequin) with its morph targets, and builds:

    /Game/ArcaneRealms/Characters/Human/               SKM_Human_Body, SKM_Hair_*, SKM_Beard_*
    /Game/ArcaneRealms/Characters/Human/Textures/      skins, eyes, hair, the shared skin normal map
    /Game/ArcaneRealms/Characters/Garments/            SKM_Garment_* and their textures
    /Game/ArcaneRealms/Materials/Character/            M_WW_Skin, M_WW_Eye, M_WW_Hair, M_WW_Cloth + instances

The game reads the materials' parameters at run time (skin tone, eye and hair colour, fabric colours and motif),
so every customisation is a parameter, not a separate asset.

    UnrealEditor-Cmd.exe <project> -run=pythonscript -script=ww_character.py   (add -AllowCommandletRendering)
"""
import json
import os

import unreal

import ww_import_assets as base

ROOT = "/Game/ArcaneRealms/Characters"
HUMAN = ROOT + "/Human"
GARMENTS = ROOT + "/Garments"
MATS = "/Game/ArcaneRealms/Materials/Character"
SKELETON = "/Game/Characters/Mannequins/Meshes/SK_Mannequin"

_eal = unreal.EditorAssetLibrary
_mel = unreal.MaterialEditingLibrary
_tools = unreal.AssetToolsHelpers.get_asset_tools()
_MP = unreal.MaterialProperty


def _note(text):
    unreal.log("ArcaneRealms character: " + text)


def _source(*parts):
    return os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceAssets", *parts)


# ------------------------------------------------------------------ import
def _import_texture(path, destination, normal=False, srgb=True, replace=False):
    name = os.path.splitext(os.path.basename(path))[0]
    target = "{}/{}".format(destination, name)
    if _eal.does_asset_exist(target) and not replace:
        return _eal.load_asset(target)
    base._import(path, destination, name, replace=True)
    tex = _eal.load_asset(target)
    if tex:
        if normal:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("flip_green_channel", True)   # MakeHuman normal maps are OpenGL style
        elif not srgb:
            # Data maps (spec, height): sampled as masks by the materials.
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property("srgb", False)
        _eal.save_loaded_asset(tex)
    return tex


def _import_skeletal(fbx, destination, replace=False):
    name = os.path.splitext(os.path.basename(fbx))[0]
    target = "{}/{}".format(destination, name)
    if _eal.does_asset_exist(target) and not replace:
        return _eal.load_asset(target)
    skeleton = _eal.load_asset(SKELETON)
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    ui.set_editor_property("skeleton", skeleton)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("create_physics_asset", False)
    sk = ui.get_editor_property("skeletal_mesh_import_data")
    sk.set_editor_property("import_morph_targets", True)
    base._try_set(sk, "vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    sk.set_editor_property("update_skeleton_reference_pose", False)
    sk.set_editor_property("use_t0_as_ref_pose", False)
    sk.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_COMPUTE_NORMALS)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", fbx)
    task.set_editor_property("destination_path", destination)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    _tools.import_asset_tasks([task])
    mesh = _eal.load_asset(target)
    if not mesh:
        _note("FAILED to import " + fbx)
        return None
    morphs = mesh.get_all_morph_target_names() if hasattr(mesh, "get_all_morph_target_names") else []
    _note("imported {} on {} with {} morph targets".format(name, mesh.get_editor_property("skeleton").get_name(), len(morphs)))
    return mesh


# ------------------------------------------------------------------ materials
def _new_material(name, replace):
    path = "{}/{}".format(MATS, name)
    if _eal.does_asset_exist(path):
        if not replace:
            return None
        _eal.delete_asset(path)
    return _tools.create_asset(name, MATS, unreal.Material, unreal.MaterialFactoryNew())


def _tex_param(g, name, texture, sampler, uv=None):
    n = g.node(unreal.MaterialExpressionTextureSampleParameter2D)
    n.set_editor_property("parameter_name", name)
    n.set_editor_property("texture", texture)
    n.set_editor_property("sampler_type", sampler)
    if uv is not None:
        g.link(uv, "", n, "UVs")
    return n


def _scalar(g, name, value):
    return g.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=float(value))


def _vector(g, name, rgb):
    return g.node(unreal.MaterialExpressionVectorParameter, parameter_name=name,
                  default_value=unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))


def _finish(mat, skinned=True):
    if skinned:
        base._try_set(mat, "used_with_skeletal_mesh", True)
        base._try_set(mat, "used_with_morph_targets", True)
    _mel.recompile_material(mat)
    _eal.save_loaded_asset(mat)


def build_skin_material(albedo, normal, spec, replace=False):
    """Skin: the MakeHuman colour map tinted for tone, the shared pore normal map, subsurface light through it."""
    mat = _new_material("M_WW_Skin", replace)
    if mat is None:
        return _eal.load_asset(MATS + "/M_WW_Skin")
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE)
    g = base._Graph(mat)
    tex = _tex_param(g, "SkinTexture", albedo, base._COLOR)
    tint = _vector(g, "SkinTint", (1.0, 1.0, 1.0))
    col = g.mul(tex, tint, "RGB")
    flush = _vector(g, "Blush", (1.0, 1.0, 1.0))
    col = g.mul(col, flush)
    _mel.connect_material_property(col, "", _MP.MP_BASE_COLOR)
    nrm = _tex_param(g, "SkinNormal", normal, base._NORMAL)
    strength = _scalar(g, "NormalStrength", 0.8)
    flat = g.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0, 0, 1, 1))
    n2 = g.lerp(flat, nrm, strength, "", "RGB")
    _mel.connect_material_property(n2, "", _MP.MP_NORMAL)
    sp = _tex_param(g, "SkinSpec", spec, base._MASKS)
    rough = g.sub(_scalar(g, "Roughness", 0.62), g.mul(sp, 0.25, "R"))
    _mel.connect_material_property(rough, "", _MP.MP_ROUGHNESS)
    _mel.connect_material_property(_scalar(g, "Specular", 0.38), "", _MP.MP_SPECULAR)
    ss = g.mul(col, _vector(g, "SubsurfaceTint", (0.85, 0.32, 0.22)))
    _mel.connect_material_property(ss, "", _MP.MP_SUBSURFACE_COLOR)
    _mel.connect_material_property(_scalar(g, "SubsurfaceOpacity", 0.55), "", _MP.MP_OPACITY)
    _finish(mat)
    return mat


def build_eye_material(iris, replace=False):
    mat = _new_material("M_WW_Eye", replace)
    if mat is None:
        return _eal.load_asset(MATS + "/M_WW_Eye")
    g = base._Graph(mat)
    tex = _tex_param(g, "EyeTexture", iris, base._COLOR)
    # The iris is the saturated part of the map: tint that, keep the white of the eye.
    lum = g.node(unreal.MaterialExpressionDesaturation)
    g.link(tex, "RGB", lum, "")
    tinted = g.mul(lum, _vector(g, "IrisColor", (1.0, 1.0, 1.0)))
    amount = _scalar(g, "IrisTintAmount", 0.0)
    col = g.lerp(tex, tinted, amount, "RGB")
    _mel.connect_material_property(col, "", _MP.MP_BASE_COLOR)
    _mel.connect_material_property(_scalar(g, "Roughness", 0.06), "", _MP.MP_ROUGHNESS)
    _mel.connect_material_property(_scalar(g, "Specular", 0.6), "", _MP.MP_SPECULAR)
    _finish(mat)
    return mat


def build_hair_material(tex, replace=False):
    """Hair cards: the strand map's alpha cuts the card; its brightness shades a colour the player chooses."""
    mat = _new_material("M_WW_Hair", replace)
    if mat is None:
        return _eal.load_asset(MATS + "/M_WW_Hair")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("two_sided", True)
    base._try_set(mat, "opacity_mask_clip_value", 0.4)
    base._try_set(mat, "dithered_lod_transition", True)
    g = base._Graph(mat)
    t = _tex_param(g, "HairTexture", tex, base._COLOR)
    lum = g.node(unreal.MaterialExpressionDesaturation)
    g.link(t, "RGB", lum, "")
    shade = g.add(g.mul(lum, 1.6), 0.25)
    keep = _scalar(g, "KeepTextureColour", 0.0)
    dyed = g.mul(shade, _vector(g, "HairColor", (0.18, 0.11, 0.06)))
    col = g.lerp(dyed, t, keep, "", "RGB")
    _mel.connect_material_property(col, "", _MP.MP_BASE_COLOR)
    _mel.connect_material_property(t, "A", _MP.MP_OPACITY_MASK)
    _mel.connect_material_property(_scalar(g, "Roughness", 0.48), "", _MP.MP_ROUGHNESS)
    _mel.connect_material_property(_scalar(g, "Specular", 0.35), "", _MP.MP_SPECULAR)
    _finish(mat)
    return mat


def _instance(name, parent, textures=None, vectors=None, scalars=None, replace=False):
    path = "{}/{}".format(MATS, name)
    if _eal.does_asset_exist(path):
        if not replace:
            return _eal.load_asset(path)
        _eal.delete_asset(path)
    mi = _tools.create_asset(name, MATS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    _mel.set_material_instance_parent(mi, parent)
    for k, v in (textures or {}).items():
        _mel.set_material_instance_texture_parameter_value(mi, k, v)
    for k, v in (vectors or {}).items():
        _mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(v[0], v[1], v[2], 1.0))
    for k, v in (scalars or {}).items():
        _mel.set_material_instance_scalar_parameter_value(mi, k, float(v))
    _eal.save_loaded_asset(mi)
    return mi


def _assign(mesh, slot_materials):
    mats = list(mesh.get_editor_property("materials"))
    changed = False
    for i, m in enumerate(mats):
        slot = str(m.get_editor_property("material_slot_name"))
        for key, mi in slot_materials.items():
            if slot.startswith(key) and mi:
                m.set_editor_property("material_interface", mi)
                mats[i] = m
                changed = True
    if changed:
        mesh.set_editor_property("materials", mats)
        _eal.save_loaded_asset(mesh)


# ------------------------------------------------------------------ the human
def import_human(replace=False):
    folder = _source("Character")
    manifest_path = os.path.join(folder, "character_manifest.json")
    if not os.path.exists(manifest_path):
        _note("no character manifest; run Tools/Character/build_human.py first")
        return False
    man = json.load(open(manifest_path, encoding="utf-8"))
    texdir = os.path.join(folder, "Textures")
    tdest = HUMAN + "/Textures"
    tex = {}
    for f in sorted(os.listdir(texdir)):
        stem = os.path.splitext(f)[0]
        tex[stem] = _import_texture(os.path.join(texdir, f), tdest, normal=stem.endswith("_N"),
                                    srgb=not stem.endswith("_Spec"), replace=replace)
    skins = {k: tex[os.path.splitext(v)[0]] for k, v in man["skins"].items()}
    eyes = {k: tex[os.path.splitext(v)[0]] for k, v in man["eyes"].items()}
    first_skin = skins.get("young_caucasian_male") or list(skins.values())[0]
    skin = build_skin_material(first_skin, tex["T_Skin_N"], tex["T_Skin_Spec"], replace)
    eye = build_eye_material(eyes.get("brown") or list(eyes.values())[0], replace)
    hair_tex = tex.get("T_Hair_Short") or tex.get("T_Brows")
    hair = build_hair_material(hair_tex, replace)
    mi = {"M_Skin": _instance("MI_WW_Skin", skin, replace=replace),
          "M_Eyes": _instance("MI_WW_Eye", eye, replace=replace),
          "M_Brows": _instance("MI_WW_Brows", hair, {"HairTexture": tex["T_Brows"]}, replace=replace),
          "M_Lashes": _instance("MI_WW_Lashes", hair, {"HairTexture": tex["T_Lashes"]}, {"HairColor": (0.03, 0.025, 0.02)}, replace=replace)}
    for part, asset in man["parts"].items():
        mesh = _import_skeletal(os.path.join(folder, asset + ".fbx"), HUMAN, replace)
        if not mesh:
            continue
        if part == "Body":
            _assign(mesh, mi)
        else:
            key = "M_" + part
            t = tex.get("T_" + part)
            m = _instance("MI_WW_" + part, hair, {"HairTexture": t} if t else None, replace=replace)
            _assign(mesh, {key: m})
    _note("human done: {} parts, {} morphs".format(len(man["parts"]), len(man["morphs"])))
    return True


def run(replace=False):
    import_human(replace)
    try:
        import ww_garments
        ww_garments.run(replace)
    except ImportError:
        pass


if __name__ == "__main__":
    run(replace=True)
