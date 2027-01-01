"""Schreibt die Eckpunkte aller Fahrzeugmodelle als JSON (zum Finden der Räder)."""
import json
import os

import unreal

OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "Raeder")
os.makedirs(OUT, exist_ok=True)
for name in ["Abschleppwagen", "Auto", "Bus", "Feuerwehr", "Lieferwagen", "Limo", "LKW", "Polizei", "Reisebus", "Traktor"]:
    mesh = unreal.load_asset("/Game/Fahrzeuge/%s/%s/StaticMeshes/%s" % (name, name, name))
    points = []
    for section in range(mesh.get_num_sections(0)):
        verts = unreal.ProceduralMeshLibrary.get_section_from_static_mesh(mesh, 0, section)[0]
        points += [(round(v.x, 2), round(v.y, 2), round(v.z, 2)) for v in verts]
    with open(os.path.join(OUT, name + ".json"), "w") as f:
        json.dump(points, f)
    unreal.log("RAEDER: %s %d Punkte" % (name, len(points)))
