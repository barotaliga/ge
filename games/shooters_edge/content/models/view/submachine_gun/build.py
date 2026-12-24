# The submachine gun's builder (held weapon 22), in the forge style (../../STYLE.md): short and thick,
# with a round PAN of bullets lying flat on its back, turning as it feeds. Its outline: a plate on a
# stub.
#
# THE CLIP `fire`: the bolt's knob jumps and the pan steps round, in the 0.1 s between shots.
#
# ge:summary The submachine gun's Blender builder: the turning pan, the finned stub barrel, the clip
# ge:keywords submachine-gun pan magazine fins bolt stub heavy-rounds forge builder blender clip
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

BORE_Z = 0.050
PAN = (0.088, 0.0930, 0.0760)  # its middle along the gun, its foot's height, its radius
RIBS = 12


def parts(kit):
    s = rounds.smith(kit, "heavy")
    s.block("body", -0.088, 0.170, 0.040, 0.0290, 0.0380, s.dark, cut=0.013, nose=0.008, tail=0.014)
    s.plate("side", -0.066, 0.026, 0.016, 0.062, 0.0295, cut=0.013)
    s.tail("tail", -0.0895, 0.0600, 0.0180, 0.0090)
    s.block("seat", PAN[0] - 0.040, PAN[0] + 0.040, 0.0840, 0.0300, 0.0085, s.iron, cut=0.005, bevel=0.0022)
    for sx in (-1, 1):  # the seat's two latches
        s.block("latch%d" % sx, PAN[0] - 0.012, PAN[0] + 0.012, 0.0800, 0.0060, 0.0130, s.brass, cut=0.003,
                cx=sx * 0.0320, bevel=0.0014)
    with kit.group("pan", pivot=(0, PAN[0], PAN[1])):
        y, z, r = PAN
        sides = 28 if kit.light else 48
        kit.lathe("pan", [(0, 0), (r * 0.94, 0), (r, 0.004), (r, 0.022), (r * 0.95, 0.0265), (r * 0.62, 0.0290),
                          (r * 0.56, 0.0255), (r * 0.30, 0.0255), (0, 0.0255)], (0, y, z), s.paint, axis="Z",
                  sides=sides, bevel=0.0010)
        kit.tube("pan_rim", r + 0.0040, r - 0.002, 0.0070, (0, y, z + 0.0130), s.iron, axis="Z", sides=sides,
                 bevel=0.0014)
        kit.lathe("hub", [(0, 0.024), (0.0190, 0.024), (0.0190, 0.0310), (0.0150, 0.0350), (0, 0.0350)], (0, y, z),
                  s.brass, axis="Z", sides=24, bevel=0.0008)
        kit.box("hub_bar", (0.0300, 0.0070, 0.0060), (0, y, z + 0.0375), s.steel, bevel=0.0014)
        for i in range(RIBS // 2 if kit.light else RIBS):
            a = 2 * math.pi * i / (RIBS // 2 if kit.light else RIBS)
            kit.box("rib%d" % i, (r * 0.33, 0.0062, 0.0042), (r * 0.79 * math.cos(a), y + r * 0.79 * math.sin(a),
                                                             z + 0.0280), s.iron, bevel=0.0010, rot=(0, 0.09, a))
        # Its lid is cut open over a third of it: the bullets lie there like spokes.
        for i in range(3 if kit.light else 5):
            a = -math.pi / 2 + (i - (1 if kit.light else 2)) * 0.26
            s.cartridge("round%d" % i, (0.046 * math.cos(a) + 0.026 * math.cos(a), y + 0.072 * math.sin(a), z + 0.0260),
                        0.0066, 0.034, axis="Y", rot=(0, 0, a + math.pi / 2), sides=10)
    # The barrel: a stub in cooling fins, a slotted cup on its end.
    kit.tube("barrel", 0.0145, 0.0078, 0.190, (0, 0.262, BORE_Z), s.steel, sides=24)
    n = 5 if kit.light else 9
    for i in range(n):
        y = 0.184 + 0.104 * i / (n - 1)
        kit.lathe("fin%d" % i, [(0.013, -0.0026), (0.0265, -0.0026), (0.0280, 0), (0.0265, 0.0026), (0.013, 0.0026)],
                  (0, y, BORE_Z), s.iron, sides=24, bevel=0.0)
    s.collar("muzzle", 0.340, BORE_Z, 0.0100, 0.0230, length=0.044, sides=24)
    s.slits("cup", 0.330, 0.012, 2, BORE_Z, 0.0225, height=0.016, width=0.0050)
    s.block("spine", 0.160, 0.306, BORE_Z - 0.0385, 0.0125, 0.0100, s.dark, cut=0.004, nose=0.008, bevel=0.002)
    s.strap("strap", 0.300, BORE_Z - 0.010, 0.0290, 0.0310, 0.012, width=0.012)
    with kit.group("bolt", pivot=(0.032, 0.020, 0.062)):
        kit.cyl("bolt_bar", 0.0058, 0.026, (0.0400, 0.030, 0.064), s.steel, axis="X", sides=14)
        kit.cyl("bolt_knob", 0.0092, 0.018, (0.0580, 0.030, 0.064), s.brass, axis="X", sides=18, bevel=0.002)
    s.grip(0.0)
    s.foregrip(0.232, BORE_Z - 0.0460, length=0.096)
    s.stock(-0.078, 0.040, length=0.140)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    rest = (0, 0.232, BORE_Z - 0.104)
    kit.anchor("support", rest)
    kit.hand("l", holds="support", centre=rest, axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019,
             index_curl=1.0)
    still = ((0, 0, 0), (0, 0, 0))
    step = 2 * math.pi / RIBS
    kit.clip("fire", {
        "body": [(0.0, *still), (0.0334, (0.0006, -0.0075, 0.0014), (0.012, 0, 0.004)), (0.1, *still)],
        "bolt": [(0.0, *still), (0.0334, (0, -0.030, 0), (0, 0, 0)), (0.0667, (0, -0.012, 0), (0, 0, 0)), (0.1, *still)],
        "pan": [(0.0, *still), (0.0334, (0, 0, 0), (0, 0, step * 0.5)), (0.0999, (0, 0, 0), (0, 0, step)), (0.1, *still)],
    }, ease="linear")
    # The pan lifted off and a full one set down on the seat.
    rounds.smith(kit, "heavy").reload(rest, [
        {"part": "pan", "takes": True, "at": (-0.082, PAN[0], PAN[1] + 0.014), "way": (-0.050, 0.0, 0.090),
         "turn": (0.30, 0.30, 0.0)}], tilt=((0.02, -0.01, -0.03), (0.14, 0.20, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "submachine_gun")
    kit.stance = 34.0
    parts(kit)
    hold(kit)
    kit.finish("submachine_gun", out, turn=Matrix.Rotation(0.06, 4, "Z"))
