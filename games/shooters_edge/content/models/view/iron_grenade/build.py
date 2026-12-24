# The iron grenade's builder (held weapon 28), in the forge style (../../STYLE.md): a cast BALL in six
# staves like a small cask, two hoops round it, a brass neck with a ring and a long lever down its side
# (../../rounds.py). Its outline: a cask in the fist, where the hand grenade is a club.
#
# THE CLIP `fire`: rolled back over the shoulder, thrown, the hand down and up with the next.
#
# ge:summary The iron grenade's Blender builder: the staved ball in the fist, the throw
# ge:keywords iron-grenade fragmentation ball staves lever ring throw hand forge builder blender clip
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

HOLD = Matrix.Rotation(-0.20, 4, "Z") @ Matrix.Rotation(0.22, 4, "Y") @ Matrix.Rotation(-0.12, 4, "X")
R = 0.0400


def parts(kit):
    s = rounds.smith(kit, "bombs")
    with kit.group("grenade", pivot=(0, 0, 0)):
        rounds.iron(s, (0, 0, 0), R)


def hold(kit):
    kit.hand("r", centre=(0, 0, -0.010), axis=(0, 0.10, 1), knuckles=(1, 0.35, 0), grip_r=0.0385,
             pole=(1.0, -0.3, -1.0))
    kit.groups["body"]["pivot"] = "shoulder_r"
    kit.groups["body"]["parent"] = "torso"
    zero = (0, 0, 0)
    gone, down = 0.02, ((0, -0.05, -0.12), (-0.75, 0, 0))
    kit.clip("fire", {
        "body": [(0.00, (0, -0.02, 0.03), (0.20, 0, 0)), (0.10, (0.00, 0.09, 0.02), (-0.22, 0, 0.10)),
                 (0.18, (0.00, 0.08, -0.03), (-0.42, 0, 0.12)), (0.38, *down), (0.52, *down),
                 (0.80, zero, zero), (0.88, zero, zero)],
        "torso": [(0.00, zero, (0.02, 0, -0.06)), (0.12, (0, 0.03, -0.01), (-0.05, 0, 0.12)),
                  (0.40, (0, 0.01, 0), (-0.02, 0, 0.04)), (0.88, zero, zero)],
        "grenade": [(0.00, zero, zero, 1.0), (0.05, zero, zero, 1.0), (0.066, zero, zero, gone),
                    (0.44, zero, zero, gone), (0.46, zero, zero, 1.0), (0.88, zero, zero, 1.0)],
    })


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "iron_grenade")
    parts(kit)
    hold(kit)
    kit.finish("iron_grenade", out, turn=HOLD)
