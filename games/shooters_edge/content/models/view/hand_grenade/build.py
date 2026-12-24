# The hand grenade's builder (held weapon 15), in the forge style (../../STYLE.md): the stick grenade
# (../../grenade.py) upright in the right fist, its can by the cheek. Its outline: a hammer.
#
# THE CLIP `fire`: the arm whips over and the grenade is gone with it, then the hand comes up from
# below with the next, in the 0.9 s between throws. The game's own grenade flies from the hand.
#
# ge:summary The hand grenade's Blender builder: the fist, the throw, the next one brought up
# ge:keywords hand-grenade stick-grenade throw fist arm forge builder blender clip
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

import grenade  # noqa: E402

LIFT = math.radians(66)  # how far the haft stands up from the way it is thrown
HOLD = Matrix.Rotation(-0.10, 4, "Z") @ Matrix.Rotation(0.20, 4, "Y") @ Matrix.Rotation(LIFT, 4, "X")


def parts(kit):
    s = forge.Forge(kit, "bombs")
    with kit.group("grenade", pivot=(0, 0.06, 0)):
        grenade.body(s)


def hold(kit):
    kit.hand("r", centre=(0, 0.058, 0), axis=(0, 1, 0), knuckles=(1, 0, -0.55), grip_r=0.0145,
             pole=(1.0, -0.3, -1.0))
    kit.groups["body"]["pivot"] = "shoulder_r"
    kit.groups["body"]["parent"] = "torso"
    zero = (0, 0, 0)
    gone, down = 0.02, ((0, -0.05, -0.12), (-0.75, 0, 0))
    kit.clip("fire", {
        # About the shoulder (x right, y away, z up): whipped over and forward, dropped out of sight,
        # and up again with the next.
        "body": [(0.00, (0, -0.02, 0.02), (0.16, 0, 0)), (0.10, (0.00, 0.09, 0.02), (-0.22, 0, 0.10)),
                 (0.18, (0.00, 0.08, -0.03), (-0.42, 0, 0.12)), (0.38, *down), (0.52, *down),
                 (0.80, zero, zero), (0.88, zero, zero)],
        "torso": [(0.00, zero, (0.02, 0, -0.06)), (0.12, (0, 0.03, -0.01), (-0.05, 0, 0.12)),
                  (0.40, (0, 0.01, 0), (-0.02, 0, 0.04)), (0.88, zero, zero)],
        "grenade": [(0.00, zero, zero, 1.0), (0.05, zero, zero, 1.0), (0.066, zero, zero, gone),
                    (0.44, zero, zero, gone), (0.46, zero, zero, 1.0), (0.88, zero, zero, 1.0)],
    })


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "hand_grenade")
    parts(kit)
    hold(kit)
    kit.finish("hand_grenade", out, turn=HOLD)
