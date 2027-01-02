"""Holzmaserung für das Wirtshaus: Textur T_STB_Maserung und Material-Instanz MI_STBFarbe_Maserung.

Start:  UnrealEditor-Cmd.exe <SmallTownBoss.uproject> -run=pythonscript -script="<dieses Skript>" -unattended
"""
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
SIZE = 512

rnd = random.Random(5)
waves = [(rnd.randint(1, 2), rnd.uniform(0, 6.28), rnd.uniform(1, 3)) for _ in range(2)]
rows = [rnd.uniform(-1, 1) for _ in range(SIZE)]
rows = [(rows[y] + rows[y - 1] + rows[(y + 1) % SIZE]) / 3 for y in range(SIZE)]
knots = [(rnd.uniform(0, SIZE), rnd.uniform(0, SIZE), rnd.uniform(5, 11)) for _ in range(5)]


def pixel(x, y):
    yy = y + sum(a * math.sin(2 * math.pi * f * x / SIZE + p) for f, p, a in waves)
    for kx, ky, r in knots:
        dx, dy = (x - kx) / 3.0, y - ky
        d = math.hypot(dx, dy)
        if d < r * 3:
            yy += math.copysign((r * 3 - d) * 0.6, dy)
    v = 175 + rows[int(yy) % SIZE] * 75 + 28 * math.sin(2 * math.pi * 11 * yy / SIZE) + rnd.uniform(-8, 8)
    for kx, ky, r in knots:
        if math.hypot((x - kx) / 3.0, y - ky) < r:
            v -= 55
    return max(0, min(255, int(v)))


data = b"".join(b"\0" + b"".join(bytes((v, v, v)) for v in (pixel(x, y) for x in range(SIZE))) for y in range(SIZE))


def chunk(tag, body):
    return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)


path = os.path.join(tempfile.gettempdir(), "T_STB_Maserung.png")
with open(path, "wb") as f:
    f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", SIZE, SIZE, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(data, 9)) + chunk(b"IEND", b""))

task = unreal.AssetImportTask()
task.filename = path
task.destination_path = "/Game/Umgebung/Textures"
task.destination_name = "T_STB_Maserung"
task.automated = True
task.replace_existing = True
task.save = True
tools.import_asset_tasks([task])
tex = unreal.load_asset("/Game/Umgebung/Textures/T_STB_Maserung")

mi_path = "/Game/Umgebung/MI_STBFarbe_Maserung"
mi = unreal.load_asset(mi_path) if eal.does_asset_exist(mi_path) else tools.create_asset(
    "MI_STBFarbe_Maserung", "/Game/Umgebung", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
mel.set_material_instance_parent(mi, unreal.load_asset("/Game/Umgebung/M_STBFarbe"))
mel.set_material_instance_texture_parameter_value(mi, "DetailTex", tex)
for name, value in (("Tile", 170.0), ("Contrast", 0.6), ("Rough", 0.55)):
    mel.set_material_instance_scalar_parameter_value(mi, name, value)
eal.save_asset(mi_path, only_if_is_dirty=False)
unreal.log("WIRTSHAUS: Maserung FERTIG")
