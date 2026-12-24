# The health and armour items (SPEC.md): sculpted (sculpt.py), surfaced and baked by the pick-ups' kit
# (content/kit/item_bake.py), made from nothing but them. Built by `ge asset build vitals`: one model
# holding a mesh an item, the health items under one set of pictures and the armours under another
# (colour, normal, occlusion with roughness and metal, and the ember's light).
#
# ge:summary Builds the health and armour items from their sculpt with the pick-ups' kit
# ge:keywords item pickup health armour vitals blender builder ge-asset glb
# ge:skill original-assets assets

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "../../kit")]

import item_bake  # noqa: E402
import sculpt  # noqa: E402

if __name__ == "__main__":
    item_bake.main(sculpt.ITEMS)
