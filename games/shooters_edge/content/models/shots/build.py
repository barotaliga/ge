# What our weapons throw, a node each in one file under one picture, in the forge style (../STYLE.md):
# the rocket, the pipe bomb, the hand grenade and the two nails. The nose is +Y; the origin the
# middle of its length, on its axis (the game turns it there). A game unit is 1/56 m here: a round is
# drawn twice as big as it would be beside the gun, so a player can see it coming.
#
# - The rocket is the launcher's own (forge.py's nose and ring) with the rest of it: four iron fins
#   strapped on, a flared throat behind.
# - The pipe bomb is what stands in the grenade launcher's drum: a domed green nose on a length of
#   iron pipe, a fuse burning at its back.
# - The hand grenade is `grenade.py`'s, the one the hand held.
# - The hook is the grapple's grapnel, and twelve links of its chain are the piece its cable is laid of.
# - The nail is square-forged, all head and point; the heavy one is a railway spike with three fins.
#
# ge:summary The builder of what flies: our rocket, bomb, hand grenade, nails, the grapple's hook and chain
# ge:keywords missile projectile shot_rocket shot_bomb shot_grenade shot_nail shot_spike shot_hook
# ge:keywords shot_links grapnel chain pipe-bomb
# ge:keywords fins fuse forge builder blender in-flight
# ge:skill original-assets held-weapons
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "view"), os.path.join(HERE, "..")]

import ge_asset  # noqa: E402
import forge  # noqa: E402
import grapnel  # noqa: E402
import grenade  # noqa: E402
import weapon_kit as wk  # noqa: E402

TEXTURE = (1024, 1024)


def rocket(s):
    """0.36 m long, 0.036 in the body's radius."""
    k, r, back = s.kit, 0.036, -0.180
    s.rocket("rocket", (0, -0.040, 0), r, 0.220, sides=14)
    k.lathe("motor", [(0, back + 0.022), (r * 0.80, back + 0.022), (r * 0.86, back + 0.030),
                      (r * 0.86, -0.030), (0, -0.030)], (0, 0, 0), s.iron, sides=12, bevel=0.0)
    k.lathe("throat", [(r * 0.36, back + 0.030), (r * 0.44, back + 0.030), (r * 0.62, back + 0.016),
                       (r * 0.98, back), (r * 0.86, back), (r * 0.40, back + 0.026)], (0, 0, 0), s.steel,
            sides=12, bevel=0.0)
    for y in (back + 0.052, -0.062):
        k.lathe("strap%d" % (y > -0.1), [(r * 0.8, y - 0.005), (r * 1.00, y - 0.005), (r * 1.00, y + 0.005),
                                        (r * 0.8, y + 0.005)], (0, 0, 0), s.brass, sides=12, bevel=0.0)
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2
        c, d = math.cos(a), math.sin(a)
        blade = [(-0.060, 0.028), (-0.104, 0.072), (-0.166, 0.078), (-0.158, 0.050), (-0.140, 0.028)]
        wedge(s, "fin%d" % i, blade, 0.0060, c, d, s.dark)


def wedge(s, name, line, thick, c, d, mat):
    """A plate `thick` across, its outline `line` [(y, out)...] standing out along (c, d) in x, z."""
    import bmesh
    bm = bmesh.new()
    sides = []
    for t in (-0.5, 0.5):
        ox, oz = -d * thick * t, c * thick * t
        sides.append([bm.verts.new((c * out + ox, y, d * out + oz)) for y, out in line])
    n = len(line)
    bm.faces.new(sides[0])
    bm.faces.new(list(reversed(sides[1])))
    for k in range(n):
        bm.faces.new((sides[0][k], sides[1][k], sides[1][(k + 1) % n], sides[0][(k + 1) % n]))
    s.kit._add(name, bm, mat, 0.0)


def bomb(s):
    """0.18 m long, 0.034 in radius, the fuse 0.03 more."""
    r, back = 0.034, -0.085
    s.bomb("bomb", (0, back, 0), r, 0.180, sides=18)
    s.hull("cord", [(back + d, 0, 0, r * 0.96, r * 0.96, r * 0.54) for d in (0.106, 0.121)], s.cord,
           bevel=0.0)
    s.kit.cable("fuse", [(0.010, back + 0.004, 0), (0.012, back - 0.010, 0.002), (0.004, back - 0.020, 0.007),
                         (-0.006, back - 0.028, 0.003)], 0.0050, s.cord, sides=8)
    s.kit.lathe("spark", [(0, -0.008), (0.0070, -0.004), (0.0080, 0), (0.0060, 0.005), (0, 0.008)],
                (-0.007, back - 0.030, 0.003), s.lamp, sides=8, bevel=0.0)


def nail(s):
    """0.20 m: a square shank drawn out to its point, a hammered head."""
    s.hull("nail", [(-0.092, 0, 0, 0.0085, 0.0085, 0.003), (0.030, 0, 0, 0.0075, 0.0075, 0.003),
                    (0.102, 0, 0, 0.0010, 0.0010, 0.0003)], s.steel, bevel=0.0)
    s.hull("head", [(-0.102, 0, 0, 0.0140, 0.0140, 0.006), (-0.096, 0, 0, 0.0210, 0.0210, 0.009),
                    (-0.089, 0, 0, 0.0190, 0.0190, 0.008)], s.iron, bevel=0.0)


def spike(s):
    """0.28 m: thicker, its head domed, a painted collar, three short fins behind."""
    s.hull("spike", [(-0.110, 0, 0, 0.0135, 0.0135, 0.005), (0.050, 0, 0, 0.0120, 0.0120, 0.004),
                     (0.144, 0, 0, 0.0012, 0.0012, 0.0004)], s.steel, bevel=0.0)
    s.hull("head", [(-0.138, 0, 0, 0.0130, 0.0130, 0.006), (-0.128, 0, 0, 0.0240, 0.0240, 0.010),
                    (-0.112, 0, 0, 0.0240, 0.0240, 0.010)], s.iron, bevel=0.0)
    s.hull("collar", [(-0.050, 0, 0, 0.0170, 0.0170, 0.007), (-0.026, 0, 0, 0.0170, 0.0170, 0.007)],
           s.fresh, bevel=0.0)
    for i in range(3):
        a = math.pi / 2 + i * 2 * math.pi / 3
        wedge(s, "fin%d" % i, [(-0.052, 0.008), (-0.108, 0.036), (-0.112, 0.008)], 0.0050,
              math.cos(a), math.sin(a), s.dark)


def hook(s):
    """The grapple's grapnel (`grapnel.py`), 0.27 m: its point a hand ahead of the origin, which stands on
    the wall it bites; the ring the chain ends at 10 units behind."""
    grapnel.grapnel(s, "hook", (0, -0.016, 0), size=1.25, shank=0.120)


def links(s):
    """Twelve links of its chain, one step of client/chain.hpp long (30 units): the next twelve reach on."""
    s.kit.light, light = True, s.kit.light
    half = 15 / 56
    grapnel.chain(s, "links", (0, -half, 0), (0, half, 0), 12, 0.0046, s.iron)
    s.kit.light = light


SHOTS = (("shot_rocket", "rockets", rocket), ("shot_bomb", "bombs", bomb),
         ("shot_grenade", "bombs", grenade.thrown), ("shot_nail", "nails", nail),
         ("shot_spike", "nails", spike), ("shot_hook", None, hook), ("shot_links", None, links))


def lay_all(kit):
    """Every round, each a stride along X from the last: small, so nothing of them is left out."""
    for i, (name, ammo, make) in enumerate(SHOTS):
        with kit.lay(name, (i * 0.5, 0, 0)):
            kit.light = False
            shift, kit.shift = kit.shift, (0, 0, 0)
            s = forge.Forge(kit, ammo) if ammo else forge.Forge(kit)
            kit.uneven = 0.0006
            first = len(kit.parts)
            make(s)
            for part in kit.parts[first:]:
                part.data.transform(wk.Matrix.Translation(shift))
            kit.light, kit.shift = True, shift


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "shots")
    lay_all(kit)
    kit.finish_set("shots", out, TEXTURE)
