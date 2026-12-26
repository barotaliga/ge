# The grapple's builder (held weapon 29), in the forge style (../../STYLE.md): a BOARDING GUN. A great
# spoked reel of chain stands over the lock, wide enough to be seen from behind; the chain runs down
# its front into the breech of a short iron barrel, and out of the mouth stands the grapnel, its four
# claws folded back round it. Its outline: a wheel behind, a claw before. It takes no ammunition, so
# it wears no paint.
#
# THE CLIPS: `fire`: the grapnel leaves and the reel is torn round; from kLoop on it turns a sixth
# of a turn and stands as it did, so the game plays that end over and over, forward while the chain
# runs out and backward while it is wound in. `catch`: the grapnel slams home into the mouth.
#
# ge:summary The grapple's Blender builder: the reel of chain, the breech, the barrel, the grapnel
# ge:keywords grapple grapnel hook reel chain winch boarding-gun forge builder blender clip catch
# ge:skill held-weapons original-assets
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, ".."), os.path.join(HERE, "..", "..")]

from mathutils import Matrix  # noqa: E402

import ge_asset  # noqa: E402
import forge  # noqa: E402
import grapnel  # noqa: E402
import weapon_kit as wk  # noqa: E402

REEL = (0.0, 0.020, 0.062)  # its axle, along X
R = 0.048                   # its rims'
WOUND = 0.0305              # the chain's on it, the middle of its iron
HALF = 0.0315               # from the middle to a rim
SPOKES = 6
BARREL_Z = 0.056
MOUTH = 0.300
NOSE = MOUTH + 0.050        # where the grapnel's point begins, loaded
STEP = 2 * math.pi / SPOKES
kLoop = 0.20                # s into `fire`


def reel(s):
    kit = s.kit
    x, y, z = REEL
    kit.cyl("drum", WOUND - 0.0075, 2 * HALF, REEL, s.wood, axis="X", sides=24, bevel=0.0)
    for sx in (-1, 1):
        kit.tube("rim%d" % sx, R, R - 0.0095, 0.0085, (sx * HALF, y, z), s.iron, axis="X", sides=48, bevel=0.0018)
        kit.tube("tyre%d" % sx, R + 0.0022, R - 0.0020, 0.0040, (sx * HALF, y, z), s.steel, axis="X", sides=48, bevel=0.0008)
        kit.cyl("hub%d" % sx, 0.0175, 0.0120, (sx * (HALF + 0.001), y, z), s.dark, axis="X", sides=24, bevel=0.0018)
        for i in range(SPOKES):
            a = i * STEP
            mid = (0.0150 + R - 0.007) / 2
            kit.box("spoke%d_%d" % (sx, i), (0.0062, R - 0.018, 0.0120),
                    (sx * HALF, y + mid * math.cos(a), z + mid * math.sin(a)), s.iron, bevel=0.0014, rot=(a, 0, 0))
            s.rivet("spoke_r%d_%d" % (sx, i), (sx * (HALF + 0.0046), y + (R - 0.0055) * math.cos(a), z + (R - 0.0055) * math.sin(a)),
                    "X" if sx > 0 else "-X", r=0.0040)
    # The chain wound on it: two turns side by side, two links a spoke, each turn a link on.
    if kit.light:  # in another player's hands: a rope's thickness of iron, not its links
        kit.tube("wound", WOUND + 0.0085, WOUND - 0.0085, 0.030, REEL, s.steel, axis="X", sides=16, bevel=0.0)
        return
    turns = 2
    links = SPOKES * 2
    for t in range(turns):
        cx = (t - (turns - 1) / 2) * 0.0245
        for i in range(links):
            a = (i + 0.5) * 2 * math.pi / links
            along = (0, -math.sin(a), math.cos(a))
            grapnel.link(s, "wound%d_%d" % (t, i), (cx, y + WOUND * math.cos(a), z + WOUND * math.sin(a)), along,
                         ((i + t) % 2) * math.pi / 2, 0.0285, 0.0036)


def parts(kit):
    s = forge.Forge(kit)
    # The lock in two halves on one iron bed, the reel hung in the gap between them.
    s.block("bed", -0.092, 0.150, 0.0105, 0.0290, 0.0105, s.dark, cut=0.006, nose=0.006, tail=0.008)
    s.block("back", -0.095, -0.043, 0.034, 0.0310, 0.0340, s.dark, cut=0.013, nose=0.004, tail=0.014)
    s.block("front", 0.076, 0.150, 0.038, 0.0310, 0.0380, s.dark, cut=0.013, nose=0.010, tail=0.004)
    s.tail("tail", -0.0965, 0.0440, 0.0200, 0.0110)
    # The barrel: iron, short and wide, bound twice, its mouth swelling to a lip the claws lie round.
    kit.tube("barrel", 0.0270, 0.0195, 0.190, (0, 0.205, BARREL_Z), s.iron, sides=32, bevel=0.0014)
    s.collar("mouth", MOUTH - 0.040, BARREL_Z, 0.0195, 0.0330, length=0.040)
    for i, y in enumerate((0.166, 0.246)):
        s.strap("band%d" % i, y, BARREL_Z, 0.0265, 0.0265, 0.013, width=0.014)
    s.lashing("cord", 0.186, 0.222, BARREL_Z, 0.0265, 0.0265, 0.0150)
    # The breech: a low throat on top that the chain runs down into, a brass roller across it.
    s.hull("throat", [(0.092, 0, 0.074, 0.0180, 0.0100, 0.005), (0.120, 0, 0.076, 0.0200, 0.0150, 0.006),
                      (0.158, 0, 0.068, 0.0190, 0.0100, 0.005)], s.iron, bevel=0.0022)
    kit.box("throat_in", (0.0170, 0.030, 0.0020), (0, 0.112, 0.0915), s.bore, bevel=0.0, rot=(-0.10, 0, 0))
    kit.cyl("roller", 0.0060, 0.0440, (0, 0.134, 0.0925), s.brass, axis="X", sides=18, bevel=0.0010)
    # The cheeks the reel hangs between, bolted to the body's sides.
    x, y, z = REEL
    for sx in (-1, 1):
        cx = sx * (HALF + 0.0145)
        kit.prism("cheek%d" % sx, [(-0.050, 0.004), (0.090, 0.004), (0.084, 0.030), (y + 0.017, z + 0.004), (y + 0.010, z + 0.017),
                                   (y - 0.010, z + 0.017), (y - 0.017, z + 0.004), (-0.044, 0.030)], 0.0080, s.dark,
                  x=cx, bevel=0.0022)
        kit.box("cheek_foot%d" % sx, (0.0230, 0.126, 0.0140), (sx * (HALF + 0.0030), 0.020, 0.0120), s.iron, bevel=0.0024)
        for i, py in enumerate((-0.032, 0.072)):
            s.rivet("cheek_r%d_%d" % (sx, i), (cx + sx * 0.0045, py, 0.0170), "X" if sx > 0 else "-X", r=0.0056)
        kit.cyl("axle%d" % sx, 0.0110, 0.0130, (cx + sx * 0.0050, y, z), s.brass, axis="X", sides=20, bevel=0.0018)
    # The crank it is wound by, on the right, out of gear.
    end = (y - 0.036, z - 0.040)
    lean = math.atan2(end[1] - z, end[0] - y)
    kit.box("crank", (0.0070, 0.0560, 0.0130), (HALF + 0.0285, (y + end[0]) / 2, (z + end[1]) / 2), s.steel, bevel=0.0018,
            rot=(lean, 0, 0))
    kit.cyl("crank_hub", 0.0125, 0.0100, (HALF + 0.0280, y, z), s.iron, axis="X", sides=20, bevel=0.0018)
    kit.cyl("crank_knob", 0.0100, 0.0360, (HALF + 0.0480, *end), s.wood, axis="X", sides=18, bevel=0.0030)
    with kit.group("reel", pivot=REEL):
        reel(s)
    # The chain from the reel's front down into the throat, in the open: two links a step of the reel.
    a = math.radians(38)
    off = (0, y + WOUND * math.cos(a), z + WOUND * math.sin(a))
    down = (0, 0.1190, 0.0830)
    with kit.group("run"):
        grapnel.chain(s, "run", off, down, 2, 0.0036)
    with kit.group("hook", pivot=(0, NOSE, BARREL_Z)):
        grapnel.grapnel(s, "hook", (0, NOSE, BARREL_Z), size=1.12, shank=0.100)
    s.grip(-0.004)
    s.foregrip(0.206, 0.034, length=0.100)
    s.stock(-0.085, 0.036, length=0.160)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, grip="pistol")
    kit.hand("l", centre=(0, 0.206, -0.026), axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019)
    still = ((0, 0, 0), (0, 0, 0))
    gone, out = (0, 0.60, 0.0), (0, 0, 0)

    def turned(steps):
        return (0, 0, 0), (-steps * STEP, 0, 0)

    kit.clip("catch", {
        "body": [(0.0, *still), (0.0667, *still), (0.10, (0, -0.012, 0.002), (0.045, 0, 0)), (0.16, (0, 0.003, 0), (-0.010, 0, 0)),
                 (0.22, *still)],
        "hook": [(0.0, gone, out, 0.02), (0.0167, (0, 0.22, 0), out, 1.0), (0.0667, (0, 0.016, 0), out, 1.0), (0.0834, *still, 1.0),
                 (0.22, *still, 1.0)],
        "reel": [(0.0, *still), (0.0834, *turned(-1)), (0.22, *turned(-1))],
    }, ease="linear")
    # Last: what stands at its start is the weapon at rest in the file.
    kit.clip("fire", {
        "body": [(0.0, *still), (0.0334, (0, -0.016, 0.004), (0.070, 0, 0)), (0.10, (0, -0.006, 0.001), (0.022, 0, 0)),
                 (kLoop, *still), (0.30, *still)],
        "hook": [(0.0, *still, 1.0), (0.0334, gone, out, 1.0), (0.05, gone, out, 0.02), (0.30, gone, out, 0.02)],
        "reel": [(0.0, *still), (kLoop, *turned(2)), (0.30, *turned(3))],
    }, ease="linear")
    kit.carried("hook")


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "grapple")
    kit.stance = 35.0
    parts(kit)
    hold(kit)
    kit.finish("grapple", out, turn=Matrix.Rotation(0.06, 4, "Z"))
