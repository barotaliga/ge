# The power saw's builder (held weapon 16), in the forge style (../../STYLE.md): a toothed iron disc
# as big as a plate at the end of a short arm, half under a riveted guard, turned by open brass gears.
# Held by a grip and a wound handle standing out of its left cheek, low, so that nothing is between
# the eye and the disc, which is leaned over to show its face. Its outline: a wheel.
#
# THE CLIP `fire`: the disc turned on by a fifth, as many of its teeth and holes as leave it looking
# as it did, in the 0.1 s between cuts, so held fire runs on without a seam.
#
# ge:summary The power saw's Blender builder: the toothed disc, the guard, the open gears, the clip
# ge:keywords power-saw saw disc teeth guard gears side-handle forge builder blender clip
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

HUB = (0.345, 0.046)  # the disc's middle: how far along, how high
RADIUS, TEETH = 0.112, 30
PINION = (0.205, 0.046)
SIDE = (0.098, 0.030)  # the side handle: how far along, how high
LEAN = 0.42  # rad the top is leaned to the right, the disc's left face up to the eye


def arc(r, a0, a1, steps):
    """Points round the hub from `a0` to `a1` degrees (0: ahead, 90: up)."""
    return [(HUB[0] + r * math.cos(math.radians(a0 + (a1 - a0) * i / steps)),
             HUB[1] + r * math.sin(math.radians(a0 + (a1 - a0) * i / steps))) for i in range(steps + 1)]


def disc(kit, s, ground):
    """The disc: raked teeth round it, five holes through it, a brass boss."""
    rim = []
    for i in range(TEETH):
        a = 2 * math.pi * i / TEETH
        for t, r in ((0.0, 0.100), (0.62, RADIUS), (0.80, RADIUS * 0.985)):
            b = a - t * 2 * math.pi / TEETH
            rim.append((HUB[0] + r * math.cos(b), HUB[1] + r * math.sin(b)))
    rim.reverse()
    kit.prism("disc", rim, 0.0046, ground, bevel=0.0)
    kit.tube("disc_ring", 0.0830, 0.0560, 0.0064, (0, *HUB), s.dark, axis="X", sides=40, bevel=0.0010)
    for i in range(5):
        a = 2 * math.pi * i / 5
        kit.cyl("disc_hole%d" % i, 0.0095, 0.0070, (0, HUB[0] + 0.0695 * math.cos(a), HUB[1] + 0.0695 * math.sin(a)),
                s.bore, axis="X", sides=14, bevel=0.0)
        with kit.detail():
            kit.cyl("disc_bolt%d" % i, 0.0050, 0.0140, (0, HUB[0] + 0.036 * math.cos(a), HUB[1] + 0.036 * math.sin(a)),
                    s.steel, axis="X", sides=6, bevel=0.0008)


def parts(kit):
    s = forge.Forge(kit)
    ground = wk.surface("ground_steel", (0.44, 0.425, 0.40), mottle=0.24, mottle_scale=50, wear=(0.66, 0.64, 0.60),
                        wear_amount=0.60, wear_width=0.0018, chip_scale=140, cavity=0.40, rough=0.28,
                        metal=1.0, bare=(0.15, 1.0), scratch=0.9, rust=(forge.RUST, 0.30), grime=0.30)
    s.block("body", -0.090, 0.170, 0.040, 0.030, 0.038, s.dark, cut=0.013, nose=0.010, tail=0.016)
    s.plate("side", -0.070, 0.062, 0.014, 0.062, 0.0305, cut=0.012, mat=s.timber("Y"))
    s.slits("vent", 0.084, 0.015, 3, 0.040, 0.0300, height=0.034, width=0.007)
    s.crest("crest", -0.078, 0.060, 0.0795, 0.0190, rivets=4)
    s.tail("tail", -0.0915, 0.0600, 0.0180, 0.0085)
    # The arm: a cheek of iron on each side out to the hub.
    for sx in (-1, 1):
        kit.prism("arm%d" % sx, [(0.120, 0.022), (0.230, 0.026), (0.352, 0.034), (0.360, 0.046), (0.352, 0.058),
                                 (0.230, 0.066), (0.120, 0.070)], 0.0062, s.iron, x=sx * 0.0205, bevel=0.0018)
        kit.cyl("hub%d" % sx, 0.0165, 0.0090, (sx * 0.0260, *HUB), s.brass, axis="X", sides=24, bevel=0.0020)
        kit.cyl("hub_nut%d" % sx, 0.0085, 0.0080, (sx * 0.0325, *HUB), s.steel, axis="X", sides=6, bevel=0.0012)
        s.rivet("arm_r%d" % sx, (sx * 0.0236, 0.262, 0.046), "X" if sx > 0 else "-X", r=0.0058)
    with kit.group("blade", pivot=(0, *HUB)):
        disc(kit, s, ground)
        s.gear("wheel", (-0.0105, *HUB), 0.0480, 20, 0.0075, s.brass, axis="X", bore=0.012)
    with kit.group("pinion", pivot=(0, *PINION)):
        # Its pitch meets the wheel's half way between the two hubs' gears.
        s.gear("idler", (-0.0105, HUB[0] - 0.0805, HUB[1]), 0.0365, 15, 0.0075, s.brass, axis="X", bore=0.006,
               start=math.pi / 15)
    kit.groups.get("pinion", {})["pivot"] = (0, HUB[0] - 0.0805, HUB[1])
    # The guard: an iron hood over the back and top of the disc, riveted to the arms by two stays.
    n = 9 if kit.light else 18
    outer, inner = arc(RADIUS + 0.018, 52, 206, n), arc(RADIUS + 0.008, 206, 52, n)
    kit.prism("hood", outer + inner, 0.0340, s.iron, bevel=0.0016)
    for sx in (-1, 1):
        lip_out, lip_in = arc(RADIUS + 0.0180, 52, 206, n), arc(RADIUS - 0.014, 206, 52, n)
        kit.prism("hood_lip%d" % sx, lip_out + lip_in, 0.0040, s.dark, x=sx * 0.0170, bevel=0.0010)
        for i in range(7):
            y, z = arc(RADIUS + 0.002, 62, 196, 6)[i]
            s.rivet("hood_r%d_%d" % (sx, i), (sx * 0.0190, y, z), "X" if sx > 0 else "-X")
        a, b = arc(RADIUS - 0.006, 128, 128, 1)[0], (HUB[0] - 0.012, HUB[1] + 0.012)
        kit.cable("stay%d" % sx, [(sx * 0.0190, *a), (sx * 0.0225, *b)], 0.0045, s.steel, sides=8)
    # The side handle: a brass collar on the left cheek, a leather-wound bar, an iron cap.
    y, z = SIDE
    kit.cyl("side_collar", 0.0190, 0.0120, (-0.0350, y, z), s.brass, axis="X", sides=24, bevel=0.0020)
    kit.cyl("side_neck", 0.0105, 0.0200, (-0.0480, y, z), s.iron, axis="X", sides=20, bevel=0.0012)
    rings = [(-0.150 + i * 0.0119, y, z, 0.0150 + 0.0008 * math.sin(i * 1.7), 0.0150 + 0.0008 * math.sin(i * 1.7))
             for i in ((0, 8) if kit.light else range(9))]
    # Built lying along Y, then turned to run across.
    kit.loft("side_handle", [(x, -cy, cz, rx, rz) for x, cy, cz, rx, rz in rings], s.wound, sides=18,
             rot=(0, 0, -math.pi / 2))
    kit.cyl("side_cap", 0.0180, 0.0100, (-0.1550, y, z), s.iron, axis="X", sides=24, bevel=0.0024)
    kit.cyl("side_nut", 0.0075, 0.0060, (-0.1625, y, z), s.steel, axis="X", sides=6, bevel=0.0010)
    s.grip(0.000)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.069), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    kit.hand("l", centre=(-0.103, *SIDE), axis=(1, 0, 0), knuckles=(0, 0.6, 1), grip_r=0.0155)
    step = 2 * math.pi / 5
    still = ((0, 0, 0), (0, 0, 0))
    kit.clip("fire", {
        "blade": [(0.0, *still), (0.1, (0, 0, 0), (-step, 0, 0))],
        "pinion": [(0.0, *still), (0.1, (0, 0, 0), (step * 20 / 15, 0, 0))],
        "body": [(0.0, *still), (0.0334, (0.0008, -0.0018, 0.0010), (0.003, 0, 0)),
                 (0.0667, (-0.0008, 0.0, -0.0006), (-0.002, 0, 0)), (0.1, *still)],
    }, ease="linear")


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "power_saw")
    kit.stance = 20.0
    parts(kit)
    hold(kit)
    kit.finish("power_saw", out, turn=Matrix.Rotation(0.10, 4, "Z") @ Matrix.Rotation(LEAN, 4, "Y"))
