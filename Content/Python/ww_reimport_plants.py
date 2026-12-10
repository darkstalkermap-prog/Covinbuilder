"""Arcane Realms: import the plant models again (after their cut-out textures changed).

    UnrealEditor-Cmd.exe <project> -run=pythonscript -script=ww_reimport_plants.py

Removes the imported copies under /Game/ArcaneRealms/Nature for every slot that has leaves or blades
(not boulders or deadwood), then runs the normal import, which brings them in again from SourceAssets.
"""
import os

import unreal

import ww_import_assets

eal = unreal.EditorAssetLibrary
# WW_REIMPORT_SLOTS=Grass,Fern limits it to some slots.
wanted = os.environ.get("WW_REIMPORT_SLOTS", "Pine,Oak,Bush,Wildflower,Grass,Fern,Litter").split(",")
for slot in wanted:
    path = "/Game/ArcaneRealms/Nature/" + slot
    if eal.does_directory_exist(path):
        eal.delete_directory(path)
for line in ww_import_assets.run():
    unreal.log("ww_reimport: " + line)
ww_import_assets.ensure_material_usages()
ww_import_assets.ensure_plant_nanite()
