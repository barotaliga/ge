# The nailgun's builder (held weapon 4), in the forge style (../../STYLE.md): a flat round PAN of
# nails lying on top like a little shield, and two slim barrels side by side that fire in turn. Its outline: a disc
# over a thin gun.
#
# THE CLIP `fire`: the pan turns on by one nail in the 0.1 s between shots, so held fire runs on
# without a seam, and the two bolts jump.
#
# ge:summary The nailgun's Blender builder: the pan of nails on top, two slim barrels, the clip
# ge:keywords nailgun pan-magazine nails twin-barrel forge builder blender clip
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

BORE_Z = 0.044
HALF = 0.0185
PAN = (0, 0.158, 0.080)  # the middle of the pan's underside
PAN_R = 0.068
NAILS = 12


def parts(kit):
    s = forge.Forge(kit, "nails")
    s.block("body", -0.085, 0.185, 0.036, 0.032, 0.036, s.dark, cut=0.012, nose=0.008, tail=0.014)
    s.plate("side", -0.062, 0.070, 0.014, 0.058, 0.0325, cut=0.012)
    s.studs("studs", 0.136, 0.034, 0.0325, step=0.014)
    s.crest("crest", -0.070, 0.082, 0.0730, 0.0220, rivets=3)
    s.block("throat", 0.112, 0.180, 0.076, 0.024, 0.010, s.steel, cut=0.005, bevel=0.002)
    # The two barrels, their cross clamp and collars.
    for sx in (1, -1):
        kit.tube("barrel_%d" % (sx + 1), 0.0100, 0.0055, 0.340, (sx * HALF, 0.350, BORE_Z), s.steel,
                 sides=20)
        s.collar("muzzle_%d" % (sx + 1), 0.505, BORE_Z, 0.0055, 0.0145, length=0.050, x=sx * HALF,
                 sides=20)
        with kit.group("bolts"):
            s.block("bolt_%d" % (sx + 1), 0.196, 0.226, BORE_Z, 0.0140, 0.0140, s.steel, cut=0.005,
                    cx=sx * HALF, bevel=0.0018)
    s.block("sleeve", 0.250, 0.400, BORE_Z, 0.0380, 0.0200, s.iron, cut=0.010, nose=0.006,
            tail=0.006)
    # The iron shoe from the body to the sleeve, which the foregrip hangs from.
    s.block("shoe", 0.176, 0.262, 0.0195, 0.0210, 0.0085, s.dark, cut=0.006, bevel=0.002)
    s.lashing("cord", 0.415, 0.452, BORE_Z, 0.0290, 0.0110, 0.006)
    s.buckle("belt", 0.090, 0.036, 0.0330, 0.0370, 0.012, width=0.020)
    s.slits("vent", 0.278, 0.0235, 5, BORE_Z, 0.0380, height=0.022, width=0.010)
    s.block("clamp", 0.462, 0.486, BORE_Z, 0.0350, 0.0165, s.dark, cut=0.008, bevel=0.002)
    s.grip(-0.001)
    s.foregrip(0.215, 0.006, length=0.100)
    s.stock(-0.078, 0.036, length=0.150)
    # The foresight, tall enough to stand over the pan's lid for the eye behind it.
    s.block("fore_post", 0.466, 0.480, BORE_Z + 0.024, 0.0045, 0.0100, s.dark, cut=0.002, bevel=0.0012)
    s.rivet("fore_bead", (0, 0.473, BORE_Z + 0.034), "Z", r=0.0046)
    # The pan: a little round shield, its painted field in an iron rim with rivets all the way round,
    # the nails showing in their slots, turning on an iron boss.
    x, y, z = PAN
    with kit.group("pan", pivot=PAN):
        kit.lathe("pan", [(0, 0), (PAN_R * 0.90, 0), (PAN_R, 0.006), (PAN_R, 0.014), (0, 0.014)], PAN,
                  s.dark, axis="Z", sides=36, bevel=0.0015)
        kit.lathe("rim", [(0, 0.014), (PAN_R + 0.004, 0.014), (PAN_R + 0.004, 0.034),
                          (PAN_R * 0.97, 0.0395), (PAN_R * 0.85, 0.0435), (PAN_R * 0.84, 0.030),
                          (0, 0.030)], PAN, s.iron, axis="Z", sides=36, bevel=0.0018)
        kit.lathe("lid", [(0, 0.028), (PAN_R * 0.86, 0.028), (PAN_R * 0.86, 0.0405),
                          (PAN_R * 0.50, 0.0440), (0, 0.0440)], PAN, s.paint, axis="Z", sides=36,
                  bevel=0.0)
        for i in range(NAILS):
            a = 2 * math.pi * (i + 0.5) / NAILS
            s.rivet("rim_r%d" % i, (x + math.cos(a) * PAN_R * 0.93, y + math.sin(a) * PAN_R * 0.93,
                                    z + 0.0408), "Z", r=0.0042)
        for i in range(NAILS):
            a = 2 * math.pi * i / NAILS
            c, d = math.cos(a), math.sin(a)
            kit.box("slot%d" % i, (0.027, 0.0068, 0.003),
                    (x + c * PAN_R * 0.60, y + d * PAN_R * 0.60, z + 0.0445), s.bore, bevel=0.0,
                    rot=(0, 0, a))
            with kit.detail():
                kit.box("nail%d" % i, (0.023, 0.0040, 0.003),
                        (x + c * PAN_R * 0.60, y + d * PAN_R * 0.60, z + 0.0455), s.steel,
                        bevel=0.0008, rot=(0, 0, a))
        kit.lathe("hub", [(0, 0.042), (0.0210, 0.042), (0.0200, 0.0475), (0.0140, 0.0540),
                          (0.0060, 0.0570), (0, 0.0570)], PAN, s.iron, axis="Z", sides=24, bevel=0.0012)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    kit.anchor("support", (0, 0.215, -0.056))
    kit.hand("l", holds="support", centre=(0, 0.215, -0.056), axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019,
             index_curl=1.0)
    still = ((0, 0, 0), (0, 0, 0))
    kit.clip("fire", {
        "pan": [(0.0, *still), (0.1, (0, 0, 0), (0, 0, -2 * math.pi / NAILS))],
        "bolts": [(0.0, *still), (0.0334, (0, -0.012, 0), (0, 0, 0)), (0.1, *still)],
    }, ease="linear")
    # The empty pan lifted off by its rim, a full one set on the hub.
    forge.Forge(kit, "nails").reload((0, 0.215, -0.056), [
        {"part": "pan", "takes": True, "at": (-PAN_R - 0.012, PAN[1] + 0.012, PAN[2] + 0.018),
         "way": (-0.110, 0.0, 0.030), "turn": (1.05, 0.0, 0.0)}], tilt=((0.02, -0.01, -0.01), (0.10, 0.26, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "nailgun")
    kit.stance = 32.0
    parts(kit)
    hold(kit)
    kit.finish("nailgun", out, turn=Matrix.Rotation(0.06, 4, "Z"))
