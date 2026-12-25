# The heavy pistol's builder (held weapon 21), in the forge style (../../STYLE.md): a revolver that
# BREAKS in the middle. A fluted drum as fat as a fist, a long eight-sided barrel with a rib along its
# back, a hinge before the guard and a big hammer behind. Its outline: a wheel, and a long bare barrel.
#
# THE CLIP `fire`: the hammer falls, the hand is thrown up, the drum steps round one chamber.
# THE CLIP `reload`: barrel and drum swing down about the hinge and six rounds go in at once.
#
# ge:summary The heavy pistol's Blender builder: the drum, the breaking barrel, the hammer, the clips
# ge:keywords heavy-pistol revolver drum chambers break-top hinge hammer forge builder blender clip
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

DRUM = (0.060, 0.0360, 0.0400)  # its middle along the gun and above it, its radius
LONG = 0.072
BORE_Z = DRUM[1] + 0.0225


def drum(kit, s):
    """The drum: six chambers, a flute between each two, the rounds' heads showing behind."""
    import bmesh
    y, z, r = DRUM
    bm = bmesh.new()
    n = 24 if kit.light else 60
    rows = []
    for at, size, deep in ((-0.5, 0.93, 0.0), (-0.44, 1.0, 0.0), (-0.12, 1.0, 0.0), (0.02, 1.0, 1.0), (0.46, 1.0, 1.0),
                           (0.5, 0.95, 1.0)):
        row = []
        for i in range(n):
            a = 2 * math.pi * i / n
            dip = max(0.0, math.cos(6 * (a - math.pi / 6))) ** 2 * 0.17 * deep
            q = r * size * (1 - dip)
            row.append(bm.verts.new((q * math.sin(a), y + at * LONG, z + q * math.cos(a))))
        rows.append(row)
    for p, q in zip(rows, rows[1:]):
        for i in range(n):
            bm.faces.new((p[i], p[(i + 1) % n], q[(i + 1) % n], q[i]))
    bm.faces.new(rows[0])
    bm.faces.new(list(reversed(rows[-1])))
    kit._add("drum", bm, s.steel, 0.0)
    kit.cyl("axle", 0.0080, LONG + 0.012, (0, y, z), s.iron, sides=16)
    for i in range(6):
        a = math.pi * i / 3
        x, h = 0.0225 * math.sin(a), z + 0.0225 * math.cos(a)
        kit.cyl("chamber%d" % i, 0.0088, 0.0012, (x, y + LONG / 2 + 0.0004, h), s.bore, sides=16, bevel=0.0)


def parts(kit):
    s = rounds.smith(kit, "heavy")
    # The frame: a low iron tray under the drum, a standing breech behind it, wood round the grip.
    s.block("tray", -0.020, 0.112, -0.0085, 0.0160, 0.0085, s.iron, cut=0.004, bevel=0.0020)
    s.block("breech", -0.022, 0.016, 0.034, 0.0230, 0.0400, s.dark, cut=0.012, tail=0.006, bevel=0.0026)
    s.plate("side", -0.020, 0.012, 0.012, 0.050, 0.0235, thick=0.004, cut=0.008, rivets=False)
    for sx in (-1, 1):
        s.rivet("side_r%d" % sx, (sx * 0.0265, -0.004, 0.031), "X" if sx > 0 else "-X", r=0.0052)
    s.block("tang", -0.066, -0.012, 0.004, 0.0140, 0.0120, s.iron, cut=0.005, tail=0.006, bevel=0.002)
    with kit.group("barrel", pivot=(0, 0.112, -0.010)):
        s.block("bridge", 0.100, 0.128, 0.026, 0.0190, 0.0420, s.dark, cut=0.010, bevel=0.0024)
        s.block("strap_top", 0.004, 0.126, DRUM[1] + DRUM[2] + 0.0085, 0.0100, 0.0052, s.dark, cut=0.003, bevel=0.0016)
        s.block("barrel", 0.120, 0.318, BORE_Z, 0.0155, 0.0155, s.steel, cut=0.0088, bevel=0.0016)
        s.block("rib", 0.112, 0.312, BORE_Z + 0.0195, 0.0058, 0.0062, s.iron, cut=0.002, bevel=0.0012)
        s.block("under", 0.120, 0.246, BORE_Z - 0.0260, 0.0105, 0.0130, s.paint, cut=0.004, nose=0.008, bevel=0.002)
        s.band("band", 0.236, BORE_Z - 0.006, 0.0172, 0.0230, 0.009, width=0.013)
        s.collar("muzzle", 0.316, BORE_Z, 0.0088, 0.0205, length=0.022, sides=24)
        s.block("post", 0.292, 0.306, BORE_Z + 0.030, 0.0030, 0.0065, s.brass, cut=0.001, bevel=0.0010)
        for sx in (-1, 1):
            s.rivet("hinge%d" % sx, (sx * 0.0185, 0.114, -0.004), "X" if sx > 0 else "-X", r=0.0085)
        s.block("latch", 0.002, 0.018, DRUM[1] + DRUM[2] + 0.017, 0.0072, 0.0050, s.brass, cut=0.002, bevel=0.0014)
    with kit.group("drum", pivot=(0, DRUM[0], DRUM[1]), parent="barrel"):
        drum(kit, s)
    with kit.group("rounds", parent="drum"):
        for i in range(6):
            a = math.pi * i / 3
            s.cartridge("round%d" % i, (0.0225 * math.sin(a), DRUM[0] - LONG / 2 - 0.0040,
                                        DRUM[1] + 0.0225 * math.cos(a)), 0.0098, 0.062, axis="Y", sides=14)
    with kit.group("hammer", pivot=(0, -0.020, 0.040)):
        kit.prism("hammer", [(-0.030, 0.030), (-0.012, 0.030), (-0.010, 0.056), (-0.018, 0.074), (-0.026, 0.086),
                             (-0.056, 0.096), (-0.062, 0.088), (-0.038, 0.074), (-0.034, 0.058)], 0.0110,
                  s.steel, bevel=0.0018)
    s.grip(-0.006)
    with kit.detail():
        kit.tube("ring", 0.0110, 0.0070, 0.0045, (0, -0.092, -0.134), s.brass, axis="X", sides=16)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, grip="pistol")
    # The left hand under the hinge, its palm up.
    rest = (0, 0.150, -0.016)
    kit.anchor("support", rest)
    kit.hand("l", centre=rest, axis=(0, 1, 0), knuckles=(0.7, 0, -0.7), grip_r=0.022, holds="support", grip="cradle")
    still = ((0, 0, 0), (0, 0, 0))
    step = math.pi / 3
    kit.clip("fire", {
        "body": [(0.00, *still), (0.04, (0, -0.022, 0.012), (0.24, 0, 0)), (0.14, (0, -0.008, 0.004), (0.09, 0, 0)),
                 (0.26, *still), (0.40, *still)],
        "hammer": [(0.00, (0, 0, 0), (-0.70, 0, 0)), (0.025, *still), (0.16, *still), (0.30, (0, 0, 0), (-0.70, 0, 0)),
                   (0.34, *still), (0.40, *still)],
        # One chamber round is the drum's own sixth, so its end is its beginning.
        "drum": [(0.00, *still), (0.14, *still), (0.30, (0, 0, 0), (0, step, 0)), (0.3999, (0, 0, 0), (0, step, 0)),
                 (0.40, *still)],
    })
    down = -0.78
    c, d = math.cos(down), math.sin(down)
    y, z = DRUM[0] - LONG / 2 - 0.112, DRUM[1] + 0.010
    at = (-0.010, 0.112 + y * c - z * d, -0.010 + y * d + z * c)
    rounds.smith(kit, "heavy").reload(rest, [
        {"part": "rounds", "takes": True, "at": at, "way": (-0.012, -0.090, 0.0),
         "turn": (0.35, 0.31, 0.0), "seat": (0, -0.042, 0), "slips": (0, 0.042, 0), "wide": True}],
        tilt=((0.02, 0.02, 0.05), (0.36, 0.30, 0.0)),
        opens={"barrel": ((0, 0, 0), (down, 0, 0))})


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "heavy_pistol")
    kit.stance = 12.0
    parts(kit)
    hold(kit)
    kit.finish("heavy_pistol", out, turn=Matrix.Rotation(0.05, 4, "Z"))
