# The twelve weapons the mission packs and Wolfenstein brought, as they lie on the floor and are
# carried by others, and the boxes of what they fire: weapons 17 to 28, a node each in one file under
# one picture, as ../arms has the eight before them. The chest itself is ../items'.
#
# ge:summary The builder of the floor's twelve pack weapons and nine kinds of ammunition boxes
# ge:keywords item pickup floor-weapon ammo-box armory mines charges heavy rifle fuel moon-clip
# ge:keywords stripper-clip tank brands clusters forge builder blender light-build
# ge:skill original-assets held-weapons
import importlib.util
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "view"), os.path.join(HERE, "..")]

import ge_asset  # noqa: E402
import rounds  # noqa: E402
import weapon_kit as wk  # noqa: E402

spec = importlib.util.spec_from_file_location("items_build", os.path.join(HERE, "..", "items", "build.py"))
items = importlib.util.module_from_spec(spec)
spec.loader.exec_module(items)

WEAPONS = ("mine_launcher", "planted_charge", "ricochet_gun", "pulse_cannon", "heavy_pistol", "submachine_gun",
           "silent_gun", "automatic_rifle", "scoped_rifle", "night_rifle", "flamethrower", "iron_grenade")


def start(s, large):
    half, h = items.LARGE if large else items.SMALL
    items.case(s, half, h)
    return h


def mines(s, large):
    """Mines lying flat, one half over the next like plates on a table."""
    h = start(s, large)
    for b, (cx, cy) in enumerate(items.pairs(large, 0.225)):
        rounds.mine(s, "mine%d" % b, (cx, cy, h - 0.012 + 0.012 * (b % 3)), 0.092, sides=14)


def charges(s, large):
    """Three pipes to a bundle, corded, a clockwork key standing on each."""
    h = start(s, large)
    k = s.kit
    for b, (cx, cy) in enumerate(items.pairs(large, 0.222)):
        for i in range(3):
            a = 0.5 + b * 0.8 + i * 2 * math.pi / 3
            x, y = cx + 0.040 * math.cos(a), cy + 0.040 * math.sin(a)
            k.lathe("pipe%d_%d" % (b, i), [(0.032, h - 0.050), (0.032, h + 0.122)], (x, y, 0), s.fresh, axis="Z",
                    sides=9, bevel=0.0)
            k.lathe("cap%d_%d" % (b, i), [(0.0375, h + 0.108), (0.0355, h + 0.152), (0, h + 0.154)], (x, y, 0), s.iron,
                    axis="Z", sides=9, bevel=0.0)
        k.lathe("cord%d" % b, [(0.066, h + 0.052), (0.078, h + 0.056), (0.078, h + 0.074), (0.066, h + 0.078)],
                (cx, cy, 0), s.cord, axis="Z", sides=11, bevel=0.0)
        k.cyl("stem%d" % b, 0.0100, 0.090, (cx, cy, h + 0.165), s.brass, axis="Z", sides=6, bevel=0.0)
        for sx in (-1, 1):
            k.tube("key%d_%d" % (b, sx), 0.026, 0.013, 0.012, (cx + sx * 0.025, cy, h + 0.222), s.steel, axis="Y",
                   sides=10, bevel=0.0)


def heavy(s, large):
    """Six rounds to a wheel, as they go into the drum all at once."""
    h = start(s, large)
    for b, (cx, cy) in enumerate(items.pairs(large, 0.222)):
        z = h + 0.012 + 0.010 * (b % 2)
        s.kit.lathe("wheel%d" % b, [(0.086, 0.0), (0.082, 0.026), (0, 0.026)],
                    (cx, cy, z), s.iron, axis="Z", sides=10, bevel=0.0)
        s.kit.lathe("knob%d" % b, [(0.016, 0.024), (0.016, 0.076), (0.026, 0.080), (0.022, 0.104), (0, 0.104)],
                    (cx, cy, z), s.brass, axis="Z", sides=10, bevel=0.0)
        for i in range(6):
            a = 0.3 * b + i * math.pi / 3
            at = (cx + 0.056 * math.cos(a), cy + 0.056 * math.sin(a), z)
            s.kit.lathe("case%d_%d" % (b, i), [(0.024, 0.026), (0.024, 0.104)], at, s.brass, axis="Z",
                        sides=6, bevel=0.0)
            s.kit.lathe("bullet%d_%d" % (b, i), [(0.021, 0.103), (0.015, 0.130), (0, 0.146)], at, s.fresh, axis="Z",
                        sides=6, bevel=0.0)


def rifle(s, large):
    """Five long rounds to a strip, the strips stood in rows like fences."""
    h = start(s, large)
    rows = 4 if large else 3
    for r in range(rows):
        y = (r - (rows - 1) / 2) * (0.118 if large else 0.104)
        n = 5 if not large or r in (0, rows - 1) else 7
        lean = 0.10 * (-1) ** r
        s.kit.box("strip%d" % r, (n * 0.054 + 0.020, 0.030, 0.034), (0, y, h + 0.030), s.brass, bevel=0.0)
        for i in range(n):
            x = (i - (n - 1) / 2) * 0.054
            s.cartridge("round%d_%d" % (r, i), (x, y, h - 0.030), 0.0245, 0.290, sides=8, rot=(math.pi / 2 + lean, 0, 0))


def fuel(s, large):
    """Flasks of fuel, their domes up, a brass wheel on each neck."""
    h = start(s, large)
    k = s.kit
    for b, (cx, cy) in enumerate(items.pairs(large, 0.226)):
        up = 0.030 * (b % 2)
        r = 0.078
        dome = [(r * math.cos(a), h + 0.086 + up + r * 0.62 * math.sin(a)) for a in
                [0.5 * math.pi * i / 5 for i in range(5)]]
        k.lathe("flask%d" % b, [(r, h - 0.040)] + dome + [(0, h + 0.086 + up + r * 0.62)], (cx, cy, 0), s.fresh,
                axis="Z", sides=16, bevel=0.0)
        k.lathe("hoop%d" % b, [(r * 0.98, h + 0.050 + up), (r * 1.06, h + 0.054 + up), (r * 1.06, h + 0.072 + up),
                               (r * 0.98, h + 0.076 + up)], (cx, cy, 0), s.iron, axis="Z", sides=16, bevel=0.0)
        k.cyl("neck%d" % b, 0.020, 0.062, (cx, cy, h + 0.150 + up), s.brass, axis="Z", sides=10, bevel=0.0)
        k.tube("valve%d" % b, 0.044, 0.028, 0.014, (cx, cy, h + 0.182 + up), s.iron, axis="Z", sides=12, bevel=0.0)
        k.box("spoke%d" % b, (0.070, 0.012, 0.010), (cx, cy, h + 0.182 + up), s.iron, bevel=0.0, rot=(0, 0, 0.6 * b))


def pulses(s, large):
    """Capsules stood in their cups: a glass ball that burns, held between two brass horns."""
    h = start(s, large)
    k = s.kit
    glass = s.jarred((0.050, 0.010, 0.045), (1.0, 0.36, 0.86), 15.0)  # as the cannon's own
    for b, (cx, cy) in enumerate(items.pairs(large, 0.226)):
        z = h + 0.092 + 0.020 * (b % 2)
        r = 0.062
        k.lathe("cup%d" % b, [(0.074, h - 0.020), (0.066, h + 0.026), (0.040, h + 0.044), (0, h + 0.044)], (cx, cy, 0),
                s.brass, axis="Z", sides=12, bevel=0.0)
        k.lathe("ball%d" % b, [(r * math.sin(math.pi * i / 6) if 0 < i < 6 else 0.0, z - r * math.cos(math.pi * i / 6))
                               for i in range(7)], (cx, cy, 0), glass, axis="Z", sides=10, bevel=0.0)
        k.lathe("cap%d" % b, [(0.046, z + 0.034), (0.052, z + 0.056), (0.022, z + 0.074), (0, z + 0.080)], (cx, cy, 0),
                s.iron, axis="Z", sides=12, bevel=0.0)
        a = 0.4 + 0.9 * b
        for sx in (-1, 1):
            dx, dy = sx * math.cos(a), sx * math.sin(a)
            k.cable("horn%d_%d" % (b, sx), [(cx + dx * 0.060, cy + dy * 0.060, h + 0.020), (cx + dx * 0.082, cy + dy * 0.082, z),
                                            (cx + dx * 0.040, cy + dy * 0.040, z + 0.056)], 0.010, s.brass, sides=5)


def belts(s, large):
    """Belts of cartridges wound over a wooden roller set in the chest."""
    h = start(s, large)
    rows, n, reach, wide = (2, 9, 0.150, 0.230) if large else (2, 10, 0.138, 0.172)
    s.kit.lathe("roller", [(0, 0), (reach - 0.026, 0), (reach - 0.026, rows * wide + 0.010), (0, rows * wide + 0.010)],
                (0, -rows * wide / 2 - 0.005, h + 0.010), s.timber("Y"), axis="Y", sides=16, bevel=0.0)
    s.kit.lathe("axle", [(0.026, -0.024), (0.026, rows * wide + 0.034)], (0, -rows * wide / 2 - 0.005, h + 0.050), s.steel,
                axis="Y", sides=8, bevel=0.0)
    for r in range(rows):
        y = (r - 0.5 * (rows - 1)) * wide
        for i in range(n):
            a = math.pi * (0.03 + 0.94 * i / (n - 1))
            x, z = -reach * math.cos(a), h + 0.010 + reach * math.sin(a)
            long = 0.205 if large else 0.158
            s.cartridge("round%d_%d" % (r, i), (x, y - long / 2, z), 0.0230, long, axis="Y", sides=6)
            s.kit.box("link%d_%d" % (r, i), (0.046, 0.022, 0.048), (x, y - long * 0.22, z), s.iron, bevel=0.0,
                      rot=(0, 0.5 * math.pi - a, 0))


def brands(s, large):
    """Nails to burn with: short spikes stood points up in iron cups, dipped in red lead."""
    h = start(s, large)
    k = s.kit
    for b, (cx, cy) in enumerate(items.pairs(large, 0.222)):
        k.lathe("cup%d" % b, [(0.078, h - 0.020), (0.086, h + 0.062), (0.074, h + 0.062), (0.066, h + 0.030),
                              (0, h + 0.030)], (cx, cy, 0), s.iron, axis="Z", sides=10, bevel=0.0)
        for i in range(6):
            a = 0.4 * b + 2 * math.pi * i / 5
            q = 0.046 if i < 5 else 0.0
            at = (cx + q * math.cos(a), cy + q * math.sin(a), h + 0.026)
            tall = 0.128 + 0.016 * (i % 2) + (0.030 if i == 5 else 0)
            k.lathe("shank%d_%d" % (b, i), [(0.0165, 0), (0.0165, tall * 0.55)], at, s.steel, axis="Z", sides=6,
                    bevel=0.0)
            k.lathe("dip%d_%d" % (b, i), [(0.0205, tall * 0.50), (0.0205, tall * 0.72), (0, tall)], at, s.fresh,
                    axis="Z", sides=6, bevel=0.0)


def clusters(s, large):
    """Four slim rockets lashed to a bundle, to go at one pull."""
    h = start(s, large)
    k = s.kit
    for b, (cx, cy) in enumerate(items.pairs(large, 0.226)):
        up = 0.022 * (b % 2)
        for i in range(4):
            a = 0.3 * b + math.pi / 4 + i * math.pi / 2
            at = (cx + 0.046 * math.cos(a), cy + 0.046 * math.sin(a), h - 0.040 + up)
            k.lathe("body%d_%d" % (b, i), [(0.031, 0), (0.031, 0.150)], at, s.fresh, axis="Z", sides=8, bevel=0.0)
            k.lathe("nose%d_%d" % (b, i), [(0.034, 0.148), (0.028, 0.196), (0.012, 0.232), (0, 0.238)], at,
                    s.steel if i % 2 else s.brass, axis="Z", sides=8, bevel=0.0)
        k.lathe("lash%d" % b, [(0.072, h + 0.036 + up), (0.082, h + 0.042 + up), (0.082, h + 0.066 + up),
                               (0.072, h + 0.072 + up)], (cx, cy, 0), s.cord, axis="Z", sides=12, bevel=0.0)


BOXES = {"mines": mines, "charges": charges, "heavy": heavy, "rifle": rifle, "fuel": fuel, "pulses": pulses,
         "belts": belts, "brands": brands, "clusters": clusters}


def lay_all(kit):
    """Every model, each a stride along X from the last."""
    at = 0
    for name in WEAPONS:
        with kit.lay(name, (at * 2.0, 0, 0)):
            items.weapon(name)(kit)
        at += 1
    for name, fill in BOXES.items():
        for large in (False, True):
            with kit.lay("%s_%s" % (name, "large" if large else "small"), (at * 2.0, 0, 0)):
                s = rounds.smith(kit, name)
                fill(s, large)
                if large:
                    items.handles(s, *items.LARGE)
            at += 1


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "armory")
    lay_all(kit)
    kit.finish_set("armory", out, items.TEXTURE)
