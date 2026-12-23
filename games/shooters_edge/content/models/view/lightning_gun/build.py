# The lightning gun's builder (held weapon 8), in the forge style (../../STYLE.md): two long flat
# JAWS, one above the other, held apart by a stack of iron and brass discs, the arc between their tips; the lit
# cell it drinks from lies open on top. Its outline: a fork.
#
# THE CLIP `fire`: the ring between the jaws turns a third in the 0.1 s between the beam's ticks, so
# held fire runs on without a seam.
#
# ge:summary The lightning gun's Blender builder: the two jaws, the discs, the open cell, the clip
# ge:keywords lightning-gun jaws fork insulator discs cell arc forge builder blender clip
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

AXIS_Z = 0.052
CELL = (0, -0.010, 0.094)  # its foot's end


def parts(kit):
    s = forge.Forge(kit, "cells")
    s.block("body", -0.095, 0.160, 0.040, 0.030, 0.042, s.dark, cut=0.013, nose=0.010, tail=0.016)
    s.plate("side", -0.074, 0.098, 0.014, 0.062, 0.0305, cut=0.013)
    s.studs("studs", 0.118, 0.036, 0.0305, step=0.013)
    # The cell sunk in the top between its two cradles, low, so the eye over the stock sees along
    # it; bars over its lit core.
    with kit.group("cell"):
        s.cell("cell", CELL, 0.0225, 0.150)
        for i in range(5):
            a = math.pi * i / 4
            kit.box("cell_bar%d" % i, (0.0050, 0.104, 0.0034),
                    (0.0198 * math.cos(a), CELL[1] + 0.075, CELL[2] + 0.0198 * math.sin(a)), s.dark,
                    bevel=0.0008, rot=(0, math.pi / 2 - a, 0))
    for i, y in enumerate((-0.014, 0.142)):
        s.block("cradle%d" % i, y - 0.009, y + 0.009, 0.083, 0.0270, 0.0150, s.iron, cut=0.008,
                bevel=0.002)
        for sx in (-1, 1):
            s.rivet("cradle_r%d_%d" % (i, sx), (sx * 0.0270, y, 0.083), "X" if sx > 0 else "-X")
    s.tail("tail", -0.0965, 0.0640, 0.0180, 0.0080)
    s.crest("crest", -0.086, -0.028, 0.0835, 0.0230, rivets=2, high=0.0070)
    # The stack of discs and the coil's bands between them.
    kit.cyl("core", 0.022, 0.140, (0, 0.222, AXIS_Z), s.dark, sides=24, bevel=0.0)
    for i in range(4):
        y = 0.178 + i * 0.027
        kit.lathe("disc%d" % i, [(0.020, y - 0.007), (0.042, y - 0.005), (0.047, y), (0.042, y + 0.005),
                                 (0.020, y + 0.007)], (0, 0, AXIS_Z), s.brass if i % 2 else s.iron, sides=32, bevel=0.0)
        if i < 3:
            kit.tube("coil%d" % i, 0.037, 0.020, 0.009, (0, y + 0.0135, AXIS_Z), s.core, sides=24,
                     bevel=0.0)
    s.block("head", 0.276, 0.316, AXIS_Z, 0.034, 0.050, s.dark, cut=0.014)
    s.band("band", 0.322, AXIS_Z, 0.0290, 0.0440, 0.013, width=0.014)
    # The jaws: two forged horns, steel within, a spark at each tip.
    for up in (1, -1):
        def at(pts):
            return [(y, AXIS_Z + up * z) for y, z in (pts if up > 0 else reversed(pts))]

        kit.prism("jaw_%d" % (up + 1), at([(0.300, 0.034), (0.360, 0.041), (0.430, 0.042),
                                           (0.500, 0.034), (0.562, 0.016), (0.572, 0.020),
                                           (0.530, 0.046), (0.470, 0.064), (0.400, 0.072),
                                           (0.340, 0.069), (0.300, 0.058)]), 0.026, s.iron, bevel=0.003)
        kit.prism("jaw_in_%d" % (up + 1), at([(0.310, 0.030), (0.420, 0.035), (0.585, 0.012),
                                              (0.590, 0.019), (0.430, 0.046), (0.310, 0.042)]), 0.014,
                  s.steel, bevel=0.0024)
        kit.lathe("tip_%d" % (up + 1), [(0, -0.009), (0.0065, -0.006), (0.0085, 0.0), (0.0065, 0.006),
                                        (0, 0.009)], (0, 0.590, AXIS_Z + up * 0.0145), s.lamp, sides=16,
                  bevel=0.0)
    s.lashing("cord", 0.330, 0.352, AXIS_Z + 0.053, 0.0140, 0.0160, 0.006)
    s.grip(-0.003)
    s.foregrip(0.215, AXIS_Z - 0.036, length=0.096)
    s.stock(-0.085, 0.040, length=0.150)
    with kit.group("ring", pivot=(0, 0.350, AXIS_Z)):
        kit.tube("ring", 0.0270, 0.0205, 0.012, (0, 0.350, AXIS_Z), s.brass, sides=24, bevel=0.001)
        with kit.detail():
            for i in range(3):
                a = 2 * math.pi * i / 3
                kit.box("ring_node%d" % i, (0.009, 0.016, 0.009),
                        (0.0240 * math.cos(a), 0.350, AXIS_Z + 0.0240 * math.sin(a)), s.lamp,
                        bevel=0.0, rot=(0, -a, 0))


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    kit.anchor("support", (0, 0.215, -0.048))
    kit.hand("l", holds="support", centre=(0, 0.215, -0.048), axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019,
             index_curl=1.0)
    kit.clip("fire", {"ring": [(0.0, (0, 0, 0), (0, 0, 0)),
                               (0.1, (0, 0, 0), (0, 2 * math.pi / 3, 0))]}, ease="linear")
    # The spent cell lifted out of its cradles, a lit one laid in.
    forge.Forge(kit, "cells").reload((0, 0.215, -0.048), [
        {"part": "cell", "takes": True, "at": (-0.036, 0.066, 0.100), "way": (-0.035, 0.0, 0.065), "turn": (0.35, 0.31, 0.0)}],
        tilt=((0.01, -0.01, -0.01), (0.12, 0.22, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "lightning_gun")
    kit.stance = 32.0
    parts(kit)
    hold(kit)
    kit.finish("lightning_gun", out, turn=Matrix.Rotation(0.06, 4, "Z"))
