"""Lässt die Räder der Fahrzeuge drehen (ergänzt M_STBFahrzeug und setzt die Radmitten je Fahrzeug).

Die Modelle sind aus einem Stück. Darum dreht sich nur die innere Radscheibe (Felge, Radkappe);
der schwarze Reifen außen herum ist rund und sieht gleich aus.
Das Spiel übergibt den gefahrenen Weg in Custom Primitive Data 0.
"""
import unreal

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary

# Name: (linkes Ende X, unterstes Z, Bildmaßstab, halbe Breite, [(Radmitte Bildpunkt X, Radius Bildpunkte), ...])
RAEDER = {
    "Abschleppwagen": (-95.34, -48.97, 4.904, 38.9, [(232, 70), (685, 71)]),
    "Auto": (-95.2, -42.24, 5.712, 40.9, [(214, 88), (875, 88)]),
    "Bus": (-95.26, -43.09, 5.637, 40.1, [(192, 74), (820, 74)]),
    "Feuerwehr": (-95.28, -43.27, 5.509, 35.7, [(207, 80), (805, 80)]),
    "Lieferwagen": (-95.18, -48.7, 4.937, 47.2, [(255, 85), (753, 86)]),
    "Limo": (-95.28, -31.77, 6.089, 35.9, [(212, 84), (903, 84)]),
    "LKW": (-95.24, -42.18, 5.654, 34.5, [(197, 71), (829, 82)]),
    "Polizei": (-95.19, -44.02, 5.504, 39.5, [(206, 81), (825, 82)]),
    "Reisebus": (-95.32, -41.02, 5.89, 39.5, [(202, 78), (825, 80)]),
    "Traktor": (-92.02, -69.66, 3.424, 49.3, [(108, 75), (519, 126)]),
}

CODE = """
float3 D = 0;
float3 W[2] = { A, B };
for (int i = 0; i < 2; i++)
{
    float2 d = P.xz - W[i].xy;
    if (W[i].z > 0 && abs(P.y) > Side && dot(d, d) < 0.54 * W[i].z * W[i].z)
    {
        float s, c;
        sincos(Way / (W[i].z * max(Scale, 0.001)), s, c);
        D = float3(d.x * c - d.y * s - d.x, 0, d.x * s + d.y * c - d.y);
    }
}
return D;
"""

master = unreal.load_asset("/Game/Fahrzeuge/M_STBFahrzeug")


def node(cls):
    return mel.create_material_expression(master, cls, -900, 900)


def link(a, out, b, into):
    if not mel.connect_material_expressions(a, out, b, into):
        unreal.log_error("RAEDER: Verbindung fehlgeschlagen -> %s" % into)


if mel.get_material_property_input_node(master, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET):
    unreal.log("RAEDER: Material dreht schon")
else:
    wp = node(unreal.MaterialExpressionWorldPosition)
    wp.set_editor_property("world_position_shader_offset", unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    lp = node(unreal.MaterialExpressionTransformPosition)
    lp.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    lp.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    link(wp, "", lp, "")

    def vec(name):
        e = node(unreal.MaterialExpressionVectorParameter)
        e.set_editor_property("parameter_name", name)
        e.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 0))
        return e

    def scalar(name, value):
        e = node(unreal.MaterialExpressionScalarParameter)
        e.set_editor_property("parameter_name", name)
        e.set_editor_property("default_value", value)
        return e

    one = node(unreal.MaterialExpressionConstant3Vector)
    one.set_editor_property("constant", unreal.LinearColor(1, 0, 0, 0))
    axis = node(unreal.MaterialExpressionTransform)
    axis.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    axis.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    link(one, "", axis, "")
    sq = node(unreal.MaterialExpressionDotProduct)
    link(axis, "", sq, "A")
    link(axis, "", sq, "B")
    scale = node(unreal.MaterialExpressionSquareRoot)
    link(sq, "", scale, "")

    way = scalar("Weg", 0.0)
    way.set_editor_property("use_custom_primitive_data", True)
    way.set_editor_property("primitive_data_index", 0)

    names = ["P", "A", "B", "Side", "Way", "Scale"]
    custom = node(unreal.MaterialExpressionCustom)
    inputs = []
    for n in names:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", n)
        inputs.append(pin)
    custom.set_editor_property("inputs", inputs)
    custom.set_editor_property("code", CODE)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    for e, n in zip([lp, vec("RadA"), vec("RadB"), scalar("RadSeite", 1000.0), way, scale], names):
        link(e, "", custom, n)

    back = node(unreal.MaterialExpressionTransform)
    back.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    back.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    link(custom, "", back, "")
    mel.connect_material_property(back, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    mel.recompile_material(master)
    eal.save_asset("/Game/Fahrzeuge/M_STBFahrzeug", only_if_is_dirty=False)

for name, (x0, z0, px, half, wheels) in RAEDER.items():
    path = "/Game/Fahrzeuge/%s/MI_%s" % (name, name)
    mi = unreal.load_asset(path)
    for label, (cx, radius) in zip(("RadA", "RadB"), wheels):
        r = radius / px
        mel.set_material_instance_vector_parameter_value(mi, label, unreal.LinearColor(x0 + (cx - 20) / px, z0 + r, r, 0))
    mel.set_material_instance_scalar_parameter_value(mi, "RadSeite", 0.55 * half)
    eal.save_asset(path, only_if_is_dirty=False)
    mesh = unreal.load_asset("/Game/Fahrzeuge/%s/%s/StaticMeshes/%s" % (name, name, name))
    unreal.log("RAEDER: %s Material %s" % (name, mesh.get_material(0).get_name()))
unreal.log("RAEDER: FERTIG")
