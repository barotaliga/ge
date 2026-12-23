# The minigun's builder (held weapon 11), in the forge style (../../STYLE.md): six barrels in iron
# clamps, a brass ring of teeth round their root driven by an open gear, a chest of cartridges hung on
# its left with their belt running up into it. Its outline: a bundle, a box at its side.
#
# THE CLIP `fire`: the barrels turned on by one and the belt by one round, in the 0.1 s between shots,
# so held fire runs on without a seam.
#
# ge:summary The minigun's Blender builder: the six barrels, the open gears, the chest and belt, the clip
# ge:keywords minigun rotary barrels clamps gears chest belt cartridges forge builder blender clip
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

AXIS_Z = 0.050
TEETH, SMALL = 30, 10  # the barrels' ring and the gear that drives it
CHEST = (-0.096, 0.050, -0.020)
BELT = [(-0.088, 0.034), (-0.090, 0.050), (-0.087, 0.066), (-0.078, 0.079), (-0.064, 0.086), (-0.049, 0.085),
        (-0.036, 0.077)]  # the rounds' places (x, z) from the chest up into the gun


def parts(kit):
    s = forge.Forge(kit, "bullets")
    s.block("body", -0.100, 0.150, 0.044, 0.034, 0.044, s.dark, cut=0.014, nose=0.008, tail=0.016)
    s.plate("side", -0.080, 0.000, 0.016, 0.070, 0.0345, cut=0.013)
    s.crest("crest", -0.088, 0.010, 0.0890, 0.0230, rivets=4)
    s.tail("tail", -0.1015, 0.0680, 0.0200, 0.0090)
    s.strap("strap", 0.118, 0.044, 0.034, 0.044, 0.014, width=0.024)
    kit.lathe("bearing", [(0, 0.148), (0.0440, 0.148), (0.0470, 0.152), (0.0470, 0.166), (0.0400, 0.172), (0, 0.172)],
              (0, 0, AXIS_Z), s.iron, sides=32, bevel=0.0016)
    ring_y = 0.186
    with kit.group("barrels", pivot=(0, 0.300, AXIS_Z)):
        s.gear("ring", (0, ring_y, AXIS_Z), 0.0480, TEETH, 0.0130, s.brass, bore=0.0120, deep=0.09)
        kit.cyl("axle", 0.0110, 0.390, (0, 0.372, AXIS_Z), s.dark, sides=16)
        for i in range(6):
            a = math.pi * i / 3
            x, z = 0.0268 * math.cos(a), AXIS_Z + 0.0268 * math.sin(a)
            kit.tube("barrel%d" % i, 0.0098, 0 if kit.light else 0.0056, 0.402, (x, 0.392, z), s.steel, sides=16, bevel=0.0010)
            with kit.detail():
                kit.cyl("bore%d" % i, 0.0057, 0.002, (x, 0.580, z), s.bore, sides=12, bevel=0.0)
        for i, y in enumerate((0.262, 0.400, 0.548)):
            wide = 0.0110 if i < 2 else 0.0160
            if kit.light:
                kit.cyl("clamp%d" % i, 0.0425, wide * 2, (0, y, AXIS_Z), s.iron, sides=16, bevel=0.0)
            else:
                s.gear("clamp%d" % i, (0, y, AXIS_Z), 0.0440, 6, wide * 2, s.iron, deep=0.10, bevel=0.0020)
            with kit.detail():
                for k in range(6):
                    a = math.pi * (k + 0.5) / 3
                    kit.lathe("clamp_bolt%d_%d" % (i, k), [(0, 0), (0.0050, 0), (0.0040, 0.0030), (0, 0.0042)],
                              (0.0310 * math.cos(a), y - wide - 0.0040, AXIS_Z + 0.0310 * math.sin(a)), s.brass, sides=8,
                              bevel=0.0)
    # The gear that drives them, up on the left where the eye finds it, on a stub of the body.
    lean = math.radians(128)
    reach = 0.0480 * 0.955 + 0.0160 * 0.90
    small = (reach * math.cos(lean), AXIS_Z + reach * math.sin(lean))
    kit.cyl("motor", 0.0190, 0.090, (small[0], 0.128, small[1]), s.iron, sides=24, bevel=0.0024)
    kit.cyl("motor_cap", 0.0150, 0.012, (small[0], 0.080, small[1]), s.brass, sides=24, bevel=0.0024)
    with kit.group("driver", pivot=(small[0], ring_y, small[1])):
        s.gear("driver", (small[0], ring_y, small[1]), 0.0170, SMALL, 0.0130, s.brass, deep=0.22,
               start=math.pi / 2 - lean + math.pi / SMALL)
        kit.cyl("driver_nut", 0.0065, 0.008, (small[0], ring_y + 0.010, small[1]), s.steel, sides=6, bevel=0.0010)
    # The chest and its belt.
    with kit.group("chest", pivot=CHEST):
        x, y, z = CHEST
        s.block("chest", y - 0.056, y + 0.056, z, 0.0330, 0.0440, s.dark, cut=0.007, cx=x, bevel=0.0024)
        s.plate("chest_side", y - 0.044, y + 0.044, z - 0.032, z + 0.028, x - 0.0335, cut=0.010, both=False)
        for i, dy in enumerate((-0.050, 0.050)):
            s.block("chest_strap%d" % i, y + dy - 0.006, y + dy + 0.006, z, 0.0360, 0.0470, s.iron, cut=0.008, cx=x,
                    bevel=0.0016)
        for i, (bx, bz) in enumerate(BELT[:2]):
            s.cartridge("chest_round%d" % i, (bx, y - 0.032, bz), 0.0068, 0.064, sides=12, axis="Y")
    with kit.group("belt"):
        for i, (bx, bz) in enumerate(BELT[1:]):
            s.cartridge("belt_round%d" % i, (bx, CHEST[1] - 0.032, bz), 0.0068, 0.064, sides=12, axis="Y")
            with kit.detail():
                for k, dy in enumerate((-0.014, 0.010)):
                    kit.tube("belt_link%d_%d" % (i, k), 0.0082, 0.0060, 0.0075, (bx, CHEST[1] + dy, bz), s.leather,
                             sides=12, bevel=0.0)
    s.block("feed", 0.012, 0.090, 0.070, 0.0120, 0.0160, s.iron, cut=0.005, cx=-0.0340, bevel=0.0022)
    s.grip(-0.004)
    # The fore grip on a keel out under the barrels' root.
    s.block("keel", 0.090, 0.262, -0.014, 0.0130, 0.0100, s.iron, cut=0.004, nose=0.004, bevel=0.0022)
    s.foregrip(0.236, -0.018, length=0.100)
    s.stock(-0.090, 0.040, length=0.130)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.074), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    rest = (0, 0.236, -0.078)
    kit.anchor("support", rest)
    kit.hand("l", holds="support", centre=rest, axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019,
             index_curl=1.0)
    still = ((0, 0, 0), (0, 0, 0))
    step = math.pi / 3
    kit.clip("fire", {
        "barrels": [(0.0, *still), (0.1, (0, 0, 0), (0, step, 0))],
        "driver": [(0.0, *still), (0.1, (0, 0, 0), (0, -step * TEETH / SMALL, 0))],
        "belt": [(0.0, *still), (0.1, (0.0135, 0, 0.004), (0, 0, 0))],
        "body": [(0.0, *still), (0.0334, (0.0006, -0.0030, 0.0012), (0.005, 0, 0)),
                 (0.0667, (-0.0006, -0.0010, -0.0004), (-0.001, 0, 0)), (0.1, *still)],
    }, ease="linear")
    # The empty chest unhooked, a full one hung in its place.
    forge.Forge(kit, "bullets").reload(rest, [
        {"part": "chest", "takes": True, "at": (CHEST[0] - 0.010, CHEST[1] + 0.010, CHEST[2] - 0.056),
         "way": (-0.070, 0.0, -0.050), "turn": (1.0, 0.0, 0.0)}],
        tilt=((0.04, -0.01, 0.03), (0.10, 0.18, -0.04)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "minigun")
    kit.stance = 32.0
    parts(kit)
    hold(kit)
    kit.finish("minigun", out, turn=Matrix.Rotation(0.06, 4, "Z"))
