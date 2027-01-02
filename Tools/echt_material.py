# Echt wirkende Hausoberflaechen: eigene Texturen mit Relief (Putz, Holz, Dachziegel) und das Material M_STBEcht.
# Start:  UnrealEditor-Cmd.exe <SmallTownBoss.uproject> -run=pythonscript -script="<dieses Skript>" -unattended -AllowCommandletRendering
import math
import os
import random
import struct
import tempfile
import zlib
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
ENV = "/Game/Umgebung"
TEX = ENV + "/Textures"
SIZE = 512


def write_png(path, rgb):
    rows = bytearray()
    for y in range(SIZE):
        rows.append(0)
        rows += rgb[y * SIZE * 3:(y + 1) * SIZE * 3]

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", SIZE, SIZE, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(bytes(rows), 6)) + chunk(b"IEND", b""))


def noise(cells_x, cells_y, seed):
    """Nahtlos kachelbares weiches Rauschen 0..1."""
    rnd = random.Random(seed)
    grid = [rnd.random() for _ in range(cells_x * cells_y)]
    out = [0.0] * (SIZE * SIZE)
    xs = []
    for x in range(SIZE):
        f = x * cells_x / SIZE
        i = int(f)
        t = f - i
        xs.append((i, (i + 1) % cells_x, t * t * (3 - 2 * t)))
    for y in range(SIZE):
        f = y * cells_y / SIZE
        j = int(f)
        t = f - j
        t = t * t * (3 - 2 * t)
        a, b = j * cells_x, ((j + 1) % cells_y) * cells_x
        row = [grid[a + i] + (grid[b + i] - grid[a + i]) * t for i in range(cells_x)]
        o = y * SIZE
        for x, (i0, i1, s) in enumerate(xs):
            out[o + x] = row[i0] + (row[i1] - row[i0]) * s
    return out


def plaster():
    big, mid, fine, grain = noise(5, 5, 1), noise(24, 24, 2), noise(90, 90, 3), noise(220, 220, 4)
    height = [mid[i] * 1.2 + fine[i] * 1.1 + grain[i] * 0.7 for i in range(SIZE * SIZE)]
    color = [200 + (big[i] - 0.5) * 46 + (mid[i] - 0.5) * 20 + (grain[i] - 0.5) * 22 for i in range(SIZE * SIZE)]
    return color, height, 2.2


def wood():
    warp, long_grain, pores, tone = noise(3, 7, 11), noise(4, 150, 12), noise(40, 256, 13), noise(2, 9, 14)
    height, color = [0.0] * (SIZE * SIZE), [0.0] * (SIZE * SIZE)
    for y in range(SIZE):
        for x in range(SIZE):
            i = y * SIZE + x
            yy = int(y + warp[i] * 38) % SIZE
            g = long_grain[yy * SIZE + x]
            ring = 0.5 + 0.5 * math.sin((yy / SIZE * 22 + tone[i] * 3) * 2 * math.pi)
            crack = 1.0 if long_grain[((yy * 3) % SIZE) * SIZE + x] > 0.82 else 0.0
            color[i] = 185 + (g - 0.5) * 80 + (ring - 0.5) * 42 + (pores[i] - 0.5) * 40 + (tone[i] - 0.5) * 46 - crack * 38
            height[i] = g * 2.2 + ring * 0.8 + pores[i] * 0.5 - crack * 2.4
    return color, height, 1.6


def rooftiles():
    """Biberschwanzziegel: 5 Ziegel breit, 4 Reihen, unten rund, jede Reihe ueberdeckt die naechste."""
    cols, rows = 5, 4
    w, h = SIZE / cols, SIZE / rows
    rnd = random.Random(21)
    shade = [rnd.uniform(-62, 42) for _ in range(cols * rows)]
    grain, moss = noise(150, 150, 22), noise(9, 9, 23)
    height, color = [0.0] * (SIZE * SIZE), [0.0] * (SIZE * SIZE)
    for y in range(SIZE):
        r = int(y / h)
        v = y / h - r
        for x in range(SIZE):
            i = y * SIZE + x
            # Ziegel dieser Reihe; unterhalb seines runden Rands sieht man die Reihe darunter
            row, local = r, v
            u = (x / w + 0.5 * (row % 2)) % cols
            du = (u - int(u)) * 2 - 1
            edge = 0.55 + 0.45 * math.sqrt(max(0.0, 1 - du * du))
            if local > edge:
                row, local = (r + 1) % rows, local - 1
                u = (x / w + 0.5 * (row % 2)) % cols
                du = (u - int(u)) * 2 - 1
                edge = 0.55 + 0.45 * math.sqrt(max(0.0, 1 - du * du))
                under = (v - (0.55 + 0.45 * math.sqrt(max(0.0, 1 - (((x / w + 0.5 * (r % 2)) % 1) * 2 - 1) ** 2))))
            else:
                under = 1.0
            gap = 1.0 if abs(du) > 0.86 else 0.0
            height[i] = (local + 0.3) * 20 + (1 - du * du) * 9 - gap * 9 + grain[i] * 1.2
            shadow = max(0.0, 1 - under / 0.16) * 105
            color[i] = 188 + shade[row * cols + int(u)] + (grain[i] - 0.5) * 36 - gap * 95 - shadow - max(0.0, moss[i] - 0.68) * 110
    return color, height, 1.0


def import_png(name, rgb, normal):
    path = os.path.join(tempfile.gettempdir(), name + ".png")
    write_png(path, rgb)
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = TEX
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    tools.import_asset_tasks([task])
    tex = unreal.load_asset(TEX + "/" + name)
    if normal:
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
    eal.save_asset(TEX + "/" + name, only_if_is_dirty=False)
    return tex


def build(name, maker):
    color, height, strength = maker()
    rgb = bytearray(SIZE * SIZE * 3)
    for i, c in enumerate(color):
        v = max(0, min(255, int(c)))
        rgb[i * 3] = rgb[i * 3 + 1] = rgb[i * 3 + 2] = v
    nrm = bytearray(SIZE * SIZE * 3)
    for y in range(SIZE):
        for x in range(SIZE):
            i = y * SIZE + x
            dx = (height[y * SIZE + (x + 1) % SIZE] - height[y * SIZE + (x - 1) % SIZE]) * 0.5 * strength
            dy = (height[((y + 1) % SIZE) * SIZE + x] - height[((y - 1) % SIZE) * SIZE + x]) * 0.5 * strength
            ln = math.sqrt(dx * dx + dy * dy + 1)
            nrm[i * 3] = int((-dx / ln * 0.5 + 0.5) * 255)
            nrm[i * 3 + 1] = int((-dy / ln * 0.5 + 0.5) * 255)
            nrm[i * 3 + 2] = int((1 / ln * 0.5 + 0.5) * 255)
    return import_png("T_STB_Echt%s" % name, rgb, False), import_png("T_STB_Echt%s_N" % name, nrm, True)


# Die Textur liegt auf jeder Flaeche "bergab" ausgerichtet: waagrecht entlang u, nach unten entlang v.
COMMON = """
float3 n = normalize(N);
float3 down = float3(0, 0, -1) - n * dot(float3(0, 0, -1), n);
if (dot(down, down) < 0.01) down = float3(0, 1, 0) - n * n.y;
float3 B = normalize(down);
float3 T = cross(B, n);
float2 uv = float2(dot(P, T), dot(P, B)) / Tile;
"""
COLOR_CODE = COMMON + """
float3 L = float3(0.3, 0.59, 0.11);
float lum = dot(Tex.Sample(TexSampler, uv).rgb, L);
float avg = dot(Tex.SampleLevel(TexSampler, float2(0.5, 0.5), 12).rgb, L);
return lum / max(avg, 0.01);
"""
NORMAL_CODE = COMMON + """
float2 s = Tex.Sample(TexSampler, uv).rg * 2.0 - 1.0;
float z = sqrt(saturate(1.0 - dot(s, s)));
return normalize(n * z + (T * s.x + B * s.y) * Strength);
"""

sets = {"Putz": build("Putz", plaster), "Holz": build("Holz", wood), "Dach": build("Dach", rooftiles)}
cobble = (unreal.load_asset(TEX + "/T_TL_Cobble_Base"), unreal.load_asset(TEX + "/T_TL_Cobble_Normal"))

path = ENV + "/M_STBEcht"
if eal.does_asset_exist(path):
    m = unreal.load_asset(path)
    mel.delete_all_material_expressions(m)
else:
    m = tools.create_asset("M_STBEcht", ENV, unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property("tangent_space_normal", False)


def node(cls):
    return mel.create_material_expression(m, cls)


def link(a, out, b, into):
    if not mel.connect_material_expressions(a, out, b, into):
        unreal.log_error("ECHT: Verbindung fehlgeschlagen -> %s" % into)


def scalar(name, v):
    e = node(unreal.MaterialExpressionScalarParameter)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", float(v))
    return e


def binary(cls, a, b):
    e = node(cls)
    link(a, "", e, "A")
    link(b, "", e, "B")
    return e


def transform(a, source, target, cls=unreal.MaterialExpressionTransform):
    e = node(cls)
    e.set_editor_property("transform_source_type", source)
    e.set_editor_property("transform_type", target)
    link(a, "", e, "")
    return e


def custom(code, kind, inputs):
    e = node(unreal.MaterialExpressionCustom)
    pins = []
    for n, _ in inputs:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", n)
        pins.append(i)
    e.set_editor_property("inputs", pins)
    e.set_editor_property("code", code)
    e.set_editor_property("output_type", kind)
    for n, src in inputs:
        link(src, "", e, n)
    return e


def tex_object(name, tex, normal):
    e = node(unreal.MaterialExpressionTextureObjectParameter)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("texture", tex)
    if normal:
        e.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    return e


# Ort und Richtung im eigenen Raum des Hauses (in Zentimetern)
wp = node(unreal.MaterialExpressionWorldPosition)
local = transform(wp, unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                  unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL, unreal.MaterialExpressionTransformPosition)
normal_in = transform(node(unreal.MaterialExpressionVertexNormalWS),
                      unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                      unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
tile = scalar("Tile", 150.0)
color_tex = tex_object("DetailTex", sets["Putz"][0], False)
normal_tex = tex_object("NormalTex", sets["Putz"][1], True)
detail = custom(COLOR_CODE, unreal.CustomMaterialOutputType.CMOT_FLOAT1,
                [("P", local), ("N", normal_in), ("Tex", color_tex), ("Tile", tile)])
bump = custom(NORMAL_CODE, unreal.CustomMaterialOutputType.CMOT_FLOAT3,
              [("P", local), ("N", normal_in), ("Tex", normal_tex), ("Tile", tile), ("Strength", scalar("Strength", 1.0))])
world_normal = transform(bump, unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                         unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
color = node(unreal.MaterialExpressionVectorParameter)
color.set_editor_property("parameter_name", "Color")
color.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
one = node(unreal.MaterialExpressionConstant)
one.set_editor_property("r", 1.0)
shade = node(unreal.MaterialExpressionLinearInterpolate)
link(one, "", shade, "A")
link(detail, "", shade, "B")
link(scalar("Contrast", 1.0), "", shade, "Alpha")
base = binary(unreal.MaterialExpressionMultiply, color, shade)
spec = node(unreal.MaterialExpressionConstant)
spec.set_editor_property("r", 0.3)
glow = binary(unreal.MaterialExpressionMultiply, color, scalar("Glow", 0.0))
for e, prop in ((base, "MP_BASE_COLOR"), (world_normal, "MP_NORMAL"), (scalar("Rough", 0.85), "MP_ROUGHNESS"),
                (spec, "MP_SPECULAR"), (glow, "MP_EMISSIVE_COLOR")):
    mel.connect_material_property(e, "", getattr(unreal.MaterialProperty, prop))
mel.recompile_material(m)
eal.save_asset(path, only_if_is_dirty=False)

factory = unreal.MaterialInstanceConstantFactoryNew()
for name, pair, tile_cm, contrast, strength, rough in (
        ("Putz", sets["Putz"], 160.0, 0.75, 1.0, 0.9),
        ("Maserung", sets["Holz"], 120.0, 1.0, 1.0, 0.62),
        ("Dach", sets["Dach"], 160.0, 1.25, 1.2, 0.68),
        ("Stein", cobble, 150.0, 0.85, 1.4, 0.82)):
    mi_path = ENV + "/MI_STBEcht_" + name
    mi = unreal.load_asset(mi_path) if eal.does_asset_exist(mi_path) else tools.create_asset(
        "MI_STBEcht_" + name, ENV, unreal.MaterialInstanceConstant, factory)
    mel.set_material_instance_parent(mi, m)
    mel.set_material_instance_texture_parameter_value(mi, "DetailTex", pair[0])
    mel.set_material_instance_texture_parameter_value(mi, "NormalTex", pair[1])
    for param, value in (("Tile", tile_cm), ("Contrast", contrast), ("Strength", strength), ("Rough", rough)):
        mel.set_material_instance_scalar_parameter_value(mi, param, value)
    eal.save_asset(mi_path, only_if_is_dirty=False)

stats = mel.get_statistics(m)
unreal.log_warning("STBECHT FERTIG vs=%s ps=%s" % (stats.num_vertex_shader_instructions, stats.num_pixel_shader_instructions))
