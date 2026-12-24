# The flamethrower's builder (held weapon 27), in the forge style (../../STYLE.md): a LANCE. A long
# copper pipe runs from two fat tanks slung beneath to a bell pierced with holes, and a pilot flame
# burns on a bent wick before it. Its outline: two barrels below a long thin pipe with a flower's end.
#
# THE CLIP `fire`: the lance trembles, the pilot flares and the gauge's needle shakes, held.
#
# ge:summary The flamethrower's Blender builder: the lance, its tanks, the pierced bell, the pilot
# ge:keywords flamethrower lance tanks copper-pipe bell pilot-flame gauge valve fuel forge builder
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

BORE_Z = 0.066
TANKS_Y = (0.052, 0.214)
BELL_Y = 0.476


def tanks(kit, s):
    a, b = TANKS_Y
    n = 4 if kit.light else 7
    for sx in (-1, 1):
        r, x, z = 0.0350, sx * 0.0370, -0.004
        shape = [(r * math.sin(0.5 * math.pi * i / n), a - r * 0.55 * math.cos(0.5 * math.pi * i / n)) for i in range(n + 1)]
        shape += [(r * math.cos(0.5 * math.pi * i / n), b + r * 0.55 * math.sin(0.5 * math.pi * i / n)) for i in range(n + 1)]
        shape[0], shape[-1] = (0, a - r * 0.55), (0, b + r * 0.55)
        kit.lathe("tank%d" % sx, shape, (x, 0, z), s.fresh, sides=20 if kit.light else 32, bevel=0.0)
        for i, y in enumerate((b - 0.022, a + 0.022)[kit.light:]):
            kit.tube("tank_hoop%d_%d" % (sx, i), r + 0.0030, r - 0.001, 0.0110, (x, y, z), s.iron, sides=32, bevel=0.0016)
        kit.cyl("tank_neck%d" % sx, 0.0110, 0.0180, (x, b + r * 0.55 + 0.004, z), s.brass, sides=16, bevel=0.0018)
        # From each neck a bent pipe up into the lance.
        kit.cable("pipe%d" % sx, [(x, b + r * 0.55 + 0.010, z), (x, b + 0.044, z + 0.002), (x * 0.86, b + 0.060, z + 0.020),
                                  (x * 0.5, b + 0.064, BORE_Z - 0.022), (sx * 0.006, b + 0.066, BORE_Z - 0.008)], 0.0068,
                  s.brass, sides=10)
    s.block("saddle", a + 0.050, b - 0.050, 0.0100, 0.0300, 0.0120, s.wood, cut=0.004, bevel=0.0022)


def parts(kit):
    s = rounds.smith(kit, "fuel")
    s.block("body", -0.090, 0.110, 0.044, 0.0255, 0.0360, s.dark, cut=0.012, nose=0.012, tail=0.014)
    s.plate("side", -0.070, 0.030, 0.026, 0.066, 0.0260, cut=0.012)
    s.crest("crest", -0.076, 0.020, 0.0815, 0.0185, rivets=3)
    s.tail("tail", -0.0915, 0.0620, 0.0160, 0.0085)
    with kit.group("tanks", pivot=(0, 0.130, 0.0)):
        tanks(kit, s)
    # The lance: copper, sleeved in iron where the hand would burn, a hoop where it was mended.
    kit.cyl("lance", 0.0125, 0.372, (0, 0.286, BORE_Z), s.brass, sides=24, bevel=0.0)
    s.block("yoke", 0.100, 0.132, BORE_Z, 0.0215, 0.0215, s.iron, cut=0.010, nose=0.004, bevel=0.0024)
    s.block("tee", 0.262, 0.300, BORE_Z, 0.0195, 0.0195, s.iron, cut=0.009, bevel=0.0024)
    s.lashing("cord", 0.318, 0.352, BORE_Z, 0.0132, 0.0132, 0.006)
    kit.tube("mend", 0.0168, 0.0120, 0.0140, (0, 0.402, BORE_Z), s.iron, sides=24, bevel=0.0018)
    # The gauge on its top, tipped to the eye, and the valve's wheel at the right.
    kit.lathe("gauge", [(0, 0), (0.0200, 0), (0.0215, 0.003), (0.0215, 0.012), (0.0185, 0.0150), (0.0175, 0.0125),
                        (0, 0.0125)], (0, 0.074, 0.0960), s.brass, axis="Y", sides=24, bevel=0.0, rot=(math.pi - 0.45, 0, 0))
    turn = Matrix.Translation((0, 0.074, 0.0960)) @ Matrix.Rotation(math.pi - 0.45, 4, "X")
    kit.cyl("gauge_face", 0.0174, 0.0010, tuple(turn @ Matrix.Translation((0, 0.0131, 0)).to_translation()), s.steel,
            sides=24, bevel=0.0, rot=(-0.45, 0, 0))
    kit.cyl("gauge_foot", 0.0062, 0.022, (0, 0.080, 0.0860), s.brass, axis="Z", sides=12, bevel=0.0)
    with kit.group("needle", pivot=tuple(turn @ Matrix.Translation((0, 0.0145, 0)).to_translation())):
        at = turn @ Matrix.Translation((0.0040, 0.0145, -0.0045)).to_translation()
        kit.box("needle", (0.0022, 0.0012, 0.0150), tuple(at), s.dark, bevel=0.0, rot=(-0.45, 0.7, 0))
    kit.tube("wheel", 0.0190, 0.0135, 0.0060, (0.0420, 0.060, 0.050), s.iron, axis="X", sides=20, bevel=0.0018)
    kit.cyl("wheel_stem", 0.0050, 0.026, (0.0340, 0.060, 0.050), s.steel, axis="X", sides=12, bevel=0.0)
    for i in range(1 if kit.light else 2):
        kit.box("wheel_spoke%d" % i, (0.0040, 0.0320, 0.0045), (0.0420, 0.060, 0.050), s.iron, bevel=0.0008,
                rot=(math.pi / 4 + i * math.pi / 2, 0, 0))
    # The bell: an iron flower pierced with two rows of holes, blackened within.
    kit.lathe("bell", [(0.0120, -0.030), (0.0175, -0.030), (0.0190, -0.010), (0.0235, 0.026), (0.0330, 0.066), (0.0375, 0.078),
                       (0.0340, 0.080), (0.0200, 0.026), (0.0120, 0.0)], (0, BELL_Y, BORE_Z), s.iron,
              sides=20 if kit.light else 32, bevel=0.0010)
    for row, (y, r, size) in enumerate(((0.012, 0.0210, 0.0042), (0.040, 0.0262, 0.0056))[kit.light:]):
        n = 4 if kit.light else 8
        for i in range(n):
            a = 2 * math.pi * (i + 0.5 * row) / n
            kit.cyl("hole%d_%d" % (row, i), size, 0.0024, (r * math.sin(a), BELL_Y + y, BORE_Z + r * math.cos(a)), s.bore,
                    axis="Z", sides=10, bevel=0.0, rot=(0, a, 0))
    kit.tube("bell_lip", 0.0400, 0.0350, 0.0070, (0, BELL_Y + 0.0785, BORE_Z), s.steel, sides=32, bevel=0.0016)
    # The pilot: a thin pipe under the lance bent up to a wick, and its flame.
    kit.cable("pilot_pipe", [(0, 0.296, BORE_Z - 0.018), (0, 0.330, BORE_Z - 0.036), (0, 0.480, BORE_Z - 0.048),
                             (0, 0.556, BORE_Z - 0.054), (0, 0.574, BORE_Z - 0.046)], 0.0044, s.steel, sides=8)
    kit.cyl("wick", 0.0078, 0.0160, (0, 0.576, BORE_Z - 0.036), s.brass, axis="Z", sides=14, bevel=0.0014)
    with kit.group("pilot", pivot=(0, 0.576, BORE_Z - 0.028)):
        kit.lathe("flame", [(0, 0), (0.0046, 0.002), (0.0066, 0.009), (0.0050, 0.019), (0.0020, 0.029), (0, 0.035)],
                  (0, 0.576, BORE_Z - 0.029), s.lamp, axis="Z", sides=12, bevel=0.0)
    s.grip(0.004)
    s.foregrip(0.284, BORE_Z - 0.0200, length=0.098)
    s.stock(-0.080, 0.042, length=0.140)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    rest = (0, 0.284, BORE_Z - 0.080)
    kit.anchor("support", rest)
    kit.hand("l", holds="support", centre=rest, axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019,
             index_curl=1.0)
    still = ((0, 0, 0), (0, 0, 0))
    kit.clip("fire", {
        "body": [(0.0, *still), (0.05, (0.0008, -0.0030, 0.0006), (0.004, 0, 0.002)),
                 (0.10, (-0.0006, -0.0014, -0.0004), (-0.002, 0, -0.003)), (0.15, (0.0004, -0.0026, 0.0004), (0.003, 0, 0.001)),
                 (0.20, *still)],
        "pilot": [(0.0, *still, 1.0), (0.05, (0, 0, 0), (-0.5, 0, 0), 1.5), (0.10, (0, 0, 0), (-0.8, 0, 0), 1.25),
                  (0.15, (0, 0, 0), (-0.6, 0, 0), 1.6), (0.20, *still, 1.0)],
        "needle": [(0.0, *still), (0.05, (0, 0, 0), (0, 0.30, 0)), (0.10, (0, 0, 0), (0, -0.10, 0)),
                   (0.15, (0, 0, 0), (0, 0.24, 0)), (0.20, *still)],
    }, ease="linear")
    # Both tanks dropped and a full pair hung in their place.
    rounds.smith(kit, "fuel").reload(rest, [
        {"part": "tanks", "takes": True, "at": (-0.072, 0.130, -0.010), "way": (-0.060, 0.0, -0.100),
         "turn": (0.3, 0.2, 0.0)}], tilt=((0.02, -0.02, 0.02), (0.16, 0.24, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "flamethrower")
    kit.stance = 34.0
    parts(kit)
    hold(kit)
    kit.finish("flamethrower", out, turn=Matrix.Rotation(0.05, 4, "Z"))
