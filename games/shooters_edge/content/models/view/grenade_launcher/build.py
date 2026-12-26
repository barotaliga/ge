# The grenade launcher's builder (held weapon 6), in the forge style (../../STYLE.md): a fat DRUM of
# five chambers, a grenade's green nose in each, behind one short wide barrel. Its outline: round
# in the middle and stubby.
#
# THE CLIP `fire`: the kick, then the drum turns one chamber on in the 0.6 s between shots.
#
# ge:summary The grenade launcher's Blender builder: the drum of five, the short wide barrel, the clip
# ge:keywords grenade-launcher drum five-chamber wide-barrel forge builder blender clip
# ge:skill held-weapons original-assets
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, ".."), os.path.join(HERE, "..", "..")]

from mathutils import Matrix  # noqa: E402

import ge_asset  # noqa: E402
import forge  # noqa: E402
import weapon_kit as wk  # noqa: E402

BORE_Z = 0.092
DRUM_R = 0.068
CHAMBER = 0.040  # each chamber's axis from the drum's
DRUM_Z = BORE_Z - CHAMBER  # the top chamber lines up with the barrel
CHAMBERS = 5


def parts(kit):
    s = forge.Forge(kit, "rockets")
    # The frame round the drum: the back plate, the strap over it, the arm under it, the front.
    s.block("back", -0.075, -0.012, 0.050, 0.034, 0.058, s.dark, cut=0.016, tail=0.014)
    s.plate("side", -0.062, -0.018, 0.022, 0.080, 0.0345, cut=0.011)
    s.block("strap", -0.040, 0.190, BORE_Z + 0.040, 0.016, 0.0085, s.iron, cut=0.004, bevel=0.002)
    s.tail("tail", -0.0765, 0.0800, 0.0240, 0.0120)
    s.crest("crest", -0.038, 0.186, BORE_Z + 0.0505, 0.0150, rivets=5)
    s.block("arm", -0.040, 0.170, DRUM_Z - DRUM_R - 0.010, 0.018, 0.0085, s.dark, cut=0.004,
            bevel=0.002)
    s.block("front", 0.134, 0.172, 0.056, 0.040, 0.078, s.dark, cut=0.020)
    s.studs("studs", 0.139, 0.050, 0.0400, step=0.013)
    # The barrel: short and wide, its iron shell, the collar.
    kit.tube("barrel", 0.0340, 0.0265, 0.180, (0, 0.250, BORE_Z), s.steel, sides=32)
    s.block("shell", 0.188, 0.296, BORE_Z, 0.0430, 0.0410, s.iron, cut=0.016, nose=0.008, tail=0.004)
    s.slits("vent", 0.208, 0.019, 5, BORE_Z, 0.0430, height=0.034, width=0.008)
    s.lashing("cord", 0.298, 0.314, BORE_Z, 0.0345, 0.0345, 0.018)
    s.band("band", 0.179, BORE_Z, 0.0390, 0.0375, 0.016, width=0.014)
    s.collar("muzzle", 0.312, BORE_Z, 0.0265, 0.0410, length=0.044, sides=32)
    s.grip(-0.004)
    s.foregrip(0.236, BORE_Z - 0.040, length=0.112)
    s.stock(-0.068, 0.046, length=0.160)
    # Two spares inside the drum, for the reload.
    for i in range(2):
        with kit.detail(), kit.group("spare%d" % i, parent="drum"):
            s.rocket("spare_grenade%d" % i, (0, 0.030, DRUM_Z), 0.0215, 0.044, sides=20)
    with kit.group("drum", pivot=(0, 0.060, DRUM_Z)):
        kit.lathe("drum", [(0, -0.006), (DRUM_R - 0.006, -0.006), (DRUM_R, 0.002), (DRUM_R, 0.104),
                           (DRUM_R - 0.006, 0.112), (0, 0.112)], (0, 0, DRUM_Z), s.iron, sides=40,
                  bevel=0.0026)
        for i in range(CHAMBERS):
            a = math.pi / 2 + 2 * math.pi * i / CHAMBERS
            f = a + math.pi / CHAMBERS
            kit.box("flute%d" % i, (0.010, 0.074, 0.026),
                    ((DRUM_R - 0.002) * math.cos(f), 0.053, DRUM_Z + (DRUM_R - 0.002) * math.sin(f)),
                    s.paint, bevel=0.0026, rot=(0, -f, 0))
            for dy in (0.024, 0.082):
                s.rivet("flute_r%d_%d" % (i, int(dy * 1000)), (
                    (DRUM_R + 0.0026) * math.cos(f), dy, DRUM_Z + (DRUM_R + 0.0026) * math.sin(f)),
                    lean=math.pi / 2 - f)
            x, z = CHAMBER * math.cos(a), DRUM_Z + CHAMBER * math.sin(a)
            s.rocket("load%d" % i, (x, 0.090, z), 0.0215, 0.044, sides=20)
            with kit.detail():
                kit.cyl("head%d" % i, 0.0215, 0.004, (x, -0.007, z), s.brass, sides=20, bevel=0.0008)
        with kit.detail():
            kit.cyl("axle", 0.012, 0.150, (0, 0.056, DRUM_Z), s.steel, sides=16, bevel=0.001)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, grip="pistol")
    kit.anchor("support", (0, 0.236, BORE_Z - 0.108))
    kit.hand("l", holds="support", centre=(0, 0.236, BORE_Z - 0.108), axis=(0, 0, 1), knuckles=(-1, 0.3, 0),
             grip_r=0.019)
    still = ((0, 0, 0), (0, 0, 0))
    step = 2 * math.pi / CHAMBERS
    kit.clip("fire", {
        "body": [(0.00, *still), (0.05, (0, -0.016, 0.006), (0.08, 0, 0)), (0.20, *still),
                 (0.58, *still)],
        "drum": [(0.00, *still), (0.18, *still), (0.45, (0, 0, 0), (0, step, 0)),
                 (0.58, (0, 0, 0), (0, step, 0))],
    })
    # The drum swung out to the left, two grenades pushed in from the front, the drum shut.
    out = (-0.105, 0.0, -0.020)
    forge.Forge(kit, "rockets").reload((0, 0.236, BORE_Z - 0.108), [
        {"part": "spare%d" % i, "like": "spare0", "at": (x - 0.105, 0.150, z - 0.020),
         "way": (-0.030, 0.090, 0.010), "turn": (-0.35, 0.0, 0.0), "seat": (x, 0.060, z - DRUM_Z + 0.022)}
        for i, (x, z) in enumerate(((0.0, BORE_Z), (-0.038, DRUM_Z + 0.012)))],
        tilt=((0.03, -0.03, 0.0), (0.30, 0.20, -0.10)), opens={"drum": (out, (0, -0.35, 0))},
        far=(-0.20, 0.12, -0.36))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "grenade_launcher")
    kit.stance = 35.0
    parts(kit)
    hold(kit)
    kit.finish("grenade_launcher", out, turn=Matrix.Rotation(0.07, 4, "Z"))
