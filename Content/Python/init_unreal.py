"""Arcane Realms: The Worldweaver - one-time project material setup.

The game is code-driven and ships no binary assets, so the four small materials
it needs are generated here. Unreal runs this file automatically when the editor
starts (it is named init_unreal.py); it does nothing once the materials exist.
It can also be run by hand: Tools > Execute Python Script.
"""
import unreal

MATERIAL_DIR = "/Game/ArcaneRealms/Materials"

_mel = unreal.MaterialEditingLibrary
_eal = unreal.EditorAssetLibrary


def _new_material(name):
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    return tools.create_asset(name, MATERIAL_DIR, unreal.Material, unreal.MaterialFactoryNew())


def _vector_param(mat, name, default, y):
    node = _mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", unreal.LinearColor(*default))
    return node


def _scalar_param(mat, name, default, y):
    node = _mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", default)
    return node


def _constant(mat, value, y):
    node = _mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -400, y)
    node.set_editor_property("r", value)
    return node


def _finish(mat):
    _mel.recompile_material(mat)
    _eal.save_loaded_asset(mat)


def _try_set(obj, prop, value):
    try:
        obj.set_editor_property(prop, value)
    except Exception as error:  # property names differ slightly between engine versions
        unreal.log_warning("ArcaneRealms setup: could not set {}: {}".format(prop, error))


def _make_tint():
    """Opaque surface with Color / Roughness / Emissive parameters. Used by everything built."""
    mat = _new_material("M_WW_Tint")
    color = _vector_param(mat, "Color", (0.5, 0.5, 0.5, 1.0), 0)
    rough = _scalar_param(mat, "Roughness", 0.85, 250)
    emissive = _scalar_param(mat, "Emissive", 0.0, 400)
    glow = _mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, 350)
    _mel.connect_material_expressions(color, "", glow, "A")
    _mel.connect_material_expressions(emissive, "", glow, "B")
    _mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    _mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    _mel.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _finish(mat)


def _make_terrain():
    """Terrain: per-vertex colour written by the terrain generator."""
    mat = _new_material("M_WW_Terrain")
    _try_set(mat, "two_sided", True)
    vertex = _mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -700, 0)
    _mel.connect_material_property(vertex, "", unreal.MaterialProperty.MP_BASE_COLOR)
    _mel.connect_material_property(_constant(mat, 0.93, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
    _mel.connect_material_property(_constant(mat, 0.15, 300), "", unreal.MaterialProperty.MP_SPECULAR)
    _finish(mat)


# Engine-supplied tiling normal maps that can serve as water ripples. The first one found is used.
_RIPPLE_CANDIDATES = [
    "/Engine/Functions/Engine_MaterialFunctions02/ExampleContent/Textures/water_n",
    "/Engine/EngineMaterials/WaterNormal",
    "/Engine/EngineMaterials/DefaultNormal_Uncompressed",
]


def _make_water():
    """Translucent water: depth-based clarity, glancing-angle reflectivity, two drifting ripple layers."""
    mat = _new_material("M_WW_Water")
    _try_set(mat, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    _try_set(mat, "translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    _try_set(mat, "two_sided", True)
    color = _vector_param(mat, "Color", (0.010, 0.045, 0.060, 1.0), 0)
    _mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    _mel.connect_material_property(_constant(mat, 0.04, 400), "", unreal.MaterialProperty.MP_ROUGHNESS)
    _mel.connect_material_property(_constant(mat, 0.0, 500), "", unreal.MaterialProperty.MP_METALLIC)

    # Shallow water is clear, deep water is opaque; edges fade out against the shore.
    try:
        depth = _mel.create_material_expression(mat, unreal.MaterialExpressionDepthFade, -700, 250)
        depth.set_editor_property("fade_distance_default", 220.0)
        fresnel = _mel.create_material_expression(mat, unreal.MaterialExpressionFresnel, -700, 600)
        base = _scalar_param(mat, "Opacity", 0.78, 700)
        glance = _mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -400, 600)
        _mel.connect_material_expressions(base, "", glance, "A")
        _mel.connect_material_expressions(_constant(mat, 1.0, 800), "", glance, "B")
        _mel.connect_material_expressions(fresnel, "", glance, "Alpha")
        opacity = _mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 450)
        _mel.connect_material_expressions(depth, "", opacity, "A")
        _mel.connect_material_expressions(glance, "", opacity, "B")
        _mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    except Exception as error:
        unreal.log_warning("ArcaneRealms setup: simple water opacity used ({})".format(error))
        _mel.connect_material_property(_scalar_param(mat, "Opacity", 0.82, 250), "", unreal.MaterialProperty.MP_OPACITY)

    # Ripples: two copies of a tiling normal map drifting in different directions.
    ripple = next((path for path in _RIPPLE_CANDIDATES if _eal.does_asset_exist(path)), None)
    if ripple:
        try:
            texture = _eal.load_asset(ripple)
            layers = []
            for index, (tiling, speed_x, speed_y) in enumerate(((60.0, 0.010, 0.006), (23.0, -0.007, 0.009))):
                coords = _mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1300, 1000 + index * 300)
                coords.set_editor_property("u_tiling", tiling)
                coords.set_editor_property("v_tiling", tiling)
                panner = _mel.create_material_expression(mat, unreal.MaterialExpressionPanner, -1050, 1000 + index * 300)
                panner.set_editor_property("speed_x", speed_x)
                panner.set_editor_property("speed_y", speed_y)
                _mel.connect_material_expressions(coords, "", panner, "Coordinate")
                sample = _mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -800, 1000 + index * 300)
                sample.set_editor_property("texture", texture)
                sample.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
                _mel.connect_material_expressions(panner, "", sample, "UVs")
                layers.append(sample)
            mixed = _mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -500, 1100)
            _mel.connect_material_expressions(layers[0], "RGB", mixed, "A")
            _mel.connect_material_expressions(layers[1], "RGB", mixed, "B")
            _mel.connect_material_expressions(_constant(mat, 0.5, 1300), "", mixed, "Alpha")
            _mel.connect_material_property(mixed, "", unreal.MaterialProperty.MP_NORMAL)
        except Exception as error:
            unreal.log_warning("ArcaneRealms setup: water ripples skipped ({})".format(error))
    _finish(mat)


def _make_glow():
    """Unlit translucent glow for placement previews and magical effects."""
    mat = _new_material("M_WW_Glow")
    _try_set(mat, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    _try_set(mat, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    _try_set(mat, "two_sided", True)
    color = _vector_param(mat, "Color", (0.35, 0.75, 1.0, 1.0), 0)
    opacity = _scalar_param(mat, "Opacity", 0.35, 250)
    emissive = _scalar_param(mat, "Emissive", 2.0, 400)
    glow = _mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, 350)
    _mel.connect_material_expressions(color, "", glow, "A")
    _mel.connect_material_expressions(emissive, "", glow, "B")
    _mel.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    _mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    _finish(mat)


_BUILDERS = {
    "M_WW_Tint": _make_tint,
    "M_WW_Terrain": _make_terrain,
    "M_WW_Water": _make_water,
    "M_WW_Glow": _make_glow,
}


def setup_materials():
    created = []
    for name, build in _BUILDERS.items():
        if _eal.does_asset_exist("{}/{}".format(MATERIAL_DIR, name)):
            continue
        build()
        created.append(name)
    if created:
        unreal.log("ArcaneRealms setup: created materials {}".format(", ".join(created)))
    return created


# Asset tools are not ready while the editor is still starting, so defer the
# work to the first editor tick. When run by hand the same path is used.
_handle = None


def _on_tick(_delta):
    global _handle
    if _handle is not None:
        unreal.unregister_slate_post_tick_callback(_handle)
        _handle = None
    try:
        setup_materials()
    except Exception as error:
        unreal.log_error("ArcaneRealms setup failed: {}".format(error))
    # Import any third-party assets that have been downloaded (see Tools/fetch_assets.py).
    try:
        import ww_import_assets
        if ww_import_assets.has_pending_sources():
            ww_import_assets.run()
    except Exception as error:
        unreal.log_error("ArcaneRealms asset import failed: {}".format(error))
    # Every start: materials made here, by the import or by hand need these flags to draw in a
    # standalone game (see ensure_material_usages).
    try:
        import ww_import_assets
        ww_import_assets.ensure_material_usages()
        ww_import_assets.ensure_plant_nanite()
    except Exception as error:
        unreal.log_error("ArcaneRealms material usage check failed: {}".format(error))


def _in_editor():
    """True only in the full editor. The Python plugin also loads when the project runs as a
    standalone game (-game), where the editor's asset tools do not exist and calling them crashes."""
    is_editor = getattr(unreal, "is_editor", None)
    if is_editor is not None and not is_editor():
        return False
    command_line = unreal.SystemLibrary.get_command_line().lower()
    return not any(flag in command_line.split() for flag in ("-game", "-server"))


if _in_editor():
    _handle = unreal.register_slate_post_tick_callback(_on_tick)
