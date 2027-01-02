# Gibt den Vorlagen-Haeusern echte Oberflaechen wie im Wirtshaus: Putzkorn, Holzmaserung, Dachziegel, Mauersteine.
# Form und Farben der Vorlagen bleiben. Aendert nur das Material M_STBGebaeude. Mehrfach ausfuehrbar (nach haus_putz.py).
# Start:  UnrealEditor-Cmd.exe <SmallTownBoss.uproject> -run=pythonscript -script="<dieses Skript>" -unattended -AllowCommandletRendering
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
TEX = "/Game/Umgebung/Textures/"
mat = eal.load_asset("/Game/Gebaeude/Wirtshaus/MI_Wirtshaus").get_base_material()

# Was ist es? Dach = schraege Flaeche, Stein = grauer Sockel, Holz = dunkel, sonst Putz. Muster liegt "bergab".
COMMON = """
float3 n = normalize(N);
float3 down = float3(0, 0, -1) - n * dot(float3(0, 0, -1), n);
if (dot(down, down) < 0.01) down = float3(0, 1, 0) - n * n.y;
float3 B = normalize(down);
float3 T = cross(B, n);
float2 uv = float2(dot(P, T), dot(P, B));
float mx = max(C.r, max(C.g, C.b));
float mn = min(C.r, min(C.g, C.b));
float sat = (mx - mn) / max(mx, 0.001);
float roof = smoothstep(0.28, 0.45, n.z) * (1.0 - smoothstep(0.93, 0.98, n.z)) * smoothstep(0.02, 0.06, mx);
float stone = (1.0 - roof) * (1.0 - smoothstep(70.0, 110.0, P.z)) * (1.0 - smoothstep(0.22, 0.38, sat)) * smoothstep(0.05, 0.12, mx);
float wood = (1.0 - roof) * (1.0 - stone) * (1.0 - smoothstep(0.12, 0.24, mx)) * smoothstep(0.008, 0.02, mx);
float plaster = (1.0 - roof) * (1.0 - stone) * smoothstep(0.18, 0.32, mx);
float2 uvP = uv / 190.0, uvH = uv / 110.0, uvD = uv / 170.0, uvS = uv / 170.0;
"""
COLOR = COMMON + """
#define DETAIL(Tex, st) (dot(Tex.Sample(Tex##Sampler, st).rgb, L) / max(dot(Tex.SampleLevel(Tex##Sampler, float2(0.5, 0.5), 12).rgb, L), 0.01))
float3 L = float3(0.3, 0.59, 0.11);
// Gemalte Flecken und Streifen im Putz glaetten: Helligkeit angleichen, Farbton bleibt
float mitte = clamp(0.72 / max(mx, 0.001), 0.8, 1.35);
C *= lerp(1.0, mitte, plaster * 0.75);
float f = 1.0;
f = lerp(f, DETAIL(PutzT, uvP), plaster * 0.55);
f = lerp(f, DETAIL(HolzT, uvH), wood * 0.75);
f = lerp(f, DETAIL(DachT, uvD), roof * 0.65);
f = lerp(f, DETAIL(SteinT, uvS), stone * 0.80);
return saturate(C * f);
"""
NORMAL = COMMON + """
#define BUMP(Tex, st) (Tex.Sample(Tex##Sampler, st).rg * 2.0 - 1.0)
float2 s = BUMP(PutzN, uvP) * plaster * 0.55 + BUMP(HolzN, uvH) * wood * 0.9 + BUMP(DachN, uvD) * roof * 1.1 + BUMP(SteinN, uvS) * stone * 1.3;
return T * s.x + B * s.y;
"""


def node(cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


def custom_node(desc, names, y):
    c = node(unreal.MaterialExpressionCustom, -100, y)
    c.set_editor_property("description", desc)
    inputs = []
    for name in names:
        entry = unreal.CustomInput()
        entry.set_editor_property("input_name", name)
        inputs.append(entry)
    c.set_editor_property("inputs", inputs)
    c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    return c


def link(a, out, b, into):
    if not mel.connect_material_expressions(a, out, b, into):
        unreal.log_error("BM nicht verbunden: " + into)


def tex(asset, normal, y):
    e = node(unreal.MaterialExpressionTextureObject, -700, y)
    e.set_editor_property("texture", eal.load_asset(TEX + asset))
    if normal:
        e.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    return e


def found(prop, desc):
    n = mel.get_material_property_input_node(mat, prop)
    return n if isinstance(n, unreal.MaterialExpressionCustom) and n.get_editor_property("description") == desc else None


BASE = unreal.MaterialProperty.MP_BASE_COLOR
NRM = unreal.MaterialProperty.MP_NORMAL
if found(BASE, "STBDetail"):
    # schon eingebaut: nur den Rechenschritt erneuern
    found(BASE, "STBDetail").set_editor_property("code", COLOR)
    mel.recompile_material(mat)
    eal.save_asset(mat.get_path_name())
    unreal.log("BM Detail erneuert")
else:
    color_in = mel.get_material_property_input_node(mat, BASE)
    color_pin = mel.get_material_property_input_node_output_name(mat, BASE)
    normal_in = mel.get_material_property_input_node(mat, NRM)
    normal_pin = mel.get_material_property_input_node_output_name(mat, NRM)
    pos = node(unreal.MaterialExpressionWorldPosition, -700, -900)
    vn = node(unreal.MaterialExpressionVertexNormalWS, -700, -800)

    c = custom_node("STBDetail", ["C", "P", "N", "PutzT", "HolzT", "DachT", "SteinT"], -700)
    link(color_in, color_pin, c, "C")
    link(pos, "", c, "P")
    link(vn, "", c, "N")
    for name, asset, y in (("PutzT", "T_STB_EchtPutz", -700), ("HolzT", "T_STB_EchtHolz", -600),
                           ("DachT", "T_STB_EchtDach", -500), ("SteinT", "T_TL_Cobble_Base", -400)):
        link(tex(asset, False, y), "", c, name)
    c.set_editor_property("code", COLOR)

    w = custom_node("STBReliefWelt", ["C", "P", "N", "PutzN", "HolzN", "DachN", "SteinN"], 500)
    link(color_in, color_pin, w, "C")
    link(pos, "", w, "P")
    link(vn, "", w, "N")
    for name, asset, y in (("PutzN", "T_STB_EchtPutz_N", 500), ("HolzN", "T_STB_EchtHolz_N", 600),
                           ("DachN", "T_STB_EchtDach_N", 700), ("SteinN", "T_TL_Cobble_Normal", 800)):
        link(tex(asset, True, y), "", w, name)
    w.set_editor_property("code", NORMAL)
    to_tangent = node(unreal.MaterialExpressionTransform, 150, 500)
    to_tangent.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD)
    to_tangent.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_TANGENT)
    link(w, "", to_tangent, "")
    r = custom_node("STBRelief", ["In", "D"], 350)
    link(normal_in, normal_pin, r, "In")
    link(to_tangent, "", r, "D")
    r.set_editor_property("code", "return normalize(In + float3(D.xy, 0.0));")

    mel.connect_material_property(c, "", BASE)
    mel.connect_material_property(r, "", NRM)
    mel.recompile_material(mat)
    eal.save_asset(mat.get_path_name())
    unreal.log("BM Detail fertig")
