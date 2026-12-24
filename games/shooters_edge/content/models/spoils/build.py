# The spoils (SPEC.md): sculpted (sculpt.py), surfaced and baked by the pick-ups' kit
# (content/kit/item_bake.py), made from nothing but them. Built by `ge asset build spoils`: one model
# holding a mesh a thing, all under one set of pictures (colour, normal, occlusion with roughness and
# metal, and what burns).
#
# ge:summary Builds the spoils from its sculpt with the pick-ups' kit
# ge:keywords item pickup mission-pack team-arena power helper trait food blender builder ge-asset glb
# ge:skill original-assets assets

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "../../kit")]

import item_bake  # noqa: E402
import sculpt  # noqa: E402

if __name__ == "__main__":
    item_bake.main(sculpt.ITEMS)
