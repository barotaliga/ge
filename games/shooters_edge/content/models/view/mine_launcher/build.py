# The mine launcher's builder (held weapon 17), in the forge style (../../STYLE.md): a SLING for iron
# plates. Mines lie flat on each other in an open cage over the lock; the lowest slides onto a bed as
# wide as itself, and a steel bow across the front, drawn by its cord, throws it like a plate. Its
# outline: a stack behind, a bow before.
#
# THE CLIP `fire`: the bow springs forward with the cord, then the cocking bar draws it back.
#
# ge:summary The mine launcher's Blender builder: the caged stack, the bed, the steel bow, the clip
# ge:keywords mine-launcher sling bow stack cage bed cocking forge builder blender clip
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

BED_Z = 0.074  # the bed's floor
STACK_Y = 0.058
R = 0.056
PITCH = 0.0385
BOW = ((0.196, 0.0052), (0.142, 0.0048), (0.092, 0.0044))  # each leaf's reach and its thickness


def parts(kit):
    s = rounds.smith(kit, "mines")
    s.block("body", -0.095, 0.150, 0.034, 0.030, 0.034, s.dark, cut=0.013, nose=0.010, tail=0.016)
    s.plate("side", -0.076, 0.024, 0.012, 0.056, 0.0305, cut=0.013)
    s.tail("tail", -0.0965, 0.0480, 0.0190, 0.0100)
    s.strap("strap", 0.120, 0.034, 0.030, 0.034, 0.013, width=0.016)
    # The bed: a plank with an iron lip down each side, on a rail under it.
    s.block("rail", 0.140, 0.352, 0.040, 0.0150, 0.0190, s.iron, cut=0.007, nose=0.008, bevel=0.0024)
    s.hull("bed", [(-0.020, 0, BED_Z - 0.006, 0.0600, 0.0065, 0.004), (0.250, 0, BED_Z - 0.006, 0.0600, 0.0065, 0.004),
                   (0.352, 0, BED_Z - 0.006, 0.0300, 0.0065, 0.004)], s.wood, bevel=0.0016)
    for sx in (-1, 1):
        s.block("lip%d" % sx, -0.024, 0.248, BED_Z + 0.004, 0.0052, 0.0135, s.iron, cut=0.003, cx=sx * 0.0635,
                nose=0.005, bevel=0.0018)
        for i in range(2 if kit.light else 4):
            s.rivet("lip_r%d_%d" % (sx, i), (sx * 0.0690, 0.000 + i * (0.222 if kit.light else 0.074), BED_Z + 0.003),
                    "X" if sx > 0 else "-X")
    for i, y in enumerate((0.176, 0.232)[kit.light:]):
        s.block("tie%d" % i, y - 0.007, y + 0.007, BED_Z - 0.0145, 0.0640, 0.0040, s.iron, cut=0.002, bevel=0.0012)
    # The cage: three posts and two hoops round the stack, a lid of leather over it.
    top = BED_Z + 0.012 + 3 * PITCH
    for i in range(3):
        a = math.pi / 2 + math.pi / 3 + 2 * math.pi * i / 3
        kit.box("post%d" % i, (0.0150, 0.0065, 3 * PITCH + 0.006),
                ((R + 0.0085) * math.cos(a), STACK_Y + (R + 0.0085) * math.sin(a), BED_Z + 0.006 + 1.5 * PITCH),
                s.dark, bevel=0.0014, rot=(0, 0, a + math.pi / 2))
    for i, z in enumerate((BED_Z + 0.022, top)):
        kit.tube("hoop%d" % i, R + 0.0135, R + 0.0040, 0.0125, (0, STACK_Y, z), s.iron, axis="Z", sides=20 if kit.light else 36,
                 bevel=0.0016)
        for j in range(3):
            a = math.pi / 2 + math.pi / 3 + 2 * math.pi * j / 3
            s.stud("hoop_r%d_%d" % (i, j), ((R + 0.0135) * math.cos(a), STACK_Y + (R + 0.0135) * math.sin(a), z),
                   0.0046)
    with kit.group("stack"):
        for i in range(kit.light, 3):  # the lowest is behind the hoop
            rounds.mine(s, "mine%d" % i, (0, STACK_Y, BED_Z + 0.002 + i * PITCH), R)
    # The bow: three steel leaves lashed on across the front, its cord drawn back to the lock.
    y0 = 0.300
    s.block("yoke", y0 - 0.026, y0 + 0.026, BED_Z - 0.030, 0.0260, 0.0230, s.dark, cut=0.010, bevel=0.0026)
    with kit.group("bow", pivot=(0, y0, BED_Z - 0.030)):
        for sx in (-1, 1):
            for j, (reach, thick) in enumerate(BOW[:1] if kit.light else BOW):
                pts = [(sx * t * reach, y0 + 0.012 + j * 0.0060 - 0.062 * (t * reach / 0.196) ** 2, BED_Z - 0.030)
                       for t in (0.10, 0.4, 0.7, 1.0)]
                for m, (a, b) in enumerate(zip(pts, pts[1:])):
                    mid = [(p + q) / 2 for p, q in zip(a, b)]
                    dx, dy = b[0] - a[0], b[1] - a[1]
                    kit.box("leaf%d_%d_%d" % (sx, j, m), (math.hypot(dx, dy) + 0.004, thick, 0.0250 - 0.003 * j - 0.002 * m),
                            mid, s.steel, bevel=0.0012, rot=(0, 0, math.atan2(dy, dx)))
            s.block("clip%d" % sx, y0 - 0.022, y0 + 0.030, BED_Z - 0.030, 0.0060, 0.0165, s.iron, cut=0.004,
                    cx=sx * 0.0700, bevel=0.0016)
            tip = (sx * 0.194, y0 - 0.050, BED_Z - 0.030)
            kit.box("tip%d" % sx, (0.012, 0.018, 0.030), tip, s.iron, bevel=0.0022, rot=(0, 0, -sx * 0.55))
    with kit.group("cord"):
        for sx in (-1, 1):
            kit.cable("cord%d" % sx, [(sx * 0.194, y0 - 0.056, BED_Z - 0.028), (sx * 0.110, y0 - 0.112, BED_Z - 0.004),
                                      (sx * 0.066, y0 - 0.142, BED_Z + 0.008), (sx * 0.020, y0 - 0.160, BED_Z + 0.010)],
                      0.0042, s.cord, sides=8)
        s.block("pusher", y0 - 0.170, y0 - 0.152, BED_Z + 0.011, 0.0440, 0.0100, s.iron, cut=0.004, bevel=0.0018)
        s.block("pusher_pad", y0 - 0.153, y0 - 0.146, BED_Z + 0.011, 0.0380, 0.0082, s.leather, cut=0.003, bevel=0.0012)
    with kit.group("next"):
        rounds.mine(s, "load", (0, y0 - 0.088, BED_Z + 0.001), R)
    # The cocking bar on the right.
    with kit.group("lever", pivot=(0.036, 0.020, 0.036)):
        kit.box("arm", (0.0070, 0.120, 0.0125), (0.0380, 0.074, 0.040), s.steel, bevel=0.0018, rot=(0.10, 0, 0))
        kit.cyl("knob", 0.0095, 0.034, (0.0520, 0.130, 0.046), s.brass, axis="X", sides=18, bevel=0.002)
    s.lashing("cord_wrap", 0.196, 0.222, 0.036, 0.0160, 0.0195, 0.007)
    s.grip(-0.004)
    s.foregrip(0.206, 0.024, length=0.100)
    s.stock(-0.085, 0.036, length=0.160)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    rest = (0, 0.206, -0.036)
    kit.anchor("support", rest)
    kit.hand("l", holds="support", centre=rest, axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019,
             index_curl=1.0)
    still = ((0, 0, 0), (0, 0, 0))
    gone = (0, 0.55, 0.02)
    kit.clip("fire", {
        "body": [(0.00, *still), (0.05, (0, -0.014, 0.004), (0.06, 0, 0)), (0.20, *still), (0.58, *still)],
        "cord": [(0.00, *still), (0.03, (0, 0.120, 0), (0, 0, 0)), (0.07, (0, 0.104, 0), (0, 0, 0)),
                 (0.22, (0, 0.106, 0), (0, 0, 0)), (0.48, *still), (0.58, *still)],
        "next": [(0.00, *still, 1.0), (0.03, gone, (0, 0, 0), 1.0), (0.031, gone, (0, 0, 0), 0.02),
                 (0.30, (0, -0.154, 0), (0, 0, 0), 0.02), (0.36, (0, -0.154, 0), (0, 0, 0), 1.0),
                 (0.52, *still, 1.0), (0.58, *still, 1.0)],
        "lever": [(0.00, *still), (0.20, *still), (0.34, (0, 0, 0), (0.55, 0, 0)), (0.50, *still), (0.58, *still)],
    })
    # A fresh stack set into the cage from above.
    rounds.smith(kit, "mines").reload(rest, [
        {"part": "stack", "takes": True, "at": (-0.066, STACK_Y, BED_Z + 0.060), "way": (-0.030, -0.010, 0.140),
         "turn": (0.30, 0.30, 0.0)}], tilt=((0.02, -0.02, -0.03), (0.16, 0.20, 0.0)))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "mine_launcher")
    kit.stance = 35.0
    parts(kit)
    hold(kit)
    kit.finish("mine_launcher", out, turn=Matrix.Rotation(0.06, 4, "Z"))
