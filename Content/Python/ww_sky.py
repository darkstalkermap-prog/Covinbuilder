"""Arcane Realms: (re)build the sky material headless.
    UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=ww_sky.py
"""
import os
import traceback

import unreal

import ww_import_assets

report = os.path.join(unreal.Paths.project_saved_dir(), "ArcaneRealms", "sky_report.txt")
os.makedirs(os.path.dirname(report), exist_ok=True)
try:
    ww_import_assets.build_sky_material()
    text = "\n".join(ww_import_assets._log) + "\nok\n"
except Exception:
    text = traceback.format_exc()
with open(report, "w", encoding="utf-8") as f:
    f.write(text)
