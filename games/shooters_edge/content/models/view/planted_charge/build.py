# The planted charge's builder (held weapon 18), in the forge style (../../STYLE.md): three pipes of
# powder on a STAKE with a clock ticking on their front (../../rounds.py), held by the stake and driven
# into the ground or thrown to stand where it lands. Its outline: a signpost.
#
# THE CLIP `fire`: the key is wound by the throw, the arm goes over and down, the next comes up.
#
# ge:summary The planted charge's Blender builder: the clocked pipes on their stake, the throw
# ge:keywords planted-charge stake clockwork pipes powder throw hand forge builder blender clip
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

HOLD = Matrix.Rotation(-0.16, 4, "Z") @ Matrix.Rotation(0.14, 4, "Y") @ Matrix.Rotation(-0.10, 4, "X")
GRIP = (0, 0.012, -0.050)  # where on the stake the hand is


def parts(kit):
    s = rounds.smith(kit, "charges")
    with kit.group("charge", pivot=(0, 0, 0.06)):
        rounds.charge(s, (0, 0, 0))


def hold(kit):
    kit.hand("r", centre=GRIP, axis=(0, 0.06, 1), knuckles=(1, 0.35, 0), grip_r=0.0165, pole=(1.0, -0.3, -1.0))
    kit.groups["body"]["pivot"] = "shoulder_r"
    kit.groups["body"]["parent"] = "torso"
    zero = (0, 0, 0)
    gone, down = 0.02, ((0, -0.05, -0.12), (-0.75, 0, 0))
    kit.clip("fire", {
        "body": [(0.00, (0, -0.02, 0.03), (0.18, 0, 0)), (0.11, (0.00, 0.10, 0.01), (-0.24, 0, 0.10)),
                 (0.20, (0.00, 0.08, -0.05), (-0.46, 0, 0.12)), (0.42, *down), (0.58, *down),
                 (0.90, zero, zero), (0.98, zero, zero)],
        "torso": [(0.00, zero, (0.02, 0, -0.06)), (0.13, (0, 0.03, -0.01), (-0.05, 0, 0.12)),
                  (0.44, (0, 0.01, 0), (-0.02, 0, 0.04)), (0.98, zero, zero)],
        "charge": [(0.00, zero, zero, 1.0), (0.05, zero, zero, 1.0), (0.066, zero, zero, gone),
                   (0.48, zero, zero, gone), (0.50, zero, zero, 1.0), (0.98, zero, zero, 1.0)],
    })


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "planted_charge")
    parts(kit)
    hold(kit)
    kit.finish("planted_charge", out, turn=HOLD)
