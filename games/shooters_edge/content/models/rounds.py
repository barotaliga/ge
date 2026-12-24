# THE AMMUNITION THE MISSION PACKS' AND WOLFENSTEIN'S WEAPONS BROUGHT, the same in a weapon, in the
# hand, on the floor and in the air: its paints, the mine, the charge and the iron grenade. It stands
# beside forge.py, not in it, so a new round leaves every model already baked as it is.
#
# - The MINE: a round iron pan, a painted lid with a brass plunger in its middle, three claws folded
#   under it that hold on to what it lands on.
# - The CHARGE: three capped pipes strapped to a board, a clockwork drum with its key on their front,
#   and the board drawn out below into an iron-shod STAKE: it is planted.
# - The IRON GRENADE: a ball cast in six staves, bound by two hoops, a lever down its side.
#
# ge:summary The rounds of the packs' weapons in the forge style: paints, mine, charge, iron grenade
# ge:keywords mine planted-charge iron-grenade clockwork claws plunger paint ammunition heavy rifle
# ge:keywords fuel verdigris forge builder blender
# ge:skill original-assets held-weapons
import math

import forge

PAINTS = {"mines": (0.055, 0.185, 0.150), "charges": (0.055, 0.185, 0.150),
          "heavy": (0.115, 0.150, 0.200), "rifle": (0.215, 0.235, 0.050),
          "fuel": (0.440, 0.130, 0.018), "belts": (0.420, 0.370, 0.270),
          "pulses": (0.150, 0.035, 0.115), "brands": (0.360, 0.046, 0.016),
          "clusters": (0.300, 0.215, 0.040)}
BURNS = (1.0, 0.36, 0.06)


def smith(kit, ammo):
    """The forge with one of these rounds' paints in it."""
    forge.AMMO.update(PAINTS)
    forge.GLOW.update({"mines": BURNS, "charges": BURNS, "fuel": BURNS})
    return forge.Forge(kit, ammo)


def mine(s, name, loc, r=0.058, claws=0.0, sides=24):
    """A mine lying flat, `loc` the middle of its foot; `claws`: how far they are out, 0 to 1."""
    k = s.kit
    x, y, z = loc

    def turned(part, profile, mat):
        k.lathe(name + part, [(r * a, r * b) for a, b in profile], loc, mat, axis="Z", sides=sides,
                bevel=0.0)

    turned("_pan", [(0, 0), (0.80, 0), (0.97, 0.09), (1.0, 0.20), (1.0, 0.30), (0.93, 0.34), (0, 0.34)], s.iron)
    turned("_lid", [(0, 0.34), (0.86, 0.34), (0.80, 0.44), (0.52, 0.55), (0, 0.58)], s.fresh)
    turned("_hoop", [(0.40, 0.50), (0.50, 0.55), (0.47, 0.63), (0.36, 0.64), (0.30, 0.58)], s.steel)
    turned("_plunger", [(0, 0.55), (0.17, 0.55), (0.17, 0.72), (0.25, 0.75), (0.22, 0.84), (0, 0.87)], s.brass)
    for i in range(0 if k.light else 3):  # from afar its claws are too thin to see
        a = math.pi / 2 + 2 * math.pi * i / 3
        c, d = math.cos(a), math.sin(a)
        out = 0.10 + 0.42 * claws
        k.cable("%s_claw%d" % (name, i), [
            (x + c * r * 0.93, y + d * r * 0.93, z + r * 0.26),
            (x + c * r * (1.02 + out * 0.6), y + d * r * (1.02 + out * 0.6), z + r * 0.30),
            (x + c * r * (1.04 + out), y + d * r * (1.04 + out), z + r * 0.12),
            (x + c * r * (1.00 + out * 0.96), y + d * r * (1.00 + out * 0.96), z - r * 0.02)], r * 0.085,
                s.steel, sides=6 if sides >= 24 else 4)
        s.stud("%s_stud%d" % (name, i), (x - c * r * 0.66, y - d * r * 0.66, z + r * 0.49), r * 0.075)


def charge(s, at=(0, 0, 0), sides=16):
    """A charge upright along +Z, `at` the middle of its pipes' foot: 0.16 m of pipes over 0.14 m of
    stake; the clock's face looks along -Y."""
    k = s.kit
    x, y, z = at
    fine = 1 if sides >= 16 else 0  # in the air: small, no bevels and fewer ticks on its face
    for i, px in enumerate((-0.040, 0.0, 0.040)):
        k.lathe("pipe%d" % i, [(0, 0.012), (0.0175, 0.012), (0.0175, 0.148), (0, 0.148)], (x + px, y, z),
                s.fresh, axis="Z", sides=sides, bevel=0.0)
        for j, dz in enumerate((0.0, 0.140)):
            rim = [(0.0185, dz), (0.0205, dz + 0.003), (0.0205, dz + 0.017), (0.0185, dz + 0.020)]
            k.lathe("cap%d_%d" % (i, j), [(0, dz)] + (rim if fine else [rim[1], rim[2]]) + [(0, dz + 0.020)],
                    (x + px, y, z), s.iron, axis="Z", sides=sides, bevel=0.0)
    k.box("board", (0.118, 0.012, 0.118), (x, y + 0.0225, z + 0.080), s.timber("Z"), bevel=0.0020 * fine)
    down = (math.pi / 2, 0, 0)  # built along Y, stood up: +Y becomes +Z
    s.hull("stake", [(z - 0.112, x, -(y + 0.0100), 0.0120, 0.0120, 0.004), (z + 0.030, x, -(y + 0.0190), 0.0165, 0.0140, 0.004)],
           s.timber("Z"), bevel=0.0018 * fine, rot=down)
    s.hull("shoe", [(z - 0.150, x, -(y + 0.0080), 0.0012, 0.0012, 0.0004), (z - 0.106, x, -(y + 0.0100), 0.0136, 0.0136, 0.004),
                    (z - 0.092, x, -(y + 0.0110), 0.0140, 0.0140, 0.004)], s.iron, bevel=0.0014 * fine, rot=down)
    for i, dz in enumerate((0.044, 0.112)):  # two straps round the pipes and the board
        s.hull("strap%d" % i, [(z + dz - 0.007, x, -(y + 0.0045), 0.0625, 0.0275, 0.016),
                               (z + dz + 0.007, x, -(y + 0.0045), 0.0625, 0.0275, 0.016)], s.leather,
               bevel=0.0012 * fine, rot=(math.pi / 2, 0, 0))
    # The clock: a brass drum strapped to the pipes' front, its key standing out, a hand on its face.
    k.lathe("clock", [(0, 0), (0.0300, 0), (0.0315, 0.004), (0.0315, 0.018), (0.0285, 0.0215), (0.0265, 0.0190),
                      (0, 0.0190)], (x, y - 0.0165, z + 0.078), s.brass, axis="Y", sides=24 if fine else 12, bevel=0.0,
            rot=(math.pi, 0, 0))
    k.cyl("face", 0.0262, 0.0012, (x, y - 0.0360, z + 0.078), s.dark, axis="Y", sides=24 if fine else 12, bevel=0.0)
    for i in range(8 if fine else 1):
        a = i * math.pi / 4
        k.box("tick%d" % i, (0.0022, 0.0012, 0.0062), (x + 0.0205 * math.sin(a), y - 0.0370,
                                                      z + 0.078 + 0.0205 * math.cos(a)), s.steel, bevel=0.0,
              rot=(0, a, 0))
    k.box("key_stem", (0.0062, 0.026, 0.0062), (x, y - 0.0480, z + 0.078), s.steel, bevel=0.0)
    for sx in (-1, 1):
        k.tube("key%d" % sx, 0.0125, 0.0068, 0.0052, (x + sx * 0.0125, y - 0.0600, z + 0.078), s.steel, axis="Y",
               sides=14 if fine else 8, bevel=0.0)


def iron(s, at=(0, 0, 0), r=0.040, pulled=False, sides=24):
    """The iron grenade, its ball's middle at `at`, the neck and the lever up +Z."""
    k = s.kit
    x, y, z = at
    ball = [(r * math.sin(t), -r * 1.06 * math.cos(t)) for t in [math.pi * i / 10 for i in range(11)]]
    ball[0], ball[-1] = (0, -r * 1.06), (0, r * 1.06)
    k.lathe("core", [(0.93 * a, 0.95 * b) for a, b in ball], at, s.dark, axis="Z", sides=sides, bevel=0.0)
    # Six staves lying on the ball, a gap between them that shows it dark.
    for i in range(6):
        a = i * math.pi / 3
        pts = []
        for j in range(7):
            t = math.radians(34 + 112 * j / 6)
            pts.append((r * math.sin(t), -r * 1.06 * math.cos(t)))
        half = 0.36
        import bmesh
        bm = bmesh.new()
        rows = []
        for q, h in pts:
            row = []
            for (f, lift) in ((-half, 0.94), (-half * 0.72, 1.07), (half * 0.72, 1.07), (half, 0.94)):
                row.append(bm.verts.new((x + q * lift * math.cos(a + f), y + q * lift * math.sin(a + f),
                                         z + h * lift)))
            rows.append(row)
        for p, q in zip(rows, rows[1:]):
            for m in range(3):
                bm.faces.new((p[m], p[m + 1], q[m + 1], q[m]))
        k._add("stave%d" % i, bm, s.fresh if i % 2 == 0 else s.iron, 0.0)
    for i, h in enumerate((-0.36, 0.36)):
        q = math.sqrt(1 - (h / 1.06) ** 2) * r
        k.tube("hoop%d" % i, q * 1.12, q * 0.94, r * 0.17, (x, y, z + h * r), s.steel, axis="Z", sides=sides,
               bevel=0.0)
    k.lathe("neck", [(0, r * 0.90), (r * 0.42, r * 0.90), (r * 0.42, r * 1.16), (r * 0.32, r * 1.20),
                     (r * 0.32, r * 1.52), (0, r * 1.52)], at, s.brass, axis="Z", sides=16, bevel=0.0)
    if pulled:
        k.lathe("spark", [(0, r * 1.46), (r * 0.17, r * 1.54), (r * 0.20, r * 1.66), (0, r * 1.84)], at, s.lamp,
                axis="Z", sides=8, bevel=0.0)
        return
    k.cable("lever", [(x + r * 0.10, y, z + r * 1.56), (x + r * 0.62, y, z + r * 1.50), (x + r * 1.10, y, z + r * 1.02),
                      (x + r * 1.28, y, z + r * 0.30), (x + r * 1.24, y, z - r * 0.46)], r * 0.105, s.steel, sides=6)
    k.tube("ring", r * 0.40, r * 0.28, r * 0.12, (x - r * 0.62, y, z + r * 1.34), s.brass, axis="Y", sides=18,
           bevel=0.0)
