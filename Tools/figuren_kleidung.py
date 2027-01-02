# Kleidungsfarben: Figuren bekommen einen Regler "Kleidfarbe" (0 = unverändert).
# Nur kräftige Stofffarben werden gedreht, Haut und Haare (Orange/Braun) bleiben.
import unreal

mat = unreal.load_asset('/Game/Figuren/M_STBFigur')
lib = unreal.MaterialEditingLibrary
vorher = lib.get_material_property_input_node(mat, unreal.MaterialProperty.MP_BASE_COLOR)
CODE = """
float mx = max(C.r, max(C.g, C.b));
float mn = min(C.r, min(C.g, C.b));
float d = mx - mn;
if (Dreh < 0.001) return C;
float3 bunt = saturate(abs(frac(Dreh + float3(0, 0.6667, 0.3333)) * 6 - 3) - 1);
if (d / max(mx, 0.0001) < 0.25) return (mx > 0.02 && mx < 0.2) ? lerp(C, mx * (0.35 + 1.1 * bunt), 0.75) : C;
float h = mx == C.r ? (C.g - C.b) / d : mx == C.g ? 2 + (C.b - C.r) / d : 4 + (C.r - C.g) / d;
h = frac(h / 6);
if (h > 0.0 && h < 0.14) return C;
float n = frac(h + Dreh);
float3 f = saturate(abs(frac(n + float3(0, 0.6667, 0.3333)) * 6 - 3) - 1);
return mn + d * f;
"""
if isinstance(vorher, unreal.MaterialExpressionCustom):
    vorher.set_editor_property('code', CODE)
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    unreal.log_warning('STBKLEID erneuert')
else:
    regler = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -250, 260)
    regler.set_editor_property('parameter_name', 'Kleidfarbe')
    regler.set_editor_property('default_value', 0.0)
    dreh = lib.create_material_expression(mat, unreal.MaterialExpressionCustom, -100, 120)
    namen = []
    for n in ('C', 'Dreh'):
        i = unreal.CustomInput()
        i.set_editor_property('input_name', n)
        namen.append(i)
    dreh.set_editor_property('inputs', namen)
    dreh.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    dreh.set_editor_property('code', CODE)
    lib.connect_material_expressions(vorher, '', dreh, 'C')
    lib.connect_material_expressions(regler, '', dreh, 'Dreh')
    lib.connect_material_property(dreh, '', unreal.MaterialProperty.MP_BASE_COLOR)
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    unreal.log_warning('STBKLEID fertig')
