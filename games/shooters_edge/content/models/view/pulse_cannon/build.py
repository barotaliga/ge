# The pulse cannon's builder (held weapon 20), in the forge style (../../STYLE.md): a great HORSESHOE
# lying flat round the muzzle, its two arms reaching past it, wound with brass wire; between its poles
# hangs the ball it is about to throw. Its outline from above: a claw; from the side: short and deep.
#
# THE CLIP `fire`: the whole gun is thrown back, the breech opens and shuts on the next slug.
#
# ge:summary The pulse cannon's Blender builder: the horseshoe magnet, its windings, the clip
# ge:keywords pulse-cannon horseshoe magnet poles windings breech slugs forge builder blender clip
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

BORE_Z = 0.060
ARM = 0.086  # each arm's middle from the bore's axis
BEND_Y = 0.230  # where the horseshoe's bow ends and its arms run straight


def parts(kit):
    s = rounds.smith(kit, "slugs")
    s.block("body", -0.100, 0.130, 0.044, 0.038, 0.046, s.dark, cut=0.017, nose=0.008, tail=0.018)
    s.plate("side", -0.078, 0.036, 0.016, 0.070, 0.0385, cut=0.015)
    s.crest("crest", -0.080, 0.036, 0.0915, 0.0240, rivets=4)
    s.tail("tail", -0.1015, 0.0660, 0.0220, 0.0110)
    s.block("collar", 0.110, 0.170, BORE_Z, 0.0520, 0.0500, s.iron, cut=0.022, nose=0.006, tail=0.006)
    kit.tube("barrel", 0.0360, 0.0270, 0.110, (0, 0.215, BORE_Z), s.steel, sides=32)
    s.collar("muzzle", 0.262, BORE_Z, 0.0270, 0.0400, length=0.034)
    # The horseshoe: square iron, its bow round the barrel, its arms out past it to two bare poles.
    n = 6 if kit.light else 12
    line = [(-ARM, 0.400), (-ARM, 0.330), (-ARM, BEND_Y)]
    line += [(-ARM * math.cos(math.pi * i / n), BEND_Y - ARM * 0.92 * math.sin(math.pi * i / n)) for i in range(1, n)]
    line += [(ARM, BEND_Y), (ARM, 0.330), (ARM, 0.400)]
    import bmesh
    bm = bmesh.new()
    rows = []
    for i, (x, y) in enumerate(line):
        a, b = line[max(0, i - 1)], line[min(len(line) - 1, i + 1)]
        dx, dy = b[0] - a[0], b[1] - a[1]
        L = math.hypot(dx, dy)
        nx, ny = -dy / L, dx / L
        rows.append([bm.verts.new((x + nx * u, y + ny * u, BORE_Z + v)) for u, v in (
            (-0.0170, -0.0150), (-0.0170, 0.0150), (-0.0110, 0.0215), (0.0110, 0.0215), (0.0170, 0.0150),
            (0.0170, -0.0150), (0.0110, -0.0215), (-0.0110, -0.0215))])
    for p, q in zip(rows, rows[1:]):
        for k in range(8):
            bm.faces.new((p[k], p[(k + 1) % 8], q[(k + 1) % 8], q[k]))
    bm.faces.new(rows[0])
    bm.faces.new(list(reversed(rows[-1])))
    kit._add("shoe", bm, s.paint, 0.0024)
    for sx in (-1, 1):
        s.block("pole%d" % sx, 0.386, 0.436, BORE_Z, 0.0205, 0.0250, s.steel, cut=0.007, cx=sx * ARM, nose=0.004,
                bevel=0.0024)
        turns = 3 if kit.light else 9
        for i in range(turns):  # brass wire wound round each arm
            y = 0.262 + 0.092 * (i + 0.5) / turns
            w = 0.092 / turns * 0.5
            s.hull("wire%d_%d" % (sx, i), [(y - w, sx * ARM, BORE_Z, 0.0180, 0.0225, 0.008),
                                           (y, sx * ARM, BORE_Z, 0.0225, 0.0270, 0.010),
                                           (y + w, sx * ARM, BORE_Z, 0.0180, 0.0225, 0.008)], s.brass, bevel=0.0)
        for i, y in enumerate((0.254, 0.362)[kit.light:]):
            s.block("keeper%d_%d" % (sx, i), y - 0.005, y + 0.005, BORE_Z, 0.0250, 0.0290, s.iron, cut=0.010,
                    cx=sx * ARM, bevel=0.0014)
        # The lead from the breech to the winding.
        with kit.detail():
            kit.cable("lead%d" % sx, [(sx * 0.036, 0.100, 0.082), (sx * 0.062, 0.124, 0.100),
                                      (sx * 0.092, 0.176, 0.104), (sx * ARM, 0.236, 0.090), (sx * ARM, 0.258, 0.082)],
                      0.0052, s.cord, sides=8)
    # What it throws, hanging between the poles: plum light in dark glass, in a steel ring.
    glass = s.jarred((0.050, 0.010, 0.045), (1.0, 0.36, 0.86), 15.0)
    with kit.group("ball", pivot=(0, 0.352, BORE_Z)):
        kit.lathe("ball", [(0.030 * math.sin(math.pi * i / 10) if 0 < i < 10 else 0.0,
                            -0.030 * math.cos(math.pi * i / 10)) for i in range(11)], (0, 0.352, BORE_Z), glass,
                  sides=12 if kit.light else 24, bevel=0.0)
        kit.tube("ball_ring", 0.0355, 0.0290, 0.0085, (0, 0.352, BORE_Z), s.iron, axis="Z",
                 sides=16 if kit.light else 28, bevel=0.0014)
    # The slugs, three in a clip on the left, and the breech's handle on the right.
    with kit.group("slugs"):
        s.block("clip", -0.004, 0.092, 0.046, 0.0062, 0.0300, s.iron, cut=0.004, cx=-0.0470, bevel=0.002)
        for i in range(2 if kit.light else 3):
            s.slug("slug%d" % i, (-0.0620, 0.010 + i * 0.034, 0.018), 0.0145, 0.072, axis="Z", sides=8 if kit.light else 16)
    with kit.group("handle", pivot=(0.040, 0.0, 0.060)):
        kit.cyl("bar", 0.0070, 0.050, (0.0580, -0.012, 0.062), s.steel, axis="X", sides=16)
        kit.cyl("knob", 0.0125, 0.026, (0.0880, -0.012, 0.062), s.wood, axis="X", sides=18, bevel=0.003)
    s.block("arm", 0.110, 0.262, BORE_Z - 0.0560, 0.0160, 0.0110, s.dark, cut=0.005, bevel=0.002)
    s.grip(-0.002)
    s.foregrip(0.206, BORE_Z - 0.0640, length=0.094)
    s.stock(-0.092, 0.044, length=0.150)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    rest = (0, 0.206, BORE_Z - 0.122)
    kit.anchor("support", rest)
    kit.hand("l", holds="support", centre=rest, axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019,
             index_curl=1.0)
    still = ((0, 0, 0), (0, 0, 0))
    kit.clip("fire", {
        "body": [(0.00, *still), (0.05, (0, -0.030, 0.008), (0.09, 0, 0)), (0.28, *still), (0.78, *still)],
        "ball": [(0.00, *still, 1.0), (0.03, (0, 0.10, 0), (0, 0, 0), 0.02), (0.45, (0, 0, 0), (0, 0, 0), 0.02),
                 (0.70, *still, 1.12), (0.78, *still, 1.0)],
        "handle": [(0.00, *still), (0.26, *still), (0.36, (0, -0.052, 0), (0, 0, 0)), (0.54, *still), (0.78, *still)],
    })
    rounds.smith(kit, "slugs").reload(rest, [
        {"part": "slugs", "takes": True, "at": (-0.078, 0.044, 0.050), "way": (-0.110, 0.0, -0.010),
         "turn": (0.30, 0.20, 0.0)}], tilt=((0.02, -0.01, -0.02), (0.10, 0.24, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "pulse_cannon")
    kit.stance = 34.0
    parts(kit)
    hold(kit)
    kit.finish("pulse_cannon", out, turn=Matrix.Rotation(0.05, 4, "Z"))
