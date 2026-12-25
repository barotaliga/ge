# The double shotgun's builder (held weapon 3), in the forge style (../../STYLE.md): TWO wide bores
# side by side in one broad flat block. Its outline: short, low and twice as wide as anything else,
# ending square.
#
# THE CLIP `fire`: the kick, then the barrels tip down on their hinge, show the two brass heads, and
# snap shut inside the 0.7 s between shots.
#
# ge:summary The double shotgun's Blender builder: two wide bores in a block, the hinge, the clip
# ge:keywords double-shotgun two-barrel side-by-side hinge break-open forge builder blender clip
# ge:skill held-weapons original-assets
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, ".."), os.path.join(HERE, "..", "..")]

from mathutils import Matrix  # noqa: E402

import ge_asset  # noqa: E402
import forge  # noqa: E402
import weapon_kit as wk  # noqa: E402

BORE_Z = 0.046
HALF = 0.0285  # each bore's place from the middle
HINGE = (0, 0.075, 0.010)


def parts(kit):
    s = forge.Forge(kit, "shells")
    s.hull("body", [(-0.085, 0, 0.030, 0.020, 0.026, 0.010), (-0.040, 0, 0.034, 0.040, 0.038, 0.013),
                    (0.058, 0, 0.036, 0.050, 0.040, 0.013)], s.iron)
    s.plate("side", -0.030, 0.050, 0.014, 0.056, 0.0480, cut=0.011)
    # A cocked hammer behind each barrel, the lever that breaks it open between them.
    s.block("latch", -0.070, -0.012, 0.0765, 0.0065, 0.0050, s.steel, cut=0.002, bevel=0.0016)
    with kit.detail():
        for sx in (1, -1):
            kit.prism("hammer%d" % (sx + 1), [
                (-0.044, 0.058), (-0.028, 0.058), (-0.030, 0.074), (-0.037, 0.084), (-0.050, 0.092),
                (-0.060, 0.093), (-0.060, 0.088), (-0.050, 0.084), (-0.044, 0.076)], 0.0090, s.steel,
                x=sx * 0.0255, bevel=0.0016)
            s.rivet("hammer_pin%d" % (sx + 1), (sx * 0.0300, -0.036, 0.0660), "X" if sx > 0 else "-X")
    s.crest("crest", -0.004, 0.056, 0.0750, 0.0260, rivets=2)
    s.grip(-0.003)
    s.stock(-0.070, 0.034, length=0.165)
    with kit.group("barrels", pivot=HINGE):
        for sx in (1, -1):
            x = sx * HALF
            kit.tube("barrel_%d" % (sx + 1), 0.0235, 0.0175, 0.400, (x, 0.262, BORE_Z), s.steel,
                     sides=28, bevel=0.0015)
            with kit.group("loads", parent="barrels"):
                s.shell("load_%d" % (sx + 1), (x, 0.0595, BORE_Z), 0.0172, 0.060, axis="Y")
            s.collar("muzzle_%d" % (sx + 1), 0.452, BORE_Z, 0.0175, 0.0255, length=0.036, x=x)
        s.band("band", 0.078, BORE_Z, 2 * HALF - 0.006, 0.0250, 0.014, width=0.020)
        # The barrels lie open to the eye, in a wooden trough, bound by iron and by cord, a painted
        # rib riveted down between them.
        s.hull("fore_end", [(0.098, 0, BORE_Z - 0.018, 0.0530, 0.0200, 0.013),
                            (0.290, 0, BORE_Z - 0.018, 0.0515, 0.0190, 0.013),
                            (0.322, 0, BORE_Z - 0.013, 0.0470, 0.0130, 0.010)], s.wood)
        for i in range(5):
            s.block("rib%d" % i, 0.150 + i * 0.024, 0.165 + i * 0.024, BORE_Z - 0.0185, 0.0543, 0.0208,
                    s.wood, cut=0.013, bevel=0.0024)
        s.strap("strap_back", 0.116, BORE_Z, 0.0535, 0.0245, 0.014)
        s.strap("strap_front", 0.426, BORE_Z, 0.0535, 0.0250, 0.014, width=0.030)
        s.lashing("cord", 0.300, 0.346, BORE_Z - 0.002, 0.0525, 0.0262, 0.015)
        s.crest("spine", 0.136, 0.290, BORE_Z + 0.0215, 0.0130, rivets=5, high=0.0090)
    with kit.detail():
        kit.cyl("hinge_pin", 0.0075, 0.104, HINGE, s.steel, axis="X", sides=16, bevel=0.001)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, grip="pistol")
    kit.anchor("support", (0, 0.205, BORE_Z - 0.032), parent="barrels")
    kit.hand("l", centre=(0, 0.205, BORE_Z - 0.032), axis=(0, 1, 0), knuckles=(0.7, 0, -0.7),
             grip_r=0.026, holds="support", grip="cradle")
    still = ((0, 0, 0), (0, 0, 0))
    kit.clip("fire", {
        "body": [(0.00, *still), (0.05, (0, -0.016, 0.006), (0.07, 0, 0)), (0.18, *still),
                 (0.66, *still)],
        "barrels": [(0.00, *still), (0.14, *still), (0.27, (0, 0, 0), (-0.42, 0, 0)),
                    (0.40, (0, 0, 0), (-0.42, 0, 0)), (0.52, *still), (0.66, *still)],
    })
    # Broken open, the spent pair drawn out, a fresh pair pushed home.
    forge.Forge(kit, "shells").reload((0, 0.205, BORE_Z - 0.032), [
        {"part": "loads", "takes": True, "at": (0.000, 0.036, BORE_Z + 0.004),
         "way": (-0.055, -0.045, 0.000), "turn": (0.35, 0.31, 0.0),
         "seat": (0, -0.040, 0), "slips": (0, 0.040, 0), "wide": True}],
        tilt=((0.01, 0.055, -0.015), (0.20, 0.10, 0.0)),
        opens={"barrels": ((0, 0, 0), (-0.52, 0, 0))}, far=(-0.17, 0.02, -0.34))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "double_shotgun")
    kit.stance = 30.0
    parts(kit)
    hold(kit)
    kit.finish("double_shotgun", out, turn=Matrix.Rotation(0.05, 4, "Z"))
