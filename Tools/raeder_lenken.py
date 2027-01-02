# Vorderräder lenken mit: ergänzt das Raddreh-Material um den Lenkwinkel (Custom Primitive Data 1).
# Nach raeder_material.py ausführen.
import unreal

mel = unreal.MaterialEditingLibrary
master = unreal.load_asset("/Game/Fahrzeuge/M_STBFahrzeug")
back = mel.get_material_property_input_node(master, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
custom = mel.get_inputs_for_material_expression(master, back)[0]

CODE = """
float3 D = 0;
float3 W[2] = { A, B };
for (int i = 0; i < 2; i++)
{
    float2 d = P.xz - W[i].xy;
    if (W[i].z > 0 && abs(P.y) > Side && dot(d, d) < 1.02 * W[i].z * W[i].z)
    {
        float s, c;
        sincos(Way / (W[i].z * max(Scale, 0.001)), s, c);
        float3 N = float3(W[i].x + d.x * c - d.y * s, P.y, W[i].y + d.x * s + d.y * c);
        if (i == 0)
        {
            float cy = sign(P.y) * Side * 1.45;
            float2 r = float2(N.x - W[i].x, N.y - cy);
            sincos(Steer, s, c);
            N.x = W[i].x + r.x * c - r.y * s;
            N.y = cy + r.x * s + r.y * c;
        }
        D = N - P;
    }
}
return D;
"""

names = [str(i.get_editor_property("input_name")) for i in custom.get_editor_property("inputs")]
if "Steer" in names:
    custom.set_editor_property("code", CODE)
else:
    nodes = list(mel.get_inputs_for_material_expression(master, custom))
    steer = mel.create_material_expression(master, unreal.MaterialExpressionScalarParameter, -900, 1300)
    steer.set_editor_property("parameter_name", "Lenk")
    steer.set_editor_property("use_custom_primitive_data", True)
    steer.set_editor_property("primitive_data_index", 1)
    inputs = []
    for n in names + ["Steer"]:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", n)
        inputs.append(pin)
    custom.set_editor_property("inputs", inputs)
    custom.set_editor_property("code", CODE)
    for e, n in zip(nodes + [steer], names + ["Steer"]):
        out = ""
        if not mel.connect_material_expressions(e, out, custom, n):
            unreal.log_error("STBLENK Verbindung fehlt %s" % n)
unreal.log_warning("STBLENK Eingaenge %s" % [x.get_class().get_name() for x in mel.get_inputs_for_material_expression(master, custom) if x])
mel.recompile_material(master)
unreal.EditorAssetLibrary.save_asset("/Game/Fahrzeuge/M_STBFahrzeug", only_if_is_dirty=False)
unreal.log_warning("STBLENK FERTIG")
