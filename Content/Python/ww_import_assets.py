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


MPC_PATH = GAME_ROOT + "/Materials/MPC_WW_World"


def ensure_world_parameters():
    """MPC_WW_World: values the game sets at run time and every material can read
    (ground wetness after rain, wind strength and direction for plants and water)."""
    if _eal.does_asset_exist(MPC_PATH):
        return _eal.load_asset(MPC_PATH)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mpc = tools.create_asset("MPC_WW_World", GAME_ROOT + "/Materials", unreal.MaterialParameterCollection,
                             unreal.MaterialParameterCollectionFactoryNew())
    scalars = []
    for name, value in (("Wetness", 0.0), ("WindStrength", 0.35), ("WindDirX", 0.8), ("WindDirY", 0.6)):
        param = unreal.CollectionScalarParameter()
        param.set_editor_property("parameter_name", name)
        param.set_editor_property("default_value", value)
        scalars.append(param)
    mpc.set_editor_property("scalar_parameters", scalars)
    _eal.save_loaded_asset(mpc)
    _note("created MPC_WW_World")
    return mpc


class _Graph(object):
    """Small helpers for building a material graph from Python."""

    def __init__(self, mat):
        self.mat = mat
        self.y = 0

    def node(self, cls, x=-1200, y=None, **props):
        if y is None:
            self.y += 60
            y = self.y
        n = _mel.create_material_expression(self.mat, cls, x, y)
        for key, value in props.items():
            n.set_editor_property(key, value)
        return n

    def link(self, src, src_out, dst, dst_in):
        _mel.connect_material_expressions(src, src_out, dst, dst_in)

    def const(self, value):
        return self.node(unreal.MaterialExpressionConstant, r=float(value))

    def op(self, cls, a, b, a_out="", b_out=""):
        n = self.node(cls)
        for src, out, pin in ((a, a_out, "A"), (b, b_out, "B")):
            if isinstance(src, (int, float)):
                n.set_editor_property("const_" + pin.lower(), float(src))
            else:
                self.link(src, out, n, pin)
        return n

    def mul(self, a, b, a_out="", b_out=""):
        return self.op(unreal.MaterialExpressionMultiply, a, b, a_out, b_out)

    def add(self, a, b, a_out="", b_out=""):
        return self.op(unreal.MaterialExpressionAdd, a, b, a_out, b_out)

    def sub(self, a, b, a_out="", b_out=""):
        return self.op(unreal.MaterialExpressionSubtract, a, b, a_out, b_out)

    def div(self, a, b, a_out="", b_out=""):
        return self.op(unreal.MaterialExpressionDivide, a, b, a_out, b_out)

    def sat(self, a, a_out=""):
        n = self.node(unreal.MaterialExpressionSaturate)
        self.link(a, a_out, n, "")
        return n

    def mask(self, src, channels, src_out=""):
        n = self.node(unreal.MaterialExpressionComponentMask)
        for ch in "rgba":
            n.set_editor_property(ch, ch in channels)
        self.link(src, src_out, n, "")
        return n

    def lerp(self, a, b, alpha, a_out="", b_out="", alpha_out=""):
        n = self.node(unreal.MaterialExpressionLinearInterpolate)
        for src, out, pin in ((a, a_out, "A"), (b, b_out, "B"), (alpha, alpha_out, "Alpha")):
            if isinstance(src, (int, float)):
                n.set_editor_property("const_" + pin.lower(), float(src))
            else:
                self.link(src, out, n, pin)
        return n

    def sample(self, texture, sampler_type, uv):
        n = self.node(unreal.MaterialExpressionTextureSample)
        n.set_editor_property("texture", texture)
        n.set_editor_property("sampler_type", sampler_type)
        # Shared wrap sampler: lifts the 16-sampler limit for multi-layer materials.
        _try_set(n, "sampler_source", unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        self.link(uv, "", n, "UVs")
        return n

    def append(self, a, b, a_out="", b_out=""):
        n = self.node(unreal.MaterialExpressionAppendVector)
        self.link(a, a_out, n, "A")
        self.link(b, b_out, n, "B")
        return n


_COLOR = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
_NORMAL = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
_MASKS = unreal.MaterialSamplerType.SAMPLERTYPE_MASKS

# Blend order over the base layer (ForestFloor), with where each weight is stored on the terrain's
# vertices by AWWTerrain::LayerWeights: (slot, source, channel).
_TERRAIN_ORDER = [
    ("Meadow", "color", "r"),
    ("Needles", "uv2", "r"),
    ("Moss", "uv1", "r"),
    ("Mud", "uv1", "g"),
    ("Shore", "color", "b"),
    ("Scree", "uv2", "g"),
    ("Rock", "color", "g"),
    ("Snow", "color", "a"),
]


def build_terrain_material(layers, manifest):
    """M_WW_TerrainPBR: nine scanned ground layers blended by weights the terrain writes per vertex.

    Weights (written by AWWTerrain::LayerWeights): vertex colour = meadow, rock, river sediment, snow;
    UV1 = moss, mud; UV2 = pine needles, scree; UV3.x = wetness. The remainder is the base layer,
    broadleaf leaf litter. Against repetition and stretching:
      * every flat layer is also sampled at about a quarter of its scale and mixed in with distance,
        and a very large brightness variation runs over everything;
      * rock is projected from three sides (triplanar), so cliffs are not smeared, with a second rock
        blended in in large patches.
    Wet ground (streams, banks, after rain: MPC_WW_World.Wetness) is darker and glossier.
    """
    if "ForestFloor" not in layers:
        _note("terrain material skipped: the ForestFloor layer is not downloaded")
        return False
    sizes = {entry["slot"]: float(entry.get("size_cm", 200)) for entry in manifest.get("terrain_layers", [])}
    mpc = ensure_world_parameters()
    mat = _new_material("M_WW_TerrainPBR")
    g = _Graph(mat)

    vertex = g.node(unreal.MaterialExpressionVertexColor)
    uv1 = g.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=1)
    uv2 = g.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=2)
    uv3 = g.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=3)
    sources = {"color": vertex, "uv1": uv1, "uv2": uv2}
    base_uv = g.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=0)   # world cm / 400

    # Distance from the camera: 0 within 15 m, 1 beyond about 55 m.
    depth = g.node(unreal.MaterialExpressionPixelDepth)
    far = g.sat(g.div(g.sub(depth, 1500.0), 4000.0))
    far_mix = g.mul(far, 0.6)

    def planar(slot):
        maps = layers.get(slot) or layers["ForestFloor"]
        tiling = TERRAIN_UV_CM / sizes.get(slot if slot in layers else "ForestFloor", 200.0)
        near_uv = g.mul(base_uv, tiling)
        far_uv = g.mul(base_uv, tiling * 0.27)
        near_d = g.sample(maps["D"], _COLOR, near_uv)
        far_d = g.sample(maps["D"], _COLOR, far_uv)
        return {
            "D": g.lerp(near_d, far_d, far_mix, "RGB", "RGB"),
            "N": g.mask(g.sample(maps["N"], _NORMAL, near_uv), "rgb", "RGB"),
            "ARM": g.mask(g.sample(maps["ARM"], _MASKS, near_uv), "rgb", "RGB"),
        }

    # Triplanar projection for rock (world position in cm).
    world = g.node(unreal.MaterialExpressionWorldPosition)
    vnormal = g.node(unreal.MaterialExpressionVertexNormalWS)
    absn = g.node(unreal.MaterialExpressionAbs)
    g.link(vnormal, "", absn, "")
    sharp = g.mul(g.mul(absn, absn), g.mul(absn, absn))   # |n|^4: crisp transitions between projections
    wsum = g.add(g.add(g.mask(sharp, "r"), g.mask(sharp, "g")), g.mask(sharp, "b"))
    wts = g.div(sharp, wsum)
    wx, wy, wz = g.mask(wts, "r"), g.mask(wts, "g"), g.mask(wts, "b")
    proj = {"xy": g.mask(world, "rg"), "xz": g.mask(world, "rb"), "yz": g.mask(world, "gb")}

    def triplanar(slot, size_scale=1.0):
        maps = layers.get(slot) or layers["Rock"]
        size = sizes.get(slot, 600.0) * size_scale
        out = {}
        for key, sampler in (("D", _COLOR), ("N", _NORMAL), ("ARM", _MASKS)):
            tz = g.mask(g.sample(maps[key], sampler, g.div(proj["xy"], size)), "rgb", "RGB")
            ty = g.mask(g.sample(maps[key], sampler, g.div(proj["xz"], size)), "rgb", "RGB")
            tx = g.mask(g.sample(maps[key], sampler, g.div(proj["yz"], size)), "rgb", "RGB")
            out[key] = g.add(g.add(g.mul(tx, wx), g.mul(ty, wy)), g.mul(tz, wz))
        # Far away the same rock is also laid at seven times its size, so mountainsides keep
        # visible strata and cracks instead of averaging out to a flat colour.
        big = size * 7.0
        fz = g.mask(g.sample(maps["D"], _COLOR, g.div(proj["xy"], big)), "rgb", "RGB")
        fy = g.mask(g.sample(maps["D"], _COLOR, g.div(proj["xz"], big)), "rgb", "RGB")
        fx = g.mask(g.sample(maps["D"], _COLOR, g.div(proj["yz"], big)), "rgb", "RGB")
        far_d = g.add(g.add(g.mul(fx, wx), g.mul(fy, wy)), g.mul(fz, wz))
        out["D"] = g.lerp(out["D"], far_d, g.mul(far, 0.4))
        return out

    samples = {"ForestFloor": planar("ForestFloor")}
    for slot, _src, _ch in _TERRAIN_ORDER:
        if slot == "Rock":
            continue
        samples[slot] = planar(slot)
    if "Rock" in layers:
        rock = triplanar("Rock")
        if "RockAlt" in layers:
            alt = triplanar("RockAlt")
            noise = g.node(unreal.MaterialExpressionNoise)
            _try_set(noise, "scale", 0.00009)
            _try_set(noise, "levels", 3)
            _try_set(noise, "output_min", 0.0)
            _try_set(noise, "output_max", 1.0)
            g.link(world, "", noise, "Position")
            patches = g.sat(g.mul(g.sub(noise, 0.45), 2.0))
            rock = {k: g.lerp(rock[k], alt[k], patches) for k in rock}
        samples["Rock"] = rock
    else:
        samples["Rock"] = planar("Rock")

    # Meadow tint: tones a lush scanned lawn down to a field's colour (manifest "tint").
    tint = next((entry.get("tint") for entry in manifest.get("terrain_layers", [])
                 if entry["slot"] == "Meadow" and entry.get("tint")), None)
    if tint and "Meadow" in layers:
        param = g.node(unreal.MaterialExpressionVectorParameter, parameter_name="MeadowTint",
                       default_value=unreal.LinearColor(tint[0], tint[1], tint[2], 1.0))
        lawn = g.node(unreal.MaterialExpressionDesaturation)
        g.link(samples["Meadow"]["D"], "", lawn, "")
        g.link(g.const(0.35), "", lawn, "Fraction")
        samples["Meadow"]["D"] = g.mul(lawn, g.mask(param, "rgb"))
    if "MeadowAlt" in layers and "Meadow" in layers:
        # Drier, browner grass in broad, soft patches (features of 40-120 m).
        dry = planar("MeadowAlt")
        # The dry grass scan is pale and yellow from above: pulled towards a late-summer field green.
        dry["D"] = g.mul(dry["D"], g.node(unreal.MaterialExpressionConstant3Vector,
                                         constant=unreal.LinearColor(0.62, 0.78, 0.45, 1.0)))
        noise = g.node(unreal.MaterialExpressionNoise)
        _try_set(noise, "scale", 0.00012)
        _try_set(noise, "levels", 4)
        _try_set(noise, "output_min", 0.0)
        _try_set(noise, "output_max", 1.0)
        g.link(world, "", noise, "Position")
        patches = g.sat(g.mul(g.sub(noise, 0.42), 2.2))
        samples["Meadow"] = {k: g.lerp(samples["Meadow"][k], dry[k], patches) for k in samples["Meadow"]}

    blended = dict(samples["ForestFloor"])
    for slot, src, ch in _TERRAIN_ORDER:
        # Vertex colour: read each channel from its own output pin (the default pin is RGB only).
        weight = sources[src] if src != "color" else None
        weight = g.mask(sources[src], ch) if src != "color" else g.mask(vertex, "r", ch.upper())
        for key in ("D", "N", "ARM"):
            blended[key] = g.lerp(blended[key], samples[slot][key], weight)

    # Large-scale brightness variation (features of 30-90 m) so no stretch of ground looks stamped.
    macro = g.sample(layers["ForestFloor"]["D"], _COLOR, g.mul(base_uv, 0.011))
    lum = g.mask(macro, "g", "RGB")
    variation = g.lerp(0.82, 1.14, g.sat(g.mul(lum, 2.4)))
    base_color = g.mul(blended["D"], variation)

    # Wetness: streams, banks and hollows, plus rain over everything.
    rain = g.node(unreal.MaterialExpressionCollectionParameter, collection=mpc, parameter_name="Wetness")
    local_wet = g.sat(g.mul(g.sub(g.mask(uv3, "r"), 0.55), 2.5))
    wet = g.sat(g.add(local_wet, g.mul(rain, g.sub(1.0, g.mask(vertex, "r", "A")))))
    base_color = g.mul(base_color, g.lerp(1.0, 0.58, wet))
    rough = g.lerp(g.mask(blended["ARM"], "g"), 0.2, g.mul(wet, 0.85))

    _mel.connect_material_property(base_color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    _mel.connect_material_property(blended["N"], "", unreal.MaterialProperty.MP_NORMAL)
    _mel.connect_material_property(g.mask(blended["ARM"], "r"), "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    _mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    _mel.recompile_material(mat)
    _eal.save_loaded_asset(mat)
    _note("built M_WW_TerrainPBR from layers: {}".format(
        ", ".join(s for s in ["ForestFloor"] + [o[0] for o in _TERRAIN_ORDER] if s in layers)))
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
        if subsystem is not None:
            subsystem.set_nanite_settings(mesh, settings, True)
        else:  # no editor subsystems when run as a commandlet: set it on the mesh (rebuilds it)
            mesh.set_editor_property("nanite_settings", settings)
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
            # A plant imported from the command line may not have Nanite on yet either.
            enabled = settings.get_editor_property("enabled")
            settings.set_editor_property("enabled", True)
            if hasattr(unreal, "NaniteShapePreservation"):
                wanted = unreal.NaniteShapePreservation.PRESERVE_AREA
                if enabled and settings.get_editor_property("shape_preservation") == wanted:
                    continue
                settings.set_editor_property("shape_preservation", wanted)
            else:
                if enabled and settings.get_editor_property("preserve_area"):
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
