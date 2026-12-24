# The pistol's builder (held weapon 9), in the forge style (../../STYLE.md): a short thick iron slide
# with brass cheeks over a wooden frame, a hammer as big as a thumb behind it, a rope on its butt.
# Its outline: the only one with neither a stock nor a foregrip.
#
# THE CLIP `fire`: the slide thrown back and home, the hammer down with it, in the 0.3 s between
# shots.
#
# ge:summary The pistol's Blender builder: the slide, the hammer, the wooden frame, the clip
# ge:keywords pistol sidearm slide hammer lanyard magazine cartridges forge builder blender clip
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


def parts(kit):
    s = forge.Forge(kit)
    rounds = forge.Forge(kit, "bullets")
    # The frame: wood under the slide from the hammer to the dust cover, shod in iron at the front.
    s.block("frame", -0.066, 0.150, 0.012, 0.0165, 0.0140, s.wood, cut=0.006, tail=0.006)
    s.block("shoe", 0.128, 0.176, 0.012, 0.0185, 0.0160, s.iron, cut=0.007, nose=0.006, bevel=0.002)
    s.block("tang", -0.092, -0.058, 0.020, 0.0125, 0.0080, s.dark, cut=0.004, bevel=0.002)
    # The barrel: eight-sided and thick, standing out of the slide.
    s.block("barrel", 0.080, 0.236, BORE_Z, 0.0140, 0.0140, s.steel, cut=0.0078, bevel=0.0014)
    s.collar("muzzle", 0.222, BORE_Z, 0.0068, 0.0185, length=0.036, sides=24)
    with kit.group("slide"):
        s.block("slide", -0.070, 0.180, BORE_Z, 0.0205, 0.0205, s.iron, cut=0.0085, nose=0.007, tail=0.006)
        s.plate("cheek", -0.020, 0.090, BORE_Z - 0.0130, BORE_Z + 0.0130, 0.0205, thick=0.005,
                cut=0.007, mat=s.brass, rim=0.0040)
        s.slits("slit", -0.056, 0.0095, 3, BORE_Z, 0.0205, height=0.022, width=0.0042)
        s.block("ridge", -0.050, 0.166, BORE_Z + 0.0215, 0.0062, 0.0030, s.dark, cut=0.002, bevel=0.0012)
        s.strap("strap", 0.134, BORE_Z, 0.0205, 0.0205, 0.0085, width=0.014)
        s.block("post", 0.150, 0.162, BORE_Z + 0.028, 0.0030, 0.0052, s.steel, cut=0.001, bevel=0.0010)
        for sx in (-1, 1):
            s.block("notch%d" % sx, -0.062, -0.052, BORE_Z + 0.026, 0.0034, 0.0048, s.steel, cut=0.001,
                    cx=sx * 0.0072, bevel=0.0010)
    with kit.group("hammer", pivot=(0, -0.078, 0.030)):
        kit.prism("hammer", [(-0.084, 0.022), (-0.070, 0.022), (-0.070, 0.040), (-0.078, 0.056),
                             (-0.104, 0.070), (-0.112, 0.064), (-0.092, 0.048), (-0.088, 0.036)], 0.0095,
                  s.steel, bevel=0.0016)
    s.rivet("hammer_pin", (-0.0125, -0.074, 0.022))
    s.grip(0.000)
    # The clip in the grip, its foot standing out below; a ring behind it and the rope through that.
    with kit.group("magazine", pivot=(0, -0.076, -0.120)):
        with kit.detail():
            s.hull("magazine", [(0.030, 0, -0.045, 0.0085, 0.0130, 0.003),
                                (0.118, 0, -0.072, 0.0085, 0.0130, 0.003)], s.dark, bevel=0.0010,
                   rot=(-math.pi / 2, 0, 0))
            for i in range(3):
                rounds.cartridge("round%d" % i, (0, -0.060 - i * 0.002, -0.036 - i * 0.012), 0.0056, 0.030,
                                 axis="Y")
        s.hull("magazine_foot", [(0.118, 0, -0.074, 0.0200, 0.0250, 0.007),
                                 (0.130, 0, -0.077, 0.0185, 0.0235, 0.007)], s.iron, bevel=0.0018,
               rot=(-math.pi / 2, 0, 0))
    with kit.detail():
        kit.tube("ring", 0.0090, 0.0058, 0.0040, (0, -0.104, -0.112), s.brass, axis="X", sides=16)
    kit.cable("rope", [(0, -0.106, -0.120), (-0.004, -0.114, -0.136), (-0.003, -0.112, -0.158),
                       (0.003, -0.104, -0.176)], 0.0042, s.cord, sides=8)
    if not kit.light:
        kit.lathe("rope_knot", [(0, -0.008), (0.0070, -0.005), (0.0088, 0), (0.0070, 0.005), (0, 0.008)],
                  (0.003, -0.104, -0.178), s.cord, axis="Z", sides=10, bevel=0.0)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.066), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    # The left hand under the shoe, its palm up.
    rest = (0, 0.122, 0.004)
    kit.anchor("support", rest)
    kit.hand("l", centre=rest, axis=(0, 1, 0), knuckles=(0.7, 0, -0.7), grip_r=0.021, holds="support",
             index_curl=1.0, grip="cradle")
    still = ((0, 0, 0), (0, 0, 0))
    kit.clip("fire", {
        "body": [(0.00, *still), (0.04, (0, -0.014, 0.006), (0.12, 0, 0)), (0.18, *still), (0.28, *still)],
        "slide": [(0.00, *still), (0.03, (0, -0.040, 0), (0, 0, 0)), (0.07, (0, -0.040, 0), (0, 0, 0)),
                  (0.13, *still), (0.28, *still)],
        "hammer": [(0.00, (0, 0, 0), (-0.75, 0, 0)), (0.03, (0, 0, 0), (0.25, 0, 0)), (0.08, *still),
                   (0.28, *still)],
    })
    # The clip drawn down out of the grip, a full one pushed up.
    forge.Forge(kit, "bullets").reload(rest, [
        {"part": "magazine", "takes": True, "at": (-0.010, -0.078, -0.150), "way": (0.0, -0.028, -0.095),
         "turn": (0.5, 0.0, 0.3)}], tilt=((0.02, 0.02, 0.05), (0.42, 0.42, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "pistol")
    kit.stance = 12.0
    parts(kit)
    hold(kit)
    kit.finish("pistol", out, turn=Matrix.Rotation(0.05, 4, "Z"))
