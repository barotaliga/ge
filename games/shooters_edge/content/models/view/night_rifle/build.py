# The night rifle's builder (held weapon 26), in the forge style (../../STYLE.md): an EYE. A great
# round glass, faintly lit from within, sits in an iron hood over a short dark rifle; a box of cells
# hangs on its left with a cord to it, and the barrel ends in a wrapped silencer. Its outline: a lamp
# on a short gun.
#
# THE CLIP `fire`: a soft kick, the hood's shutter blinks, the slide runs once.
#
# ge:summary The night rifle's Blender builder: the hooded lit glass, its cell box, the silencer
# ge:keywords night-rifle hooded-glass night-sight cell-box silencer slide rifle-rounds forge builder
# ge:keywords blender clip
# ge:skill held-weapons original-assets
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, ".."), os.path.join(HERE, "..", "..")]

from mathutils import Matrix  # noqa: E402

import ge_asset  # noqa: E402
import rounds  # noqa: E402
import weapon_kit as wk  # noqa: E402

BORE_Z = 0.046
EYE = (0.070, 0.138, 0.0420)  # the glass: along the gun, above it, its radius
MAG_Y = 0.112


def eye(kit, s):
    y, z, r = EYE
    sides = 24 if kit.light else 40
    # The hood: a deep iron cup, wide in front, drawn in to a brass eyepiece behind.
    kit.lathe("hood", [(0.0150, -0.086), (0.0225, -0.086), (0.0225, -0.062), (0.0300, -0.044), (r * 0.98, -0.016),
                       (r, 0.0), (r, 0.072), (r - 0.0045, 0.072), (r - 0.0045, 0.030)], (0, y, z), s.dark, sides=sides,
              bevel=0.0010)
    kit.tube("hood_rim", r + 0.0040, r - 0.0045, 0.0120, (0, y + 0.068, z), s.paint, sides=sides, bevel=0.0020)
    kit.tube("hood_band", r + 0.0034, r - 0.002, 0.0100, (0, y + 0.002, z), s.iron, sides=sides, bevel=0.0018)
    for i in range(6):
        a = math.pi * (i + 0.5) / 3
        s.stud("hood_r%d" % i, ((r + 0.0034) * math.sin(a), y + 0.002, z + (r + 0.0034) * math.cos(a)), 0.0040)
    kit.tube("eyepiece", 0.0262, 0.0165, 0.0200, (0, y - 0.088, z), s.leather, sides=sides, bevel=0.0040)
    kit.tube("eyepiece_ring", 0.0246, 0.0200, 0.0070, (0, y - 0.070, z), s.brass, sides=sides, bevel=0.0012)
    lit = s.jarred((0.012, 0.030, 0.022), (0.30, 0.85, 0.42), 9.0)
    n = 4 if kit.light else 7
    dome = [((r - 0.0050) * math.sin(0.5 * math.pi * i / n), 0.030 + 0.016 * math.cos(0.5 * math.pi * i / n))
            for i in range(n + 1)]
    dome[0] = (0, 0.046)
    kit.lathe("lens", dome, (0, y, z), lit, sides=sides, bevel=0.0)
    kit.cyl("eye_glass", 0.0168, 0.002, (0, y - 0.082, z), lit, sides=20, bevel=0.0)
    with kit.group("shutter", pivot=(0, y + 0.040, z + r)):  # a lid over the top of the glass
        kit.box("lid", (0.046, 0.034, 0.0050), (0, y + 0.082, z + r + 0.0060), s.iron, bevel=0.0018, rot=(0.24, 0, 0))
    # Its foot: a split block on the gun's back.
    s.block("foot", y - 0.034, y + 0.040, z - r - 0.0070, 0.0140, 0.0130, s.iron, cut=0.005, bevel=0.0022)
    for sx in (-1, 1):
        kit.cyl("foot_nut%d" % sx, 0.0088, 0.0100, (sx * 0.0180, y + 0.004, z - r - 0.0080), s.brass, axis="X", sides=8,
                bevel=0.0014)


def parts(kit):
    s = rounds.smith(kit, "rifle")
    s.block("body", -0.090, 0.170, 0.036, 0.0245, 0.0330, s.dark, cut=0.011, nose=0.010, tail=0.012)
    s.plate("side", -0.070, 0.012, 0.014, 0.056, 0.0250, cut=0.011)
    s.tail("tail", -0.0915, 0.0540, 0.0155, 0.0080)
    eye(kit, s)
    # The cell's box on the left, strapped on, a cord up to the hood.
    s.block("box", 0.026, 0.090, 0.0340, 0.0120, 0.0230, s.leather, cut=0.005, cx=-0.0370, bevel=0.0026)
    s.block("box_lid", 0.024, 0.092, 0.0560, 0.0135, 0.0050, s.brass, cut=0.003, cx=-0.0370, bevel=0.0016)
    s.block("box_strap", 0.050, 0.064, 0.0340, 0.0138, 0.0245, s.iron, cut=0.005, cx=-0.0370, bevel=0.0014)
    kit.cable("cord", [(-0.040, 0.034, 0.060), (-0.052, 0.018, 0.084), (-0.050, 0.010, 0.112), (-0.030, 0.012, 0.134)],
              0.0046, s.cord, sides=8)
    with kit.group("slide", pivot=(0.026, 0.120, 0.050)):
        s.block("slide", 0.088, 0.150, 0.0500, 0.0050, 0.0100, s.steel, cut=0.002, cx=0.0255, bevel=0.0014)
        kit.cyl("slide_knob", 0.0072, 0.016, (0.0370, 0.138, 0.0500), s.brass, axis="X", sides=16, bevel=0.0018)
    s.block("well", MAG_Y - 0.026, MAG_Y + 0.026, 0.0030, 0.0180, 0.0100, s.iron, cut=0.005, bevel=0.002)
    with kit.group("magazine", pivot=(0, MAG_Y, 0.0)):
        s.block("mag", MAG_Y - 0.0205, MAG_Y + 0.0205, -0.034, 0.0125, 0.0320, s.dark, cut=0.003, bevel=0.0016)
        s.block("mag_foot", MAG_Y - 0.0240, MAG_Y + 0.0240, -0.0670, 0.0155, 0.0055, s.paint, cut=0.003, bevel=0.0016)
        with kit.detail():
            s.cartridge("mag_round", (0, MAG_Y - 0.020, 0.0010), 0.0060, 0.042, axis="Y")
    # The silencer: slimmer than the silent gun's, bound along its whole length in one leather strip.
    s.block("shank", 0.166, 0.226, BORE_Z, 0.0205, 0.0205, s.iron, cut=0.0095, nose=0.004, bevel=0.002)
    kit.cyl("silencer", 0.0200, 0.176, (0, 0.310, BORE_Z), s.dark, sides=28, bevel=0.0020)
    s.wrap("roll", 0.232, 0.370, BORE_Z, 0.0222, 0.0222, 0.0100)
    kit.tube("silencer_cap", 0.0238, 0.0085, 0.0200, (0, 0.392, BORE_Z), s.steel, sides=28, bevel=0.0024)
    s.block("arm", 0.160, 0.268, BORE_Z - 0.0320, 0.0120, 0.0090, s.dark, cut=0.004, nose=0.010, bevel=0.002)
    s.grip(0.002)
    s.foregrip(0.206, BORE_Z - 0.0380, length=0.094)
    s.stock(-0.080, 0.038, length=0.140)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    rest = (0, 0.206, BORE_Z - 0.096)
    kit.anchor("support", rest)
    kit.hand("l", holds="support", centre=rest, axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019,
             index_curl=1.0)
    still = ((0, 0, 0), (0, 0, 0))
    kit.clip("fire", {
        "body": [(0.00, *still), (0.05, (0, -0.012, 0.002), (0.028, 0, 0)), (0.18, *still), (0.38, *still)],
        "slide": [(0.00, *still), (0.04, (0, -0.044, 0), (0, 0, 0)), (0.12, *still), (0.38, *still)],
        "shutter": [(0.00, *still), (0.03, (0, 0, 0), (-0.55, 0, 0)), (0.16, (0, 0, 0), (-0.50, 0, 0)), (0.30, *still),
                    (0.38, *still)],
    })
    rounds.smith(kit, "rifle").reload(rest, [
        {"part": "magazine", "takes": True, "at": (-0.006, MAG_Y, -0.050), "way": (-0.010, 0.0, -0.110),
         "turn": (0.4, 0.0, 0.2)}], tilt=((0.02, 0.0, 0.03), (0.22, 0.34, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "night_rifle")
    kit.stance = 34.0
    parts(kit)
    hold(kit)
    kit.finish("night_rifle", out, turn=Matrix.Rotation(0.06, 4, "Z"))
