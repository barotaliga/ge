# The rest of the arsenal as it lies on the floor and as other players carry it: the light builds of
# weapons 9 to 16 and the boxes of bullets, slugs and bombs, a node each in one file under one
# picture. The first eight and the chest itself are ../items; the frames are the same.
#
# ge:summary The builder of the floor's other eight weapons and the boxes of bullets, slugs and bombs
# ge:keywords item pickup floor-weapon ammo-box bullets slugs bombs pistol machine-gun minigun railgun
# ge:keywords plasma-rifle room-clearer hand-grenade power-saw forge builder blender light-build
# ge:skill original-assets held-weapons
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "view"), os.path.join(HERE, "..")]

import ge_asset  # noqa: E402
import forge  # noqa: E402
import weapon_kit as wk  # noqa: E402

spec = importlib.util.spec_from_file_location("items_build", os.path.join(HERE, "..", "items", "build.py"))
items = importlib.util.module_from_spec(spec)
spec.loader.exec_module(items)

WEAPONS = ("pistol", "machine_gun", "minigun", "plasma_rifle", "railgun", "room_clearer", "hand_grenade",
           "power_saw", "grapple")


def start(s, large):
    half, h = items.LARGE if large else items.SMALL
    items.case(s, half, h)
    return h


def bullets(s, large):
    """Cartridges stood in rows, close as teeth."""
    h = start(s, large)
    n = 5 if large else 3
    step = 0.090 if large else 0.098
    for i in range(n):
        for j in range(n):
            if large and i in (0, n - 1) and j in (0, n - 1):
                continue  # the chest's corners are cut
            s.cartridge("round%d_%d" % (i, j), ((i - (n - 1) / 2) * step, (j - (n - 1) / 2) * step, h - 0.020),
                        0.036, 0.205, sides=8)


def slugs(s, large):
    """Long darts, few and far apart."""
    h = start(s, large)
    for b, (cx, cy) in enumerate(items.pairs(large, 0.210)):
        s.slug("slug%d" % b, (cx, cy, h - 0.040), 0.052, 0.330, sides=12)


def bombs(s, large):
    """Pipe bombs stood on their fuses, their painted caps up."""
    h = start(s, large)
    for b, (cx, cy) in enumerate(items.pairs(large, 0.220)):
        s.bomb("bomb%d" % b, (cx, cy, h - 0.080), 0.070, 0.270, axis="Z", sides=14)


BOXES = {"bullets": bullets, "slugs": slugs, "bombs": bombs}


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
                s = forge.Forge(kit, name)
                fill(s, large)
                if large:
                    items.handles(s, *items.LARGE)
            at += 1


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "arms")
    lay_all(kit)
    kit.finish_set("arms", out, items.TEXTURE)
