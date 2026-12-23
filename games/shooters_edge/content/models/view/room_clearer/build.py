# The room clearer's builder (held weapon 14), in the forge style (../../STYLE.md): a glass ball full
# of lightning, as big as a head, in a cage of iron ribs, a short wide mortar's mouth before it and a
# cell lying in its tail. Its outline: a ball with a mouth, no stock.
#
# THE CLIP `fire`: the cage's brass girdle spun half round and the whole gun thrown back, settling
# in the 1.2 s between shots.
#
# ge:summary The room clearer's Blender builder: the caged ball, the mortar's mouth, the girdle, the clip
# ge:keywords room-clearer ball lightning cage ribs mortar girdle cells forge builder blender clip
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

BORE_Z = 0.066
BALL = (0.150, 0.0720)  # how far along its middle is, its radius
CELL = (0, -0.098, 0.090)


def parts(kit):
    s = forge.Forge(kit, "cells")
    y0, r = BALL
    s.block("body", -0.110, 0.074, 0.038, 0.032, 0.040, s.dark, cut=0.013, nose=0.006, tail=0.016)
    s.plate("side", -0.086, 0.056, 0.014, 0.058, 0.0325, cut=0.013)
    s.tail("tail", -0.1115, 0.0580, 0.0190, 0.0080)
    # The cell it drinks from, sunk in its back between two cradles.
    with kit.group("cell"):
        s.cell("cell", CELL, 0.0230, 0.140)
    for i, y in enumerate((-0.098, 0.034)):
        s.block("cradle%d" % i, y - 0.009, y + 0.009, 0.080, 0.0275, 0.0145, s.iron, cut=0.008, bevel=0.002)
        for sx in (-1, 1):
            s.rivet("cradle_r%d_%d" % (i, sx), (sx * 0.0275, y, 0.080), "X" if sx > 0 else "-X")
    # The ball, and a ring of iron before and behind it for the cage to stand on.
    ball = [(r * math.sin(math.pi * i / 14), y0 - r * math.cos(math.pi * i / 14)) for i in range(15)]
    kit.lathe("ball", ball, (0, 0, BORE_Z),
              s.jarred((0.016, 0.105, 0.036), (0.20, 1.0, 0.28), 11.0), sides=32, bevel=0.0)
    kit.lathe("seat", [(0.0, 0.062), (0.050, 0.062), (0.0560, 0.068), (0.0560, 0.092), (0.0500, 0.099),
                       (0.0, 0.099)], (0, 0, BORE_Z), s.iron, sides=32, bevel=0.0016)
    kit.lathe("throat", [(0.038, 0.200), (0.0510, 0.200), (0.0570, 0.206), (0.0570, 0.230), (0.0500, 0.240),
                         (0.0480, 0.330), (0.038, 0.330)], (0, 0, BORE_Z), s.iron, sides=32, bevel=0.0016)
    for i in range(6):
        a = math.pi * (i + 0.5) / 3
        pts = []
        for k in range(9):
            b = math.radians(42 + 96 * k / 8)
            out = r + 0.0065
            pts.append((out * math.sin(b) * math.cos(a), y0 - out * math.cos(b), BORE_Z + out * math.sin(b) * math.sin(a)))
        kit.cable("rib%d" % i, pts, 0.0062, s.dark, sides=10)
        with kit.detail():
            for y in (0.080, 0.218):
                kit.lathe("bolt%d_%d" % (i, y > 0.1), [(0, 0.0550), (0.0058, 0.0550), (0.0058, 0.0595), (0.0030, 0.0615),
                                                      (0, 0.0615)], (0, y, BORE_Z), s.brass, axis="X", sides=10,
                          bevel=0.0, rot=(0, -a, -math.pi / 2))
    # The girdle about the ball's middle, brass, with a stud at every sixth.
    with kit.group("girdle", pivot=(0, y0, BORE_Z)):
        kit.tube("girdle", r + 0.0165, r + 0.0110, 0.0200, (0, y0, BORE_Z), s.brass, sides=40, bevel=0.0014)
        for i in range(12):
            a = math.pi * i / 6
            kit.box("girdle_stud%d" % i, (0.0075, 0.0110, 0.0100),
                    ((r + 0.0175) * math.cos(a), y0, BORE_Z + (r + 0.0175) * math.sin(a)), s.steel, bevel=0.0014,
                    rot=(0, -a, 0))
    # The mouth: short, wide and thick-lipped, the paint about its neck.
    s.lashing("cord", 0.246, 0.272, BORE_Z, 0.0480, 0.0480, 0.0280)
    kit.tube("band", 0.0525, 0.0440, 0.0200, (0, 0.288, BORE_Z), s.paint, sides=32, bevel=0.0016)
    kit.lathe("mouth", [(0.0390, 0.300), (0.0500, 0.300), (0.0560, 0.322), (0.0640, 0.340), (0.0660, 0.350),
                        (0.0640, 0.362), (0.0500, 0.366), (0.0420, 0.350)], (0, 0, BORE_Z), s.iron, sides=36,
              bevel=0.0014)
    kit.tube("mouth_ring", 0.0560, 0.0470, 0.0080, (0, 0.367, BORE_Z), s.steel, sides=36, bevel=0.0012)
    kit.cyl("mouth_bore", 0.0400, 0.002, (0, 0.308, BORE_Z),
            s.jarred((0.016, 0.105, 0.036), (0.20, 1.0, 0.28), 34.0), sides=28, bevel=0.0)
    s.grip(-0.003)
    # The keel under the ball from the body to the mouth, and the grip on it.
    kit.prism("keel", [(0.050, 0.004), (0.090, -0.034), (0.262, -0.034), (0.300, 0.008), (0.300, 0.022),
                       (0.250, 0.014), (0.226, -0.014), (0.110, -0.014), (0.070, 0.016), (0.050, 0.020)],
              0.024, s.iron, bevel=0.0028)
    s.foregrip(0.206, -0.030, length=0.096)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    rest = (0, 0.206, -0.088)
    kit.anchor("support", rest)
    kit.hand("l", holds="support", centre=rest, axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019,
             index_curl=1.0)
    still = ((0, 0, 0), (0, 0, 0))
    kit.clip("fire", {
        "body": [(0.00, *still), (0.07, (0, -0.050, 0.014), (0.13, 0, 0)), (0.40, (0, -0.010, 0.002), (0.02, 0, 0)),
                 (0.70, *still), (1.15, *still)],
        "girdle": [(0.00, *still), (0.25, (0, 0, 0), (0, 1.9, 0)), (1.10, (0, 0, 0), (0, math.pi, 0)),
                   (1.15, (0, 0, 0), (0, math.pi, 0))],
    })
    forge.Forge(kit, "cells").reload(rest, [
        {"part": "cell", "takes": True, "at": (-0.036, -0.026, 0.094), "way": (-0.040, 0.0, 0.065),
         "turn": (0.35, 0.31, 0.0)}], tilt=((0.02, 0.03, -0.02), (0.12, 0.22, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "room_clearer")
    kit.stance = 28.0
    parts(kit)
    hold(kit)
    kit.finish("room_clearer", out, turn=Matrix.Rotation(0.06, 4, "Z"))
