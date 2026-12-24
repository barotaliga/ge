# The powers' sculpt: what makes a player more than the rest for a while, each a few parts as signed
# distances with a material a point (kit/sdf.py), in the sculpt's frame: x toward the front, y left,
# z up, centimetres, standing on z = 0 with its middle over the origin; 2.5 cm is one game unit.
#
# THE IDEA. The warden's world has no magic and no machines, only things a smith, a tanner and a
# sailor could make, and each of these is the plainest thing that does what the power does: a sledge
# hits harder, a shield stops what comes, a cloak with nobody in it is a man not seen, a diver's
# helmet keeps the water out, a bellows breathes, a bell with its tongue tied is quiet, a pair of
# boots runs, a flask hung to drip heals slowly, a fire balloon flies, a door goes elsewhere. What
# makes them powers is that something in each has begun to burn, in the light its carrier will wear.
#
# ge:summary The powers' sculpt: maul, shield, empty cloak, diver's helm, bellows, bell, boots, balloon
# ge:keywords item pickup power-up quad invulnerable invisible haste regeneration flight teleporter medkit
# ge:keywords rebreather silencer sculpt sdf maul shield cloak bellows bell boots balloon door
# ge:skill original-assets assets

import numpy as np

from fittings import (BRASS, COWL, DARK, EDGE, GLASS, GLOW, GUNMETAL, IRON, LEATHER, PLATE, QUILT, SOLE, STRAP,
                      WOOD, WRAP, Part, arc, buckle, lathe, lying, tube, vial)
from sdf import (Clay, Frame, ball, box, cloud, dot, egg, join, limb, noise, poly, ring, rod, slab, smooth,
                 unit, v)
from shapes import band, barrel, dents, rolled


def turned(p):
    """How far from the upright axis, and which way."""
    return np.hypot(p[:, 0], p[:, 1]), np.arctan2(p[:, 1], p[:, 0])


def spoke(a, count, r, at=0.0):
    """The distance along a circle of radius `r` to the nearest of `count` even directions."""
    k = 2 * np.pi / count
    return np.abs((a - at + k / 2) % k - k / 2) * r


# ---- what more than one game lays down ----


def power_damage(p):
    """A sledge stood on its face, its haft up: the head is split, and the split burns."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    # The head: a block with its long corners off, spread at both faces by the blows it gave.
    flare = 1.8 * smooth(15, 27, np.abs(y)) + dents(p, 7.0, 0.9, 5)
    hx, hz = 13.5 + flare, 14.0 + flare
    q = np.stack([np.abs(x) - hx, np.abs(z - 16.5) - hz, np.abs(y) - 27.5], 1)
    head = np.maximum(q.max(1), (q[:, 0] + q[:, 1]) * 0.7071 + 4.2) - 0.4
    c.add(head, IRON)
    # The split: it wanders over the head from face to face and burns to its depth.
    wander = 5.0 * (cloud(p, 14.0, 4, 3) - 0.5)
    a = np.abs(z - 17 + 0.35 * y * np.sign(x) + 3.4 * wander) - 1.25 * smooth(27, 16, np.abs(y))
    b = np.abs(y + 7 * np.sign(x) - 0.5 * (z - 16) + 3.0 * wander) - 0.95 * smooth(17, 7, np.abs(z - 16.5))
    split = np.minimum(a, b)
    c.carve(np.maximum(split, -head - 3.2), GLOW)
    # An iron band shrunk on either side of the haft to keep it whole a little longer.
    for s in (-1, 1):
        c.add(band(head, np.abs(y - s * 19.5) - 2.3, 1.3, 0.4, under=0.8), EDGE)
        for sx in (-1, 1):
            c.add(ball(p, (sx * 16.0, s * 19.5, 16.5), 1.5), BRASS)
    # The haft, wedged through it, bound in leather where a hand goes.
    haft = np.maximum(np.hypot(x / 1.15, y) - 3.2 - 0.5 * np.sin(z * 0.11) - 0.3 * (noise(p, 5.0, 3) - 0.5), np.abs(z - 45) - 38)
    c.add(haft, WOOD)
    c.add(lathe(p, (0, 0, 0), [(0, 29), (6.4, 29), (6.8, 31), (5.4, 34.5), (4.4, 36.0), (0, 36)], 0.4), IRON)
    wind = 0.45 * np.abs(np.sin(z * 0.95 + 0.5 * np.arctan2(y, x)))
    c.add(np.maximum(np.hypot(x / 1.1, y) - 4.0 - wind, np.abs(z - 68) - 10.5), LEATHER)
    for zz in (57.2, 78.8):
        c.add(ring(p, (0, 0, zz), 4.0, 1.0), STRAP)
    c.add(lathe(p, (0, 0, 0), [(0, 79), (4.0, 79), (5.6, 81.5), (5.6, 84.5), (3.6, 87.2), (0, 87.8)], 0.4), IRON)
    # A thong through its end, hanging.
    c.add(tube(p, [(4.6, 2.4, 83), (8.4, 4.0, 79), (9.2, 4.4, 71), (8.0, 3.0, 65), (6.0, 0.6, 71), (4.8, -1.4, 81)], 0.75), STRAP)
    return c.done()


def power_ward(p):
    """A round shield on edge in a claw of iron: quartered paint, a rim that has turned blades, and
    at its boss a coal nothing has put out."""
    c = Clay(p)
    q = p - v(0, 0, 50.0)
    r, a = np.hypot(q[:, 1], q[:, 2]), np.arctan2(q[:, 2], q[:, 1])
    nick = 1.1 * smooth(0.70, 0.86, noise(np.stack([a * 5.5, a * 0, a * 0 + 2], 1), 1.0, 6))
    R = 37.0 - nick
    dome = q[:, 0] - 8.5 * (1 - (r / 37.0) ** 2) + 2.0 + dents(p, 7.0, 0.8, 8) * smooth(36, 28, r)
    c.add(np.maximum(np.abs(dome + 1.3) - 1.5, r - R + 1), PLATE)
    # The back is boards under leather.
    c.add(np.maximum(np.abs(dome + 3.4) - 0.9, r - R + 2.2), WOOD)
    c.add(np.hypot(r - R + 0.6, (dome + 1.6) * 0.72) - 2.3, IRON)
    # Eight straps from the boss to the rim, riveted.
    s = spoke(a, 8, r, np.pi / 8)
    c.add(band(dome - 0.1, np.maximum(s - 1.5 - 0.035 * r, np.maximum(r - R + 1.5, 9 - r)), 1.1, 0.35, under=0.8), IRON)
    c.add(np.maximum(np.hypot(s, r - 32.0) - 1.25, np.abs(dome - 0.9) - 1.2), BRASS)
    c.add(np.maximum(np.hypot(s, r - 19.5) - 1.15, np.abs(dome - 0.9) - 1.2), BRASS)
    # The boss: a coal behind six claws.
    coal = egg(q, (7.0, 0, 0), (8.2, 9.6, 9.6))
    c.add(coal, GLOW)
    c.add(np.hypot(r - 10.6, q[:, 0] - 6.6) - 2.3, IRON)
    claw = np.maximum(spoke(a, 6, r, 0.2) - 2.1 + 0.13 * (10 - r), 3.4 - r)
    c.add(band(coal, np.maximum(claw, 6.0 - q[:, 0]), 1.2, 0.4, under=0.8), IRON)
    # Behind: the arm's strap and the hand's grip.
    for yy, w in ((9.5, 2.2), (-11.0, 1.7)):
        loop = np.hypot((q[:, 0] + 0.5) * 1.6, q[:, 2]) - 11.0
        c.add(np.maximum(np.maximum(np.abs(loop) - 0.9, np.abs(q[:, 1] - yy) - w), q[:, 0] + 0.5), LEATHER)
    c.add(rod(p, (-5.6, -11, 48.0), (-5.6, -11, 52.0), 0.6, 0.2), LEATHER)
    # The foot: two iron claws hold the rim, on a ring.
    c.add(np.hypot(np.hypot(p[:, 0], p[:, 1] * 0.72) - 13.0, p[:, 2] - 1.8) - 1.8, IRON)
    for s in (-1, 1):
        for sx in (-1, 1):
            c.add(tube(p, [(sx * 10.0, s * 11.5, 1.8), (sx * 7.6, s * 13.5, 7.5), (sx * 4.4 - 0.6, s * 15.5, 15.0), (sx * 3.6 + 0.2, s * 16.6, 21.0)], 1.7), IRON, 1.2)
    c.add(tube(p, [(-4, -14, 9.5), (-1, 0, 8.6), (-4, 14, 9.5)], 1.6), IRON, 1.0)
    return c.done()


def cloak_shape(p):
    """The empty cloak's outer surface: folds hanging from the shoulders, a hood drawn forward."""
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    a = np.arctan2(y, x)
    fold = 1.7 * smooth(58, 22, z) * np.sin(9 * a + 1.6 * np.sin(2 * a) + 0.02 * z) + 0.8 * smooth(62, 30, z) * np.sin(17 * a + 1)
    body = barrel(p, np.minimum(z, 74), [(0, 0.0, 24.0, 30.0), (14, 0.0, 21.0, 26.5), (34, -0.5, 16.0, 21.5), (50, -1.0, 13.0, 20.5), (58, -1.5, 10.5, 17.0), (66, -1.0, 8.0, 9.0),
                          (74, 0.0, 7.0, 7.0)], 2.1)
    body = np.maximum(body, z - 70)
    hood = egg(p, (0.5, 0, 74.5), (13.5, 11.8, 14.5))
    peak = limb(p, (-6, 0, 82), (-15.5, 0, 76.5), 6.5, 2.2)
    brow = egg(p, (6.0, 0, 77.5), (10.5, 9.8, 11.5))
    whole = join(join(join(hood, peak, 5.0), brow, 4.0), body, 7.0)
    return whole - fold + 0.6 * (noise(p, 8.0, 5) - 0.5)


def power_veil(p):
    """A hooded cloak that stands with nobody in it, going out from the hem up."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    a = np.arctan2(y, x)
    d = cloak_shape(p)
    # Eaten from below: tongues reach up between the folds, and their edges burn pale.
    eaten = z - 2.5 - 17.0 * smooth(0.36, 0.72, cloud(p * v(1, 1, 0.42), 9.0, 12, 3)) - 2.0 * np.sin(5 * a + 1.0)
    face = np.hypot((y) / 7.4, (z - 74.5) / 9.6) - 1
    face = np.maximum(face * 7.4, 3.0 - x)
    front = np.maximum(np.abs(y) - 1.2 - 0.13 * np.maximum(56 - z, 0), np.maximum(2 - x, z - 58))
    shell = np.maximum(d, -d - 1.7)
    cloth = np.maximum(np.maximum(shell, -eaten), np.maximum(-face, -front))
    c.add(cloth, COWL)
    c.dye((np.abs(cloth - c.d) < 1e-3) & (eaten < 1.7) & (z < 40), GLOW)
    # Nothing in it: a dark that has the cloak's shape, a hand smaller.
    c.add(np.maximum(d + 1.3, np.maximum(14.0 - z + 6 * (noise(p, 6, 9) - 0.5), -eaten + 1.5)), DARK)
    c.carve(np.maximum(np.minimum(face, front) + 0.4, -d - 4.5), DARK)
    # The hood's stitched edge, the clasp and its chain.
    c.add(np.maximum(np.abs(face) - 1.1, np.abs(d) - 1.5), STRAP)
    mantle = np.maximum(np.abs(z - 53.5 + 0.10 * np.abs(y) + 1.4 * np.sin(9 * a)) - 7.0, -front - 0.2)
    c.add(band(d, mantle, 1.5, 0.5, under=0.8), COWL)
    c.add(band(d, np.maximum(np.abs(mantle + 0.8) - 0.9, -front), 1.9, 0.4, under=0.6), STRAP)
    for s in (-1, 1):
        c.add(egg(p, (13.6, s * 5.0, 56.5), (1.8, 3.2, 3.6)), BRASS)
    chain = np.abs(np.sin(y * 1.5)) * 0.35
    c.add(tube(p, [(14.6, -4.4, 56), (15.6, -2.0, 53.6), (15.9, 0, 52.9), (15.6, 2.0, 53.6), (14.6, 4.4, 56)], 0.75) - chain, EDGE)
    # The iron rod and foot it was left on, seen under the hem.
    c.add(limb(p, (-3, 0, 1), (-3, 0, 62), 1.5, 1.5), IRON)
    for t in (0.3, 2.4, 4.5):
        c.add(tube(p, [(-3, 0, 6.5), (-3 + 9 * np.cos(t), 9 * np.sin(t), 3.6), (-3 + 15 * np.cos(t), 15 * np.sin(t), 1.2)], 1.3), IRON, 0.8)
    return c.done()


def power_suit(p):
    """A diver's helmet on its breastplate: beaten brass, three barred windows, air still in it."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    r, a = turned(p)
    # The breastplate: it sits on the shoulders, dips before and behind, its collar bolted.
    corselet = barrel(p, z, [(0, 0.0, 26.0, 36.0), (8, 0.0, 24.5, 34.0), (18, 0.0, 20.5, 27.5), (26, 0.0, 17.5, 19.0), (32, 0, 17.0, 17.5)], 2.3) + dents(p, 7.0, 0.9, 14)
    hem = 2.0 + 7.0 * smooth(12, 33, np.abs(y)) - z
    c.add(np.maximum(np.maximum(corselet, -corselet - 2.4), np.maximum(hem, z - 30)), BRASS)
    c.add(np.maximum(corselet + 1.6, np.maximum(5.0 + 6 * smooth(12, 33, np.abs(y)) - z, z - 30)), DARK)
    c.add(rolled(corselet - 0.2, hem + 0.8, 1.7), LEATHER)
    c.add(lathe(p, (0, 0, 0), [(0, 27.5), (21.0, 27.5), (21.8, 29.5), (21.0, 32.5), (0, 32.5)], 0.5), IRON)
    k = spoke(a, 10, 19.2, np.pi / 10)
    c.add(np.maximum(np.hypot(k, r - 19.2) - 1.5, np.abs(z - 33.2) - 1.5), BRASS)
    # The helmet, its seam, and the windows: thick glass in a ring, bars over it.
    helm = egg(p, (0, 0, 54.0), (22.0, 21.0, 24.5)) + dents(p, 8.0, 1.0, 15)
    c.add(np.maximum(helm, 31 - z), BRASS)
    c.add(band(helm, np.maximum(np.abs(y) - 1.7, z * 0 - (z - 58) + 8), 0.9, 0.35, under=0.8), IRON)
    for at, way, big in (((19.0, 0, 55.5), (1, 0, 0.02), 11.0), ((3.5, 18.6, 56.0), (0.18, 1, 0.06), 7.6), ((3.5, -18.6, 56.0), (0.18, -1, 0.06), 7.6)):
        q = lying(p, at, way)
        rr = np.hypot(q[:, 0], q[:, 1])
        c.carve(np.maximum(rr - big + 0.6, np.abs(q[:, 2] - 2) - 5), DARK)
        c.add(np.maximum(np.maximum(rr - big - 1.2, big - 1.7 - rr), np.abs(q[:, 2] - 1.0) - 3.6), IRON)
        c.add(egg(q, (0, 0, -0.6), (big - 1.0, big - 1.0, 3.6)), GLOW)
        w = np.arctan2(q[:, 1], q[:, 0])
        c.add(np.maximum(np.hypot(spoke(w, 6, big - 0.3, 0.5), rr - big + 0.3) - 1.15, np.abs(q[:, 2] - 4.9) - 0.9), BRASS)
        for b in ((-1, 0, 1) if big > 9 else (-0.5, 0.5)):
            c.add(rod(q, (-big, b * big * 0.46, 5.0), (big, b * big * 0.46, 5.0), 0.85, 0.2), IRON)
    # Its crown valve, and the air hose off the back, cut through.
    c.add(lathe(p, (-2, 0, 0), [(0, 76), (5.6, 76), (5.6, 79.0), (3.4, 80.0), (3.4, 83.5), (0, 84)], 0.4), IRON)
    c.add(rod(p, (-2, -6.5, 85.0), (-2, 6.5, 85.0), 1.7, 0.6), BRASS)
    hose = tube(p, [(-19.5, 6, 62), (-26, 7.5, 62), (-31, 10, 57), (-33, 12.5, 47), (-31.5, 15.5, 36), (-33, 19, 25), (-36, 21, 17)], 2.9)
    s = z * 1.5 + x * 0.9
    c.add(np.maximum(hose - 0.45 * np.sin(s), 17.5 - z + 0.8 * np.sin(y * 2)), STRAP)
    c.add(rod(p, (-19, 6, 62), (-24.5, 7.0, 62), 4.0, 0.8), IRON)
    b = Frame((23.5, 0, 14.5), x=(0, 1, 0), z=(0.93, 0, 0.35)).into(p)
    buckle(c, b, 4.6, 3.4)
    c.add(band(corselet, np.maximum(np.abs(z - 14.0) - 2.4, -x), 1.0, 0.35, under=0.8), LEATHER)
    return c.done()


# ---- what one game alone lays down ----


def power_breath(p):
    """A bellows stood on its tail, its pleats full, a hose from its nose to a mouthpiece."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    # A teardrop seen from the front, pleated between two boards.
    out2 = np.stack([y, z], 1)
    drop = np.minimum(np.hypot(y, z - 27.0) - 21.0, poly(out2, [(-19.5, 34.5), (-4.0, 62.0), (4.0, 62.0), (19.5, 34.5), (0, 20)]))
    drop = join(np.hypot(y, z - 27.0) - 21.0, drop, 3.0)
    wedge = 11.5 * smooth(66, 20, z) + 3.0
    pleat = 2.8 * np.abs(((x / (wedge * 0.40)) % 1.0) - 0.5) * 2
    c.add(np.maximum(drop + 1.6 + pleat, np.abs(x) - wedge), LEATHER)
    for s in (-1, 1):
        f = np.abs(s * x - wedge - 0.6) - 1.5
        c.add(slab(drop, s * x - wedge - 0.8, 1.6, 0.6), WOOD)
        c.add(np.maximum(np.abs(drop + 1.6) - 1.4, f - 0.5), IRON)
        k = spoke(np.arctan2(z - 27.0, y), 12, 20)
        c.add(np.maximum(np.hypot(k, drop + 1.6) - 0.9, f - 1.2), BRASS)
        c.add(np.maximum(np.abs(y) - 2.2, np.maximum(np.maximum(8 - z, z - 58), f - 0.4)), IRON)
    # The valve in the front board: a leather flap over a burning breath.
    q = lying(p, (15.4, 0, 31.0), (1, 0, 0.18))
    rr = np.hypot(q[:, 0], q[:, 1])
    c.add(np.maximum(np.maximum(rr - 8.2, 5.6 - rr), np.abs(q[:, 2]) - 2.6), IRON)
    c.add(np.maximum(rr - 5.8, np.abs(q[:, 2]) - 1.0), GLOW)
    for t in (0, np.pi / 2):
        c.add(limb(q, (-6 * np.cos(t), -6 * np.sin(t), 1.6), (6 * np.cos(t), 6 * np.sin(t), 1.6), 0.8, 0.8), IRON)
    # Its two feet are the handles; it leans on nothing.
    for s in (-1, 1):
        c.add(tube(p, [(s * 11, 0, 12), (s * 14, 0, 5), (s * 17.0, 0, 1.8), (s * 21, 0, 1.8)], 2.1), WOOD, 1.0)
    c.add(limb(p, (0, -14, 2.0), (0, 14, 2.0), 2.0, 2.0), IRON)
    c.add(limb(p, (0, 0, 2.0), (0, 0, 9.0), 2.0, 2.6), IRON, 1.0)
    # The nose, and the hose round to the front.
    c.add(lathe(p, (0, 0, 0), [(0, 56), (6.2, 56), (6.2, 60), (4.2, 63), (3.4, 72), (0, 72)], 0.4), IRON)
    path = [(0, 0, 70), (0, 1, 78), (3, 4, 84), (8, 9, 86), (13, 15, 82), (16.5, 20.5, 73), (18.5, 24, 62), (20, 25.5, 52)]
    along = z * 1.7 + x * 1.2 + y * 0.8
    c.add(tube(p, path, 2.5) - 0.4 * np.sin(along), STRAP)
    m = lying(p, (20.4, 26.0, 51.0), (0.35, 0.10, -1))
    c.add(lathe(m, (0, 0, 0), [(0, -2), (3.8, -2), (4.2, 1), (3.6, 4), (6.4, 9), (7.4, 12), (5.6, 12.4), (0, 7.4)], 0.4), BRASS)
    c.add(np.hypot(np.hypot(m[:, 0], m[:, 1]) - 6.8, m[:, 2] - 12) - 1.4, LEATHER)
    return c.done()


def power_hush(p):
    """A bell whose tongue has been bound in rag and tied off: it leans on it, and cannot ring."""
    c = Clay(p)
    tip = Frame((-5.0, 0, 6.5), x=(np.cos(0.36), 0, np.sin(0.36)), z=(-np.sin(0.36), 0, np.cos(0.36)))
    q = tip.into(p)
    r, a = turned(q)
    z = q[:, 2]
    wall = [(0, 51.0), (9.0, 50.4), (14.0, 47.6), (16.0, 42.0), (17.2, 32.0), (19.6, 20.0), (23.6, 9.0), (28.4, 1.5), (28.6, 0.0),
            (25.6, 0.0), (20.6, 9.0), (16.4, 20.0), (14.0, 32.0), (12.4, 42.0), (9.0, 46.0), (0, 47.0)]
    c.add(lathe(q, (0, 0, 0), wall, 0.3) + dents(p, 6.0, 0.6, 3), GUNMETAL)
    for zz, rr, s in ((44.5, 15.8, 0.75), (41.5, 16.4, 0.75), (13.0, 22.2, 0.9), (9.5, 23.8, 0.9), (4.0, 27.4, 1.3)):
        c.add(ring(q, (0, 0, zz), rr, s), EDGE)
    # The crown it hung by.
    c.add(lathe(q, (0, 0, 0), [(0, 50), (7.0, 50), (7.0, 53.0), (5.6, 54.5), (0, 54.5)], 0.4), IRON)
    for s in (-1, 1):
        c.add(tube(q, [(0, s * 5.0, 53), (0, s * 7.0, 58), (0, s * 4.6, 63.5), (0, 0, 65.0)], 1.9), IRON, 0.6)
    # Rope round its waist, over a band of felt, knotted in front, an end hanging.
    side = 0.6 * np.sin(z * 0.3)
    c.add(np.maximum(np.maximum(r - 20.2 + 0.20 * (z - 24) - 0.4 * noise(q, 4, 6), 14.8 - r), np.abs(z - 26.0 + side) - 6.4), QUILT)
    for i, zz in enumerate((21.8, 25.4, 29.0)):
        lay = 0.35 * np.sin(a * 24 + z * 1.6)
        c.add(np.hypot(r - 21.4 + 0.18 * (zz - 24), z - zz - 0.8 * np.sin(a + i)) - 1.65 - lay, WRAP)
    c.add(egg(q, (22.8, 1.0, 25.0), (3.4, 4.4, 4.0)), WRAP, 1.0)
    c.add(tube(q, [(23.6, 3.0, 24), (26.0, 6.0, 18), (27.4, 7.4, 10), (30.6, 8.6, 3.0)], 1.35) - 0.3 * np.sin(z * 2.4), WRAP)
    c.add(tube(q, [(23.6, -1.5, 24), (25.4, -4.4, 19), (27.0, -5.0, 13.5)], 1.35) - 0.3 * np.sin(z * 2.4), WRAP)
    # The tongue: a ball of rag as big as the mouth lets out.
    rag = egg(p, (13.0, 0, 9.4), (11.0, 11.5, 9.2)) - 0.7 * np.sin(p[:, 1] * 0.7 + p[:, 2] * 0.5 + 2 * np.sin(p[:, 0] * 0.2)) - 0.8 * (noise(p, 4.5, 7) - 0.5)
    c.add(rag, WRAP)
    for d in ((0.25, 0.9, 0.35), (0.3, -0.75, 0.6)):
        n = unit(d)
        c.add(band(rag, np.abs(dot(p - v(13, 0, 9.4), n)) - 1.0, 1.0, 0.4, under=0.6), STRAP)
    c.add(limb(q, (0, 0, 46), (4, 0, 8), 1.8, 1.8), IRON)
    return c.done()


def boot(c, q, seed):
    """One boot, its heel's middle over q's origin, the toe along +x."""
    x, y, z = q[:, 0], q[:, 1], q[:, 2]
    shaft = barrel(q, z, [(0, -1.0, 7.0, 6.2), (9, -0.6, 7.6, 6.4), (16, -0.5, 7.0, 6.2), (30, -1.6, 8.6, 7.8), (40, -2.0, 9.4, 8.6), (46, -2.4, 10.0, 9.0)], 2.1)
    leg, shaft = shaft, np.maximum(shaft, z - 45 - 2.0 * smooth(-6, 8, x))
    foot = join(egg(q, (9.0, 0, 6.6), (14.0, 7.2, 6.0)), egg(q, (21.0, 0.0, 5.4), (9.6, 7.6, 4.6)), 5.0)
    skin = join(shaft, np.maximum(foot, 2.6 - z), 6.0) - 0.8 * np.sin(z * 0.9 + x * 0.35) * smooth(26, 12, z) * smooth(2, 10, z) * smooth(14, 2, x) + 0.6 * (noise(q, 6.0, seed) - 0.5)
    c.add(skin, LEATHER)
    c.carve(np.maximum(leg + 1.9, 28 - z), DARK)
    c.add(rolled(leg + 0.4, z - 43.6 - 2.0 * smooth(-6, 8, x), 1.5), STRAP)
    # The sole and heel shod with iron, the toe capped, two straps over the instep.
    plan = np.minimum(np.hypot((x - 19.5) / 1.25, y) - 8.6, np.minimum(np.hypot(x + 0.5, y) - 7.6, np.maximum(np.abs(y) - 5.6, np.abs(x - 9) - 10)))
    c.add(slab(plan, z - 1.9, 1.3, 0.5), SOLE)
    c.add(np.maximum(plan - 0.3, np.maximum(np.abs(z - 1.0) - 1.0, 8 - np.abs(x - 11.0))), IRON)
    c.add(band(skin, np.maximum(18.5 - x + 0.10 * y * y * 0.4, 3.0 - z), 1.1, 0.4, under=1.0), IRON)
    c.add(rolled(skin, np.maximum(19.0 - x + 0.04 * y * y, 3.0 - z), 1.0), EDGE)
    for zz, lean in ((14.0, 0.35), (36.0, -0.05)):
        s = np.abs(z - zz - lean * x) - 1.7
        c.add(band(skin, s, 0.95, 0.3, under=0.6), STRAP)
        b = Frame((3.2 if zz < 20 else 0.5, -7.6 if zz < 20 else -9.6, zz + lean * 3), x=(1, 0, lean), z=(0, -1, 0.02)).into(q)
        buckle(c, b, 2.7, 2.4)
    # The spur: an iron yoke round the heel, its wheel a burning star.
    y2 = np.abs(y)
    yoke = np.maximum(np.abs(np.hypot(x * 0.92, y) - 8.6) - 0.9, np.abs(z - 9.5) - 1.5)
    c.add(np.maximum(yoke, x - 3), EDGE)
    c.add(limb(q, (-8, 0, 9.5), (-13.5, 0, 11.0), 1.5, 1.3), EDGE)
    w = q - v(-17.5, 0, 12.0)
    rr, t = np.hypot(w[:, 0], w[:, 2]), np.arctan2(w[:, 2], w[:, 0])
    star = rr - 5.0 - 4.2 * (1 - spoke(t, 8, 1.0) / (np.pi / 8)) ** 1.5
    c.add(np.maximum(star * 0.6, y2 - 1.6), GLOW)
    c.add(np.maximum(rr - 1.9, y2 - 2.8), BRASS)
    # The heat it leaves runs up the heel's seam.
    seam = np.maximum(np.abs(y + 0.8 * np.sin(z * 0.5)) - 0.8 * smooth(40, 14, z), np.maximum(x + 2, np.abs(z - 24) - 13))
    c.carve(np.maximum(seam, -skin - 1.0), GLOW)


def power_haste(p):
    """A pair of boots in mid stride, spurred, the wheels of the spurs still burning."""
    c = Clay(p)
    boot(c, Frame((-3.0, 12.5, 0), x=(1, 0.05, 0), z=(0, 0, 1)).into(p), 3)
    lift = 0.42
    boot(c, Frame((-21.0, -12.5, 7.6), x=(np.cos(lift), -0.05, -np.sin(lift) * 0.92), z=(np.sin(lift), 0, np.cos(lift))).into(p), 7)
    # What the back one treads off from: a cleft stone sole-deep in the ground.
    stone = np.maximum(egg(p, (-15, -13, 0), (15.0, 11.0, 5.4)) - 0.9 * (noise(p, 5, 21) - 0.5), -p[:, 2])
    c.add(stone, IRON)
    return c.done()


def power_regen(p):
    """A flask hung neck down from an iron crook, dripping through a tube into a cup: slow, and it
    does not stop."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    r, a = turned(p)
    c.add(ring(p, (0, 0, 1.9), 20.0, 1.9), IRON)
    for i in range(3):
        t = i * 2 * np.pi / 3 + np.pi
        d = np.array([np.cos(t), np.sin(t)])
        c.add(tube(p, [(20 * d[0], 20 * d[1], 1.9), (14 * d[0] - 5, 14 * d[1], 4.4), (-13 + 3 * d[0], 3 * d[1], 7.5), (-13, 0, 10)], 1.6), IRON, 1.0)
    crook = [(-13, 0, 6), (-13, 0, 72)] + arc(lambda t: (-2.0 - 11.0 * np.cos(np.pi * t), 0, 76.0 + 13.0 * np.sin(np.pi * t)), 9) + [(8.4, 0, 72.5), (4.0, 0, 71.0)]
    c.add(tube(p, crook, 1.75), IRON)
    for zz in (22, 47, 66):
        c.add(ring(p, (-13, 0, zz), 1.6, 1.35), EDGE)
    wind = 0.35 * np.abs(np.sin(z * 1.1))
    c.add(np.maximum(np.hypot(x + 13, y) - 2.4 - wind, np.abs(z - 34) - 9), LEATHER)
    # The flask, belly up in an iron basket.
    big = lathe(p, (4, 0, 0), [(0, 31), (2.4, 31), (2.8, 38), (7.0, 42), (12.4, 48), (13.6, 55), (11.6, 62), (6.0, 66.5), (0, 67)], 0.5)
    c.add(big, GLASS)
    c.dye((big < 0.5) & (z < 60.5) & (z > 37) & (np.abs(big - c.d) < 1e-3), GLOW)
    q = p - v(4, 0, 0)
    ra, aa = turned(q)
    cage = np.maximum(spoke(aa, 6, ra, 0.3) - 1.1, np.maximum(41 - z, z - 67))
    c.add(band(big, cage, 1.1, 0.35, under=0.8), IRON)
    c.add(ring(p, (4, 0, 55.0), 14.3, 1.0), IRON)
    c.add(lathe(p, (4, 0, 0), [(0, 65.6), (6.6, 65.6), (6.6, 68.2), (2.6, 69.5), (2.6, 71.8), (0, 71.8)], 0.4), IRON)
    c.add(ring(p, (4, 0, 39.8), 5.0, 1.2), IRON)
    c.add(ring(p, (4, 0, 32.0), 3.0, 1.1), BRASS)
    # A gut tube, tied, that swings round to the cup; a drop on its way.
    c.add(tube(p, [(4, 0, 32), (4.4, 0.6, 27.5), (6.6, 2.6, 23.4), (7.4, 1.6, 19.5)], 1.15), STRAP)
    c.add(egg(p, (7.5, 1.2, 16.2), (1.5, 1.5, 2.2)), GLOW)
    cup = lathe(p, (6, 0, 0), [(0, 1.0), (7.0, 1.0), (7.4, 2.4), (4.0, 4.0), (6.4, 6.4), (9.4, 13.0), (8.0, 13.2), (6.2, 9.5), (0, 9.5)], 0.35)
    c.add(cup, BRASS)
    c.add(np.maximum(np.hypot(x - 6, y) - 7.4, np.abs(z - 9.6) - 0.9), GLOW)
    c.add(limb(p, (-13, 0, 4), (1, 0, 2.4), 1.6, 1.6), IRON)
    return c.done()


def power_flight(p):
    """A fire balloon small enough to carry: striped cloth, patched, over a brazier in a net."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    r, a = turned(p)
    prof = [(0, 36), (8.0, 36), (12.5, 41), (19.5, 50), (24.5, 60), (25.8, 69), (23.8, 78), (17.0, 86.5), (8.0, 91.0), (0, 92.0)]
    gore = spoke(a, 12, 1.0) / (np.pi / 12)
    skin = lathe(p, (0, 0, 0), prof, 0.3) + 1.6 * gore ** 2 * smooth(36, 55, z) * smooth(93, 80, z) + 0.5 * (noise(p, 7, 2) - 0.5)
    c.add(skin, COWL)
    odd = (np.floor(a / (np.pi / 6) + 0.5) % 2) == 0
    c.dye(odd & (np.abs(skin - c.d) < 1e-3), WRAP)
    c.carve(np.maximum(r - 6.6, z - 46), DARK)
    c.dye((r < 7.4) & (z > 44) & (z < 48), GLOW)
    # Seams sewn over, a net of cord, a patch.
    c.add(band(skin, np.maximum(1.0 - gore, 0) * r * 0.262 * 0 + np.maximum(spoke(a, 12, r, np.pi / 12) - 0.8, 39 - z), 0.6, 0.25, under=0.6), STRAP)
    for zz in (52.0, 69.0, 82.0):
        c.add(band(skin, np.abs(z - zz - 1.2 * np.cos(6 * a)) - 0.75, 1.0, 0.3, under=0.6), WRAP)
    pat = np.maximum(np.abs(y + 9 - 0.2 * (z - 60)) - 5.2, np.abs(z - 60.5) - 4.6)
    c.add(band(skin, np.maximum(pat, -x), 0.7, 0.3, under=0.4), LEATHER)
    c.add(ring(p, (0, 0, 37.4), 8.6, 1.35), IRON)
    c.add(lathe(p, (0, 0, 0), [(0, 90), (4.0, 90), (4.0, 92.6), (0, 93.4)], 0.4), LEATHER)
    # Six cords down to the basket.
    for i in range(6):
        t = i * np.pi / 3 + np.pi / 6
        d = np.array([np.cos(t), np.sin(t)])
        c.add(limb(p, (8.8 * d[0], 8.8 * d[1], 37), (11.4 * d[0], 11.4 * d[1], 13.5), 0.8, 0.8), WRAP)
        c.add(ball(p, (11.6 * d[0], 11.6 * d[1], 13.2), 1.5), BRASS)
    # The basket is woven; the brazier stands in it on three legs.
    weave = 0.55 * np.sin(z * 2.1 + np.pi * (np.floor(a / (np.pi / 12)) % 2)) * smooth(11.6, 10.0, np.abs(z - 7.2) + 5)
    wall = lathe(p, (0, 0, 0), [(0, 0.4), (9.6, 0.4), (12.0, 13.0), (9.8, 13.0), (8.0, 3.0), (0, 3.0)], 0.4) - weave
    c.add(wall, WRAP)
    for zz, rr in ((1.2, 9.8), (13.2, 11.2)):
        c.add(ring(p, (0, 0, zz), rr, 1.3), LEATHER)
    c.add(lathe(p, (0, 0, 0), [(0, 14.0), (3.4, 14.0), (6.4, 17.4), (7.2, 21.0), (6.0, 21.0), (4.6, 18.6), (0, 18.0)], 0.35), IRON)
    for i in range(3):
        t = i * 2 * np.pi / 3
        c.add(limb(p, (4.0 * np.cos(t), 4.0 * np.sin(t), 16), (7.6 * np.cos(t), 7.6 * np.sin(t), 3), 0.9, 0.9), IRON)
    flame = r - (5.4 * smooth(35, 19, z) + 0.2) - 0.9 * np.sin(3 * a + z * 0.55) * smooth(16, 24, z)
    c.add(np.maximum(flame * 0.8, np.maximum(17.5 - z, z - 35 - 1.5 * np.sin(2 * a))), GLOW)
    return c.done()


def carry_door(p):
    """A door that stands by itself, ajar, and what shows through it is not what is behind it."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]

    def arch(w):
        """A doorway `w` half wide, round-headed."""
        return np.where(z > 52, np.hypot(y, z - 52) - w, np.abs(y) - w)

    # The frame: iron, lipped, on two cross feet.
    frame = np.maximum(np.maximum(arch(26.0), -arch(20.0)), -z)
    c.add(slab(frame, x + 1.0, 4.2, 1.0) + dents(p, 7.0, 0.8, 4), IRON)
    c.add(np.hypot(arch(20.4), np.abs(x + 1.0) - 4.0) - 1.1 + np.where(z < 1.5, 50, 0), EDGE)
    c.add(box(p, (-1, 0, 1.9), (4.2, 24, 1.9), 0.8), IRON)
    for s in (-1, 1):
        c.add(box(p, (-1, s * 23.2, 2.4), (15.0, 3.4, 2.4), 1.0), IRON)
        c.add(limb(p, (10.5, s * 23.2, 4), (3.0, s * 23.2, 17), 1.5, 1.5), IRON, 0.8)
        c.add(limb(p, (-12.5, s * 23.2, 4), (-5.0, s * 23.2, 17), 1.5, 1.5), IRON, 0.8)
    t = np.arctan2(z - 52, y)
    for k in range(7):
        w = np.pi * k / 6
        for sx in (-1, 1):
            c.add(ball(p, (-1 + sx * 4.2, 23.0 * np.cos(w), 52 + 23.0 * np.sin(w)), 1.35), BRASS)
    # What is on the other side.
    c.add(np.maximum(np.maximum(arch(20.6), 1.5 - z), np.abs(x + 2.0) - 0.9), GLOW)
    # The door: boards on two iron hinges, stood a third open.
    open_ = 0.95
    d = Frame((2.4, 19.0, 0), x=(np.sin(open_), -np.cos(open_), 0), y=(np.cos(open_), np.sin(open_), 0)).into(p)
    u, n = d[:, 0], d[:, 1]
    leaf = np.where(z > 52, np.hypot(u - 19, z - 52) - 18.6, np.abs(u - 19) - 18.6)
    leaf = np.maximum(leaf, 4.2 - z)
    board = np.abs((u % 7.6) - 3.8) - 3.45
    c.add(np.maximum(slab(leaf, n, 1.7, 0.4), -np.maximum(-board, 1.0 - np.abs(n))), WOOD)
    for zz in (19.0, 50.0):
        iron = np.maximum(np.abs(z - zz) - 2.2 - 1.6 * smooth(26, 33, u) * smooth(36, 33, u), np.maximum(-1 - u, u - 34))
        c.add(slab(iron, n, 2.6, 0.4), IRON)
        for uu in (5, 15, 25):
            for s in (-1, 1):
                c.add(ball(d, (uu, s * 2.6, zz), 1.15), BRASS)
        c.add(rod(p, (2.4, 19.6, zz - 3.6), (2.4, 19.6, zz + 3.6), 2.2, 0.5), EDGE)
    for s in (-1, 1):
        c.add(np.hypot(np.hypot(u - 31.5, z - 35.5) - 3.4, n - s * 3.0) - 0.85, IRON)
        c.add(ball(d, (31.5, s * 2.2, 39.0), 1.6), IRON)
    return c.done()


def carry_case(p):
    """A surgeon's box: boards bound with iron, a grip on top, a barred window on the flask inside."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    shell = box(p, (0, 0, 21.0), (14.0, 27.0, 20.0), 1.4)
    c.add(shell, WOOD)
    c.carve(np.maximum(4.65 - np.abs((z % 10.0) - 5.0), -shell - 0.7), WOOD, fine=True)
    c.carve(np.maximum(np.maximum(np.abs(y) - 12.0, np.abs(z - 21) - 11.5), 2 - x), DARK)
    # Iron: the corners, two bands over the lid, the window's frame.
    ex, ey, ez = 14.0 - np.abs(x), 27.0 - np.abs(y), 20.0 - np.abs(z - 21.0)
    two = np.sort(np.stack([ex, ey, ez], 1), 1)
    c.add(band(shell, two[:, 1] - 3.0, 1.2, 0.4, under=0.8), IRON)
    c.add(band(shell, np.maximum(np.abs(np.abs(y) - 18.6) - 2.0, -1e3), 1.0, 0.35, under=0.8), IRON)
    window = np.maximum(np.abs(y) - 14.2, np.abs(z - 21) - 13.6)
    c.add(np.maximum(np.maximum(window, -np.maximum(np.abs(y) - 11.4, np.abs(z - 21) - 10.9)), np.abs(x - 14.2) - 1.7), IRON)
    for yy in (-1, 1):
        for zz in (9.0, 33.0):
            c.add(ball(p, (15.8, yy * 12.8, zz), 1.2), BRASS)
    for yy in (-5.8, 0.0, 5.8):
        c.add(rod(p, (14.4, yy, 9), (14.4, yy, 33), 1.05, 0.2), IRON)
    vial(c, p - v(6.4, 0, 9.0), 25.0, 7.2, claws=3)
    # The lid's line, its hasp and pin.
    c.carve(np.maximum(np.abs(z - 35.6) - 0.45, -shell - 1.0), DARK, fine=True)
    b = Frame((15.4, 0, 36.4), x=(0, 1, 0), z=(1, 0, 0)).into(p)
    buckle(c, b, 3.4, 2.8)
    # The grip: leather over an iron bow.
    for s in (-1, 1):
        c.add(tube(p, [(0, s * 13.0, 41), (0, s * 13.0, 46.0), (0, s * 9.0, 49.4), (0, 0, 49.8)], 1.6), IRON)
        c.add(rod(p, (0, s * 13.0, 40.6), (0, s * 13.0, 43.0), 3.4, 0.6), IRON)
    c.add(limb(p, (0, -8, 49.6), (0, 8, 49.6), 2.6, 2.6) - 0.3 * np.abs(np.sin(y * 1.5 + x * 0.4)), LEATHER)
    return c.done()


# What each burns in, cool and hot: the light its carrier wears for the damage and the ward (the
# games agree on those two); for the rest, what such a thing would burn with.
BLUE = ((0.010, 0.085, 0.80), (0.20, 0.62, 1.0))
RED = ((0.62, 0.012, 0.010), (1.0, 0.17, 0.085))
PALE = ((0.24, 0.27, 0.42), (0.86, 0.90, 1.0))
GREEN = ((0.020, 0.30, 0.060), (0.42, 0.95, 0.30))
AIR = ((0.030, 0.24, 0.30), (0.40, 0.88, 0.92))
YELLOW = ((0.60, 0.20, 0.004), (1.0, 0.74, 0.16))
STRAW = ((0.46, 0.35, 0.18), (1.0, 0.94, 0.76))  # a dry fire that lifts
DAY = ((0.25, 0.30, 0.37), (1.0, 0.97, 0.88))  # the sky of wherever the door leads

ITEMS = [
    Part("power_damage", power_damage, (-20, -33, -1), (20, 33, 90), 0.75, 2400, "powers", dye=(0.040, 0.105, 0.270), burns=BLUE, roil=6.0),
    Part("power_ward", power_ward, (-18, -42, -1), (22, 42, 91), 0.75, 3400, "powers", dye=(0.170, 0.020, 0.012), burns=RED, roil=5.0),
    Part("power_veil", power_veil, (-32, -36, -1), (32, 36, 93), 0.75, 3600, "powers", dye=(0.052, 0.050, 0.060), burns=PALE, roil=5.0),
    Part("power_suit", power_suit, (-42, -40, -1), (32, 40, 90), 0.75, 3800, "powers", burns=GREEN, roil=6.0),
    Part("power_breath", power_breath, (-25, -26, -1), (32, 38, 92), 0.7, 3200, "powers", burns=AIR),
    Part("power_hush", power_hush, (-36, -32, -1), (40, 32, 74), 0.7, 2800, "powers", dye=(0.090, 0.082, 0.070)),
    Part("power_haste", power_haste, (-46, -27, -1), (32, 26, 62), 0.7, 3800, "tools", burns=YELLOW),
    Part("power_regen", power_regen, (-26, -25, -1), (26, 25, 94), 0.7, 3200, "tools", roil=5.0),
    Part("power_flight", power_flight, (-29, -29, -1), (29, 29, 95), 0.7, 3600, "tools", dye=(0.165, 0.052, 0.020), burns=STRAW, roil=4.5),
    Part("carry_door", carry_door, (-20, -30, -1), (42, 30, 81), 0.75, 2800, "tools", burns=DAY, roil=8.0),
    Part("carry_case", carry_case, (-19, -31, -1), (20, 31, 54), 0.7, 3600, "tools"),
]
