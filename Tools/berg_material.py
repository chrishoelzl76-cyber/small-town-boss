# Berg-Material M_STBBerg: Fels, Wald, Wiese und Schnee werden pro Bildpunkt gerechnet (keine flachen Faltflaechen).
# Die Eckpunkte liefern: Farbe R = Dunst, B = Schneegrenze / 2; UV.x = Hoehe 0..1, UV.y = Waldgrenze.
# Start:  UnrealEditor-Cmd.exe <SmallTownBoss.uproject> -run=pythonscript -script="<dieses Skript>" -unattended -AllowCommandletRendering
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
PATH = "/Game/Umgebung/M_STBBerg"

NOISE = """
struct FNoise
{
    float h(float2 p) { p = frac(p * float2(0.1031, 0.1137)); p += dot(p, p.yx + 33.33); return frac((p.x + p.y) * p.x); }
    float n(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(h(i), h(i + float2(1, 0)), f.x), lerp(h(i + float2(0, 1)), h(i + float2(1, 1)), f.x), f.y);
    }
    float fbm(float2 p)
    {
        float s = 0.0, a = 0.53;
        for (int k = 0; k < 4; k++) { s += a * n(p); p = p * 2.07 + 17.3; a *= 0.5; }
        return s;
    }
    float tri(float3 p, float3 w, float size)
    {
        return fbm(p.yz / size) * w.x + fbm(p.xz / size + 31.7) * w.y + fbm(p.xy / size + 71.3) * w.z;
    }
};
FNoise F;
float3 w = pow(abs(N), 3.0);
w /= max(w.x + w.y + w.z, 0.001);
"""

COLOR = NOISE + """
float rel = UV.x;
float slope = saturate(N.z);
float big = F.tri(P, w, 5200.0);
float mid = F.tri(P, w, 1300.0);
float fine = F.tri(P, w, 360.0);

// Fels: helle und dunkle Baender, senkrechte Rinnen
float3 rock = lerp(float3(0.085, 0.082, 0.082), float3(0.36, 0.33, 0.28), smoothstep(0.28, 0.72, mid));
rock *= 0.78 + 0.45 * F.n(float2(P.z / 520.0 + big * 7.0, 0.5));
float gully = F.fbm(float2((P.x + P.y) / 600.0 + mid * 5.0 + fine * 2.0, P.z / 520.0 + big * 3.0));
rock *= 1.0 - 0.22 * smoothstep(0.52, 0.72, gully);
rock *= 0.8 + 0.4 * fine;

// Wald mit einzelnen Wipfeln, dazwischen Almwiesen
float trees = F.n(float2(P.x + P.y * 0.37, P.y - P.x * 0.37 + P.z * 1.6) / 230.0);
float3 forest = lerp(float3(0.010, 0.036, 0.018), float3(0.040, 0.095, 0.030), smoothstep(0.3, 0.7, mid));
forest *= 0.45 + 1.15 * trees * trees;
float3 meadow = float3(0.095, 0.165, 0.040) * (0.75 + 0.5 * fine);
float3 veg = lerp(forest, meadow, smoothstep(0.56, 0.66, big + (fine - 0.5) * 0.15));
float treeline = UV.y + (big - 0.5) * 0.35 + (fine - 0.5) * 0.14;
float vegMask = (1.0 - smoothstep(treeline - 0.03, treeline + 0.03, rel)) * smoothstep(0.42, 0.62, slope + (mid - 0.5) * 0.45);
float3 col = lerp(rock, veg, vegMask);

// Schnee: ausgefranste Grenze, bleibt nur auf flacheren Stellen und in Rinnen liegen
float snowline = VC.b * 2.0 + (mid - 0.5) * 0.28 + (fine - 0.5) * 0.10 - (gully - 0.5) * 0.18;
float snow = smoothstep(snowline - 0.025, snowline + 0.025, rel) * smoothstep(0.34, 0.58, slope + (fine - 0.5) * 0.55);
col = lerp(col, float3(0.80, 0.84, 0.90), snow);

// Blauer Dunst der Ferne
float haze = saturate(VC.r + (1.0 - rel) * 0.10);
return lerp(col, float3(0.26, 0.42, 0.66), haze);
"""

NORMAL = NOISE + """
float3 bump = float3(F.tri(P, w, 820.0), F.tri(P + 5300.0, w, 820.0), F.tri(P + 11900.0, w, 820.0)) - 0.5;
float3 crag = float3(F.tri(P + 700.0, w, 2600.0), F.tri(P + 2900.0, w, 2600.0), F.tri(P + 8100.0, w, 2600.0)) - 0.5;
// Nahe Hänge: Baumwipfel und Felskanten
float3 near = float3(F.tri(P + 100.0, w, 260.0), F.tri(P + 1700.0, w, 260.0), F.tri(P + 3100.0, w, 260.0)) - 0.5;
return normalize(N + (bump * 0.85 + crag * 0.75) * (1.0 - VC.r * 0.4) + near * 1.3 * saturate(1.0 - VC.r * 5.0));
"""

if eal.does_asset_exist(PATH):
    mat = eal.load_asset(PATH)
    mel.delete_all_material_expressions(mat)
else:
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_STBBerg", "/Game/Umgebung", unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("two_sided", True)
mat.set_editor_property("tangent_space_normal", False)


def node(cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


sources = {
    "P": node(unreal.MaterialExpressionWorldPosition, -900, 0),
    "N": node(unreal.MaterialExpressionVertexNormalWS, -900, 150),
    "VC": node(unreal.MaterialExpressionVertexColor, -900, 300),
    "UV": node(unreal.MaterialExpressionTextureCoordinate, -900, 450),
}


def custom(code, names, prop, y):
    c = node(unreal.MaterialExpressionCustom, -400, y)
    inputs = []
    for name in names:
        entry = unreal.CustomInput()
        entry.set_editor_property("input_name", name)
        inputs.append(entry)
    c.set_editor_property("inputs", inputs)
    c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    c.set_editor_property("code", code)
    for name in names:
        if not mel.connect_material_expressions(sources[name], "", c, name):
            unreal.log_error("BM nicht verbunden: " + name)
    mel.connect_material_property(c, "", prop)


custom(COLOR, ["P", "N", "VC", "UV"], unreal.MaterialProperty.MP_BASE_COLOR, 0)
custom(NORMAL, ["P", "N", "VC"], unreal.MaterialProperty.MP_NORMAL, 400)
for value, prop, y in ((1.0, unreal.MaterialProperty.MP_ROUGHNESS, 700), (0.0, unreal.MaterialProperty.MP_SPECULAR, 800)):
    c = node(unreal.MaterialExpressionConstant, -400, y)
    c.set_editor_property("r", value)
    mel.connect_material_property(c, "", prop)
mel.recompile_material(mat)
eal.save_asset(PATH)
unreal.log("BM Berg fertig")

# ---------------- Natursteinmauer der Bergstraße: Quader in versetzten Reihen, UV = (Länge, Höhe) in cm
STONE = NOISE + """
float v = UV.y / 62.0;
float row = floor(v);
float u = UV.x / 132.0 + F.h(float2(row, 3.1));
u += 0.28 * sin(u * 2.4 + row * 1.7);
float2 id = float2(floor(u), row);
float2 f = float2(frac(u), frac(v));
float2 edge = min(f, 1.0 - f) * float2(132.0, 62.0) + (F.n(UV / 23.0) - 0.5) * 9.0;
float stone = smoothstep(2.0, 7.0, min(edge.x, edge.y));
float tone = F.h(id * 7.13 + 1.7);
float grain = F.fbm(UV / 31.0);
"""
WALLCOLOR = STONE + """
float3 col = lerp(float3(0.105, 0.097, 0.085), float3(0.285, 0.250, 0.200), tone) * (0.7 + 0.6 * grain);
col = lerp(col, float3(0.055, 0.085, 0.030), smoothstep(0.62, 0.78, F.fbm(UV / 210.0)) * 0.7);
return lerp(float3(0.060, 0.056, 0.050), col, stone);
"""
WALLNORMAL = STONE + """
float3 side = normalize(cross(float3(0, 0, 1), N));
float2 bulge = (f - 0.5) * (1.0 - smoothstep(6.0, 22.0, edge));
float2 rough = float2(F.n(UV / 17.0), F.n(UV / 17.0 + 41.0)) - 0.5;
return normalize(N + side * (bulge.x * 1.4 + rough.x * 0.6) + float3(0, 0, 1) * (bulge.y * 1.4 + rough.y * 0.6));
"""
path = "/Game/Umgebung/M_STBStuetzmauer"
if eal.does_asset_exist(path):
    mat = eal.load_asset(path)
    mel.delete_all_material_expressions(mat)
else:
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_STBStuetzmauer", "/Game/Umgebung", unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("two_sided", True)
mat.set_editor_property("tangent_space_normal", False)
sources = {
    "N": node(unreal.MaterialExpressionVertexNormalWS, -900, 150),
    "UV": node(unreal.MaterialExpressionTextureCoordinate, -900, 450),
}
custom(WALLCOLOR, ["N", "UV"], unreal.MaterialProperty.MP_BASE_COLOR, 0)
custom(WALLNORMAL, ["N", "UV"], unreal.MaterialProperty.MP_NORMAL, 400)
for value, prop, y in ((0.95, unreal.MaterialProperty.MP_ROUGHNESS, 700), (0.1, unreal.MaterialProperty.MP_SPECULAR, 800)):
    c = node(unreal.MaterialExpressionConstant, -400, y)
    c.set_editor_property("r", value)
    mel.connect_material_property(c, "", prop)
mel.recompile_material(mat)
eal.save_asset(path)
unreal.log("BM Mauer fertig")
