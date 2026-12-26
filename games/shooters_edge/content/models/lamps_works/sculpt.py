# The works lamps' sculpt (kit/lamp_kit.py has the frame): what a 1940s plant, bunker or barracks is
# lit by.
#
# THE IDEA. Things ordered by the thousand: on a ceiling a shallow enamelled shade, white under the
# dirt, chipped to rust at its rim, a bulb in a wire guard; on a wall an oval cast fitting in field
# grey, ribbed glass behind three bars, its pipe leading up. The castle's torch is the common one.
#
# ge:summary The works lamps' sculpt: an enamelled shade with a guarded bulb, an oval bulkhead, 1940s
# ge:keywords lamp fitting ceiling-lamp wall-lamp enamel shade bulkhead wire-guard sculpt sdf
# ge:skill original-assets assets

import numpy as np

from fittings import EDGE, IRON, PLATE, lathe
from lamp_kit import lamp_set, lit_glass
from sdf import Clay, ball, egg, limb
from shapes import dents

ENAMEL = (0.360, 0.350, 0.300)
FIELD_GREY = (0.085, 0.100, 0.078)


def ceiling(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    r, a = np.hypot(x, y), np.arctan2(y, x)
    c.add(lathe(p, (0, 0, 0), [(0, 0.3), (11.0, 0.3), (11.0, 2.0), (8.0, 4.6), (0, 4.6)], 0.3), IRON)
    # The shade: a wide shallow dish, its rim rolled.
    shade = lathe(p, (0, 0, 0), [(0, 3.4), (9.0, 3.4), (20.0, 5.0), (31.5, 9.4), (31.5, 10.6), (20.0, 6.4), (9.0, 4.8), (0, 4.8)], 0.35)
    c.add(shade + dents(p, 7.0, 0.5, 4), PLATE)
    c.add(np.hypot(r - 31.8, z - 10.2) - 1.0, IRON)
    c.add(lathe(p, (0, 0, 0), [(0, 4.0), (8.4, 4.0), (8.4, 6.6), (6.8, 7.6), (0, 7.6)], 0.3), IRON)
    bulb = egg(p, (0, 0, 10.0), (8.6, 8.6, 7.0))
    lit_glass(c, np.maximum(bulb, 6.0 - z))
    # The guard: six wires over the bulb and a hoop round it.
    k = np.pi / 3
    s = (a + k / 2) % k - k / 2
    q = np.stack([r * np.cos(s), r * np.sin(s), z], 1)
    pts = [(14.5, 0, 5.4), (13.0, 0, 12.0), (8.6, 0, 16.8), (0, 0, 18.4)]
    for u, w in zip(pts[:-1], pts[1:]):
        c.add(limb(q, u, w, 0.75, 0.75), IRON)
    c.add(np.hypot(r - 13.2, z - 12.0) - 0.8, IRON)
    return c.done()


def far_ceiling(p):
    c = Clay(p)
    c.add(lathe(p, (0, 0, 0), [(0, 0.2), (12.0, 0.2), (32.6, 7.0), (32.6, 11.0), (9.4, 5.4), (8.8, 12.0), (5.6, 16.0), (0, 17.2)]), PLATE)
    return c.done()


def oval(x, y, long, wide):
    return np.hypot(np.maximum(np.abs(x) - (long - wide), 0), y) - wide


def wall(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    x = x - 5.0
    c.add(np.maximum(oval(x, y, 25.0, 17.0), np.abs(z - 2.6) - 2.3) + dents(p, 7.0, 0.5, 6), PLATE)
    c.add(np.maximum(oval(x, y, 23.4, 15.4), np.abs(z - 5.6) - 1.6) - 0.3, PLATE)
    q = np.stack([np.maximum(np.abs(x) - 8.0, 0), y, (z - 5.0) * 1.05], 1)
    glass = np.sqrt((q * q).sum(1)) - 12.4 + 0.25 * np.cos(y * 2.0)
    lit_glass(c, np.maximum(glass * 0.9, 5.0 - z))
    smooth_glass = np.sqrt((q * q).sum(1)) - 12.4
    # Its guard, cast in one: a bar along the glass and two across, on a ring.
    c.add(np.maximum(np.hypot(smooth_glass - 1.0, y) - 1.2, 5.0 - z), PLATE)
    for at in (-8.5, 8.5):
        c.add(np.maximum(np.hypot(smooth_glass - 1.0, x - at) - 1.2, 5.0 - z), PLATE)
    c.add(np.hypot(oval(x, y, 22.2, 14.2), z - 7.4) - 1.2, PLATE)
    for s, t in ((-1, 0.62), (-1, -0.62), (1, 0.62), (1, -0.62)):
        at = (s * 8.0 + s * 17.8 * np.cos(t), 17.8 * np.sin(t))
        c.add(np.maximum(np.hypot(x - at[0], y - at[1]) - 3.0, np.abs(z - 1.6) - 1.4), PLATE)
        c.add(ball(np.stack([x, y, z], 1), (at[0], at[1], 3.2), 1.5), EDGE)
    # The pipe it is fed by, up the wall, with its nut.
    c.add(limb(np.stack([x, y, z], 1), (-22.0, 0, 3.4), (-40.0, 0, 3.4), 1.7, 1.7), IRON)
    c.add(np.maximum(np.hypot(y, z - 3.4) - 3.0, np.abs(x + 26.6) - 1.9), IRON)
    return c.done()


def far_wall(p):
    c = Clay(p)
    x, y, z = p[:, 0] - 5.0, p[:, 1], p[:, 2]
    c.add(np.maximum(oval(x, y, 25.4, 17.4), np.abs(z - 4.3) - 4.1), PLATE)
    q = np.stack([np.maximum(np.abs(x) - 8.0, 0), y, (z - 5.0) * 1.05], 1)
    c.add(np.maximum(np.sqrt((q * q).sum(1)) - 13.4, 5.0 - z), PLATE)
    c.add(limb(np.stack([x, y, z], 1), (-22.0, 0, 3.4), (-40.0, 0, 3.4), 2.6, 2.2), IRON)
    return c.done()


ITEMS = lamp_set(ceiling, wall, far_ceiling=far_ceiling, far_wall=far_wall, dye=ENAMEL, wall_dye=FIELD_GREY, rust=0.34)
