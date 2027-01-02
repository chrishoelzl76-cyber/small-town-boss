# Macht die Waende der Vorlagen-Haeuser sauber und warm wie im Wirtshaus (dunkle Flecken im Putz verschwinden).
# Aendert nur das Haus-Material /Game/Gebaeude/.../M_STBGebaeude, die Texturen bleiben unveraendert. Mehrfach ausfuehrbar.
# Start:  UnrealEditor-Cmd.exe <SmallTownBoss.uproject> -run=pythonscript -script="<dieses Skript>" -unattended -AllowCommandletRendering
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
MARKE = "STBPutz"
CODE = """
float3 c = In;
float mx = max(c.r, max(c.g, c.b));
float mn = min(c.r, min(c.g, c.b));
float sat = (mx - mn) / max(mx, 0.001);
// Putz = hell und fast farblos; Fenster (dunkel), Holz und Dach (farbig) bleiben
float wall = smoothstep(0.08, 0.22, mx) * (1.0 - smoothstep(0.14, 0.32, sat));
c = lerp(c, float3(0.70, 0.66, 0.56), wall * 0.85);
float l = dot(c, float3(0.3, 0.59, 0.11));
return saturate(lerp(float3(l, l, l), c, 1.12));
"""

mi = eal.load_asset("/Game/Gebaeude/Wirtshaus/MI_Wirtshaus")
mat = mi.get_base_material()


def dazwischen(prop, marke, code):
    """Haengt einen kleinen Rechenschritt zwischen Textur und Material-Ausgang."""
    node = mel.get_material_property_input_node(mat, prop)
    if isinstance(node, unreal.MaterialExpressionCustom) and node.get_editor_property("description") == marke:
        node.set_editor_property("code", code)
        return
    pin = mel.get_material_property_input_node_output_name(mat, prop)
    custom = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -200, -300)
    custom.set_editor_property("description", marke)
    entry = unreal.CustomInput()
    entry.set_editor_property("input_name", "In")
    custom.set_editor_property("inputs", [entry])
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property("code", code)
    unreal.log("BM %s verbunden %s" % (marke, mel.connect_material_expressions(node, pin, custom, "In")))
    mel.connect_material_property(custom, "", prop)


dazwischen(unreal.MaterialProperty.MP_BASE_COLOR, MARKE, CODE)
# Die Beulen im Putz kommen aus der Relief-Textur: fast flach ziehen
dazwischen(unreal.MaterialProperty.MP_NORMAL, "STBGlatt", "return normalize(lerp(float3(0.0, 0.0, 1.0), In, 0.2));")
mel.recompile_material(mat)
eal.save_asset(mat.get_path_name())
unreal.log("BM Putz fertig %s" % mat.get_path_name())
