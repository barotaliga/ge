# The silent gun's builder (held weapon 23), in the forge style (../../STYLE.md): a thin bare tube of a
# gun that is mostly SILENCER, a long fat roll of felt and leather corded round the barrel, and an axe's
# haft for a shoulder stock, its end in a felt boot. Its outline: a bolster on a haft.
#
# THE CLIP `fire`: the bolt runs in its slot and the roll shivers, in the 0.1 s between shots.
#
# ge:summary The silent gun's Blender builder: the corded silencer, the slotted tube, the haft
# ge:keywords silent-gun silencer felt cord haft-stock felt-boot tube bolt magazine forge builder blender clip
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
ROLL = (0.176, 0.436, 0.0335)  # the silencer: from, to, its radius
MAG_Y = 0.104


def parts(kit):
    s = rounds.smith(kit, "bullets")
    # The receiver: a plain tube, a slot down its right for the bolt.
    kit.tube("tube", 0.0250, 0.0190, 0.276, (0, 0.040, BORE_Z), s.dark, sides=32, bevel=0.0014)
    kit.lathe("back_cap", [(0, -0.014), (0.0170, -0.014), (0.0265, -0.006), (0.0265, 0.012), (0, 0.012)],
              (0, -0.100, BORE_Z), s.iron, sides=28, bevel=0.0010)
    for i, y in enumerate((-0.054, 0.150)):
        kit.tube("tube_ring%d" % i, 0.0290, 0.0245, 0.0150, (0, y, BORE_Z), s.iron if i else s.paint, sides=32, bevel=0.0018)
    kit.box("slot", (0.0016, 0.112, 0.0085), (0.0247, 0.014, BORE_Z + 0.004), s.bore, bevel=0.0)
    s.block("under", -0.070, 0.066, 0.0125, 0.0165, 0.0130, s.iron, cut=0.005, nose=0.006, tail=0.006, bevel=0.002)
    s.block("sight", -0.076, -0.062, BORE_Z + 0.0320, 0.0095, 0.0075, s.steel, cut=0.002, bevel=0.0012)
    kit.box("sight_notch", (0.0050, 0.0150, 0.0060), (0, -0.069, BORE_Z + 0.0375), s.bore, bevel=0.0)
    with kit.group("bolt", pivot=(0.026, 0.040, BORE_Z)):
        kit.cyl("bolt_bar", 0.0055, 0.028, (0.0350, 0.048, BORE_Z + 0.004), s.steel, axis="X", sides=14)
        kit.cyl("bolt_knob", 0.0085, 0.013, (0.0530, 0.048, BORE_Z + 0.004), s.brass, axis="X", sides=18, bevel=0.002)
    # The magazine, straight down before the guard: a well in paint, a long iron box.
    s.block("well", MAG_Y - 0.026, MAG_Y + 0.026, 0.0110, 0.0200, 0.0200, s.paint, cut=0.007, bevel=0.0024)
    for sx in (-1, 1):
        for dy in (-0.016, 0.016):
            s.rivet("well_r%d_%d" % (sx, dy > 0), (sx * 0.0200, MAG_Y + dy, 0.0115), "X" if sx > 0 else "-X", r=0.0040)
    with kit.group("magazine", pivot=(0, MAG_Y, 0.0)):
        s.block("mag", MAG_Y - 0.0185, MAG_Y + 0.0185, -0.066, 0.0125, 0.0640, s.dark, cut=0.003, bevel=0.0016)
        for i in range(3):
            kit.box("mag_rib%d" % i, (0.0270, 0.0300, 0.0052), (0, MAG_Y, -0.040 - 0.027 * i), s.iron, bevel=0.0012)
        s.block("mag_foot", MAG_Y - 0.0220, MAG_Y + 0.0230, -0.1330, 0.0150, 0.0055, s.brass, cut=0.003, bevel=0.0016)
        with kit.detail():
            s.cartridge("mag_round", (0, MAG_Y - 0.016, 0.0020), 0.0060, 0.032, axis="Y")
    # The silencer: a barrel as thick as an arm in quilted felt, corded five times, an iron cap each end.
    a, b, r = ROLL
    n = 14 if kit.light else 40
    felt = []
    for i in range(n + 1):
        t = i / n
        puff = abs(math.sin(math.pi * 6 * t)) ** 0.6
        felt.append((r * (0.90 + 0.10 * puff), a + t * (b - a)))
    kit.lathe("felt", [(0, a)] + felt + [(0, b)], (0, 0, BORE_Z), s.wound, sides=32, bevel=0.0)
    for i in range(1, 6):
        y = a + (b - a) * i / 6
        for j in ((0,) if kit.light else (-1, 1)):
            kit.tube("cord%d_%d" % (i, j), r * 0.975, r * 0.86, 0.0060, (0, y + j * 0.0029, BORE_Z), s.cord, sides=28,
                     bevel=0.0010)
    for i, (y, cap) in enumerate(((a - 0.004, 0.0165), (b + 0.004, 0.0165))):
        kit.tube("cap%d" % i, r + 0.0022, 0.0120, cap, (0, y, BORE_Z), s.iron, sides=32, bevel=0.0024)
        for j in range(6):
            q = 2 * math.pi * j / 6
            s.stud("cap_r%d_%d" % (i, j), ((r + 0.0020) * math.sin(q), y, BORE_Z + (r + 0.0020) * math.cos(q)), 0.0036)
    kit.tube("lip", 0.0200, 0.0100, 0.0100, (0, b + 0.0160, BORE_Z), s.steel, sides=28, bevel=0.0018)
    kit.cyl("mouth", 0.0102, 0.002, (0, b + 0.0140, BORE_Z), s.bore, sides=20, bevel=0.0)
    if not kit.light:  # a loose end of cord hanging from the third binding
        y = a + (b - a) * 3 / 6
        kit.cable("cord_end", [(-r * 0.90, y, BORE_Z - 0.010), (-r * 1.02, y + 0.004, BORE_Z - 0.030),
                               (-r * 0.98, y - 0.004, BORE_Z - 0.052)], 0.0030, s.cord, sides=6)
    # The stock: an axe's ash haft, bowed as they are, its end shod in a felt boot tied on with cord, so
    # it is set down as quietly as it shoots.
    ash = s.timber("Y")
    kit.loft("haft", [(-0.262, 0, BORE_Z - 0.066, 0.0150, 0.0330), (-0.246, 0, BORE_Z - 0.060, 0.0145, 0.0270),
                      (-0.216, 0, BORE_Z - 0.047, 0.0128, 0.0205), (-0.176, 0, BORE_Z - 0.036, 0.0125, 0.0185),
                      (-0.140, 0, BORE_Z - 0.024, 0.0135, 0.0200), (-0.112, 0, BORE_Z - 0.010, 0.0145, 0.0215),
                      (-0.092, 0, BORE_Z - 0.004, 0.0150, 0.0220)], ash, sides=20, power=2.5)
    s.block("haft_socket", -0.112, -0.090, BORE_Z - 0.006, 0.0205, 0.0265, s.iron, cut=0.009, bevel=0.0022)
    for side in (-1, 1):
        s.rivet("haft_r%d" % side, (side * 0.0205, -0.101, BORE_Z - 0.006), "X" if side > 0 else "-X", r=0.0044)
    boot = []
    for y, sink, rx, rz in ((-0.279, -0.073, 0.0120, 0.0300), (-0.272, -0.071, 0.0190, 0.0390),
                            (-0.256, -0.064, 0.0215, 0.0400), (-0.241, -0.058, 0.0175, 0.0315),
                            (-0.231, -0.053, 0.0205, 0.0310), (-0.222, -0.049, 0.0170, 0.0265)):
        boot.append((y, 0, BORE_Z + sink, rx, rz))
    kit.loft("boot", boot, s.wound, sides=24, power=2.4, bevel=0.0)
    for j in ((0,) if kit.light else (-1, 0, 1)):
        y = -0.241 + j * 0.0052
        kit.loft("boot_cord%d" % (j + 1), [(y + d, 0, BORE_Z - 0.058 - j * 0.002, 0.0190 + g, 0.0330 + g)
                                           for d, g in ((-0.0026, -0.0010), (0, 0.0014), (0.0026, -0.0010))],
                 s.cord, sides=24, power=2.4)
    s.grip(-0.001)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    # The left hand under the roll, its palm up.
    rest = (0, 0.262, BORE_Z - 0.006)
    kit.anchor("support", rest)
    kit.hand("l", centre=rest, axis=(0, 1, 0), knuckles=(0.7, 0, -0.7), grip_r=0.0340, holds="support",
             index_curl=1.0, grip="cradle")
    still = ((0, 0, 0), (0, 0, 0))
    kit.clip("fire", {
        "body": [(0.0, *still), (0.0334, (0.0004, -0.0040, 0.0006), (0.005, 0, -0.002)), (0.1, *still)],
        "bolt": [(0.0, *still), (0.0334, (0, -0.052, 0), (0, 0, 0)), (0.0667, (0, -0.022, 0), (0, 0, 0)), (0.1, *still)],
    }, ease="linear")
    rounds.smith(kit, "bullets").reload(rest, [
        {"part": "magazine", "takes": True, "at": (-0.006, MAG_Y, -0.094), "way": (-0.010, 0.0, -0.110),
         "turn": (0.4, 0.0, 0.2)}], tilt=((0.02, 0.0, 0.03), (0.24, 0.36, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "silent_gun")
    kit.stance = 30.0
    parts(kit)
    hold(kit)
    kit.finish("silent_gun", out, turn=Matrix.Rotation(0.06, 4, "Z"))
