# The ricochet gun's builder (held weapon 19), in the forge style (../../STYLE.md): what bounces is
# thrown by a SPRING. The barrel is one great open coil of steel between two iron heads, and a rod of
# lit glass runs down its middle; two guide rods keep it true. Its outline: a ribbed, waisted barrel you
# can see through.
#
# THE CLIP `fire`: the coil is squeezed and lets go, in the 0.1 s between shots.
#
# ge:summary The ricochet gun's Blender builder: the open coil spring, the lit rod, the clip
# ge:keywords ricochet-gun spring coil bounce glass-rod cells forge builder blender clip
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

BORE_Z = 0.058
COIL = (0.176, 0.408)  # from and to, along the gun
TURNS = 8


def parts(kit):
    s = rounds.smith(kit, "cells")
    s.block("body", -0.092, 0.140, 0.040, 0.029, 0.038, s.dark, cut=0.013, nose=0.008, tail=0.016)
    s.plate("side", -0.072, 0.044, 0.016, 0.062, 0.0295, cut=0.013)
    s.crest("crest", -0.076, 0.060, 0.0795, 0.0200, rivets=4)
    s.tail("tail", -0.0935, 0.0600, 0.0170, 0.0090)
    # One cell slung crosswise in a stirrup before the crest.
    with kit.group("cells"):
        s.cell("cell", (-0.066, 0.100, 0.098), 0.0235, 0.126, axis="X")
    for sx in (-1, 1):
        kit.tube("stirrup%d" % sx, 0.0300, 0.0225, 0.0100, (sx * 0.0290, 0.100, 0.098), s.iron, axis="X", sides=28,
                 bevel=0.0016)
        s.stud("stirrup_r%d" % sx, (sx * 0.0290, 0.100, 0.1290), 0.0044)
    # The two heads the coil stands between, and the rods through them.
    s.block("back_head", 0.138, 0.178, BORE_Z, 0.0480, 0.0480, s.iron, cut=0.022, nose=0.004, tail=0.012)
    s.block("front_head", 0.406, 0.440, BORE_Z, 0.0430, 0.0430, s.iron, cut=0.020, nose=0.006, tail=0.004)
    s.band("band", 0.152, BORE_Z, 0.0480, 0.0480, 0.0225, width=0.012)
    s.collar("muzzle", 0.436, BORE_Z, 0.0190, 0.0330, length=0.040)
    for i in range(3):
        a = math.pi / 2 + 2 * math.pi * i / 3 + math.pi / 3
        x, z = 0.0375 * math.cos(a), BORE_Z + 0.0375 * math.sin(a)
        for j, y in enumerate((0.1795, 0.4405)):
            s.rivet("head_r%d_%d" % (i, j), (x * 0.9, y, z), "Y")
    kit.cyl("rod", 0.0098, COIL[1] - COIL[0] + 0.02, (0, sum(COIL) / 2, BORE_Z), s.core, sides=16, bevel=0.0)
    n = 5 if kit.light else 14
    with kit.group("coil", pivot=(0, COIL[0], BORE_Z)):
        pts = []
        for i in range(TURNS * n + 1):
            t = i / (TURNS * n)
            a = 2 * math.pi * TURNS * t
            waist = 0.0350 - 0.0085 * math.sin(math.pi * t)
            pts.append((waist * math.cos(a), COIL[0] + 0.004 + t * (COIL[1] - COIL[0] - 0.008),
                        BORE_Z + waist * math.sin(a)))
        kit.cable("coil", pts, 0.0062, s.steel, sides=8)
    # The spine that carries the front head: a wooden bar under the coil, roped where it cracked.
    s.block("spine", 0.150, 0.436, BORE_Z - 0.0560, 0.0135, 0.0120, s.wood, cut=0.005, bevel=0.0022)
    s.lashing("cord", 0.330, 0.358, BORE_Z - 0.0560, 0.0135, 0.0120, 0.005)
    for i, y in enumerate((0.172, 0.412)):
        s.block("shoe%d" % i, y - 0.014, y + 0.014, BORE_Z - 0.0510, 0.0180, 0.0190, s.iron, cut=0.006, bevel=0.002)
    s.grip(-0.003)
    s.foregrip(0.250, BORE_Z - 0.0660, length=0.094)
    s.stock(-0.082, 0.040, length=0.150)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    rest = (0, 0.250, BORE_Z - 0.124)
    kit.anchor("support", rest)
    kit.hand("l", holds="support", centre=rest, axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019,
             index_curl=1.0)
    still = ((0, 0, 0), (0, 0, 0))
    kit.clip("fire", {
        "coil": [(0.0, *still), (0.0334, (0, -0.012, 0), (0, 0.5, 0)), (0.0667, (0, 0.008, 0), (0, -0.2, 0)),
                 (0.1, *still)],
        "body": [(0.0, *still), (0.0334, (0, -0.0045, 0.0008), (0.006, 0, 0)), (0.1, *still)],
    }, ease="linear")
    rounds.smith(kit, "cells").reload(rest, [
        {"part": "cells", "takes": True, "at": (-0.074, 0.100, 0.098), "way": (-0.100, 0.0, 0.020),
         "turn": (0.30, 0.30, 0.0)}], tilt=((0.02, -0.01, -0.02), (0.12, 0.22, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "ricochet_gun")
    kit.stance = 34.0
    parts(kit)
    hold(kit)
    kit.finish("ricochet_gun", out, turn=Matrix.Rotation(0.06, 4, "Z"))
