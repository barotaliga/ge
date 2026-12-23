# The plasma rifle's builder (held weapon 12), in the forge style (../../STYLE.md): three lit cells
# lying across its back like rungs, and a wide brass-ringed trumpet for a muzzle, lit from deep
# within. Its outline: a horn with a ladder on it.
#
# THE CLIP `fire`: the brass plunger beside the barrel driven in and out and the gun trembling, in
# the 0.1 s between shots, so held fire runs on without a seam.
#
# ge:summary The plasma rifle's Blender builder: the trumpet, the rack of cells, the plunger, the clip
# ge:keywords plasma-rifle trumpet horn cells rack plunger pump forge builder blender clip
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

BORE_Z = 0.050
RACK_Z = 0.103  # the cells' middles
CELLS_Y = (-0.030, 0.026, 0.082)


def parts(kit):
    s = forge.Forge(kit, "cells")
    s.block("body", -0.095, 0.150, 0.038, 0.030, 0.040, s.dark, cut=0.013, nose=0.010, tail=0.016)
    s.plate("side", -0.074, 0.112, 0.014, 0.058, 0.0305, cut=0.013)
    s.tail("tail", -0.0965, 0.0600, 0.0180, 0.0080)
    # The rack: an iron rail down each side, notched for the cells, and the cells across it.
    for sx in (-1, 1):
        s.block("rack%d" % sx, -0.066, 0.118, 0.0835, 0.0050, 0.0110, s.iron, cut=0.003, cx=sx * 0.0270,
                nose=0.004, tail=0.004, bevel=0.0018)
        for i in (0, 1):
            s.rivet("rack_r%d_%d" % (sx, i), (sx * 0.0320, (-0.002, 0.054)[i], 0.083), "X" if sx > 0 else "-X")
    with kit.group("cells"):
        for i, y in enumerate(CELLS_Y):
            s.cell("cell%d" % i, (-0.064, y, RACK_Z), 0.0215, 0.122, axis="X")
        for sx in (-1, 1):  # the strap that carries all three
            s.block("carry%d" % sx, -0.050, 0.102, RACK_Z + 0.0215, 0.0062, 0.0026, s.steel, cut=0.002,
                    cx=sx * 0.0290, bevel=0.0010)
            for i, y in enumerate(CELLS_Y):
                s.rivet("carry_r%d_%d" % (sx, i), (sx * 0.0290, y, RACK_Z + 0.0241), "Z", r=0.0042)
    # The barrel: a leather-wrapped pipe opening into the trumpet, brass rings growing up it.
    kit.cyl("pipe", 0.0225, 0.130, (0, 0.200, BORE_Z), s.dark, sides=28, bevel=0.0)
    s.block("clamp", 0.138, 0.172, BORE_Z, 0.0300, 0.0300, s.iron, cut=0.015, nose=0.004, bevel=0.0024)
    s.wrap("wrap", 0.176, 0.250, BORE_Z, 0.0205, 0.0205, 0.0115)
    kit.lathe("trumpet", [(0.0220, 0.250), (0.0265, 0.256), (0.0265, 0.300), (0.0290, 0.340),
                          (0.0350, 0.380), (0.0450, 0.412), (0.0590, 0.436), (0.0640, 0.442),
                          (0.0640, 0.449), (0.0580, 0.449), (0.0420, 0.424), (0.0300, 0.384),
                          (0.0235, 0.340), (0.0215, 0.330)], (0, 0, BORE_Z), s.iron, sides=36, bevel=0.0012)
    kit.tube("lip", 0.0672, 0.0590, 0.0095, (0, 0.4465, BORE_Z), s.brass, sides=36, bevel=0.0014)
    for i, (y, r) in enumerate(((0.268, 0.0265), (0.306, 0.0270), (0.344, 0.0300), (0.380, 0.0355))):
        kit.lathe("hoop%d" % i, [(r - 0.004, y - 0.0065), (r + 0.0050, y - 0.0050), (r + 0.0066, y),
                                 (r + 0.0050, y + 0.0050), (r - 0.004, y + 0.0065)], (0, 0, BORE_Z), s.brass,
                  sides=32, bevel=0.0)
    kit.cyl("throat", 0.0222, 0.002, (0, 0.338, BORE_Z), s.core, sides=24, bevel=0.0)
    with kit.detail():
        for i in range(6):  # ribs up the horn's bell
            a = math.pi * (i + 0.5) / 3
            pts = [(y, r + 0.0008) for y, r in ((0.384, 0.0362), (0.412, 0.0450), (0.438, 0.0610))]
            kit.cable("rib%d" % i, [(r * math.cos(a), y, BORE_Z + r * math.sin(a)) for y, r in pts], 0.0034, s.dark,
                      sides=8)
    # The plunger on the right, its rod out of an iron barrel of its own.
    with kit.group("plunger"):
        kit.cyl("rod", 0.0058, 0.090, (0.0400, 0.168, 0.046), s.brass, sides=16)
        s.block("rod_head", 0.206, 0.222, 0.046, 0.0105, 0.0105, s.steel, cut=0.005, cx=0.0400, bevel=0.0016)
    kit.tube("pump", 0.0110, 0.0062, 0.074, (0.0400, 0.110, 0.046), s.iron, sides=20, bevel=0.0016)
    s.grip(-0.003)
    s.foregrip(0.206, BORE_Z - 0.0215, length=0.096)
    s.stock(-0.085, 0.038, length=0.150)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    rest = (0, 0.206, BORE_Z - 0.080)
    kit.anchor("support", rest)
    kit.hand("l", holds="support", centre=rest, axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019,
             index_curl=1.0)
    still = ((0, 0, 0), (0, 0, 0))
    kit.clip("fire", {
        "plunger": [(0.0, *still), (0.0334, (0, -0.036, 0), (0, 0, 0)), (0.1, *still)],
        "body": [(0.0, *still), (0.0334, (0, -0.0040, 0.0005), (0.006, 0, 0)), (0.1, *still)],
    }, ease="linear")
    # The spent rack lifted off whole, a lit one set down.
    forge.Forge(kit, "cells").reload(rest, [
        {"part": "cells", "takes": True, "at": (-0.074, 0.040, RACK_Z), "way": (-0.050, 0.0, 0.070),
         "turn": (0.30, 0.30, 0.0)}], tilt=((0.02, -0.01, -0.02), (0.12, 0.22, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "plasma_rifle")
    kit.stance = 32.0
    parts(kit)
    hold(kit)
    kit.finish("plasma_rifle", out, turn=Matrix.Rotation(0.06, 4, "Z"))
