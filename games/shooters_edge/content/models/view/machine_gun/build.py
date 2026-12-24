# The machine gun's builder (held weapon 10), in the forge style (../../STYLE.md): one long barrel in
# a slotted iron jacket, and an open iron tray curving out to the left of the receiver with its
# cartridges lying side by side in it. Its outline: a long thin gun with one arm.
#
# THE CLIP `fire`: the cartridges walk in by one and the bolt jumps, in the 0.1 s between shots, so
# held fire runs on without a seam.
#
# ge:summary The machine gun's Blender builder: the slotted jacket, the tray of cartridges, the clip
# ge:keywords machine-gun jacket barrel side-magazine tray cartridges bolt forge builder blender clip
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

BORE_Z = 0.052
TRAY = (0.104, 0.050)  # how far along the gun its middle joins, its floor's height
PITCH, ROUNDS = 0.0150, 10


def bend(out):
    """How far ahead the tray's middle lies `out` metres from the gun's side."""
    return TRAY[0] + 1.35 * out * out


def tray(kit, s):
    """The tray, built along Y and turned to run out to the left (-X), open over its rounds."""
    left = (0, 0, math.pi / 2)
    n = 3 if kit.light else 6
    steps = [0.030 + i * 0.180 / n for i in range(n + 1)]
    z = TRAY[1]
    s.hull("tray", [(d, bend(d), z - 0.0080, 0.0330, 0.0040, 0.002) for d in steps], s.dark, bevel=0.0012,
           rot=left)
    for k, side in enumerate((-1, 1)):
        s.hull("tray_lip%d" % k, [(d, bend(d) + side * 0.0330, z, 0.0032, 0.0125, 0.002) for d in steps],
               s.iron, bevel=0.0012, rot=left)
    for i, d in enumerate((0.100, 0.176)):  # straps over the rounds
        s.hull("tray_strap%d" % i, [(d - 0.007, bend(d - 0.007), z + 0.0125, 0.0360, 0.0024, 0.001),
                                    (d + 0.007, bend(d + 0.007), z + 0.0125, 0.0360, 0.0024, 0.001)], s.paint,
               bevel=0.0010, rot=left)
        for side in (-1, 1):
            s.rivet("tray_r%d_%d" % (i, side), (-d, bend(d) + side * 0.029, z + 0.0149), "Z", r=0.0038)
    s.hull("tray_end", [(0.206, bend(0.206), z, 0.0370, 0.0150, 0.006),
                        (0.216, bend(0.216), z, 0.0350, 0.0130, 0.006)], s.iron, bevel=0.0018, rot=left)


def parts(kit):
    s = forge.Forge(kit, "bullets")
    s.block("body", -0.090, 0.176, 0.040, 0.027, 0.036, s.dark, cut=0.012, nose=0.008, tail=0.014)
    s.plate("side", -0.070, 0.052, 0.018, 0.062, 0.0275, cut=0.012)
    s.crest("crest", -0.076, 0.150, 0.0775, 0.0200, rivets=5)
    s.tail("tail", -0.0915, 0.0600, 0.0170, 0.0090)
    s.block("mouth", 0.062, 0.146, TRAY[1], 0.0340, 0.0190, s.iron, cut=0.008, bevel=0.002)
    with kit.group("magazine", pivot=(-0.034, TRAY[0], TRAY[1])):
        tray(kit, s)
    with kit.group("feed", parent="magazine"):
        for i in range(ROUNDS):
            d = 0.047 + i * PITCH
            s.cartridge("round%d" % i, (-d, bend(d) - 0.0300, TRAY[1] + 0.0035), 0.0068, 0.0600, axis="Y",
                        sides=12)
    # The barrel: its jacket, two rows of slits down each side, the ring where it was mended.
    s.block("jacket", 0.176, 0.452, BORE_Z, 0.0255, 0.0255, s.iron, cut=0.0140, nose=0.004, tail=0.004)
    s.slits("vent", 0.268, *((0.0360, 5) if kit.light else (0.0240, 7)), BORE_Z, 0.0255, height=0.024, width=0.0110)
    if not kit.light:
        for i in range(7):  # and along the top, where the eye behind it looks
            kit.box("vent_top%d" % i, (0.0150, 0.0110, 0.0016), (0, 0.268 + i * 0.024, BORE_Z + 0.0255),
                    s.bore, bevel=0.0)
    s.lashing("cord", 0.196, 0.236, BORE_Z, 0.0255, 0.0255, 0.0140)
    s.band("band", 0.250, BORE_Z, 0.0255, 0.0255, 0.0150, width=0.010)
    kit.tube("barrel", 0.0110, 0.0060, 0.150, (0, 0.520, BORE_Z), s.steel, sides=24)
    s.collar("muzzle", 0.560, BORE_Z, 0.0062, 0.0185, length=0.046, sides=24)
    s.block("fore_post", 0.434, 0.446, BORE_Z + 0.032, 0.0036, 0.0100, s.steel, cut=0.001, bevel=0.0010)
    with kit.group("bolt"):
        s.block("bolt", -0.020, 0.010, 0.062, 0.0050, 0.0060, s.steel, cut=0.002, cx=0.0300, bevel=0.0012)
        kit.cyl("bolt_knob", 0.0075, 0.022, (0.0430, -0.005, 0.062), s.brass, axis="X", sides=16, bevel=0.002)
    s.grip(-0.003)
    s.foregrip(0.222, BORE_Z - 0.0265, length=0.104)
    s.stock(-0.080, 0.040, length=0.170)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    rest = (0, 0.222, BORE_Z - 0.088)
    kit.anchor("support", rest)
    kit.hand("l", holds="support", centre=rest, axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019,
             index_curl=1.0)
    still = ((0, 0, 0), (0, 0, 0))
    kit.clip("fire", {
        "feed": [(0.0, *still), (0.1, (PITCH, 0, 0), (0, 0, 0))],
        "bolt": [(0.0, *still), (0.0334, (0, -0.034, 0), (0, 0, 0)), (0.1, *still)],
        "body": [(0.0, *still), (0.0334, (0, -0.0035, 0.001), (0.008, 0, 0)), (0.1, *still)],
    }, ease="linear")
    # The empty tray pulled off to the left, a full one pushed home.
    forge.Forge(kit, "bullets").reload(rest, [
        {"part": "magazine", "takes": True, "at": (-0.170, bend(0.150) - 0.010, TRAY[1] - 0.022),
         "way": (-0.100, 0.0, 0.010), "turn": (0.9, 0.2, 0.0)}], tilt=((0.03, -0.01, 0.0), (0.10, 0.20, -0.06)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "machine_gun")
    kit.stance = 32.0
    parts(kit)
    hold(kit)
    kit.finish("machine_gun", out, turn=Matrix.Rotation(0.06, 4, "Z"))
