# Baut die Materialien fuer die Grafik-Etappe 1 in /Game/Umgebung (Content liegt nicht im Repo).
# Start:  UnrealEditor-Cmd.exe <SmallTownBoss.uproject> -run=pythonscript -script="<dieses Skript>" -unattended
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


# ---------------------------------------------------------------- eigene Texturen (Mauerwerk, Stoff)
def write_png(path, size, pixel):
    rows = b""
    for y in range(size):
        row = bytearray([0])
        for x in range(size):
            v = max(0, min(255, int(pixel(x, y))))
            row += bytes((v, v, v))
        rows += bytes(row)

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def masonry():
    rnd = random.Random(7)
    size, rows = 512, 8
    h = size // rows
    layout = []
    for r in range(rows):
        edges, x = [], rnd.randint(0, 60)
        start = x
        while x < start + size:
            edges.append(x % size)
            x += rnd.randint(70, 150)
        layout.append((sorted(edges), {e: rnd.uniform(125, 215) for e in edges}))

    def pixel(x, y):
        r = (y // h) % rows
        edges, shade = layout[r]
        left = edges[-1]
        for e in edges:
            if e <= x:
                left = e
        dx = min(min(abs(x - e), size - abs(x - e)) for e in edges)
        dy = min(y % h, h - y % h)
        wobble = rnd.uniform(-14, 14)
        if dx < 4 or dy < 4:
            return 95 + wobble
        edge = min(dx, dy)
        bevel = 22 if (y % h) < 10 else (-18 if (y % h) > h - 10 else 0)
        return shade[left] + bevel + wobble - max(0, 8 - edge) * 4

    return pixel, size


def weave():
    rnd = random.Random(11)
    warp = [rnd.uniform(-22, 22) for _ in range(256)]
    weft = [rnd.uniform(-22, 22) for _ in range(256)]

    def pixel(x, y):
        over = ((x // 4) + (y // 4)) % 2 == 0
        return 170 + (warp[x] if over else weft[y]) + (16 if over else -16) + rnd.uniform(-9, 9)

    return pixel, 256


def import_tex(name, maker):
    pixel, size = maker()
    path = os.path.join(tempfile.gettempdir(), name + ".png")
    write_png(path, size, pixel)
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = TEX
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    tools.import_asset_tasks([task])
    return unreal.load_asset(TEX + "/" + name)


# ---------------------------------------------------------------- Helfer
def new_material(name):
    path = ENV + "/" + name
    if eal.does_asset_exist(path):
        m = unreal.load_asset(path)
        mel.delete_all_material_expressions(m)
    else:
        m = tools.create_asset(name, ENV, unreal.Material, unreal.MaterialFactoryNew())
    return m, path


def node(m, cls):
    return mel.create_material_expression(m, cls)


def link(a, out, b, into):
    if not mel.connect_material_expressions(a, out, b, into):
        unreal.log_error("GRAFIK: Verbindung fehlgeschlagen -> %s" % into)


def const(m, v):
    e = node(m, unreal.MaterialExpressionConstant)
    e.set_editor_property("r", float(v))
    return e


def const3(m, r, g, b):
    e = node(m, unreal.MaterialExpressionConstant3Vector)
    e.set_editor_property("constant", unreal.LinearColor(r, g, b, 1.0))
    return e


def scalar(m, name, v):
    e = node(m, unreal.MaterialExpressionScalarParameter)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", float(v))
    return e


def vector(m, name, r, g, b):
    e = node(m, unreal.MaterialExpressionVectorParameter)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", unreal.LinearColor(r, g, b, 1.0))
    return e


def binary(m, cls, a, b, a_out="", b_out=""):
    e = node(m, cls)
    link(a, a_out, e, "A")
    link(b, b_out, e, "B")
    return e


def mul(m, a, b, a_out="", b_out=""):
    return binary(m, unreal.MaterialExpressionMultiply, a, b, a_out, b_out)


def lerp(m, a, b, alpha, a_out="", b_out="", alpha_out=""):
    e = node(m, unreal.MaterialExpressionLinearInterpolate)
    link(a, a_out, e, "A")
    link(b, b_out, e, "B")
    link(alpha, alpha_out, e, "Alpha")
    return e


TRIPLANAR = """
float3 w = pow(abs(normalize(N)), 6.0);
w /= (w.x + w.y + w.z);
float2 a = P.yz / Tile;
float2 b = P.xz / Tile;
float2 c = P.xy / Tile;
float3 L = float3(0.3, 0.59, 0.11);
float lum = dot(Tex.Sample(TexSampler, a).rgb, L) * w.x
          + dot(Tex.Sample(TexSampler, b).rgb, L) * w.y
          + dot(Tex.Sample(TexSampler, c).rgb, L) * w.z;
float avg = dot(Tex.SampleLevel(TexSampler, float2(0.5, 0.5), 12).rgb, L);
return lum / max(avg, 0.01);
"""


def triplanar(m, pos, normal, tex_param, tile):
    e = node(m, unreal.MaterialExpressionCustom)
    inputs = []
    for n in ("P", "N", "Tex", "Tile"):
        i = unreal.CustomInput()
        i.set_editor_property("input_name", n)
        inputs.append(i)
    e.set_editor_property("inputs", inputs)
    e.set_editor_property("code", TRIPLANAR)
    e.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    link(pos, "", e, "P")
    link(normal, "", e, "N")
    link(tex_param, "", e, "Tex")
    link(tile, "", e, "Tile")
    return e


def tex_object(m, tex):
    e = node(m, unreal.MaterialExpressionTextureObjectParameter)
    e.set_editor_property("parameter_name", "DetailTex")
    e.set_editor_property("texture", tex)
    return e


def finish(m, path):
    mel.recompile_material(m)
    eal.save_asset(path, only_if_is_dirty=False)
    unreal.log("GRAFIK: gebaut " + path)


def out(e, prop, name=""):
    mel.connect_material_property(e, name, getattr(unreal.MaterialProperty, prop))


# ---------------------------------------------------------------- 1. Farbe + Oberflaeche fuer alle Bauteile
mauer = import_tex("T_STB_Mauer", masonry)
stoff = import_tex("T_STB_Stoff", weave)
wood = unreal.load_asset(TEX + "/T_TL_Wood_Base")
cobble = unreal.load_asset(TEX + "/T_TL_Cobble_Base")
plaster = unreal.load_asset(TEX + "/T_TL_Plaster_Base")

m, mp = new_material("M_STBFarbe")
wp = node(m, unreal.MaterialExpressionWorldPosition)
lp = node(m, unreal.MaterialExpressionTransformPosition)
lp.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
lp.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
link(wp, "", lp, "")
lengths = []
for axis in ((1, 0, 0), (0, 1, 0), (0, 0, 1)):
    tv = node(m, unreal.MaterialExpressionTransform)
    tv.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    tv.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    link(const3(m, *axis), "", tv, "")
    ln = binary(m, unreal.MaterialExpressionDotProduct, tv, tv)
    sq = node(m, unreal.MaterialExpressionSquareRoot)
    link(ln, "", sq, "")
    lengths.append(sq)
xy = binary(m, unreal.MaterialExpressionAppendVector, lengths[0], lengths[1])
xyz = binary(m, unreal.MaterialExpressionAppendVector, xy, lengths[2])
local_cm = mul(m, lp, xyz)
vn = node(m, unreal.MaterialExpressionVertexNormalWS)
ln = node(m, unreal.MaterialExpressionTransform)
ln.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD)
ln.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
link(vn, "", ln, "")
detail = triplanar(m, local_cm, ln, tex_object(m, plaster), scalar(m, "Tile", 220.0))
color = vector(m, "Color", 0.5, 0.5, 0.5)
shade = lerp(m, const(m, 1.0), detail, scalar(m, "Contrast", 0.5))
out(mul(m, color, shade), "MP_BASE_COLOR")
out(scalar(m, "Rough", 0.82), "MP_ROUGHNESS")
out(const(m, 0.22), "MP_SPECULAR")
out(mul(m, color, scalar(m, "Glow", 0.0)), "MP_EMISSIVE_COLOR")
finish(m, mp)

factory = unreal.MaterialInstanceConstantFactoryNew()
for name, tex, tile, contrast, rough in (
        ("MI_STBFarbe_Putz", plaster, 230.0, 0.55, 0.84),
        ("MI_STBFarbe_Holz", wood, 130.0, 0.85, 0.66),
        ("MI_STBFarbe_Stein", cobble, 190.0, 0.62, 0.80),
        ("MI_STBFarbe_Mauer", mauer, 230.0, 0.95, 0.88),
        ("MI_STBFarbe_Stoff", stoff, 55.0, 0.75, 0.95)):
    path = ENV + "/" + name
    mi = unreal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(name, ENV, unreal.MaterialInstanceConstant, factory)
    mel.set_material_instance_parent(mi, m)
    mel.set_material_instance_texture_parameter_value(mi, "DetailTex", tex)
    mel.set_material_instance_scalar_parameter_value(mi, "Tile", tile)
    mel.set_material_instance_scalar_parameter_value(mi, "Contrast", contrast)
    mel.set_material_instance_scalar_parameter_value(mi, "Rough", rough)
    eal.save_asset(path, only_if_is_dirty=False)

# ---------------------------------------------------------------- 2. Berge (Farbe aus den Eckpunkten + Felsstruktur)
m, mp = new_material("M_STBBerg")
m.set_editor_property("two_sided", True)
vc = node(m, unreal.MaterialExpressionVertexColor)
detail = triplanar(m, node(m, unreal.MaterialExpressionWorldPosition), node(m, unreal.MaterialExpressionVertexNormalWS),
                   tex_object(m, plaster), const(m, 7000.0))
shade = lerp(m, const(m, 1.0), detail, const(m, 0.5))
out(mul(m, vc, shade), "MP_BASE_COLOR")
out(const(m, 1.0), "MP_ROUGHNESS")
out(const(m, 0.0), "MP_SPECULAR")
finish(m, mp)

# ---------------------------------------------------------------- 3. Grasbueschel & Blumen
m, mp = new_material("M_STBPflanze")
m.set_editor_property("used_with_instanced_static_meshes", True)
uv = node(m, unreal.MaterialExpressionTextureCoordinate)
v = node(m, unreal.MaterialExpressionComponentMask)
v.set_editor_property("r", False)
v.set_editor_property("g", True)
link(uv, "", v, "")
col = lerp(m, vector(m, "ColorBase", 0.06, 0.13, 0.02), vector(m, "ColorTip", 0.22, 0.33, 0.07), v)
out(col, "MP_BASE_COLOR")
out(const(m, 0.9), "MP_ROUGHNESS")
out(const(m, 0.05), "MP_SPECULAR")
finish(m, mp)

# ---------------------------------------------------------------- 4. Dampf & Rauch (weich und durchsichtig)
m, mp = new_material("M_STBDampf")
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
dot = binary(m, unreal.MaterialExpressionDotProduct, node(m, unreal.MaterialExpressionVertexNormalWS),
             node(m, unreal.MaterialExpressionCameraVectorWS))
sat = node(m, unreal.MaterialExpressionSaturate)
link(dot, "", sat, "")
soft = node(m, unreal.MaterialExpressionPower)
link(sat, "", soft, "Base")
link(const(m, 2.6), "", soft, "Exp")
opacity = mul(m, soft, scalar(m, "Opacity", 0.2))
fade = node(m, unreal.MaterialExpressionDepthFade)
link(opacity, "", fade, "Opacity")
link(const(m, 60.0), "", fade, "FadeDistance")
out(vector(m, "Color", 0.85, 0.88, 0.92), "MP_EMISSIVE_COLOR")
out(fade, "MP_OPACITY")
finish(m, mp)

# ---------------------------------------------------------------- 5. Waermeres, gemaltes Wiesengruen
m, mp = new_material("M_STBGras")
wp = node(m, unreal.MaterialExpressionWorldPosition)
xym = node(m, unreal.MaterialExpressionComponentMask)
xym.set_editor_property("r", True)
xym.set_editor_property("g", True)
link(wp, "", xym, "")
uv = binary(m, unreal.MaterialExpressionDivide, xym, const(m, 340.0))


def sample(tex, kind, coords):
    e = node(m, unreal.MaterialExpressionTextureSample)
    e.set_editor_property("texture", tex)
    e.set_editor_property("sampler_type", kind)
    link(coords, "", e, "UVs")
    return e


base = sample(unreal.load_asset(TEX + "/T_TL_Grass_Base"), unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, uv)
normal = sample(unreal.load_asset(TEX + "/T_TL_Grass_Normal"), unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, uv)
rough = sample(unreal.load_asset(TEX + "/T_TL_Grass_Rough"), unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, uv)


def noise(scale, lo, hi):
    n = node(m, unreal.MaterialExpressionNoise)
    n.set_editor_property("scale", scale)
    n.set_editor_property("levels", 3)
    n.set_editor_property("output_min", lo)
    n.set_editor_property("output_max", hi)
    return n  # ohne Eingang nimmt das Rauschen von selbst die Weltposition


desat = node(m, unreal.MaterialExpressionDesaturation)
link(base, "RGB", desat, "")
link(const(m, 0.28), "", desat, "Fraction")
# gedaempftes Alpengruen mit warmen und kuehleren Flecken wie gemalt
painted = mul(m, desat, lerp(m, const3(m, 0.94, 0.85, 0.62), const3(m, 1.20, 0.97, 0.58), noise(0.0016, 0.0, 1.0)))
varied = mul(m, painted, noise(0.00045, 0.82, 1.14))
tinted = mul(m, varied, vector(m, "SeasonTint", 1.0, 1.0, 1.0))
final = lerp(m, tinted, const3(m, 0.86, 0.90, 0.95), scalar(m, "SnowBlend", 0.0))
out(final, "MP_BASE_COLOR")
out(const(m, 0.0), "MP_METALLIC")
out(const(m, 0.10), "MP_SPECULAR")
out(rough, "MP_ROUGHNESS", "R")
out(normal, "MP_NORMAL", "RGB")
finish(m, mp)

unreal.log("GRAFIK: FERTIG")
