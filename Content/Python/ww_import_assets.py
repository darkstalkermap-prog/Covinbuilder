"""Arcane Realms: The Worldweaver - import third-party assets into the project.

Imports whatever is present in SourceAssets/ (downloaded by Tools/fetch_assets.py)
and BundledAssets/ (committed to the repository), then builds the materials that
use them. It is run automatically when the editor starts (from init_unreal.py)
and can be run by hand: Tools > Execute Python Script.

Everything is idempotent: assets that already exist are left alone, so it is safe
to run again after downloading more.

Destinations (the game looks in exactly these places):
    /Game/ArcaneRealms/Audio/<Event folder>/        sound variations
    /Game/ArcaneRealms/Textures/Terrain/<Slot>/      terrain layer maps
    /Game/ArcaneRealms/Textures/Surfaces/<Slot>/     building surface maps
    /Game/ArcaneRealms/Materials/                    M_WW_TerrainPBR, M_WW_Surface
    /Game/ArcaneRealms/Materials/Surfaces/           MI_WW_<Slot>
    /Game/ArcaneRealms/Nature/<Slot>/<asset>/        meshes for trees, plants, rocks
"""
import json
import os
import re

import unreal

GAME_ROOT = "/Game/ArcaneRealms"
TERRAIN_SLOTS = ["ForestFloor", "Meadow", "Shore", "Rock", "Snow"]
# Terrain UVs are world position / 400 cm (see AWWTerrain::BuildChunk).
TERRAIN_UV_CM = 400.0
# Building-piece UVs are world position / 100 cm (see WWBuildPiece.cpp).
SURFACE_UV_CM = 100.0

_eal = unreal.EditorAssetLibrary
_mel = unreal.MaterialEditingLibrary
_log = []


def _note(text):
    _log.append(text)
    unreal.log("ArcaneRealms import: " + text)


def _warn(text):
    _log.append("WARNING: " + text)
    unreal.log_warning("ArcaneRealms import: " + text)


def _project_dir():
    return os.path.abspath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))


def _source_roots():
    return [os.path.join(_project_dir(), name) for name in ("BundledAssets", "SourceAssets")]


def _manifest():
    path = os.path.join(_project_dir(), "Tools", "asset_manifest.json")
    try:
        with open(path, encoding="utf-8") as handle:
            return json.load(handle)
    except (IOError, ValueError) as error:
        _warn("could not read {}: {}".format(path, error))
        return {}


def _asset_name(text):
    return re.sub(r"[^A-Za-z0-9_]", "_", text)


def _try_set(obj, prop, value):
    try:
        obj.set_editor_property(prop, value)
        return True
    except Exception as error:  # property names vary slightly between engine versions
        _warn("could not set {} on {}: {}".format(prop, obj.get_name(), error))
        return False


def _import(path, destination, name=None, replace=False):
    """Imports one file. Returns the list of created object paths."""
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("destination_path", destination)
    if name:
        task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", replace)
    task.set_editor_property("save", True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return [str(p) for p in task.get_editor_property("imported_object_paths")]


# ----------------------------------------------------------------------- audio

def import_audio():
    count = 0
    for root in _source_roots():
        audio_root = os.path.join(root, "Audio")
        if not os.path.isdir(audio_root):
            continue
        for folder, _dirs, files in os.walk(audio_root):
            relative = os.path.relpath(folder, audio_root).replace(os.sep, "/")
            if relative == ".":
                continue
            destination = "{}/Audio/{}".format(GAME_ROOT, relative)
            for filename in sorted(files):
                stem, ext = os.path.splitext(filename)
                if ext.lower() not in (".wav", ".ogg", ".flac", ".aif", ".aiff"):
                    continue
                name = _asset_name(stem)
                if _eal.does_asset_exist("{}/{}".format(destination, name)):
                    continue
                if _import(os.path.join(folder, filename), destination, name):
                    count += 1
                else:
                    _warn("audio import failed: {}".format(filename))
    _note("imported {} sound file(s)".format(count))
    return count


# -------------------------------------------------------------------- textures

def _source_file(asset):
    try:
        return asset.get_editor_property("asset_import_data").get_first_filename()
    except Exception:
        return ""


def _import_texture_set(folder, destination, prefix, asset_id=None):
    """Imports the *_diff / *_nor / *_arm maps in a folder. Returns {'D': tex, 'N': tex, 'ARM': tex} or None.

    asset_id is the manifest's id for the slot. When the manifest names a different texture
    than the one imported before, the old maps are replaced, and only the named one's files
    are used (a slot's folder keeps older downloads)."""
    result = {}
    for suffix, key in (("_diff", "D"), ("_nor", "N"), ("_arm", "ARM")):
        name = "T_{}_{}".format(prefix, key)
        asset_path = "{}/{}".format(destination, name)
        replace = False
        if asset_id and _eal.does_asset_exist(asset_path):
            source = os.path.basename(_source_file(_eal.load_asset(asset_path)))
            if source and not source.startswith(asset_id + "_"):
                # Imported over the old texture in place: deleting it fails while the
                # terrain material still uses it.
                _note("{} changed to {}: replacing {}".format(prefix, asset_id, source))
                replace = True
        if replace or not _eal.does_asset_exist(asset_path):
            matches = [f for f in sorted(os.listdir(folder)) if os.path.splitext(f)[0].endswith(suffix)]
            if asset_id:
                matches = [f for f in matches if f.startswith(asset_id + "_")] or matches
            if not matches:
                return None
            if not _import(os.path.join(folder, matches[0]), destination, name, replace):
                _warn("texture import failed: {}".format(matches[0]))
                return None
            texture = _eal.load_asset(asset_path)
            if texture is None:
                return None
            if key == "N":
                _try_set(texture, "srgb", False)
                _try_set(texture, "compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            elif key == "ARM":
                _try_set(texture, "srgb", False)
                _try_set(texture, "compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            # Streamed mips keep memory proportional to what is on screen.
            _try_set(texture, "never_stream", False)
            _eal.save_loaded_asset(texture)
        result[key] = _eal.load_asset(asset_path)
        if result[key] is None:
            return None
    return result


def import_texture_sets(kind, manifest=None):
    """kind is 'Terrain' or 'Surfaces'. Returns {slot: maps}."""
    section = {"Terrain": "terrain_layers", "Surfaces": "surfaces"}[kind]
    ids = {entry["slot"]: entry["id"] for entry in (manifest or {}).get(section, [])}
    sets = {}
    for root in _source_roots():
        base = os.path.join(root, "PolyHaven", kind)
        if not os.path.isdir(base):
            continue
        for slot in sorted(os.listdir(base)):
            folder = os.path.join(base, slot)
            if not os.path.isdir(folder) or slot in sets:
                continue
            maps = _import_texture_set(folder, "{}/Textures/{}/{}".format(GAME_ROOT, kind, slot), slot, ids.get(slot))
            if maps:
                sets[slot] = maps
    _note("{} texture sets ready: {}".format(kind, ", ".join(sorted(sets)) or "none"))
    return sets


# ------------------------------------------------------------------- materials

def _new_material(name):
    path = "{}/Materials/{}".format(GAME_ROOT, name)
    if _eal.does_asset_exist(path):
        _eal.delete_asset(path)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    return tools.create_asset(name, GAME_ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())


def _sample(mat, texture, sampler_type, uv_node, x, y):
    node = _mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, x, y)
    node.set_editor_property("texture", texture)
    node.set_editor_property("sampler_type", sampler_type)
    # Shared wrap sampler: lifts the 16-sampler limit for multi-layer materials.
    _try_set(node, "sampler_source", unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    _mel.connect_material_expressions(uv_node, "", node, "UVs")
    return node


def _lerp(mat, a, b, alpha, alpha_output, x, y):
    node = _mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
    _mel.connect_material_expressions(a, "RGB" if _is_sample(a) else "", node, "A")
    _mel.connect_material_expressions(b, "RGB" if _is_sample(b) else "", node, "B")
    _mel.connect_material_expressions(alpha, alpha_output, node, "Alpha")
    return node


def _is_sample(node):
    return isinstance(node, unreal.MaterialExpressionTextureSample)


def _mask(mat, source, channel, x, y):
    node = _mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y)
    for name in ("r", "g", "b", "a"):
        node.set_editor_property(name, name == channel)
    _mel.connect_material_expressions(source, "RGB" if _is_sample(source) else "", node, "")
    return node


def build_terrain_material(layers, manifest):
    """M_WW_TerrainPBR: five scanned ground layers blended by the terrain's vertex colour.

    Vertex colour written by AWWTerrain in PBR mode:
        R = meadow grass, G = rock, B = shore, A = snow, remainder = forest floor.
    """
    if "ForestFloor" not in layers:
        _note("terrain material skipped: the ForestFloor layer is not downloaded")
        return False
    sizes = {entry["slot"]: float(entry.get("size_cm", 200)) for entry in manifest.get("terrain_layers", [])}
    mat = _new_material("M_WW_TerrainPBR")
    vertex = _mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -1700, -300)

    samples = {}
    for row, slot in enumerate(TERRAIN_SLOTS):
        maps = layers.get(slot) or layers["ForestFloor"]
        tiling = TERRAIN_UV_CM / sizes.get(slot if slot in layers else "ForestFloor", 200.0)
        uv = _mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1700, row * 420)
        uv.set_editor_property("u_tiling", tiling)
        uv.set_editor_property("v_tiling", tiling)
        samples[slot] = {
            "D": _sample(mat, maps["D"], unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, uv, -1400, row * 420),
            "N": _sample(mat, maps["N"], unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, uv, -1400, row * 420 + 130),
            "ARM": _sample(mat, maps["ARM"], unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, uv, -1400, row * 420 + 260),
        }

    # Meadow tint: scanned grass is dry, real-world grass; the manifest's "tint" greens it.
    tint = next((entry.get("tint") for entry in manifest.get("terrain_layers", [])
                 if entry["slot"] == "Meadow" and entry.get("tint")), None)
    if tint and "Meadow" in layers:
        param = _mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -1400, -420)
        param.set_editor_property("parameter_name", "MeadowTint")
        param.set_editor_property("default_value", unreal.LinearColor(tint[0], tint[1], tint[2], 1.0))
        tinted = _mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1150, 420)
        _mel.connect_material_expressions(samples["Meadow"]["D"], "RGB", tinted, "A")
        _mel.connect_material_expressions(param, "", tinted, "B")
        samples["Meadow"]["D"] = tinted

    # Second rock: blended into the cliffs in large, irregular patches (procedural noise in
    # world space, features about 30 m across), so one rock does not repeat across a mountain.
    if "RockAlt" in layers and "Rock" in layers:
        alt_tiling = TERRAIN_UV_CM / sizes.get("RockAlt", 900.0)
        uv_alt = _mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -2300, 2300)
        uv_alt.set_editor_property("u_tiling", alt_tiling)
        uv_alt.set_editor_property("v_tiling", alt_tiling)
        noise = _mel.create_material_expression(mat, unreal.MaterialExpressionNoise, -2000, 2700)
        _try_set(noise, "scale", 0.00033)
        _try_set(noise, "levels", 3)
        _try_set(noise, "output_min", 0.0)
        _try_set(noise, "output_max", 1.0)
        shifted = _mel.create_material_expression(mat, unreal.MaterialExpressionSubtract, -1800, 2700)
        _mel.connect_material_expressions(noise, "", shifted, "A")
        shifted.set_editor_property("const_b", 0.52)
        sharpened = _mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1650, 2700)
        _mel.connect_material_expressions(shifted, "", sharpened, "A")
        sharpened.set_editor_property("const_b", 5.0)
        patches = _mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -1500, 2700)
        _mel.connect_material_expressions(sharpened, "", patches, "")
        for row, (key, sampler) in enumerate((("D", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR),
                                               ("N", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL),
                                               ("ARM", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS))):
            alt = _sample(mat, layers["RockAlt"][key], sampler, uv_alt, -2000, 2300 + row * 130)
            samples["Rock"][key] = _lerp(mat, samples["Rock"][key], alt, patches, "", -1150, 2300 + row * 130)

    blended = {}
    for column, key in enumerate(("D", "N", "ARM")):
        x = -900 + column * 40
        y = column * 600
        node = _lerp(mat, samples["ForestFloor"][key], samples["Meadow"][key], vertex, "R", x, y)
        node = _lerp(mat, node, samples["Shore"][key], vertex, "B", x + 180, y)
        node = _lerp(mat, node, samples["Rock"][key], vertex, "G", x + 360, y)
        node = _lerp(mat, node, samples["Snow"][key], vertex, "A", x + 540, y)
        blended[key] = node

    _mel.connect_material_property(blended["D"], "", unreal.MaterialProperty.MP_BASE_COLOR)
    _mel.connect_material_property(blended["N"], "", unreal.MaterialProperty.MP_NORMAL)
    _mel.connect_material_property(_mask(mat, blended["ARM"], "r", -100, 1300), "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    _mel.connect_material_property(_mask(mat, blended["ARM"], "g", -100, 1450), "", unreal.MaterialProperty.MP_ROUGHNESS)
    _mel.recompile_material(mat)
    _eal.save_loaded_asset(mat)
    _note("built M_WW_TerrainPBR from layers: {}".format(", ".join(s for s in TERRAIN_SLOTS if s in layers)))
    return True


def build_surface_materials(surfaces, manifest):
    """M_WW_Surface (parent) and one MI_WW_<Slot> per downloaded building surface."""
    if not surfaces:
        return 0
    parent_path = "{}/Materials/M_WW_Surface".format(GAME_ROOT)
    if not _eal.does_asset_exist(parent_path):
        mat = _new_material("M_WW_Surface")
        first = surfaces[sorted(surfaces)[0]]

        tiling = _mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -1500, -100)
        tiling.set_editor_property("parameter_name", "Tiling")
        tiling.set_editor_property("default_value", 0.5)
        coords = _mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1500, 50)
        uv = _mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1250, 0)
        _mel.connect_material_expressions(coords, "", uv, "A")
        _mel.connect_material_expressions(tiling, "", uv, "B")

        def texture_param(name, texture, sampler_type, y):
            node = _mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -1000, y)
            node.set_editor_property("parameter_name", name)
            node.set_editor_property("texture", texture)
            node.set_editor_property("sampler_type", sampler_type)
            _mel.connect_material_expressions(uv, "", node, "UVs")
            return node

        base = texture_param("BaseColorTex", first["D"], unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -200)
        normal = texture_param("NormalTex", first["N"], unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, 100)
        arm = texture_param("ARMTex", first["ARM"], unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, 400)

        tint = _mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -1000, -450)
        tint.set_editor_property("parameter_name", "Tint")
        tint.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
        tinted = _mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -600, -300)
        _mel.connect_material_expressions(base, "RGB", tinted, "A")
        _mel.connect_material_expressions(tint, "", tinted, "B")

        _mel.connect_material_property(tinted, "", unreal.MaterialProperty.MP_BASE_COLOR)
        _mel.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
        _mel.connect_material_property(arm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
        _mel.connect_material_property(arm, "G", unreal.MaterialProperty.MP_ROUGHNESS)
        _mel.connect_material_property(arm, "B", unreal.MaterialProperty.MP_METALLIC)
        _mel.recompile_material(mat)
        _eal.save_loaded_asset(mat)
        _note("built M_WW_Surface")

    parent = _eal.load_asset(parent_path)
    sizes = {entry["slot"]: float(entry.get("size_cm", 200)) for entry in manifest.get("surfaces", [])}
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    made = 0
    for slot, maps in sorted(surfaces.items()):
        name = "MI_WW_{}".format(slot)
        folder = "{}/Materials/Surfaces".format(GAME_ROOT)
        if _eal.does_asset_exist("{}/{}".format(folder, name)):
            continue
        instance = tools.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        _mel.set_material_instance_parent(instance, parent)
        _mel.set_material_instance_texture_parameter_value(instance, "BaseColorTex", maps["D"])
        _mel.set_material_instance_texture_parameter_value(instance, "NormalTex", maps["N"])
        _mel.set_material_instance_texture_parameter_value(instance, "ARMTex", maps["ARM"])
        _mel.set_material_instance_scalar_parameter_value(instance, "Tiling", SURFACE_UV_CM / sizes.get(slot, 200.0))
        _mel.update_material_instance(instance)
        _eal.save_loaded_asset(instance)
        made += 1
    _note("built {} surface material instance(s)".format(made))
    return made


# ---------------------------------------------------------------------- models

def _configure_mesh(mesh):
    """Nanite on, and no collision: the game supplies simple collision proxies for plants and rocks."""
    try:
        settings = mesh.get_editor_property("nanite_settings")
        settings.set_editor_property("enabled", True)
        subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        subsystem.set_nanite_settings(mesh, settings, True)
    except Exception as error:
        _warn("could not enable Nanite on {}: {}".format(mesh.get_name(), error))
    _eal.save_loaded_asset(mesh)


def import_models():
    imported = 0
    for root in _source_roots():
        base = os.path.join(root, "PolyHaven", "Models")
        if not os.path.isdir(base):
            continue
        for slot in sorted(os.listdir(base)):
            slot_dir = os.path.join(base, slot)
            if not os.path.isdir(slot_dir):
                continue
            for asset_id in sorted(os.listdir(slot_dir)):
                source = os.path.join(slot_dir, asset_id, asset_id + ".import.gltf")
                if not os.path.isfile(source):
                    continue
                destination = "{}/Nature/{}/{}".format(GAME_ROOT, slot, _asset_name(asset_id))
                if _eal.does_directory_exist(destination) and _eal.does_directory_have_assets(destination, True):
                    continue
                _note("importing model {} (large models can take several minutes)".format(asset_id))
                created = _import(source, destination)
                if not created:
                    _warn("model import produced nothing: {}".format(asset_id))
                    continue
                for asset_path in _eal.list_assets(destination, True, False):
                    asset = _eal.load_asset(asset_path)
                    if isinstance(asset, unreal.StaticMesh):
                        _configure_mesh(asset)
                # The glTF importer (Interchange) leaves some of what it creates, such as the
                # materials, unsaved: the game, which reads only what is on disk, then drew the
                # trees without their leaves. Save everything under the model's folder.
                _eal.save_directory(destination, True, True)
                imported += 1
    _note("imported {} model(s)".format(imported))
    return imported


# ------------------------------------------------------------------------ main

def run():
    del _log[:]
    manifest = _manifest()
    steps = [
        ("audio", import_audio),
        ("terrain textures", lambda: build_terrain_material(import_texture_sets("Terrain", manifest), manifest)),
        ("surface textures", lambda: build_surface_materials(import_texture_sets("Surfaces", manifest), manifest)),
        ("models", import_models),
    ]
    with unreal.ScopedSlowTask(len(steps), "Arcane Realms: importing assets") as progress:
        progress.make_dialog(True)
        for label, step in steps:
            progress.enter_progress_frame(1, "Arcane Realms: " + label)
            try:
                step()
            except Exception as error:  # one failed step must not block the others
                _warn("{} step failed: {}".format(label, error))

    # Some imported materials are marked unsaved again after their folder was saved
    # (the editor then asks on exit, and a standalone game would not see them).
    try:
        unreal.EditorLoadingAndSavingUtils.save_dirty_packages(False, True)
    except Exception as error:
        _warn("could not save imported content: {}".format(error))

    report_dir = os.path.join(_project_dir(), "Saved", "ArcaneRealms")
    try:
        os.makedirs(report_dir, exist_ok=True)
        with open(os.path.join(report_dir, "import_report.txt"), "w", encoding="utf-8") as handle:
            handle.write("\n".join(_log) + "\n")
    except IOError:
        pass
    return list(_log)


# The game draws plants, rocks and build pieces through Nanite and instanced meshes. The
# editor adds a material's usage flags for those on the fly, but a standalone game cannot,
# and drew such meshes with the default material instead (trees without their leaves).
_USAGE_FLAGS = ("used_with_nanite", "used_with_instanced_static_meshes")


def _project_copy(material, copies):
    """Returns a copy of an engine material or material instance inside the project, made once.
    A copied instance is itself pointed at a copy of its own parent, up to the base material."""
    source = material.get_path_name().split(".")[0]
    if source in copies:
        return copies[source]
    target = "{}/Materials/Imported/{}".format(GAME_ROOT, material.get_name())
    if not _eal.does_asset_exist(target) and not _eal.duplicate_asset(source, target):
        _warn("could not copy {} into the project".format(source))
        copies[source] = None
        return None
    copy = _eal.load_asset(target)
    copies[source] = copy
    if isinstance(copy, unreal.MaterialInstanceConstant):
        parent = copy.get_editor_property("parent")
        if parent is not None and not parent.get_path_name().startswith("/Game/"):
            parent_copy = _project_copy(parent, copies)
            if parent_copy is not None:
                _mel.set_material_instance_parent(copy, parent_copy)
                _mel.update_material_instance(copy)
    _eal.save_loaded_asset(copy)
    return copy


def _own_parent_materials():
    """Imported models' materials are instances of the glTF importer's materials, which live in
    the engine (/InterchangeAssets). Usage flags belong on the base material and the engine's
    files must not be changed, so the importer's materials are copied into the project once
    and the instances are pointed at the copies."""
    copies = {}
    moved = 0
    for asset_path in _eal.list_assets(GAME_ROOT, True, False):
        if str(_eal.find_asset_data(asset_path).asset_class_path.asset_name) != "MaterialInstanceConstant":
            continue
        instance = _eal.load_asset(asset_path)
        parent = instance.get_editor_property("parent")
        if parent is None or parent.get_path_name().startswith("/Game/"):
            continue
        parent_copy = _project_copy(parent, copies)
        if parent_copy is None:
            continue
        _mel.set_material_instance_parent(instance, parent_copy)
        _mel.update_material_instance(instance)
        _eal.save_loaded_asset(instance)
        moved += 1
    if moved:
        _note("pointed {} imported material(s) at project copies of {}".format(moved, ", ".join(sorted(copies))))


def ensure_material_usages():
    """Sets the Nanite and instanced-mesh usage flags on every material under the game's folder."""
    fixed = []
    # At editor start-up the asset registry is still being filled in the background:
    # scan the game's folder first or the imported materials are not listed yet.
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([GAME_ROOT], True)
    _own_parent_materials()
    for asset_path in _eal.list_assets(GAME_ROOT, True, False):
        data = _eal.find_asset_data(asset_path)
        if str(data.asset_class_path.asset_name) != "Material":
            continue
        material = _eal.load_asset(asset_path)
        changed = False
        for flag in _USAGE_FLAGS:
            try:
                if not material.get_editor_property(flag):
                    material.set_editor_property(flag, True)
                    changed = True
            except Exception as error:
                _warn("could not set {} on {}: {}".format(flag, material.get_name(), error))
        if changed:
            _mel.recompile_material(material)
            _eal.save_loaded_asset(material)
            fixed.append(material.get_name())
    if fixed:
        _note("set Nanite / instanced usage on {} material(s)".format(len(fixed)))
    return fixed


def ensure_plant_nanite():
    """Turns on Nanite's Preserve Area for every imported plant (everything but boulders).
    Without it Nanite drops thin leaf cards as it simplifies a distant tree, and trees further
    than a few dozen metres away showed bare branches."""
    changed = []
    root = GAME_ROOT + "/Nature"
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([root], True)
    subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for asset_path in _eal.list_assets(root, True, False):
        if "/Nature/Boulder/" in asset_path:
            continue
        if str(_eal.find_asset_data(asset_path).asset_class_path.asset_name) != "StaticMesh":
            continue
        mesh = _eal.load_asset(asset_path)
        settings = mesh.get_editor_property("nanite_settings")
        try:
            # Unreal 5.4 to 5.6 call it "preserve_area"; 5.7 and later "shape_preservation".
            if hasattr(unreal, "NaniteShapePreservation"):
                wanted = unreal.NaniteShapePreservation.PRESERVE_AREA
                if settings.get_editor_property("shape_preservation") == wanted:
                    continue
                settings.set_editor_property("shape_preservation", wanted)
            else:
                if settings.get_editor_property("preserve_area"):
                    continue
                settings.set_editor_property("preserve_area", True)
            if subsystem is not None:
                subsystem.set_nanite_settings(mesh, settings, True)
            else:  # no editor subsystems when run as a commandlet: set it on the mesh (rebuilds it)
                mesh.set_editor_property("nanite_settings", settings)
            _eal.save_loaded_asset(mesh)
            changed.append(mesh.get_name())
        except Exception as error:
            _warn("could not set Preserve Area on {}: {}".format(mesh.get_name(), error))
    if changed:
        _note("Nanite Preserve Area on {} plant mesh(es)".format(len(changed)))
    return changed


def has_pending_sources():
    """True if any source folder exists, so startup can skip the import quickly when there is nothing."""
    return any(os.path.isdir(root) for root in _source_roots())


if __name__ == "__main__":
    run()
