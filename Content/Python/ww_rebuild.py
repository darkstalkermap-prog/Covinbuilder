"""Arcane Realms: rebuild generated materials and import new assets without opening the editor window.

    UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=ww_rebuild.py

Does what the editor does at start-up (init_unreal.py): the small project materials, the import of
everything in SourceAssets/ and BundledAssets/, and the usage flags a packaged game needs.
"""
import unreal

import init_unreal
import ww_import_assets

init_unreal.setup_materials()
for line in ww_import_assets.run():
    unreal.log("ww_rebuild: " + line)
try:
    import ww_character   # the human body, hair and garments (MakeHuman, CC0), and their materials
    ww_character.run()
except Exception as error:
    unreal.log_error("ww_rebuild: character import failed: {}".format(error))
ww_import_assets.ensure_material_usages()
ww_import_assets.ensure_plant_nanite()
ww_import_assets.add_plant_wind()
ww_import_assets.build_water_material()
ww_import_assets.build_sky_material()
unreal.log("ww_rebuild: done")
