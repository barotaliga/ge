# The shotgun's builder (held weapon 2), in the forge style (../../STYLE.md): ONE long barrel under
# an iron shield cut like a visor, the shell tube below it, and a wooden pump the left hand works. Its outline:
# long, level and thin, one bore, the pump hanging at the middle.
#
# THE CLIP `fire`: the kick on the first frame, then the pump back and home inside the 0.5 s between
# shots.
#
# `parts` is the weapon alone, which the floor's light build takes too (../../items/build.py).
#
# ge:summary The shotgun's Blender builder: the barrel, the heat shield, the shell tube, the pump, the clip
# ge:keywords shotgun pump barrel heat-shield shell-tube wooden-pump forge builder blender clip
# ge:skill held-weapons original-assets
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, ".."), os.path.join(HERE, "..", "..")]

from mathutils import Matrix  # noqa: E402

import ge_asset  # noqa: E402
import forge  # noqa: E402
import weapon_kit as wk  # noqa: E402

BORE_Z = 0.062
TUBE_Z = 0.024


def parts(kit):
    s = forge.Forge(kit, "shells")
    # The body, its plates, the loading port with a shell in it on the left.
    s.block("body", -0.075, 0.175, 0.036, 0.024, 0.040, s.dark, cut=0.012, nose=0.006, tail=0.012)
    s.plate("side", -0.056, 0.128, 0.040, 0.070, 0.0245, cut=0.010)
    kit.box("port", (0.003, 0.074, 0.026), (-0.0245, 0.052, 0.020), s.bore, bevel=0.0)
    s.shell("port_shell", (-0.0215, 0.020, 0.020), 0.0100, 0.062, axis="Y")
    s.studs("studs", 0.112, 0.020, 0.0240, step=0.014)
    s.band("band", 0.158, 0.036, 0.024, 0.040, 0.012)
    s.crest("crest", -0.046, 0.142, 0.0785, 0.0205, rivets=5)
    # The hammer, cocked, on its lugs behind the crest.
    with kit.detail():
        kit.prism("hammer", [(-0.070, 0.066), (-0.060, 0.066), (-0.061, 0.079), (-0.067, 0.088),
                             (-0.078, 0.094), (-0.086, 0.094), (-0.086, 0.090), (-0.077, 0.087),
                             (-0.072, 0.080)], 0.0085, s.steel, bevel=0.0014)
        for sx in (-1, 1):
            kit.box("hammer_lug%d" % sx, (0.0050, 0.020, 0.012), (sx * 0.0080, -0.064, 0.0730), s.iron,
                    bevel=0.0014)
    s.tail("tail", -0.0765, 0.0600, 0.0150, 0.0080)
    with kit.detail():  # the notch behind, cut in the crest's own line, and a brass bead in front
        for sx in (-1, 1):
            kit.box("notch%d" % sx, (0.0050, 0.010, 0.011), (sx * 0.0085, -0.034, 0.0860), s.iron,
                    bevel=0.0010)
        s.rivet("bead", (0, 0.508, 0.0850), "Z", r=0.0050)
    # The barrel under its shield, the tube, the collar.
    kit.tube("barrel", 0.0145, 0.0105, 0.520, (0, 0.420, BORE_Z), s.steel, sides=28)
    s.hull("shield", [(0.185, 0, 0.070, 0.0215, 0.0170, 0.009), (0.500, 0, 0.070, 0.0205, 0.0165, 0.009),
                      (0.520, 0, 0.069, 0.0170, 0.0130, 0.008)], s.iron, bevel=0.0022)
    s.slits("vent", 0.228, 0.040, 7, 0.070, 0.0212, height=0.020, width=0.009)
    s.strap("shield_strap", 0.204, 0.070, 0.0213, 0.0168, 0.009, width=0.016, rivets=False)
    s.lashing("cord", 0.440, 0.482, 0.047, 0.0220, 0.0400, 0.012)
    kit.cyl("tube", 0.0140, 0.400, (0, 0.360, TUBE_Z), s.dark, sides=24, bevel=0.0012)
    kit.cyl("tube_cap", 0.0165, 0.026, (0, 0.566, TUBE_Z), s.steel, sides=24, bevel=0.0025)
    s.block("lug", 0.528, 0.550, 0.043, 0.010, 0.030, s.dark, cut=0.004, bevel=0.0015)
    s.collar("muzzle", 0.655, BORE_Z, 0.0105, 0.0205, length=0.044)
    s.grip(-0.002)
    s.stock(-0.070, 0.040)
    # Two spares inside the tube, for the reload.
    for i, y in enumerate((0.240, 0.312)):
        with kit.detail(), kit.group("spare%d" % i):
            s.shell("spare_shell%d" % i, (0, y, TUBE_Z), 0.0100, 0.062, axis="Y")
    with kit.group("pump"):
        s.block("pump", 0.222, 0.372, TUBE_Z - 0.002, 0.0255, 0.0215, s.wood, cut=0.010,
                nose=0.005, tail=0.005)
        for i in range(6):  # the grooves turned in the wood for the fingers
            s.block("pump_rib%d" % i, 0.2485 + i * 0.0175, 0.2600 + i * 0.0175, TUBE_Z - 0.003, 0.0272,
                    0.0228, s.wood, cut=0.010, bevel=0.0022)
        for i, y in enumerate((0.232, 0.362)):
            s.strap("pump_strap%d" % i, y, TUBE_Z - 0.002, 0.0240, 0.0200, 0.010, width=0.014,
                    rivets=False)
        with kit.detail():
            for sx in (1, -1):
                kit.box("bar_%d" % (sx + 1), (0.003, 0.150, 0.007), (sx * 0.0165, 0.170, 0.030),
                        s.steel, bevel=0.0006)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, grip="pistol")
    kit.anchor("support", (0, 0.292, TUBE_Z - 0.002), parent="pump")
    kit.hand("l", centre=(0, 0.292, TUBE_Z - 0.002), axis=(0, 1, 0), knuckles=(0.7, 0, -0.7),
             grip_r=0.024, holds="support", grip="cradle")
    kit.clip("fire", {
        "body": [(0.00, (0, 0, 0), (0, 0, 0)), (0.04, (0, -0.012, 0.004), (0.05, 0, 0)),
                 (0.14, (0, 0, 0), (0, 0, 0)), (0.48, (0, 0, 0), (0, 0, 0))],
        "pump": [(0.00, (0, 0, 0), (0, 0, 0)), (0.12, (0, 0, 0), (0, 0, 0)),
                 (0.22, (0, -0.036, 0), (0, 0, 0)), (0.27, (0, -0.036, 0), (0, 0, 0)),
                 (0.36, (0, 0, 0), (0, 0, 0)), (0.48, (0, 0, 0), (0, 0, 0))],
    })
    # Two shells pushed in at the port, one after the other.
    port = (-0.044, 0.022, 0.000)
    forge.Forge(kit, "shells").reload((0, 0.292, TUBE_Z - 0.002), [
        {"part": "spare%d" % i, "like": "spare0", "at": port,
         "way": (-0.045, -0.030, -0.020), "turn": (0.35, 0.0, 0.35), "seat": (-0.030, 0.056 - y, -0.006),
         "slips": (0.032, 0, 0)} for i, y in enumerate((0.240, 0.312))],
        tilt=((0.0, 0.020, 0.015), (0.24, 0.42, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "shotgun")
    kit.stance = 30.0
    parts(kit)
    hold(kit)
    kit.finish("shotgun", out, turn=Matrix.Rotation(0.05, 4, "Z"))
