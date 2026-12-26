# The gothic lamps' sculpt (kit/lamp_kit.py has the frame): what lights an arena of iron and bone-pale
# stone built to be feared.
#
# THE IDEA. Black iron and dull bronze, everything drawn out to a point. On a ceiling a ring with
# thorns round it and claws that hold a bowl of glass; on a wall a pointed shield with a spindle of
# glass in the grip of three clasps; for a torch a basket of iron tines with the fire in it.
#
# ge:summary The gothic lamps' sculpt: thorned ring and claws, pointed sconce, a fire basket; bronze
# ge:keywords lamp fitting ceiling-lamp sconce fire-basket gothic bronze thorn claw sculpt sdf
# ge:skill original-assets assets

import numpy as np

from fittings import BRASS, DARK, GLOW, IRON, lathe
from lamp_kit import lamp_set, lit_glass
from sdf import Clay, ball, egg, limb, noise
from shapes import dents


def ceiling(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    r, a = np.hypot(x, y), np.arctan2(y, x)
    c.add(lathe(p, (0, 0, 0), [(0, 0.3), (25.0, 0.3), (24.0, 2.6), (19.0, 4.6), (0, 4.6)], 0.3) + dents(p, 7.0, 0.5, 4), IRON)
    bowl = egg(p, (0, 0, 4.0), (17.5, 17.5, 11.5))
    lit_glass(c, np.maximum(bowl, 4.0 - z))
    # The ring, standing off the plate, a bead of bronze round its inner side.
    c.add(lathe(p, (0, 0, 0), [(23.6, 2.0), (27.6, 2.0), (28.6, 4.6), (27.0, 7.4), (24.6, 7.4), (23.0, 4.6)], 0.3), IRON)
    c.add(np.hypot(r - 22.6, z - 6.0) - 1.1, BRASS)
    k = np.pi / 4
    s = (a + k / 2) % k - k / 2
    q = np.stack([r * np.cos(s), r * np.sin(s), z], 1)
    # Eight thorns outward, and between them eight claws in over the glass.
    c.add(limb(q, (27.0, 0, 4.6), (34.6, 0, 6.6), 2.3, 0.35), IRON)
    s = a % k - k / 2
    q = np.stack([r * np.cos(s), r * np.sin(s), z], 1)
    c.add(limb(q, (25.6, 0, 6.0), (19.0, 0, 12.2), 2.0, 1.7), IRON)
    c.add(limb(q, (19.0, 0, 12.2), (9.5, 0, 15.2), 1.7, 0.45), IRON)
    c.add(ball(q, (25.8, 0, 7.4), 2.1), BRASS)
    # The boss: a bronze bud drawn to a point.
    c.add(lathe(p, (0, 0, 0), [(0, 14.0), (3.4, 14.6), (3.8, 15.8), (1.6, 17.4), (0, 19.4)], 0.2), BRASS)
    return c.done()


def far_ceiling(p):
    c = Clay(p)
    r, a = np.hypot(p[:, 0], p[:, 1]), np.arctan2(p[:, 1], p[:, 0])
    c.add(lathe(p, (0, 0, 0), [(0, 0.2), (27.0, 0.2), (28.4, 4.6), (26.6, 7.6), (18.5, 12.4), (9.0, 15.8), (0, 17.0)]), IRON)
    k = np.pi / 4
    s = (a + k / 2) % k - k / 2
    q = np.stack([r * np.cos(s), r * np.sin(s), p[:, 2]], 1)
    c.add(limb(q, (25.0, 0, 4.4), (35.4, 0, 6.4), 3.4, 0.8), IRON)
    return c.done()


def pointed(x, y, long, wide):
    """How far outside an outline of two arcs that meet in a point at x = +-long."""
    big = (long * long + wide * wide) / (2 * wide)
    return np.hypot(x, np.abs(y) + big - wide) - big


def wall(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    shield = pointed(x, y, 35.0, 15.5)
    c.add(np.maximum(shield, np.abs(z - 1.4) - 1.1) + dents(p, 7.0, 0.5, 6), IRON)
    c.add(np.hypot(np.abs(shield + 1.4), z - 2.6) - 1.2, BRASS)  # its rim
    spindle = pointed(x, np.hypot(y, (z - 4.2) * 0.98), 25.0, 9.2)
    lit_glass(c, np.maximum(spindle, 2.0 - z))
    # Three clasps round the glass and a blade down its front.
    for at, half in ((-11.0, 1.2), (0.0, 1.9), (11.0, 1.2)):
        c.add(np.maximum(np.maximum(np.maximum(spindle - 1.5, -(spindle - 0.1)), np.abs(x - at) - half), 2.0 - z), IRON)
    c.add(np.maximum(np.maximum(np.maximum(spindle - 2.2, np.abs(y) - 0.8), -(spindle + 0.4)), 4.0 - z), IRON)
    for s in (-1, 1):
        # Where the spindle ends: a bronze cap, its thorn lying along the shield.
        c.add(limb(p, (s * 21.0, 0, 4.8), (s * 25.5, 0, 4.6), 3.8, 2.6), BRASS)
        c.add(limb(p, (s * 25.5, 0, 4.4), (s * 34.4, 0, 3.0), 2.0, 0.4), IRON)
        c.add(ball(p, (0, s * 11.6, 3.0), 2.0), BRASS)
    return c.done()


def far_wall(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    c.add(np.maximum(pointed(x, y, 35.0, 15.5), np.abs(z - 1.9) - 1.7), IRON)
    c.add(np.maximum(pointed(x, np.hypot(y, (z - 4.2) * 0.98), 29.0, 10.4), 2.0 - z), IRON)
    return c.done()


def basket(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    shield = pointed(x - 22.0, y, 20.0, 7.0)
    c.add(np.maximum(shield, np.abs(z - 1.0) - 0.9) + dents(p, 5.0, 0.4, 3), IRON)
    for at in (12.0, 32.0):
        c.add(ball(p, (at, 0, 2.0), 1.4), BRASS)
    # An arm that swings out under the basket and up into its foot.
    pts = [(27.0, 0, 1.5), (28.0, 0, 9.0), (24.0, 0, 17.0), (15.0, 0, 22.0)]
    for a, b in zip(pts[:-1], pts[1:]):
        c.add(limb(p, a, b, 1.5, 1.4), IRON)
    c.add(limb(p, (14.0, 0, 1.5), (16.0, 0, 20.0), 1.0, 0.9), IRON)
    up, r, a = 15.0 - x, np.hypot(y, z - 22.0), np.arctan2(z - 22.0, y)
    q = np.stack([r, 0 * r, up], 1)
    c.add(lathe(q, (0, 0, 0), [(0, -2.6), (1.6, -2.4), (2.6, 0.0), (5.0, 2.6), (5.4, 4.4), (0, 4.4)], 0.2), IRON)
    k = np.pi / 3
    s = (a + k / 2) % k - k / 2
    t = np.stack([r * np.cos(s), r * np.sin(s), up], 1)
    c.add(limb(t, (4.9, 0, 3.0), (5.9, 0, 12.0), 0.85, 0.7), IRON)
    c.add(limb(t, (5.9, 0, 12.0), (5.0, 0, 18.5), 0.7, 0.2), IRON)
    c.add(np.hypot(r - 5.8, up - 10.6) - 0.65, BRASS)
    # What burns in it: pitched wood, black, its cracks red.
    coals = egg(np.stack([r, 0 * r, up - 7.0], 1), (0, 0, 0), (4.7, 4.7, 6.0)) + 1.4 * (noise(p, 2.4, 5) - 0.5)
    c.add(coals, DARK)
    c.dye((np.abs(coals - c.d) < 1e-3) & (noise(p, 2.0, 11) > 0.52), GLOW)
    return c.done()


ITEMS = lamp_set(ceiling, wall, far_ceiling=far_ceiling, far_wall=far_wall, torch=basket, rust=0.0)
