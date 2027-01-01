"""Dunkle Flecken auf den Figuren beheben.

1. Lauf: holt die Farbbilder nach Saved/FigurTexturen/roh.
Dann Tools/figuren_flecken.ps1 ausfuehren.
2. Lauf (Unreal Editor geschlossen): ersetzt die Farbbilder durch die gefuellten.
Vorher Content/Figuren sichern.
"""
import os
import unreal

saved = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "FigurTexturen")
roh = os.path.join(saved, "roh")
os.makedirs(roh, exist_ok=True)
reg = unreal.AssetRegistryHelpers.get_asset_registry()
reg.scan_paths_synchronous(["/Game/Figuren"], True)
count = 0
for data in reg.get_assets_by_path("/Game/Figuren", recursive=True):
    name = str(data.asset_name)
    if not (name.startswith("T_") and name.endswith("_Base")):
        continue
    tex = data.get_asset()
    new = os.path.join(saved, name + ".png")
    old = os.path.join(roh, name + ".png")
    if os.path.exists(new):
        # neu einlesen, Einstellungen der Textur bleiben erhalten
        task = unreal.AssetImportTask()
        task.filename = new
        task.destination_path = str(data.package_path)
        task.destination_name = name
        task.replace_existing = True
        task.replace_existing_settings = False
        task.automated = True
        task.save = True
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        count += 1
    else:
        task = unreal.AssetExportTask()
        task.object = tex
        task.filename = old
        task.exporter = unreal.TextureExporterPNG()
        task.automated = True
        task.prompt = False
        task.replace_identical = True
        if unreal.Exporter.run_asset_export_task(task):
            count += 1
unreal.log("FLECKEN: %d Bilder verarbeitet" % count)