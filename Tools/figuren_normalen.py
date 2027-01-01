"""Pigmentflecken-Fix: Figuren behalten die Oberflaechen-Richtungen (Normalen) aus ihrer Datei.

Nach dem Import neuer Figuren erneut ausfuehren:
  UnrealEditor-Cmd.exe <SmallTownBoss.uproject> -run=pythonscript -script="<dieses Skript>" -unattended
"""
import unreal

eal = unreal.EditorAssetLibrary
es = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
count = 0
for path in eal.list_assets("/Game/Figuren", recursive=True):
    data = eal.find_asset_data(path)
    if str(data.asset_class_path.asset_name) != "SkeletalMesh":
        continue
    mesh = unreal.load_asset(path)
    changed = False
    for lod in range(es.get_lod_count(mesh)):
        bs = es.get_lod_build_settings(mesh, lod)
        if bs.get_editor_property("recompute_normals"):
            bs.set_editor_property("recompute_normals", False)
            es.set_lod_build_settings(mesh, lod, bs)
            changed = True
    if changed:
        eal.save_asset(path, only_if_is_dirty=False)
        count += 1
    unreal.log("NORMALEN %s geaendert=%s" % (path, changed))
unreal.log("NORMALEN: %d Figuren geaendert" % count)
