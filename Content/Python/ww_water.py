"""Arcane Realms: (re)build the water material headless.
    UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=ww_water.py   (env WW_WATER_FOAM=0 to leave foam out)
"""
import os
import traceback

import unreal

import ww_import_assets

report = os.path.join(unreal.Paths.project_saved_dir(), "ArcaneRealms", "water_report.txt")
os.makedirs(os.path.dirname(report), exist_ok=True)
try:
    ww_import_assets.build_water_material(foam=os.environ.get("WW_WATER_FOAM", "1") != "0")
    text = "\n".join(ww_import_assets._log) + "\nok\n"
except Exception:
    text = traceback.format_exc()
with open(report, "w", encoding="utf-8") as f:
    f.write(text)
