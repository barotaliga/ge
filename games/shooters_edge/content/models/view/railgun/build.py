# The railgun's builder (held weapon 13), in the forge style (../../STYLE.md): two long square rails
# side by side with daylight between them, bound together with straps and cord, a drum of wound brass at
# their root and a brass telescope over it. Its outline: the longest, thin, split down its length.
#
# THE CLIP `fire`: the gun driven back into the shoulder, then its bolt drawn and shut on the next
# slug, in the 1.5 s between shots.
#
# ge:summary The railgun's Blender builder: the two rails, the drum, the telescope, the bolt, the clip
# ge:keywords railgun rails gap drum telescope scope bolt slug forge builder blender clip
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
GAP, WIDE, TALL = 0.0170, 0.0085, 0.0230  # the rails: half the gap, half a rail's width and height
END = 0.690


def scope(kit, s):
    """The telescope: brass tubes one in another on two iron feet."""
    z = AXIS_Z + 0.078
    kit.lathe("scope", [(0.0100, -0.070), (0.0165, -0.070), (0.0165, -0.046), (0.0115, -0.040), (0.0115, 0.026),
                        (0.0135, 0.030), (0.0135, 0.072), (0.0175, 0.082), (0.0190, 0.112), (0.0140, 0.112)], (0, 0, z),
              s.brass, sides=28, bevel=0.0012)
    kit.tube("scope_eye", 0.0182, 0.0110, 0.0120, (0, -0.074, z), s.leather, sides=24, bevel=0.0020)
    kit.tube("scope_front", 0.0205, 0.0145, 0.0090, (0, 0.110, z), s.iron, sides=28, bevel=0.0014)
    for i, y in enumerate((-0.068, 0.100)):
        kit.cyl("scope_glass%d" % i, 0.0142 if i else 0.0112, 0.002, (0, y, z), s.bore, sides=24, bevel=0.0)
    for i, (y, r) in enumerate(((-0.022, 0.0115), (0.050, 0.0135))):
        s.block("scope_foot%d" % i, y - 0.008, y + 0.008, z - 0.022, 0.0085, 0.0160, s.iron, cut=0.003, bevel=0.0018)
        kit.tube("scope_ring%d" % i, r + 0.0048, r - 0.001, 0.0150, (0, y, z), s.iron, sides=24, bevel=0.0016)
        s.rivet("scope_r%d" % i, (0, y, z + r + 0.0046), "Z", r=0.0042)


def parts(kit):
    s = forge.Forge(kit, "slugs")
    s.block("body", -0.100, 0.140, 0.040, 0.027, 0.038, s.dark, cut=0.012, nose=0.008, tail=0.014)
    s.plate("side", -0.078, 0.112, 0.016, 0.064, 0.0275, cut=0.012)
    s.crest("crest", -0.090, 0.128, 0.0795, 0.0200, rivets=6, high=0.0070)
    s.tail("tail", -0.1015, 0.0600, 0.0170, 0.0085)
    scope(kit, s)
    # The drum: brass wound between iron cheeks.
    kit.cyl("drum", 0.0340, 0.092, (0, 0.190, AXIS_Z), s.dark, sides=32, bevel=0.0)
    for i in range(3 if kit.light else 9):
        n = 3 if kit.light else 9
        y = 0.156 + (i + 0.5) * 0.068 / n
        w = 0.034 / n * 0.90
        kit.lathe("coil%d" % i, [(0.030, y - w), (0.0370, y - w * 0.8), (0.0395, y), (0.0370, y + w * 0.8), (0.030, y + w)],
                  (0, 0, AXIS_Z), s.brass, sides=32, bevel=0.0)
    for i, y in enumerate((0.146, 0.232)):
        s.block("cheek%d" % i, y - 0.009, y + 0.009, AXIS_Z, 0.0450, 0.0450, s.iron, cut=0.0220, bevel=0.0026)
        for sx in (-1, 1):
            for sz in (-1, 1):
                s.rivet("cheek_r%d_%d%d" % (i, sx, sz), (sx * 0.0450, y, AXIS_Z + sz * 0.013), "X" if sx > 0 else "-X")
    # The rails, a bright face within each, and what holds them.
    for sx in (-1, 1):
        s.block("rail%d" % sx, 0.236, END, AXIS_Z, WIDE, TALL, s.iron, cut=0.0045, cx=sx * (GAP + WIDE), nose=0.003,
                bevel=0.0022)
        s.block("face%d" % sx, 0.240, END + 0.006, AXIS_Z, 0.0022, TALL - 0.0080, s.steel, cut=0.001, cx=sx * GAP,
                bevel=0.0010)
    whole = GAP + 2 * WIDE
    for i, y in enumerate((0.262, 0.420, 0.560)):
        s.strap("strap%d" % i, y, AXIS_Z, whole, TALL, 0.0090, width=0.018)
    s.lashing("cord0", 0.446, 0.478, AXIS_Z, whole, TALL, 0.0080)
    s.band("band", 0.590, AXIS_Z, whole, TALL, 0.0090, width=0.020)
    for up in (-1, 1):  # the muzzle's two bridges, over and under the gap
        s.block("bridge%d" % up, 0.644, 0.682, AXIS_Z + up * (TALL + 0.0020), whole + 0.0040, 0.0062, s.iron, cut=0.0040,
                bevel=0.0020)
        for sx in (-1, 1):
            s.rivet("bridge_r%d%d" % (up, sx), (sx * (GAP + WIDE), 0.663, AXIS_Z + up * (TALL + 0.0082)),
                    "Z" if up > 0 else "-Z", r=0.0050)
    with kit.group("slug"):
        s.slug("slug", (0, 0.250, AXIS_Z), 0.0100, 0.070, axis="Y")
    # The bolt on the right, its knob down and out.
    with kit.group("bolt"):
        kit.cyl("bolt", 0.0070, 0.090, (0.0330, 0.010, 0.058), s.steel, sides=16, bevel=0.0014)
        kit.cable("bolt_arm", [(0.0330, -0.026, 0.058), (0.0480, -0.028, 0.052), (0.0600, -0.030, 0.042)], 0.0048, s.steel,
                  sides=10)
        kit.lathe("bolt_knob", [(0, -0.011), (0.0085, -0.007), (0.0110, 0), (0.0085, 0.007), (0, 0.011)],
                  (0.0650, -0.031, 0.038), s.brass, sides=16, bevel=0.0)
    s.grip(-0.001)
    s.foregrip(0.300, AXIS_Z - TALL - 0.0040, length=0.100)
    s.stock(-0.090, 0.040, length=0.190)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.070), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, grip="pistol")
    rest = (0, 0.300, AXIS_Z - TALL - 0.066)
    kit.anchor("support", rest)
    kit.hand("l", holds="support", centre=rest, axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019)
    still = ((0, 0, 0), (0, 0, 0))
    small = ((0, 0, 0), (0, 0, 0), 0.02)
    kit.clip("fire", {
        "body": [(0.00, *still), (0.05, (0, -0.045, 0.010), (0.10, 0, 0)), (0.35, *still), (0.62, *still),
                 (0.74, (0.004, -0.008, -0.004), (0.02, -0.05, 0)), (1.00, (0.004, 0.0, -0.004), (0.01, -0.05, 0)),
                 (1.20, *still), (1.45, *still)],
        "bolt": [(0.00, *still), (0.60, *still), (0.74, (0, -0.055, 0), (0, 0, 0)), (0.90, (0, -0.055, 0), (0, 0, 0)),
                 (1.04, *still), (1.45, *still)],
        "slug": [(0.00, *still, 1.0), (0.0167, *small), (0.86, (0, -0.040, 0), (0, 0, 0), 0.02),
                 (0.88, (0, -0.040, 0), (0, 0, 0), 1.0), (1.04, *still, 1.0), (1.45, *still, 1.0)],
    })
    # A slug laid in the gap from the left, over the rail, and let down between the two.
    forge.Forge(kit, "slugs").reload(rest, [
        {"part": "slug", "takes": True, "at": (-0.030, 0.284, AXIS_Z + 0.020), "way": (-0.050, 0.0, 0.070),
         "turn": (0.35, 0.31, 0.0), "seat": (-0.012, 0, 0.034), "slips": (0.012, 0, -0.034)}],
        tilt=((0.0, -0.02, -0.03), (0.10, 0.22, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "railgun")
    kit.stance = 34.0
    parts(kit)
    hold(kit)
    kit.finish("railgun", out, turn=Matrix.Rotation(0.05, 4, "Z"))
