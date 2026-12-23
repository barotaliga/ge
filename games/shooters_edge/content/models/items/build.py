# What lies on the floor and what other players carry, for QuakeWorld's arsenal: the eight weapons'
# light builds and the eight boxes of ammunition, a node each in one file under one picture, in the
# forge style (../STYLE.md). A weapon's node is its own frame (../view/<name>/build.py: +Y the
# muzzle, the grip under the origin); a box stands on the ground with its middle at the origin, a
# game unit 1/40 m. The game's own code stands each where that game's item stands.
#
# A box is an eight-sided low chest of planks bound in iron, an iron strap up each
# corner and a band of its ammunition's paint round it, and what is in it standing out of its straw, so its shape says the ammunition even in grey:
# shells in rows with their heads up, nails in bundles, rockets nose up, cells upright and lit. The
# large one is half as wide again, holds more and has a rope handle on two sides.
#
# ge:summary The builder of the floor's weapons and ammunition boxes: light builds under one picture
# ge:keywords item pickup floor-weapon ammo-box ammunition crate shells nails rockets cells forge
# ge:keywords builder blender light-build carried-weapon quakeworld
# ge:skill original-assets held-weapons
import importlib.util
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "view"), os.path.join(HERE, "..")]

import ge_asset  # noqa: E402
import forge  # noqa: E402
import weapon_kit as wk  # noqa: E402

WEAPONS = ("axe", "shotgun", "double_shotgun", "nailgun", "heavy_nailgun", "grenade_launcher",
           "rocket_launcher", "lightning_gun")
TEXTURE = (2048, 2048)
SMALL, LARGE = (0.205, 0.200), (0.305, 0.230)  # a case's half width and its height, m


def weapon(name):
    """`parts` of a held weapon's builder."""
    path = os.path.join(HERE, "..", "view", name, "build.py")
    spec = importlib.util.spec_from_file_location("build_" + name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module.parts


def straw():
    """What the rounds are packed in."""
    return wk.surface("straw", (0.27, 0.180, 0.072), mottle=0.65, mottle_scale=34, streak=0.95,
                      streak_axis="X", streak_scale=110.0, cavity=0.90, rough=0.95, dents=0.0070,
                      grime=0.70)


def planks():
    """The chest's boards, their grain upright."""
    return wk.surface("chest_wood", (0.235, 0.120, 0.052), mottle=0.40, mottle_scale=14, streak=0.60,
                      streak_axis="Z", streak_scale=120.0, wear=(0.40, 0.25, 0.13), wear_amount=0.5,
                      wear_width=0.0060, cavity=0.80, rough=0.72, dents=0.0020, scratch=0.5,
                      grime=0.55)


def case(s, half, h):
    """The case, `half` wide each way and `h` high (m): everything a box has but its rounds."""
    up = (math.pi / 2, 0, 0)
    cut = half * 0.42

    def ring(z, r):
        return (z, 0, 0, r, r, max(r * 0.42, cut - (half - r) * 0.6))

    s.hull("foot", [ring(0.0, half - 0.012), ring(0.012, half), ring(0.044, half)], s.dark,
           bevel=0.004, rot=up)
    s.hull("wall", [ring(0.038, half - 0.016), ring(h - 0.030, half - 0.016)], planks(), bevel=0.0,
           rot=up)
    s.hull("rim", [ring(h - 0.040, half), ring(h - 0.010, half), ring(h, half - 0.010),
                   ring(h, half - 0.030)], s.iron, bevel=0.0, rot=up)
    s.hull("band", [ring(h * 0.60 - 0.024, half - 0.009), ring(h * 0.60 + 0.024, half - 0.009)],
           s.paint, bevel=0.0, rot=up)
    # The packing, heaped a little toward the middle.
    s.hull("straw", [ring(h - 0.012, half - 0.026), ring(h + 0.006, half - 0.040),
                     ring(h + 0.016, half * 0.55), ring(h + 0.018, half * 0.20)], straw(), bevel=0.0,
           rot=up)
    # An iron strap up each cut corner, over the rim, and the joints between the planks.
    reach = (half - cut / 2) * math.sqrt(2)
    for k in range(4):
        turn = math.pi / 4 + k * math.pi / 2
        x, y = math.cos(turn), math.sin(turn)
        s.kit.box("strap%d" % k, (0.012, cut * 0.62, h + 0.004), (x * reach, y * reach, h / 2 + 0.004),
                  s.iron, bevel=0.0, rot=(0, 0, turn))
        s.kit.box("strap_lap%d" % k, (0.040, cut * 0.62, 0.010),
                  (x * (reach - 0.014), y * (reach - 0.014), h + 0.003), s.iron, bevel=0.0,
                  rot=(0, 0, turn))
        for z in (0.030, h - 0.026):
            s.stud("strap_stud%d_%d" % (k, z > 0.1), (x * (reach + 0.006), y * (reach + 0.006), z), 0.0120)
    for i in (-0.5, 0.5):
        for side in (-1, 1):
            face, along = side * (half - 0.0162), i * half * 0.56
            tall, z = h - 0.082, h / 2 + 0.002
            s.kit.box("joint_x%d%d" % (i > 0, side), (0.003, 0.006, tall), (face, along, z), s.bore,
                      bevel=0.0)
            s.kit.box("joint_y%d%d" % (i > 0, side), (0.006, 0.003, tall), (along, face, z), s.bore,
                      bevel=0.0)
            s.stud("stud_x%d%d" % (i > 0, side), (side * (half - 0.009), i * half * 0.94, h * 0.60), 0.0125)
            s.stud("stud_y%d%d" % (i > 0, side), (i * half * 0.94, side * (half - 0.009), h * 0.60), 0.0125)


def handles(s, half, h):
    """A rope through each of two sides, hanging in a bow."""
    z = h * 0.80
    for sy in (-1, 1):
        bow = []
        for k in range(7):
            t = k / 6 * 2 - 1
            out = math.sqrt(max(0.0, 1 - t * t))
            bow.append((0.086 * t, sy * (half - 0.018 + 0.036 * min(1.0, out * 1.4)), z - 0.078 * out))
        s.kit.cable("handle%d" % sy, bow, 0.0125, s.cord, sides=12)
        for t in (-1, 1):
            s.kit.box("eye%d%d" % (sy, t), (0.040, 0.016, 0.040), (0.086 * t, sy * (half - 0.010), z), s.dark,
                      bevel=0.0)


HEADS_UP = (-math.pi / 2, 0, 0)  # a round turned over, its head's end at the top


def shells(s, large):
    half, h = LARGE if large else SMALL
    case(s, half, h)
    n = 4 if large else 3
    for i in range(n):
        for j in range(n):
            x, y = (i - (n - 1) / 2) * 0.108, (j - (n - 1) / 2) * 0.108
            if large and i in (0, 3) and j in (0, 3):
                x, y = x * 0.88, y * 0.88  # in from the cut corners
            s.shell("shell%d_%d" % (i, j), (x, y, h + 0.120), 0.043, 0.150, rot=HEADS_UP)


def pairs(large, step):
    """Where the big rounds stand: three in a small box, five in a large one."""
    if large:
        return [(0, 0)] + [(x * step, y * step) for x in (-0.66, 0.66) for y in (-0.66, 0.66)]
    return [(0.46 * step * math.cos(a), 0.46 * step * math.sin(a)) for a in (0.5, 2.594, 4.689)]


def nails(s, large):
    half, h = LARGE if large else SMALL
    case(s, half, h)
    for b, (cx, cy) in enumerate(pairs(large, 0.215)):
        for n in range(5):
            a = 2 * math.pi * n / 5 + b
            s.nail("nail%d%d" % (b, n), (cx + 0.040 * math.cos(a), cy + 0.040 * math.sin(a), h - 0.040),
                   0.0190, 0.220 + 0.012 * (n % 2))
        s.kit.lathe("strap%d" % b, [(0, h + 0.050), (0.066, h + 0.050), (0.066, h + 0.090),
                                    (0, h + 0.090)], (cx, cy, 0), s.paint, axis="Z", sides=20)


def rockets(s, large):
    half, h = LARGE if large else SMALL
    case(s, half, h)
    for b, (cx, cy) in enumerate(pairs(large, 0.220)):
        s.rocket("rocket%d" % b, (cx, cy, h - 0.060), 0.072, 0.300, axis="Z")


def cells(s, large):
    half, h = LARGE if large else SMALL
    case(s, half, h)
    for b, (cx, cy) in enumerate(pairs(large, 0.220)):
        s.cell("cell%d" % b, (cx, cy, h - 0.030), 0.080, 0.210, axis="Z")


BOXES = {"shells": shells, "nails": nails, "rockets": rockets, "cells": cells}


def lay_all(kit):
    """Every model, each a stride along X from the last."""
    at = 0
    for name in WEAPONS:
        with kit.lay(name, (at * 2.0, 0, 0)):
            weapon(name)(kit)
        at += 1
    for name, fill in BOXES.items():
        for large in (False, True):
            with kit.lay("%s_%s" % (name, "large" if large else "small"), (at * 2.0, 0, 0)):
                s = forge.Forge(kit, name)
                fill(s, large)
                if large:
                    handles(s, *LARGE)
            at += 1


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "items")
    lay_all(kit)
    kit.finish_set("items", out, TEXTURE)
