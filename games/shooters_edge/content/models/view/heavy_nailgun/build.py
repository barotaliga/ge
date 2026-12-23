# The heavy nailgun's builder (held weapon 5), in the forge style (../../STYLE.md): FOUR heavy
# barrels turning in one square cluster, a tall box of nails hung on the left, a carrying handle
# over it. Its outline: thick, long and high, everything the nailgun is not.
#
# THE CLIP `fire`: the cluster turns a quarter in the 0.1 s between shots, the next barrel up, so
# held fire runs on without a seam.
#
# ge:summary The heavy nailgun's Blender builder: four turning barrels, the box of nails, the clip
# ge:keywords heavy-nailgun four-barrel rotary box-magazine nails carry-handle forge builder clip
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

AXIS_Z = 0.056
RING = 0.0265  # each barrel's axis from the cluster's


def parts(kit):
    s = forge.Forge(kit, "nails")
    s.block("body", -0.095, 0.150, 0.050, 0.044, 0.050, s.dark, cut=0.016, nose=0.008, tail=0.016)
    s.plate("side", -0.070, 0.060, 0.026, 0.078, 0.0445, cut=0.014)
    s.hull("shroud", [(0.158, 0, AXIS_Z, 0.053, 0.053, 0.020), (0.262, 0, AXIS_Z, 0.053, 0.053, 0.020),
                      (0.284, 0, AXIS_Z, 0.047, 0.047, 0.018)], s.iron)
    s.block("neck", 0.140, 0.172, 0.0530, 0.0360, 0.0400, s.steel, cut=0.013, bevel=0.002)
    s.slits("vent", 0.178, 0.021, 5, AXIS_Z, 0.0530, height=0.046, width=0.009)
    s.studs("studs", 0.096, 0.088, 0.0445, step=0.014)
    s.tail("tail", -0.0965, 0.0790, 0.0280, 0.0100)
    s.crest("crest", -0.082, 0.140, 0.1015, 0.0360, rivets=4)
    # The handle over the top.
    for y in (-0.030, 0.120):
        s.block("post%d" % int(y * 1000 + 100), y - 0.010, y + 0.010, 0.114, 0.009, 0.020, s.dark,
                cut=0.004, bevel=0.0018)
    s.block("handle_ring", -0.034, -0.022, 0.140, 0.0145, 0.0125, s.paint, cut=0.006, bevel=0.0014)
    s.block("handle", -0.046, 0.136, 0.140, 0.0125, 0.0105, s.wood, cut=0.005, nose=0.004,
            tail=0.004)
    s.wrap("handle_wrap", 0.000, 0.090, 0.140, 0.0125, 0.0105, 0.005, width=0.015)
    # The box of nails on the left, a window down its side with the nails in it.
    s.block("mag_mount", 0.030, 0.092, 0.040, 0.014, 0.016, s.steel, cut=0.005, cx=-0.050, bevel=0.002)
    with kit.group("magazine"):
        s.block("magazine", 0.012, 0.110, -0.012, 0.030, 0.064, s.iron, cut=0.010, cx=-0.082)
        s.block("mag_lid", 0.006, 0.116, 0.056, 0.0335, 0.009, s.dark, cut=0.004, cx=-0.082, bevel=0.002)
        s.block("mag_band", 0.009, 0.113, 0.034, 0.0330, 0.0085, s.paint, cut=0.004, cx=-0.082,
                bevel=0.0014)
        for y in (0.024, 0.061, 0.098):
            s.rivet("mag_r%d" % int(y * 1000), (-0.1150, y, 0.034))
        kit.box("window", (0.003, 0.062, 0.070), (-0.1122, 0.061, -0.022), s.bore, bevel=0.0)
        edge = [(0.030, -0.057), (0.092, -0.057), (0.092, 0.013), (0.030, 0.013)]
        s.ring("window_rim", [(y + (0.006 if y > 0.06 else -0.006), z + (0.006 if z > -0.02 else -0.006))
                              for y, z in edge], edge, 0.0070, -0.1125, s.iron)
        for i in range(5):
            kit.cyl("shown%d" % i, 0.0042, 0.056, (-0.1125, 0.061, 0.004 - i * 0.013), s.steel, axis="Y",
                    sides=10, bevel=0.0)
            with kit.detail():
                kit.cyl("shown_head%d" % i, 0.0058, 0.004, (-0.1125, 0.035, 0.004 - i * 0.013), s.steel,
                        axis="Y", sides=10, bevel=0.0)
    s.grip(0.004)
    s.foregrip(0.222, 0.004, length=0.100)
    s.stock(-0.085, 0.046, length=0.150, spread=0.046)
    with kit.group("barrels", pivot=(0, 0, AXIS_Z)):
        kit.cyl("axle", 0.010, 0.300, (0, 0.430, AXIS_Z), s.dark, sides=12, bevel=0.0)
        for i in range(4):
            a = math.pi / 4 + i * math.pi / 2
            x, z = RING * math.cos(a), AXIS_Z + RING * math.sin(a)
            kit.tube("barrel%d" % i, 0.0130, 0.0075, 0.340, (x, 0.450, z), s.steel, sides=20)
            kit.cyl("bore%d" % i, 0.0076, 0.002, (x, 0.612, z), s.bore, sides=16, bevel=0.0)
        for name, y0, y1, half in (("clamp_mid", 0.392, 0.416, 0.043), ("clamp_front", 0.560, 0.600, 0.045)):
            s.block(name, y0, y1, AXIS_Z, half, half, s.dark, cut=0.017)
        s.band("cluster_band", 0.545, AXIS_Z, 0.0400, 0.0400, 0.0165, width=0.014)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    kit.anchor("support", (0, 0.222, -0.058))
    kit.hand("l", holds="support", centre=(0, 0.222, -0.058), axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019,
             index_curl=1.0)
    kit.clip("fire", {"barrels": [(0.0, (0, 0, 0), (0, 0, 0)),
                                  (0.1, (0, 0, 0), (0, math.pi / 2, 0))]}, ease="linear")
    # The box pulled off its mount to the left, a full one pushed on.
    forge.Forge(kit, "nails").reload((0, 0.222, -0.058), [
        {"part": "magazine", "takes": True, "at": (-0.128, 0.061, -0.030),
         "way": (-0.070, 0.0, -0.030), "turn": (0.0, 0.0, -0.7)}], tilt=((0.03, -0.01, 0.02), (0.14, 0.34, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "heavy_nailgun")
    kit.stance = 32.0
    parts(kit)
    hold(kit)
    kit.finish("heavy_nailgun", out, turn=Matrix.Rotation(0.05, 4, "Z"))
