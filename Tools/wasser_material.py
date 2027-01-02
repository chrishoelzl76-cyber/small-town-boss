# Helles, durchscheinendes Wasser fuer die Brunnenstrahlen (M_STBStrahl).
# Start:  UnrealEditor-Cmd.exe <SmallTownBoss.uproject> -run=pythonscript -script="<dieses Skript>" -unattended -AllowCommandletRendering
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
PATH = "/Game/Umgebung/M_STBStrahl"

if eal.does_asset_exist(PATH):
    mat = eal.load_asset(PATH)
    mel.delete_all_material_expressions(mat)
else:
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_STBStrahl", "/Game/Umgebung", unreal.Material, unreal.MaterialFactoryNew())

mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property("used_with_instanced_static_meshes", True)


def constant(value, prop, y):
    node = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, y)
    node.set_editor_property("r", value)
    mel.connect_material_property(node, "", prop)


def color(value, prop, y):
    node = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, y)
    node.set_editor_property("constant", unreal.LinearColor(*value))
    mel.connect_material_property(node, "", prop)


color((0.72, 0.86, 0.92, 1.0), unreal.MaterialProperty.MP_BASE_COLOR, 0)
color((0.09, 0.13, 0.16, 1.0), unreal.MaterialProperty.MP_EMISSIVE_COLOR, 150)
constant(0.45, unreal.MaterialProperty.MP_OPACITY, 300)
constant(0.15, unreal.MaterialProperty.MP_ROUGHNESS, 400)
mel.recompile_material(mat)
eal.save_asset(PATH)
unreal.log("BM Wasser fertig")
