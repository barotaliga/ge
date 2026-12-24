# The automatic rifle's builder (held weapon 24), in the forge style (../../STYLE.md): long and level,
# wood before and behind, a CURVED magazine like a ram's horn under it and two legs folded along the
# barrel. Its outline: a long line with one hook below.
#
# THE CLIP `fire`: the bolt runs back over the stock, the legs rattle, in the 0.1 s between shots.
#
# ge:summary The automatic rifle's Blender builder: the horn magazine, the folded legs, the gas pipe
# ge:keywords automatic-rifle curved-magazine bipod gas-pipe wood rifle-rounds forge builder blender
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

BORE_Z = 0.052
MAG_Y = 0.112


def horn(kit, s):
    """The magazine: a box bent forward as it goes down, ribbed, a brass foot on it."""
    import bmesh
    n = 5 if kit.light else 12

    def at(t):
        a = 0.80 * t
        return MAG_Y + 0.170 * (1 - math.cos(a)), 0.012 - 0.170 * math.sin(a), a
    for name, wide, deep, mat, span in [("horn", 0.0125, 0.0225, s.dark, (0.0, 1.0))] + [
            ("horn_rib%d" % i, 0.0142, 0.0243, s.iron, (0.26 + 0.20 * i, 0.31 + 0.20 * i)) for i in range(4)]:
        bm = bmesh.new()
        rows = []
        m = n if name == "horn" else 1
        for i in range(m + 1):
            y, z, a = at(span[0] + (span[1] - span[0]) * i / m)
            c, d = math.cos(a), math.sin(a)
            rows.append([bm.verts.new((u * wide, y + v * deep * c, z + v * deep * d))
                         for u, v in ((-1, -0.8), (-1, 0.8), (-0.7, 1), (0.7, 1), (1, 0.8), (1, -0.8), (0.7, -1), (-0.7, -1))])
        for p, q in zip(rows, rows[1:]):
            for k in range(8):
                bm.faces.new((p[k], p[(k + 1) % 8], q[(k + 1) % 8], q[k]))
        bm.faces.new(rows[0])
        bm.faces.new(list(reversed(rows[-1])))
        kit._add(name, bm, mat, 0.0014)
    y, z, a = at(1.0)
    kit.box("horn_foot", (0.0300, 0.0520, 0.0110), (0, y, z), s.brass, bevel=0.0020, rot=(a, 0, 0))
    with kit.detail():
        s.cartridge("horn_round", (0, MAG_Y - 0.020, 0.0170), 0.0062, 0.044, axis="Y")


def parts(kit):
    s = rounds.smith(kit, "rifle")
    s.block("body", -0.090, 0.166, 0.040, 0.0240, 0.0320, s.dark, cut=0.011, nose=0.008, tail=0.012)
    s.plate("side", -0.068, 0.070, 0.022, 0.060, 0.0245, cut=0.011)
    s.tail("tail", -0.0915, 0.0580, 0.0150, 0.0080)
    s.block("cover", -0.080, 0.090, 0.0765, 0.0150, 0.0062, s.iron, cut=0.004, nose=0.010, tail=0.010, bevel=0.0018)
    for i, y in enumerate((-0.060, -0.016, 0.028, 0.072)):
        s.rivet("cover_r%d" % i, (0, y, 0.0827), "Z", r=0.0040)
    with kit.group("bolt", pivot=(0.026, 0.100, 0.060)):
        s.block("bolt", 0.088, 0.156, 0.0600, 0.0052, 0.0085, s.steel, cut=0.002, cx=0.0250, bevel=0.0014)
        kit.cyl("bolt_knob", 0.0078, 0.024, (0.0400, 0.142, 0.0600), s.brass, axis="X", sides=16, bevel=0.002)
    s.block("well", MAG_Y - 0.030, MAG_Y + 0.032, 0.0070, 0.0185, 0.0095, s.iron, cut=0.005, bevel=0.0022)
    with kit.group("magazine", pivot=(0, MAG_Y, 0.010)):
        horn(kit, s)
    # The fore-end: wood round the barrel's root, three slots through it, roped where it split.
    s.block("fore", 0.158, 0.330, BORE_Z - 0.010, 0.0240, 0.0230, s.wood, cut=0.0100, nose=0.006, bevel=0.0028)
    s.slits("vent", 0.196, 0.030, 4, BORE_Z - 0.004, 0.0240, height=0.012, width=0.0180)
    s.lashing("cord", 0.300, 0.322, BORE_Z - 0.010, 0.0240, 0.0230, 0.010)
    s.band("band", 0.170, BORE_Z - 0.010, 0.0240, 0.0230, 0.010, width=0.013)
    # The gas pipe over the barrel, into its iron block.
    kit.cyl("gas", 0.0070, 0.290, (0, 0.290, BORE_Z + 0.0230), s.steel, sides=18)
    kit.tube("barrel", 0.0112, 0.0062, 0.260, (0, 0.436, BORE_Z), s.steel, sides=24)
    s.block("gas_block", 0.412, 0.446, BORE_Z + 0.0100, 0.0135, 0.0230, s.iron, cut=0.006, bevel=0.002)
    s.block("post", 0.424, 0.436, BORE_Z + 0.0400, 0.0028, 0.0090, s.brass, cut=0.001, bevel=0.0010)
    s.collar("muzzle", 0.560, BORE_Z, 0.0082, 0.0180, length=0.046, sides=24)
    s.slits("brake", 0.548, 0.012, 2, BORE_Z, 0.0176, height=0.013, width=0.0052)
    # Two legs folded back under the barrel from a collar near its end.
    s.block("leg_collar", 0.494, 0.520, BORE_Z, 0.0190, 0.0170, s.iron, cut=0.008, bevel=0.002)
    with kit.group("legs", pivot=(0, 0.506, BORE_Z - 0.012)):
        for sx in (-1, 1):
            kit.cable("leg%d" % sx, [(sx * 0.0190, 0.506, BORE_Z - 0.010), (sx * 0.0230, 0.440, BORE_Z - 0.024),
                                     (sx * 0.0250, 0.350, BORE_Z - 0.040)], 0.0052, s.steel, sides=8)
            kit.lathe("foot%d" % sx, [(0, -0.018), (0.0090, -0.016), (0.0105, 0.0), (0.0070, 0.012), (0, 0.012)],
                      (sx * 0.0252, 0.340, BORE_Z - 0.0415), s.leather, sides=14, bevel=0.0)
            s.rivet("leg_r%d" % sx, (sx * 0.0195, 0.507, BORE_Z - 0.008), "X" if sx > 0 else "-X", r=0.0060)
    s.grip(0.004)
    s.stock(-0.080, 0.042, length=0.176)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    # The left hand under the fore-end, its palm up.
    rest = (0, 0.236, BORE_Z - 0.014)
    kit.anchor("support", rest)
    kit.hand("l", centre=rest, axis=(0, 1, 0), knuckles=(0.7, 0, -0.7), grip_r=0.0265, holds="support",
             index_curl=1.0, grip="cradle")
    still = ((0, 0, 0), (0, 0, 0))
    kit.clip("fire", {
        "body": [(0.0, *still), (0.0334, (-0.0004, -0.0085, 0.0012), (0.010, 0, -0.003)), (0.1, *still)],
        "bolt": [(0.0, *still), (0.0334, (0, -0.056, 0), (0, 0, 0)), (0.0667, (0, -0.024, 0), (0, 0, 0)), (0.1, *still)],
        "legs": [(0.0, *still), (0.0334, (0, 0, 0), (0.022, 0, 0)), (0.0667, (0, 0, 0), (-0.010, 0, 0)), (0.1, *still)],
    }, ease="linear")
    rounds.smith(kit, "rifle").reload(rest, [
        {"part": "magazine", "takes": True, "at": (-0.006, MAG_Y + 0.030, -0.080), "way": (-0.014, 0.030, -0.110),
         "turn": (0.4, 0.0, 0.2)}], tilt=((0.02, -0.02, 0.03), (0.22, 0.36, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "automatic_rifle")
    kit.stance = 34.0
    parts(kit)
    hold(kit)
    kit.finish("automatic_rifle", out, turn=Matrix.Rotation(0.05, 4, "Z"))
