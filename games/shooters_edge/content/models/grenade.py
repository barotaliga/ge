# THE HAND GRENADE, the same in the hand (view/hand_grenade), on the floor (arms) and in the air
# (shots): a short wooden haft with an iron can on its end, four painted plates strapped round the
# can so it breaks into them, a cord out of the haft's foot to pull it by.
#
# ge:summary The hand grenade's shape, shared by the hand, the floor and the one in the air
# ge:keywords hand-grenade stick-grenade haft plates pull-cord fuse forge builder blender
# ge:skill original-assets held-weapons
import math


def body(s, at=(0, 0, 0), pulled=False):
    """Along +Y from the haft's foot at `at`, 0.236 m long; `pulled`: its cord drawn and burning."""
    k = s.kit
    x, y, z = at
    rough = pulled or k.light  # seen from afar: sharp edges and a cord of one piece

    def ring(d, half, cut=0.45):
        return (y + d, x, z, half, half, half * cut)

    s.hull("haft", [ring(0.006, 0.0125), ring(0.020, 0.0145), ring(0.070, 0.0120), ring(0.128, 0.0140)],
           s.timber("Y"), bevel=0.0 if rough else 0.0012)
    s.hull("foot", [ring(0.0, 0.0135), ring(0.004, 0.0165), ring(0.020, 0.0165)], s.iron, bevel=0.0 if rough else 0.0012)
    if rough:
        s.hull("cord", [ring(0.100, 0.0165), ring(0.118, 0.0165)], s.cord, bevel=0.0)
    else:
        s.lashing("cord", y + 0.100, y + 0.118, z, 0.0135, 0.0135, 0.0060, cx=x)
    s.hull("neck", [ring(0.120, 0.0180), ring(0.136, 0.0220)], s.dark, bevel=0.0 if rough else 0.0014)
    s.hull("can", [ring(0.134, 0.0290, 0.6), ring(0.140, 0.0320, 0.6), ring(0.222, 0.0320, 0.6),
                   ring(0.230, 0.0260, 0.6)], s.dark, bevel=0.0 if rough else 0.0016)
    # The plates, and the two straps over them.
    for i in range(8):
        a = i * math.pi / 4
        c, d = math.cos(a), math.sin(a)
        out = 0.0322
        k.box("plate%d" % i, (0.0044, 0.060, 0.0205), (x + c * out, y + 0.181, z + d * out),
              s.fresh if i % 2 == 0 else s.iron, bevel=0.0 if rough else 0.0012, rot=(0, -a, 0))
    for i, d in enumerate((0.160, 0.202)):
        s.hull("strap%d" % i, [ring(d - 0.0045, 0.0366, 0.6), ring(d + 0.0045, 0.0366, 0.6)], s.steel,
               bevel=0.0 if rough else 0.0010)
    s.hull("crown", [ring(0.228, 0.0190, 0.6), ring(0.236, 0.0150, 0.6)], s.brass, bevel=0.0 if rough else 0.0012)
    if pulled:
        k.lathe("spark", [(0, -0.008), (0.0070, -0.004), (0.0080, 0), (0.0060, 0.004), (0, 0.006)],
                (x, y - 0.003, z), s.lamp, sides=8, bevel=0.0)
    else:
        k.cable("pull", [(x, y + 0.004, z), (x + 0.002, y - 0.008, z - 0.002), (x + 0.004, y - 0.014, z - 0.010)],
                0.0026, s.cord, sides=8)
        k.tube("pull_ring", 0.0105, 0.0070, 0.0040, (x + 0.004, y - 0.014, z - 0.020), s.brass, axis="X",
               sides=20, bevel=0.0 if rough else 0.0008)


def thrown(s):
    """The one in the air: its middle at the origin."""
    body(s, (0, -0.136, 0), pulled=True)
