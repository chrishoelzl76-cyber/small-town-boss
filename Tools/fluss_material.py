# Echtes Flusswasser statt knallblauer Flaeche: dunkles Blaugruen, bewegte Wellen, spiegelt den Himmel (M_STBWasser).
# Start:  UnrealEditor-Cmd.exe <SmallTownBoss.uproject> -run=pythonscript -script="<dieses Skript>" -unattended -AllowCommandletRendering
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
PATH = "/Game/Umgebung/M_STBWasser"
mat = eal.load_asset(PATH)
mel.delete_all_material_expressions(mat)
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
mat.set_editor_property("used_with_instanced_static_meshes", True)
mat.set_editor_property("tangent_space_normal", False)


def node(cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


wp = node(unreal.MaterialExpressionWorldPosition, -800, 0)
time = node(unreal.MaterialExpressionTime, -800, 200)
wave = node(unreal.MaterialExpressionTextureObject, -800, 400)
wave.set_editor_property("texture", eal.load_asset("/Game/Umgebung/Textures/T_TL_Water_Normal"))
wave.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)


def custom(code, names, kind, y):
    c = node(unreal.MaterialExpressionCustom, -300, y)
    pins = []
    for n in names:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", n)
        pins.append(i)
    c.set_editor_property("inputs", pins)
    c.set_editor_property("output_type", kind)
    c.set_editor_property("code", code)
    for n in names:
        src = {"P": wp, "T": time, "Wave": wave}[n]
        if not mel.connect_material_expressions(src, "", c, n):
            unreal.log_error("BM nicht verbunden " + n)
    return c


NORMAL = """
float2 a = Wave.Sample(WaveSampler, P.xy / 620.0 + T * float2(0.022, 0.011)).rg * 2.0 - 1.0;
float2 b = Wave.Sample(WaveSampler, P.yx / 270.0 - T * float2(0.031, -0.018)).rg * 2.0 - 1.0;
float2 s = (a + b) * 0.22;
return normalize(float3(s, 1.0));
"""
COLOR = """
float2 a = Wave.Sample(WaveSampler, P.xy / 1900.0 + T * float2(0.006, 0.003)).rg;
float m = saturate((a.r - 0.5) * 2.2 + 0.5);
return lerp(float3(0.008, 0.055, 0.060), float3(0.030, 0.135, 0.125), m);
"""
mel.connect_material_property(custom(COLOR, ["P", "T", "Wave"], unreal.CustomMaterialOutputType.CMOT_FLOAT3, -200), "",
                              unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(custom(NORMAL, ["P", "T", "Wave"], unreal.CustomMaterialOutputType.CMOT_FLOAT3, 250), "",
                              unreal.MaterialProperty.MP_NORMAL)
for value, prop, y in ((0.12, unreal.MaterialProperty.MP_ROUGHNESS, 500), (0.45, unreal.MaterialProperty.MP_SPECULAR, 600)):
    k = node(unreal.MaterialExpressionConstant, -300, y)
    k.set_editor_property("r", value)
    mel.connect_material_property(k, "", prop)
mel.recompile_material(mat)
eal.save_asset(PATH)
unreal.log("BM Fluss fertig")

# Beckenwasser der Therme: gleiche Wellen, aber hell und klar (M_STBBecken)
BECKEN = "/Game/Umgebung/M_STBBecken"
if eal.does_asset_exist(BECKEN):
    eal.delete_asset(BECKEN)
mat = eal.duplicate_asset(PATH, BECKEN)
farbe = mel.get_material_property_input_node(mat, unreal.MaterialProperty.MP_BASE_COLOR)
farbe.set_editor_property("code", COLOR.replace("float3(0.008, 0.055, 0.060), float3(0.030, 0.135, 0.125)",
                                                "float3(0.08, 0.38, 0.44), float3(0.20, 0.60, 0.64)"))
mel.recompile_material(mat)
eal.save_asset(BECKEN)
unreal.log("BM Becken fertig")