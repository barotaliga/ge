# What the mission packs' and Wolfenstein's weapons throw, a node each in one file under one picture,
# as ../shots has the others: the mine, the charge and the iron grenade, all three ../rounds.py's own,
# the same that lie in the launcher, stand in the hand and fill the boxes. The nose is +Y; the origin
# the middle of its body. A game unit is 1/56 m here.
#
# - The mine flies flat and holds on with its foot: +Z is its lid, -Z what it clings to.
# - The charge stands along +Z on its stake; its pipes' middle is the origin.
#
# ge:summary The builder of what the pack weapons throw: our mine, planted charge and iron grenade
# ge:keywords missile projectile shot_mine shot_charge shot_iron clinging stake ball forge builder
# ge:keywords blender in-flight
# ge:skill original-assets held-weapons
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "view"), os.path.join(HERE, "..")]

import ge_asset  # noqa: E402
import rounds  # noqa: E402
import weapon_kit as wk  # noqa: E402

TEXTURE = (1024, 1024)
SHOTS = (("shot_mine", "mines", lambda s: rounds.mine(s, "mine", (0, 0, -0.030), 0.090, claws=1.0, sides=16)),
         ("shot_charge", "charges", lambda s: rounds.charge(s, (0, 0, -0.080), sides=12)),
         ("shot_iron", "bombs", lambda s: rounds.iron(s, (0, 0, 0), 0.064, pulled=True, sides=14)))


def lay_all(kit):
    """Every round, each a stride along X from the last: small, so nothing of them is left out."""
    for i, (name, ammo, make) in enumerate(SHOTS):
        with kit.lay(name, (i * 0.5, 0, 0)):
            kit.light = False
            shift, kit.shift = kit.shift, (0, 0, 0)
            s = rounds.smith(kit, ammo)
            kit.uneven = 0.0006
            first = len(kit.parts)
            make(s)
            for part in kit.parts[first:]:
                part.data.transform(wk.Matrix.Translation(shift))
            kit.light, kit.shift = True, shift


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "thrown")
    lay_all(kit)
    kit.finish_set("thrown", out, TEXTURE)
