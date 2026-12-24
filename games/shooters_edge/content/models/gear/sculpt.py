# The gear's sculpt: what a player carries to last longer or to carry more, each a few parts as signed
# distances with a material a point (kit/sdf.py), in the sculpt's frame: x toward the front, y left,
# z up, centimetres, standing on z = 0 with its middle over the origin; 2.5 cm is one game unit.
#
# THE IDEA. As for the powers, the plainest thing of the warden's world that does the job. What eats
# cells to stop a blow from the front is a fire screen, and what stops one from every side an iron
# parasol. What leaves a man able to bear more is a cuff that feeds an ember into his arm, or a stove
# to come home to. What lets him carry more is a yoke with two pails, and what carries everything a
# pack-frame.
#
# ge:summary The gear's sculpt: fire screen, iron parasol, ember cuff, stove, yoke and pails, pack-frame
# ge:keywords item pickup power-screen power-shield adrenaline ancient-head bandolier ammo-pack backpack
# ge:keywords sculpt sdf screen parasol cuff stove yoke pail pack-frame
# ge:skill original-assets assets

import numpy as np

from fittings import (BRASS, COWL, DARK, EDGE, GLASS, GLOW, GUNMETAL, IRON, LEATHER, MAIL, PLATE, STRAP, WOOD,
                      WRAP, Part, arc, buckle, lathe, tube, vial)
from sdf import Clay, Frame, ball, box, egg, limb, noise, poly, ring, rod, slab, smooth, unit
from shapes import band, dents


def turned(p):
    """How far from the upright axis, and which way."""
    return np.hypot(p[:, 0], p[:, 1]), np.arctan2(p[:, 1], p[:, 0])


def lamp(c, q, r):
    """A cell's light: a glass ball in an iron cage, about q's origin, its cage's ribs upright."""
    c.add(ball(q, (0, 0, 0), r), GLASS)
    c.dye(np.abs(ball(q, (0, 0, 0), r) - c.d) < 1e-3, GLOW)
    for k in range(3):
        t = np.pi * k / 3 + 0.3
        side = np.abs(q[:, 0] * np.sin(t) - q[:, 1] * np.cos(t))
        c.add(np.hypot(np.hypot(q[:, 0] * np.cos(t) + q[:, 1] * np.sin(t), q[:, 2]) - r - 0.5, side) - 0.95, IRON)
    for s in (-1, 1):
        c.add(rod(q, (0, 0, s * r), (0, 0, s * (r + 2.6)), r * 0.55, 0.6), BRASS)
    return c


def guard_screen(p):
    """A fire screen of three leaves, mail in iron frames, a cell's lamp hung on the middle one."""
    c = Clay(p)

    def leaf(q, half, top, crown):
        y, z = q[:, 1], q[:, 2]
        head = top + crown * np.sqrt(np.maximum(1 - (y / half) ** 2, 0))
        plan = np.maximum(np.maximum(np.abs(y) - half, z - head), 7 - z)
        c.add(slab(plan + 1.5, q[:, 0], 0.7, 0.2), MAIL)
        c.add(np.hypot(plan + 1.6, q[:, 0]) - 2.0 + dents(q, 6.0, 0.6, 5), IRON)
        c.add(slab(np.maximum(plan + 1.0, np.abs(z - top * 0.52) - 1.9), q[:, 0], 1.4, 0.4), IRON)
        for s in (-1, 1):
            for side in (-1, 1):
                c.add(ball(q, (side * 1.6, s * (half - 1.6), top * 0.52), 1.4), BRASS)
            c.add(limb(q, (0, s * (half - 2), 8), (0, s * (half - 2), 1.8), 1.9, 2.4), IRON)

    leaf(p, 17.0, 60.0, 11.0)
    for s in (-1, 1):
        turn = 0.92
        f = Frame((0, s * 18.6, 0), x=(s * np.cos(turn), -np.sin(turn), 0), y=(np.sin(turn), s * np.cos(turn), 0)).into(p)
        # The side leaves come toward the front.
        g = np.stack([f[:, 0], f[:, 1] - 12.6, f[:, 2]], 1)
        leaf(g, 12.2, 50.0, 7.0)
        for zz in (17.0, 42.0):
            c.add(rod(p, (0.4, s * 18.4, zz - 3.4), (0.4, s * 18.4, zz + 3.4), 2.6, 0.5), EDGE)
    # The lamp hangs from the middle leaf's crown on a hook, before the mail.
    c.add(tube(p, [(0, 0, 70), (3.0, 0, 73.5), (8.0, 0, 73.0), (9.6, 0, 68.0)], 1.5), IRON)
    lamp(c, p - np.array([9.6, 0, 56.5], dtype=np.float32), 8.2)
    return c.done()


def guard_parasol(p):
    """An iron parasol stood open on a millstone's foot, a cell's lamp under its ribs."""
    c = Clay(p)
    z = p[:, 2]
    r, a = turned(p)
    k = np.pi / 4
    way = (a + k / 2) % k - k / 2
    # Eight plates, each a little hollow between two ribs, its rim scalloped.
    t = np.clip(r / 41.0, 0, 1.2)
    sag = 1 - (way / (k / 2)) ** 2
    top = 86.0 - 25.0 * t ** 1.9 - 2.6 * sag * t
    rim = r - 41.0 + 4.6 * sag
    skin = (z - top) * 0.80
    plate = np.maximum(np.maximum(skin - 0.5 + dents(p, 7.0, 0.7, 9), -skin - 2.2), rim)
    c.add(plate, PLATE)
    c.add(np.hypot(np.maximum(np.abs(way) * r, 0), skin + 0.4) - 1.5 + np.maximum(rim - 1.0, 0), IRON)
    c.add(np.hypot(rim, skin + 0.6) - 1.35, EDGE)
    for i in range(8):
        w = (i + 0.5) * k
        c.add(ball(p, (41.6 * np.cos(w), 41.6 * np.sin(w), 60.4), 2.0), BRASS)
        # Its stretchers.
        c.add(limb(p, (3.0 * np.cos(w), 3.0 * np.sin(w), 45.0), (25.0 * np.cos(w), 25.0 * np.sin(w), 74.0), 1.05, 1.05), IRON)
    c.add(lathe(p, (0, 0, 0), [(0, 83), (5.0, 83), (3.4, 87), (1.8, 92), (0, 93.5)], 0.3), IRON)
    # The pole goes down through the lamp's cage to the foot.
    c.add(rod(p, (0, 0, 4), (0, 0, 85), 2.3, 0.2), WOOD)
    c.add(lathe(p, (0, 0, 0), [(0, 42.4), (4.6, 42.4), (4.6, 47.6), (0, 47.6)], 0.4), IRON)
    q = p - np.array([0, 0, 31.0], dtype=np.float32)
    c.add(egg(q, (0, 0, 0), (8.4, 8.4, 9.4)), GLASS)
    c.dye(np.abs(egg(q, (0, 0, 0), (8.4, 8.4, 9.4)) - c.d) < 1e-3, GLOW)
    side = np.abs((a + np.pi / 6) % (np.pi / 3) - np.pi / 6) * r
    c.add(np.hypot(egg(q, (0, 0, 0), (8.4, 8.4, 9.4)) - 0.5, side) - 1.0, IRON)
    for zz in (20.8, 41.2):
        c.add(rod(p, (0, 0, zz - 1.4), (0, 0, zz + 1.4), 5.2, 0.6), BRASS)
    c.add(lathe(p, (0, 0, 0), [(0, 0.3), (18.0, 0.3), (18.6, 3.0), (17.4, 6.0), (6.0, 7.0), (4.2, 11.0), (0, 11.0)], 0.5) - 0.7 * (noise(p, 4, 3) - 0.5), GUNMETAL)
    c.add(ring(p, (0, 0, 3.4), 18.6, 1.3), IRON)
    return c.done()


def heal_cuff(p):
    """An arm-cuff stood on its hinge, its two halves closing on a flask that feeds through it."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    mid = 25.0
    r, t = np.hypot(y, (z - mid) * 0.96), np.arctan2(z - mid, y)
    gap = 7.6 - np.where(z > mid, np.abs(y), 99)
    shell = np.maximum(np.maximum(np.abs(r - 21.6) - 1.5, np.abs(x) - 10.5), gap)
    c.add(shell + dents(p, 6.0, 0.6, 2), IRON)
    c.add(np.maximum(np.maximum(np.abs(r - 19.2) - 1.2, np.abs(x) - 11.4), gap), LEATHER)
    for s in (-1, 1):
        c.add(np.maximum(np.hypot(r - 22.6, x - s * 10.0) - 1.6, gap), EDGE)
        # Screws that fit it to the arm.
        for w in (0.25, 2.89):
            d = np.array([0, np.cos(w), np.sin(w)])
            at = np.array([0, 0, mid])
            c.add(rod(p, at + d * 22, at + d * 27.4, 2.6, 0.5), BRASS)
            c.add(rod(p, at + d * 27, at + d * 29.0 , 4.2, 0.6), IRON)
    # Rivets along the rims.
    for k in range(12):
        w = np.pi * (k + 0.5) / 6
        if np.cos(w) ** 2 < 0.13 and np.sin(w) > 0:
            continue
        for s in (-1, 1):
            c.add(ball(p, (s * 6.2, 23.2 * np.cos(w), mid + 24.1 * np.sin(w)), 1.25), BRASS)
    # The hinge is what it stands on.
    c.add(rod(p, (-12.0, 0, 3.4), (12.0, 0, 3.4), 3.4, 0.7), EDGE)
    c.add(box(p, (0, 0, 1.2), (11.0, 10.0, 1.2), 0.5), IRON)
    # Two jaws take the flask by its cup.
    for s in (-1, 1):
        c.add(box(p, (0, s * 9.4, 45.4), (5.4, 2.4, 4.6), 0.9), IRON)
        c.add(rod(p, (0, s * 10.8, 45.6), (0, s * 14.2, 45.6), 2.0, 0.4), BRASS)
    vial(c, p - np.array([0, 0, 40.5], dtype=np.float32), 31.0, 8.4, claws=4)
    # What it feeds through: a needle down into where the arm goes.
    c.add(limb(p, (0, 0, 41.0), (0, 0, 28.0), 2.2, 0.7), BRASS)
    return c.done()


def heal_hearth(p):
    """A little stove on four feet, its door barred on the fire, its pipe crooked, a kettle on it."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    # The belly: a round drum, fuller in the middle.
    r = np.hypot(x, y)
    belly = lathe(p, (0, 0, 0), [(0, 9.5), (15.0, 9.5), (18.4, 14), (20.6, 23), (20.4, 32), (17.6, 41), (15.4, 44), (0, 44)], 0.5)
    c.add(belly + dents(p, 7.0, 0.8, 6), IRON)
    for zz, rr in ((11.6, 17.0), (41.4, 17.6)):
        c.add(ring(p, (0, 0, zz), rr, 1.3), EDGE)
    c.add(lathe(p, (0, 0, 0), [(0, 43.4), (18.6, 43.4), (19.2, 45.4), (18.2, 47.0), (0, 47.6)], 0.4), IRON)
    for k in range(4):
        w = np.pi / 4 + k * np.pi / 2
        d = np.array([np.cos(w), np.sin(w)])
        c.add(tube(p, [(14 * d[0], 14 * d[1], 12), (19.5 * d[0], 19.5 * d[1], 7.5), (18.6 * d[0], 18.6 * d[1], 3.4), (21.5 * d[0], 21.5 * d[1], 1.9)], 2.0), IRON, 1.0)
    # The mouth, arched, its bars and frame.
    arch = np.where(z > 27, np.hypot(y, z - 27) - 9.0, np.maximum(np.abs(y) - 9.0, 17 - z))
    c.carve(np.maximum(np.maximum(arch, 8 - x), -belly - 6.5), DARK)
    coals = egg(p, (11.5, 0, 17.5), (8.0, 9.5, 7.0)) - 1.6 * (noise(p, 3.6, 5) - 0.5)
    tongue = np.hypot(y - 0.8 * np.sin(z * 0.4), (x - 13.0) * 1.2) - 6.8 * smooth(35, 19, z)
    c.add(np.maximum(np.minimum(coals, np.maximum(tongue * 0.8, 17 - z)), arch + 0.3), GLOW)
    front = np.abs(belly - 0.6)
    c.add(np.maximum(np.abs(arch) - 1.7, np.maximum(front - 1.5, -x)), EDGE)
    for yy in (-4.4, 0, 4.4):
        c.add(np.maximum(np.hypot(y - yy, belly - 0.8) - 1.0, np.maximum(arch, -x)), IRON)
    c.add(np.maximum(np.hypot(z - 25.0, belly - 0.9) - 0.9, np.maximum(arch, -x)), IRON)
    c.add(ball(p, (22.6, 11.4, 25.0), 2.0), BRASS)
    # The pipe, from the back of the lid, a knee in it, a hat on it.
    c.add(tube(p, [(-8.0, 5.0, 44), (-8.0, 5.0, 61), (-13.0, 9.0, 68), (-13.0, 9.0, 82)], 4.6), GUNMETAL)
    for a_, b_ in (((-8, 5, 47.0), (-8, 5, 49.4)), ((-8, 5, 58.4), (-8, 5, 60.8)), ((-13, 9, 69.4), (-13, 9, 71.8))):
        c.add(rod(p, a_, b_, 5.7, 0.5), EDGE)
    for k in range(3):
        w = k * 2 * np.pi / 3 + 0.4
        c.add(limb(p, (-13 + 4.2 * np.cos(w), 9 + 4.2 * np.sin(w), 81), (-13 + 4.6 * np.cos(w), 9 + 4.6 * np.sin(w), 88), 0.8, 0.8), IRON)
    c.add(lathe(p, (-13, 9, 0), [(0, 87.0), (8.4, 87.0), (7.0, 89.4), (0, 92.6)], 0.4), IRON)
    # The kettle.
    q = p - np.array([6.5, -5.5, 47.4], dtype=np.float32)
    c.add(lathe(q, (0, 0, 0), [(0, 0), (8.0, 0), (9.0, 3.4), (7.4, 8.4), (4.0, 10.4), (0, 10.8)], 0.4), BRASS)
    c.add(ball(q, (0, 0, 12.2), 1.7), WOOD)
    c.add(tube(q, [(5.6, -4.0, 4.0), (9.0, -6.6, 6.4), (10.8, -8.0, 10.4)], 1.5), BRASS, 1.0)
    c.add(tube(q, arc(lambda s: (0.0, 7.4 * np.cos(np.pi * s), 8.0 + 10.0 * np.sin(np.pi * s)), 10), 0.95), IRON)
    return c.done()


def pail(c, q, full):
    """A stave pail on q's origin, 24 high, its bail stood up, heaped with what `full` gives."""
    r, a = turned(q)
    z = q[:, 2]
    wide = 10.4 + 0.14 * z
    k = np.pi * 2 / 14
    stave = np.abs((a + k / 2) % k - k / 2) * r
    c.add(np.maximum(np.maximum(r - wide, wide - 1.8 - r), np.abs(z - 12.4) - 12.0), WOOD)
    c.carve(np.maximum(np.abs(stave - k * wide / 2) - 0.35, wide - 0.6 - r), DARK, fine=True)
    c.add(np.maximum(r - wide + 1.0, np.abs(z - 9.0) - 8.0), DARK)
    for zz in (4.6, 18.6):
        c.add(np.maximum(np.maximum(r - wide - 0.9, wide - 1.0 - r), np.abs(z - zz) - 1.7), IRON)
    full(c, q)
    c.add(tube(q, arc(lambda s: (0.0, 13.6 * np.cos(np.pi * s), 21.0 + 17.0 * np.sin(np.pi * s)), 12), 1.15), IRON)
    for s in (-1, 1):
        c.add(ball(q, (0, s * 13.7, 21.0), 2.0), BRASS)


def load_yoke(p):
    """A carrying yoke laid over the bails of two pails, shells in one and nails in the other."""
    c = Clay(p)
    rng = np.random.default_rng(5)

    def shells(c, q):
        for _ in range(15):
            w, d = rng.uniform(0, 2 * np.pi), 8.6 * np.sqrt(rng.uniform())
            n = unit((rng.uniform(-0.7, 0.7), rng.uniform(-0.7, 0.7), 1))
            at = np.array([d * np.cos(w), d * np.sin(w), 20.5 + 0.35 * (8.6 - d)])
            c.add(rod(q, at - n * 4, at + n * 3.6, 2.0, 0.4), LEATHER)
            c.add(rod(q, at + n * 3.0, at + n * 6.0, 2.25, 0.4), BRASS)

    def nails(c, q):
        for _ in range(17):
            w, d = rng.uniform(0, 2 * np.pi), 8.4 * np.sqrt(rng.uniform())
            n = unit((rng.uniform(-0.45, 0.45), rng.uniform(-0.45, 0.45), 1))
            at = np.array([d * np.cos(w), d * np.sin(w), 18.0])
            top = rng.uniform(6.5, 11.5)
            c.add(limb(q, at - n * 4, at + n * top, 0.95, 1.05), EDGE)
            c.add(rod(q, at + n * (top - 0.4), at + n * (top + 1.2), 2.1, 0.3), GUNMETAL)

    for s, full in ((1, shells), (-1, nails)):
        pail(c, Frame((0, s * 27.0, 0), x=(np.cos(0.5 * s), np.sin(0.5 * s), 0)).into(p), full)
    # The yoke: a beam hollowed for a neck, thinner toward its ends.
    y, z = p[:, 1], p[:, 2]
    mid = 41.4 + 7.0 * smooth(26, 6, np.abs(y))
    half_x = 3.4 + 3.4 * smooth(22, 8, np.abs(y))
    beam = np.hypot(p[:, 0] / half_x, (z - mid) / 3.2) - 1
    beam = np.maximum(beam * 3.0, np.abs(y) - 36.0)
    c.add(beam, WOOD)
    c.carve(np.hypot(p[:, 0] + 3.0, z - 40.0) - 7.6 + 0.35 * np.abs(y), WOOD, 1.5)
    for s in (-1, 1):
        for yy in (34.0, 21.0):
            c.add(np.maximum(beam - 1.0, np.abs(y - s * yy) - 1.6), IRON)
    # A pad of leather where the shoulders were.
    c.add(np.maximum(beam - 0.8, np.maximum(np.abs(y) - 11.5, -p[:, 0] - 2.0)), LEATHER)
    for s in (-1, 1):
        c.add(np.maximum(beam - 1.4, np.abs(y - s * 10.4) - 1.1), STRAP)
    return c.done()


def load_frame(p):
    """A pack-frame, its two horns up, a sack lashed to it, a blanket rolled on top, a cup hung on."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    # Two bent poles and three rungs, leaning back a little on their own feet.
    for s in (-1, 1):
        c.add(tube(p, [(4, s * 17.0, 1.9), (-8, s * 15.6, 24), (-11, s * 14.4, 50), (-10, s * 14.8, 72), (-5, s * 17.4, 86)], 2.1), WOOD, 0.6)
        c.add(tube(p, [(4, s * 17.0, 1.9), (18.0, s * 17.0, 1.9)], 2.1), WOOD, 0.6)
    for zz, xx in ((24, -8), (50, -11), (66, -10.4)):
        c.add(limb(p, (xx, -16, zz), (xx, 16, zz), 1.7, 1.7), WOOD)
        for s in (-1, 1):
            c.add(ball(p, (xx, s * (15.6 if zz == 24 else 14.6), zz), 3.0) - 0.35 * np.sin(z * 2.2 + x), WRAP)
    c.add(limb(p, (17.0, -17, 2.2), (17.0, 17, 2.2), 1.7, 1.7), WOOD)
    # The sack: heavy at the foot, its neck tied, cloth pulled by the ropes.
    fold = 0.9 * np.sin(y * 0.55 + 2.2 * np.sin(z * 0.11)) + 7.0 * (noise(p, 11.0, 3) - 0.5)
    sack = egg(p, (4.0, 0, 21.0), (15.0, 17.6, 19.0))
    up = egg(p, (1.0, 0, 38.0), (12.6, 15.4, 16.0))
    h = np.maximum(9.0 - np.abs(sack - up), 0) / 9.0
    sack = np.minimum(sack, up) - h * h * 2.25 - fold * 0.6
    for zz in (17.0, 34.0):
        sack = sack + 1.5 * smooth(4.0, 0.0, np.abs(z - zz - 0.05 * x))
    sack = np.maximum(sack, 3.4 - z)
    c.add(sack, COWL)
    for zz in (17.0, 34.0):
        c.add(np.hypot(sack - 0.2, z - zz - 0.05 * x) - 1.35 - 0.3 * np.sin((y + x) * 1.6 + z * 2), WRAP)
    c.add(np.hypot(sack - 0.2, y - 0.6 * np.sin(z * 0.2)) - 1.35 - 0.3 * np.sin(z * 1.8), WRAP)
    c.add(egg(p, (16.8, 0.4, 34.6), (3.0, 3.6, 3.2)), WRAP, 0.8)
    # A pouch on the front, buckled.
    pouch = box(p, (18.0, 0, 21.0), (4.4, 9.4, 7.6), 2.0)
    c.add(pouch, LEATHER)
    c.add(np.maximum(box(p, (18.6, 0, 25.6), (5.0, 10.2, 4.4), 1.8), 21.4 - z - 0.02 * y * y), STRAP)
    buckle(c, Frame((23.8, 0, 21.4), x=(0, 1, 0), z=(1, 0, 0)).into(p), 2.6, 2.4)
    # The blanket across the top, rolled, two straps round it.
    q = p - np.array([-2.0, 0, 61.0], dtype=np.float32)
    rr, w = np.hypot(q[:, 0], q[:, 2]), np.arctan2(q[:, 2], q[:, 0])
    lay = rr - (w + np.pi) / (2 * np.pi) * 2.2
    end = np.abs(y) - 23.5 + 0.7 * np.abs(np.sin(np.pi * lay / 2.2))
    roll = np.maximum(rr - 8.4 - 0.5 * (noise(p, 5, 8) - 0.5) + 0.9 * smooth(3.0, 0.0, np.abs(np.abs(y) - 12.0)), end)
    c.add(roll, COWL)
    for s in (-1, 1):
        c.add(np.maximum(np.abs(rr - 8.2) - 1.0, np.abs(y - s * 12.0) - 1.7), STRAP)
    # The cup on its string.
    c.add(limb(p, (4.0, 20.5, 55), (6.0, 20.6, 42), 0.55, 0.55), WRAP)
    q = p - np.array([6.4, 20.8, 35.0], dtype=np.float32)
    r = np.hypot(q[:, 0], q[:, 1])
    c.add(np.maximum(np.maximum(r - 4.6, 3.6 - r), np.abs(q[:, 2] - 3.4) - 3.6), BRASS)
    c.add(np.maximum(r - 4.0, np.abs(q[:, 2] - 0.4) - 0.7), BRASS)
    return c.done()


# What a cell burns in, cool and hot.
CELL = ((0.020, 0.30, 0.060), (0.42, 0.95, 0.30))

ITEMS = [
    Part("guard_screen", guard_screen, (-8, -38, -1), (30, 38, 78), 0.7, 3600, "gear", burns=CELL, roil=4.0),
    Part("guard_parasol", guard_parasol, (-45, -45, -1), (45, 45, 95), 0.75, 3900, "gear", dye=(0.050, 0.086, 0.060), burns=CELL, roil=4.0),
    Part("heal_cuff", heal_cuff, (-15, -31, -1), (15, 31, 73), 0.65, 3200, "gear"),
    Part("heal_hearth", heal_hearth, (-27, -25, -1), (28, 25, 94), 0.75, 3600, "gear", roil=4.0),
    Part("load_yoke", load_yoke, (-18, -43, -1), (18, 43, 54), 0.7, 3600, "gear"),
    Part("load_frame", load_frame, (-17, -27, -1), (25, 27, 90), 0.75, 3400, "gear", dye=(0.105, 0.085, 0.045)),
]
