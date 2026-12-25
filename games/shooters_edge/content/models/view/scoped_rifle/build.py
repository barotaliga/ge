# The scoped rifle's builder (held weapon 25), in the forge style (../../STYLE.md): a hunter's rifle,
# one long plank of wood nearly to the muzzle, a BOLT whose handle hangs at the right, and a blackened
# telescope as long as the stock on two tall brass feet, a leather cap hanging open at its front. Its
# outline: two thin lines, one over the other.
#
# THE CLIP `fire`: the kick, then the bolt lifted, drawn, pushed home and turned down.
# THE CLIP `reload`: the bolt open, a clip of five pressed in from above.
#
# ge:summary The scoped rifle's Blender builder: the long wood, the telescope, the bolt, the clips
# ge:keywords scoped-rifle telescope bolt-action hunter wood leather-cap rifle-rounds forge builder
# ge:keywords blender clip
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
GLASS_Z = 0.118
CLIP_Y = 0.066


def telescope(kit, s):
    z = GLASS_Z
    sides = 16 if kit.light else 28
    kit.lathe("scope", [(0.0110, -0.092), (0.0178, -0.092), (0.0178, -0.050), (0.0118, -0.034), (0.0118, 0.150),
                        (0.0205, 0.182), (0.0205, 0.226), (0.0150, 0.226)], (0, 0, z), s.dark, sides=sides, bevel=0.0010)
    for i, (y, r, w) in enumerate(((-0.090, 0.0196, 0.010), (-0.052, 0.0194, 0.007), (0.184, 0.0222, 0.007),
                                   (0.222, 0.0226, 0.010))):
        kit.tube("scope_ring%d" % i, r, r - 0.004, w, (0, y, z), s.brass, sides=sides, bevel=0.0012)
    kit.cyl("scope_glass0", 0.0135, 0.002, (0, -0.0900, z), s.bore, sides=sides, bevel=0.0)
    kit.cyl("scope_glass1", 0.0172, 0.002, (0, 0.2220, z), s.bore, sides=sides, bevel=0.0)
    kit.cyl("scope_dial", 0.0100, 0.0130, (0, 0.056, z + 0.0150), s.brass, axis="Z", sides=16, bevel=0.0016)
    kit.cyl("scope_dial2", 0.0100, 0.0130, (-0.0150, 0.056, z), s.brass, axis="X", sides=16, bevel=0.0016)
    for i, y in enumerate((-0.012, 0.126)):  # its feet: two posts of brass, a bridge one can see through
        for sx in (-1, 1):
            s.block("foot%d_%d" % (i, sx), y - 0.007, y + 0.007, (z + BORE_Z) / 2 + 0.008, 0.0028, 0.0190, s.brass,
                    cut=0.001, cx=sx * 0.0125, bevel=0.0010)
        kit.tube("foot_ring%d" % i, 0.0165, 0.0115, 0.0140, (0, y, z), s.brass, sides=sides, bevel=0.0014)
        s.block("foot_plate%d" % i, y - 0.011, y + 0.011, BORE_Z + 0.0225, 0.0170, 0.0040, s.iron, cut=0.002, bevel=0.0014)
    # The leather cap, hanging open below the front glass on its strap.
    kit.cyl("cap", 0.0225, 0.0060, (0, 0.2380, z - 0.0420), s.leather, sides=sides, bevel=0.0020, rot=(0.24, 0, 0))
    kit.box("cap_strap", (0.0100, 0.0030, 0.0180), (0, 0.2320, z - 0.0190), s.leather, bevel=0.0010, rot=(0.20, 0, 0))


def parts(kit):
    s = rounds.smith(kit, "rifle")
    # The wood in one piece from the breech to the nose cap.
    s.hull("wood", [(-0.086, 0, 0.0220, 0.0190, 0.0230, 0.009), (0.130, 0, 0.0240, 0.0215, 0.0230, 0.009),
                    (0.250, 0, 0.0300, 0.0200, 0.0190, 0.009), (0.500, 0, 0.0370, 0.0150, 0.0140, 0.007)], s.wood,
           bevel=0.0026)
    s.block("nose", 0.492, 0.520, 0.0390, 0.0165, 0.0155, s.iron, cut=0.007, nose=0.008, bevel=0.0022)
    s.band("band0", 0.262, 0.0320, 0.0202, 0.0200, 0.009, width=0.013)
    s.band("band1", 0.414, 0.0365, 0.0170, 0.0165, 0.008, width=0.012)
    s.lashing("cord", 0.300, 0.330, 0.0330, 0.0186, 0.0178, 0.008)
    # The breech, round and bare; the barrel out of it, tapering.
    s.block("breech", -0.084, 0.120, BORE_Z, 0.0175, 0.0175, s.dark, cut=0.0085, nose=0.006, tail=0.006, bevel=0.002)
    kit.box("port", (0.0016, 0.058, 0.0130), (0.0172, CLIP_Y, BORE_Z + 0.004), s.bore, bevel=0.0)
    s.plate("side", -0.050, 0.030, 0.012, 0.036, 0.0200, thick=0.0040, cut=0.007)
    kit.lathe("barrel", [(0.0050, 0.118), (0.0145, 0.118), (0.0130, 0.200), (0.0100, 0.420), (0.0092, 0.640),
                         (0.0050, 0.640)], (0, 0, BORE_Z), s.steel, sides=22, bevel=0.0008)
    s.collar("muzzle", 0.640, BORE_Z, 0.0058, 0.0150, length=0.026, sides=20)
    telescope(kit, s)
    with kit.group("bolt", pivot=(0, -0.050, BORE_Z)):
        kit.cyl("bolt", 0.0100, 0.100, (0, -0.066, BORE_Z), s.steel, sides=18, bevel=0.0014)
        kit.lathe("bolt_cap", [(0, -0.012), (0.0100, -0.010), (0.0130, 0.0), (0.0130, 0.014), (0, 0.014)],
                  (0, -0.122, BORE_Z), s.brass, sides=18, bevel=0.0)
        kit.cable("bolt_arm", [(0.012, -0.046, BORE_Z), (0.030, -0.048, BORE_Z - 0.003), (0.044, -0.052, BORE_Z - 0.016),
                               (0.050, -0.056, BORE_Z - 0.032)], 0.0052, s.steel, sides=10)
        kit.lathe("bolt_knob", [(0.0105 * math.sin(math.pi * i / 8) if 0 < i < 8 else 0.0,
                                 -0.0105 * math.cos(math.pi * i / 8)) for i in range(9)], (0.0520, -0.058, BORE_Z - 0.040),
                  s.wood, axis="Z", sides=16, bevel=0.0)
    with kit.group("clip", pivot=(0, CLIP_Y, BORE_Z)):  # five rounds in a strip, down in the breech
        for i in range(1 if kit.light else 5):
            s.cartridge("clip%d" % i, (0, CLIP_Y - 0.026, BORE_Z + 0.008 - i * 0.0115), 0.0055, 0.054, axis="Y",
                        sides=10)
        kit.box("clip_strip", (0.0120, 0.0040, 0.0600), (0, CLIP_Y - 0.0270, BORE_Z - 0.0140), s.brass, bevel=0.0010)
    s.grip(0.001)
    s.stock(-0.078, 0.026, length=0.200, drop=0.022)
    s.block("comb", -0.262, -0.176, 0.050, 0.0130, 0.0100, s.leather, cut=0.005, nose=0.012, tail=0.006, bevel=0.0022)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, grip="pistol")
    # The left hand under the wood, its palm up.
    rest = (0, 0.222, 0.0240)
    kit.anchor("support", rest)
    kit.hand("l", centre=rest, axis=(0, 1, 0), knuckles=(0.7, 0, -0.7), grip_r=0.0225, holds="support", grip="cradle")
    still = ((0, 0, 0), (0, 0, 0))
    up, back = (0, -1.05, 0), (0, -0.074, 0)
    kit.clip("fire", {
        "body": [(0.00, *still), (0.05, (0, -0.030, 0.010), (0.10, 0, 0)), (0.24, *still), (0.44, (0.004, 0, -0.004),
                 (0.03, 0.06, 0)), (0.86, (0.004, 0, -0.004), (0.03, 0.06, 0)), (1.04, *still), (1.18, *still)],
        "bolt": [(0.00, *still), (0.34, *still), (0.46, (0, 0, 0), up), (0.58, back, up), (0.68, back, up),
                 (0.82, (0, 0, 0), up), (0.94, *still), (1.18, *still)],
    })
    rounds.smith(kit, "rifle").reload(rest, [
        {"part": "clip", "at": (-0.056, CLIP_Y + 0.010, BORE_Z + 0.044), "way": (-0.070, 0.0, 0.040),
         "turn": (0.35, 0.31, 0.0), "seat": (-0.026, 0, 0.040), "slips": (0.026, 0, -0.040), "wide": True}],
        tilt=((0.02, -0.02, 0.0), (0.12, 0.34, 0.0)),
        opens={"bolt": (back, up)})


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "scoped_rifle")
    kit.stance = 34.0
    parts(kit)
    hold(kit)
    kit.finish("scoped_rifle", out, turn=Matrix.Rotation(0.05, 4, "Z"))
