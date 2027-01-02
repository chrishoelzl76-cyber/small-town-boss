"""Macht Prüf-Bildschirmfotos aus dem laufenden Spiel (PIE).

Aufruf:
  UnrealEditor.exe SmallTownBoss.uproject -ResX=1280 -ResY=720 -Windowed -nosplash -unattended -nop4
      -ExecCmds="py C:/Unreal/Github/small-town-boss/Tools/grafik_fotos.py"
Ausgabe: Saved/GrafikFotos/*.png (Umgebungsvariable STB_FOTOS ändert den Ordner,
STB_NUR="02,05" macht nur diese Bilder).
"""
import math
import os
import time
import traceback

import unreal

OUT = os.environ.get("STB_FOTOS") or os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "GrafikFotos")
NUR = [n for n in os.environ.get("STB_NUR", "").split(",") if n]
os.makedirs(OUT, exist_ok=True)


def look(name, cam, target, cmd=None):
    """Bild: Kamera an cam, Blick auf target, davor optional STBFoto <cmd>."""
    dx, dy, dz = (target[i] - cam[i] for i in range(3))
    yaw = math.degrees(math.atan2(dy, dx))
    pitch = math.degrees(math.atan2(dz, math.hypot(dx, dy)))
    return (name, cam, pitch, yaw, cmd)


SHOTS = [
    look("01_dorfplatz", (8600, 900, 950), (8600, 5200, 100), "tag"),
    look("02_berge", (8600, -2500, 1500), (8600, 30000, 3500)),
    look("m1_mauer", (8000, 7600, 260), (8800, 8300, 80)),
    look("m2_graeber", (10300, 8150, 330), (10450, 8900, 40)),
    look("m3_brunnen", (8600, 750, 220), (8850, 1080, 70)),
    look("m4_zaun", (-3100, -600, 260), (-3300, -1300, 60)),
    look("m5_grund", (3700, 900, 260), (4400, 1500, 90)),
    look("f1_brunnen", (7700, 4200, 420), (8600, 4950, 250)),
    look("f2_therme", (20600, 6400, 330), (21160, 7280, 90)),
    look("f3_ziege", (-3100, -900, 130), (-3250, -1300, 40)),
    look("f4_ziege", (-3100, -900, 130), (-3250, -1300, 40)),
    look("g1_fuesse", (7690, 4950, 40), (7780, 4950, 25)),
    look("g2_fuesse", (-6850, 7130, 45), (-6650, 7040, 20), "wirtshaus"),
    look("g3_fuesse", (6160, 2450, 60), (6160, 2900, 30)),
    look("g4_brunnen", (8150, 4450, 330), (8600, 4950, 230)),
    look("h1_haus", (6750, 3150, 260), (5280, 3250, 260), "tag"),
    look("h2_haus", (6000, 3750, 330), (5450, 3150, 380), "tag"),
    look("03_wiese", (3300, 150, 280), (4400, 1500, 0)),
    look("04_therme_liegen", (20900, 5800, 420), (19900, 6600, 40)),
    look("05_liege_nah", (19200, 6200, 200), (19640, 6500, 50)),
    look("06_haltestelle", (8350, 1250, 260), (8900, 620, 100)),
    look("07_biertische", (6650, 2560, 240), (6130, 2960, 60)),
    look("08_fahrzeuge", (23200, -120, 420), (23200, -880, 80)),
    look("09_verkehr", (5600, 500, 170), (5000, 200, 110)),
    look("10_zimmer", (-7250, -7230, 260), (-6850, -6900, 60)),
    look("11_spieler_liegt", (19300, 6230, 210), (19580, 6500, 45), "liege"),
    look("12_spieler_sitzt", (6420, 2700, 170), (6180, 2900, 70), "sitz"),
    look("13_abend_platz", (8600, 1700, 500), (8600, 5200, 200), "abend"),
    look("14_abend_therme", (21200, 5600, 500), (20000, 7000, 100)),
    look("15_wirtshaus", (-7300, 6760, 230), (-6900, 7100, 60), "wirtshaus"),
    look("16_werkstatt", (-7350, 4750, 230), (-6900, 5100, 60), "werkstatt"),
    look("17_laden0", (-7330, 8720, 300), (-6950, 9080, 60), "laden0"),
    look("18_therme_innen", (-13200, 30800, 470), (-11700, 30100, 0), "laden17"), look("18_therme_liegen_innen", (-12850, 29750, 230), (-11900, 31050, 40), "laden17"),
    look("19_tankstelle", (19000, 300, 380), (19600, 1600, 80), "tag"),
    look("20_tiere", (-2500, -100, 550), (-3300, -1400, 0)),
    look("21_kirche", (7600, 7600, 500), (8400, 9800, 250)),
    look("22_bergpass", (27000, 12000, 2600), (39000, 30000, 2500)),
    look("b1_wand", (33500, 14500, 1300), (37500, 24000, 1500)),
    look("b2_mauer", (27500, 24000, 2600), (37000, 27500, 2000)),
    look("26_wegweiser", (12550, 60, 300), (12550, 640, 210), "tag"),
    look("27_gehsteig", (15300, 2600, 650), (16100, 4300, 0)),
    look("28_baum", (6850, 8550, 420), (7450, 9200, 280)),
    look("29_troege", (8240, 780, 230), (8240, 1080, 40)),
    look("30_laterne", (6560, 2950, 330), (6850, 3250, 350)),
    look("31_sitz_seite", (6620, 2882, 120), (6160, 2900, 65)),
    look("32_gesicht", (6330, 3430, 180), (6160, 3618, 115)),
    look("33_polizeiautos", (10700, 380, 260), (10700, 1200, 60)),
    look("34_parkbank", (8100, 4650, 110), (7800, 4950, 65), "tag"),
    look("35_stube", (-7560, 6960, 215), (-6700, 7010, 120), "wirtshaus"),
    look("36_kamin", (-6850, 6640, 215), (-7180, 7500, 110), "wirtshaus"),
    ("41_hanni", "face:Wirtin_Hanni", 0, 0, "tag"),
    look("37_tisch", (-7215, 6670, 170), (-7060, 6750, 80), "wirtshaus"),
    look("38_schank", (-6890, 6690, 190), (-6725, 6760, 125), "wirtshaus"),
    look("44_kommt", (-7260, 6930, 240), (-6850, 6640, 90), "schicht"),
    look("45_unterwegs", (-7260, 6930, 240), (-6850, 6640, 90)),
    look("46_schank_gast", (-7260, 6930, 240), (-6850, 6640, 90)),
    look("47_bestellt", (-7260, 6930, 240), (-6850, 6640, 90), "bestellt"),
    look("48_weg_zum_tisch", (-7260, 6930, 240), (-6850, 6640, 90)),
    look("49_am_tisch", (-7260, 6930, 240), (-6850, 6640, 90)),
    look("50_andere_tische", (-7420, 6860, 250), (-7150, 7300, 60)),
    look("51_warten", (-7260, 6930, 240), (-6850, 6640, 90)),
    look("52_leer", (-7420, 6860, 250), (-7150, 7300, 60), "bestellt"),
    look("53_leer_spaeter", (-7420, 6860, 250), (-7150, 7300, 60)),
    look("54_serviert", (-7420, 6860, 250), (-7150, 7300, 60), "serviert"),
    look("55_tablett", (-7420, 6860, 250), (-7150, 7150, 60), "tablett"),
    look("56_hanni_geht", (-7420, 6860, 250), (-7150, 7150, 60)),
    look("57_hanni_tisch", (-7420, 6860, 250), (-7150, 7150, 60)),
    look("58_danach", (-7420, 6860, 250), (-7150, 7150, 60)),
    look("60_zapft", (-6850, 6950, 205), (-6700, 6900, 120), "zapft"),
    look("61_zapft", (-6850, 6950, 205), (-6700, 6900, 120)),
    look("80_kocht", (-6860, 7200, 210), (-6700, 7260, 115), "kocht"),
    look("81_kocht", (-6860, 7200, 210), (-6700, 7260, 115)),
    look("90_traegt", (-7130, 7010, 185), (-6940, 6955, 100), "traegt"),
    look("91_traegt", (-7130, 7010, 185), (-6940, 6955, 100), "traegtessen"),
    look("60_zapft", (-6800, 6975, 185), (-6680, 6905, 125), "zapft"),
    look("62_kocht", (-6745, 7185, 185), (-6690, 7252, 120), "kocht"),
    look("63_kocht", (-6860, 7200, 210), (-6700, 7260, 115), "kocht"),
    look("90_traegt", (-7045, 6960, 145), (-6940, 6960, 105), "traegt"),
    look("91_traegt", (-6990, 6875, 145), (-6945, 6960, 105), "traegt"),
    look("92_traegt", (-7045, 6960, 145), (-6940, 6960, 105), "traegtessen"),
    look("95_feuerwehr", (6350, -150, 420), (6050, 560, 180), "einsatz"),
    look("96_polizei", (8750, 2150, 330), (9120, 2760, 120), "polizei"),
    look("93_karten", (-7120, 6870, 215), (-7350, 6730, 80), "wirtshaus"),
    look("94_karten", (-7350, 6730, 330), (-7349, 6730, 80), "wirtshaus"),
    look("98_karten_nah", (-7250, 6790, 160), (-7350, 6720, 90), "wirtshaus"),
    look("99_zu", (-7120, 6870, 215), (-7350, 6730, 80), "sperrstunde"),
    look("a1_wirtshaus", (6750, 3150, 260), (5280, 3250, 260), "tag"),
    look("a2_baeckerei", (6500, 5300, 250), (5270, 5700, 280), "tag"),
    look("a3_bank", (10400, 5800, 300), (11850, 6200, 300), "tag"),
    look("a4_nah", (5900, 3480, 200), (5280, 3300, 190), "tag"),
    look("r00_raum", (-7375, 8750, 255), (-6800, 9060, 110), "laden0"),
    look("r03_raum", (-7375, 12500, 255), (-6800, 12810, 110), "laden3"),
    look("r05_raum", (-7375, 15000, 255), (-6800, 15310, 110), "laden5"),
    look("r06_raum", (-7375, 16250, 255), (-6800, 16560, 110), "laden6"),
    look("r11_raum", (-7375, 22500, 255), (-6800, 22810, 110), "laden11"),
    look("r16_raum", (-7375, 28750, 255), (-6800, 29060, 110), "laden16"),
    look("s02_raum", (-7375, 11250, 255), (-6800, 11560, 110), "laden2"),
    look("s04_raum", (-7375, 13750, 255), (-6800, 14060, 110), "laden4"),
    look("s07_raum", (-7375, 17500, 255), (-6800, 17810, 110), "laden7"),
    look("s08_raum", (-7375, 18750, 255), (-6800, 19060, 110), "laden8"),
    look("s10_raum", (-7375, 21250, 255), (-6800, 21560, 110), "laden10"),
    look("s12_raum", (-7375, 23750, 255), (-6800, 24060, 110), "laden12"),
    look("s13_raum", (-7375, 25000, 255), (-6800, 25310, 110), "laden13"),
    look("s14_raum", (-7375, 26250, 255), (-6800, 26560, 110), "laden14"),
    look("s15_raum", (-7375, 27500, 255), (-6800, 27810, 110), "laden15"),
    look("z8_schule", (-7375, 31250, 255), (-6800, 31560, 110), "laden18"),
    look("h1_zimmer", (-7270, -7260, 240), (-6800, -6900, 80), "tag"),
    look("h2_wohnen", (-7340, -6760, 240), (-7800, -7120, 70), "tag"),
    look("k1_karten", (-7290, 6815, 150), (-7345, 6745, 92), "schicht"),
    look("k2_karten", (-7280, 6660, 150), (-7340, 6735, 90)),
    look("k4_karten", (-7306, 6788, 134), (-7354, 6728, 80)),
    look("k3_karten", (-7255, 6735, 175), (-7360, 6730, 85)),
    look("p1_bank", (7800, 5170, 110), (7795, 4950, 60), "tag"),
    look("p2_bank", (9405, 5170, 110), (9405, 4950, 60)),
    look("p3_bank", (8830, 4145, 110), (8600, 4145, 60)),
    look("p4_biertisch", (6400, 2880, 130), (6170, 2895, 55)),
    look("p5_biertisch", (6400, 3620, 130), (6170, 3605, 55)),
    look("u1_sitz", (-7060, 6570, 105), (-7060, 6750, 60), "wirtshaus"),
    look("u2_sitz", (-7060, 7430, 105), (-7060, 7250, 60)),
    look("u3_sitz", (-7360, 7440, 105), (-7360, 7260, 60)),
    look("u4_stamm", (-7170, 6860, 95), (-7350, 6730, 55)),
    look("u5_stamm", (-7500, 6880, 95), (-7350, 6730, 55)),
    look("u1_spaeter", (-7060, 6570, 105), (-7060, 6750, 60)),
    ("23_traktor", "Traktor", 0, 0, None),
    ("24_limo", "Limo", 0, 0, None),
    ("25_lieferwagen", "Lieferwagen", 0, 0, None),
]


# Rundgang: jede Hausfront einmal von vorn (v..) und der Ort in Kacheln von oben (w..)
def front(name, x, y, yaw, dist=1150, high=360):
    dx, dy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    return look(name, (x + dx * dist - dy * 200, y + dy * dist + dx * 200, high), (x, y, 210), "tag")


SHOTS += [
    front("v01_baeckerei", 5420, 5650, 0), front("v02_wirtshaus", 5420, 3250, 0), front("v03_bank", 11680, 6200, 180),
    front("v04_trafik", 6200, 7380, -90), front("v05_friseur", 3600, -920, 90), front("v06_imbiss", 7350, 2320, 90),
    front("v07_greisslerei", 11680, 4100, 180), front("v08_baumarkt", 24200, 16920, -90), front("v09_tankstelle", 19600, 940, -90),
    front("v10_werkstatt", 23200, 920, -90), front("v11_autohaus", 23200, -1260, 90), front("v12_kirche", 8975, 8680, -90, 1900, 700),
    front("v13_gemeinde", 11480, 7750, 180), front("v14_arzt", 11800, -900, 90), front("v15_polizei", 10850, 1540, -90),
    front("v16_feuerwehr", 13800, 940, -90), front("v17_pfand", 5800, -900, 90), front("v18_therme", 20200, 8220, -90, 2300, 900),
    front("v19_schule", 19600, 28920, -90, 1500, 500), front("v20_saegewerk", 26520, 8300, -90, 1600, 600),
    front("v21_depot", -3200, 0, 0, 1600, 600),
]
SHOTS += [look("w%02d_oben" % (i * 4 + j + 1), (x, y - 1700, 2300), (x, y, 0), "tag")
          for i, x in enumerate((3500, 7000, 10500, 14000)) for j, y in enumerate((-900, 2200, 5300, 8400))]

# Nahaufnahmen der Hausfronten (c..)
SHOTS += [front("c1_baeckerei", 5420, 5650, 0, 750, 260), front("c2_wirtshaus", 5420, 3250, 0, 750, 260),
          front("c3_gemeinde", 11480, 7750, 180, 750, 260), front("c4_friseur", 3600, -920, 90, 650, 240)]


def face(w, key):
    """Nahaufnahme vom Gesicht einer Figur draussen (Figuren schauen nach +Y)."""
    for actor in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.SkeletalMeshActor):
        comp = actor.skeletal_mesh_component
        mesh = comp.get_editor_property("skeletal_mesh_asset")
        loc = actor.get_actor_location()
        if not mesh or key not in mesh.get_path_name() or loc.x < -4000:
            continue
        f = actor.get_actor_right_vector()
        head = comp.get_world_location()
        h = loc.z + 150 * 1.0
        cam = (head.x + f.x * 95, head.y + f.y * 95, h + 8)
        _, cam, pitch, yaw, _ = look(key, cam, (head.x, head.y, h))
        return cam, pitch, yaw
    return (8600, -600, 300), -10, 90


def follow(w, key):
    """Kamera neben ein fahrendes Fahrzeug (nicht die ausgestellten beim Autohaus)."""
    for actor in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        for comp in actor.get_components_by_class(unreal.StaticMeshComponent):
            mesh = comp.static_mesh
            if not mesh or "/Fahrzeuge/" not in mesh.get_path_name() or key not in mesh.get_path_name():
                continue
            loc = actor.get_actor_location()
            if math.hypot(loc.x - 23200, loc.y + 870) < 1500:
                continue
            f, r = actor.get_actor_forward_vector(), actor.get_actor_right_vector()
            cam = (loc.x + f.x * 260 + r.x * 420, loc.y + f.y * 260 + r.y * 420, loc.z + 250)
            _, cam, pitch, yaw, _ = look(key, cam, (loc.x, loc.y, loc.z + 110))
            return cam, pitch, yaw
    return (8600, -600, 300), -10, 90

state = {"phase": "init", "ticks": 0, "i": 0, "handle": None, "task": None, "t0": time.time()}
shots = [s for s in SHOTS if not NUR or s[0][:2] in NUR]


def world():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()


def level():
    return unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def console(w, cmd):
    unreal.SystemLibrary.execute_console_command(w, cmd, unreal.GameplayStatics.get_player_controller(w, 0))


def move(w, cam, pitch, yaw):
    loc = unreal.Vector(*cam)
    rot = unreal.Rotator(pitch=pitch, yaw=yaw, roll=0)
    for dc in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.DebugCameraController):
        for actor in (dc.get_spectator_pawn(), dc.get_view_target(), dc):
            if actor:
                actor.set_actor_location_and_rotation(loc, rot, False, True)
        dc.set_control_rotation(rot)


def finish():
    unreal.unregister_slate_post_tick_callback(state["handle"])
    unreal.log("STBFOTO: FERTIG " + OUT)
    unreal.SystemLibrary.quit_editor()


def goto(phase):
    state["phase"] = phase
    state["ticks"] = 0


def on_tick(delta):
    try:
        if time.time() - state["t0"] > 900:
            unreal.log_error("STBFOTO: Zeit abgelaufen")
            finish()
            return
        state["ticks"] += 1
        phase, ticks = state["phase"], state["ticks"]
        if phase == "init":
            if ticks >= 30:
                level().editor_request_begin_play()
                goto("pie")
            return
        w = world()
        if not w:
            if ticks > 900:
                finish()
            return
        if phase == "pie":
            if ticks == 40:
                unreal.GameplayStatics.set_game_paused(w, False)
                console(w, "STBFoto an")
            if ticks == 80:
                console(w, "STBFoto tag")
            if ticks == 100:
                console(w, "ToggleDebugCamera")
            if ticks == 110:
                console(w, "ShowHUD 0")
                console(w, "DisableAllScreenMessages")
            if ticks >= 200:
                goto("place")
            return
        if state["i"] >= len(shots):
            level().editor_request_end_play()
            goto("end")
            finish()
            return
        name, cam, pitch, yaw, cmd = shots[state["i"]]
        path = os.path.join(OUT, name + ".png")
        if isinstance(cam, str):
            cam, pitch, yaw = face(w, cam[5:]) if cam.startswith("face:") else follow(w, cam)
        if phase == "place":
            if ticks == 1:
                if os.path.exists(path):
                    os.remove(path)
                if cmd:
                    # "!befehl" ist ein Konsolenbefehl, alles andere geht an STBFoto
                    console(w, cmd[1:] if cmd.startswith("!") else "STBFoto " + cmd)
            move(w, cam, pitch, yaw)
            # Licht, Schatten und Texturen brauchen ein paar Sekunden
            if ticks >= 120:
                state["task"] = unreal.AutomationLibrary.take_high_res_screenshot(1280, 720, path)
                goto("capture")
            return
        if phase == "capture":
            move(w, cam, pitch, yaw)
            if (os.path.exists(path) and ticks >= 20) or ticks >= 200:
                unreal.log("STBFOTO: %s %s" % (name, "ok" if os.path.exists(path) else "FEHLT"))
                state["i"] += 1
                goto("place")
    except Exception as ex:
        unreal.log_error("STBFOTO: %s\n%s" % (ex, traceback.format_exc()))
        finish()


state["handle"] = unreal.register_slate_post_tick_callback(on_tick)
