"""Arcane Realms: (re)build the plants' wind without opening the editor window.

    UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=ww_wind.py
"""
import os
import traceback

import unreal

import ww_import_assets

report = os.path.join(unreal.Paths.project_saved_dir(), "ArcaneRealms", "wind_report.txt")
os.makedirs(os.path.dirname(report), exist_ok=True)
try:
    ww_import_assets.add_plant_wind()
    lines = ww_import_assets._log if hasattr(ww_import_assets, "_log") else []
    text = "\n".join(str(l) for l in lines) + "\nok\n"
except Exception:
    text = traceback.format_exc()
with open(report, "w", encoding="utf-8") as f:
    f.write(text)
