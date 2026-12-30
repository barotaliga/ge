# The foundry lamps' sculpt (kit/lamp_kit.py has the frame): what lights a war factory.
#
# THE IDEA. Cast, not made: thick steel housings with their corners cut off, square bars over slabs of
# glass, fins that carry the heat away, paint the colour of old machines worn to the metal at every
# edge. On a ceiling a wide one with two slabs of glass; on a wall an upright one, its glass a faceted
# prism held between two heavy ends.
#
# ge:summary The foundry lamps' sculpt: cast angular housings, slab glass, square bars, cooling fins
# ge:keywords lamp fitting ceiling-lamp wall-lamp industrial cast-steel foundry sculpt sdf
# ge:skill original-assets assets

import numpy as np

from fittings import EDGE, IRON, PLATE
from lamp_kit import lamp_set, lit_glass
from sdf import Clay, box, slab
from shapes import dents

PAINT = (0.150, 0.105, 0.048)
ROOT = np.sqrt(0.5)


def cut_corners(x, y, a, b, c):
    """How far outside a rectangle of halves a, b with `c` cut off each corner."""
    x, y = np.abs(x), np.abs(y)
    return np.maximum(np.maximum(x - a, y - b), (x + y - (a + b - c)) * ROOT)


def nut(x, y, at, tall, r=2.0):
    """A six-sided bolt's head; `tall`: how far outside its height."""
    u, w = x - at[0], y - at[1]
    side = np.maximum(np.abs(u), np.maximum(np.abs(0.5 * u + 0.866 * w), np.abs(0.5 * u - 0.866 * w))) - r
    return np.maximum(side, tall)


def ceiling(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    c.add(slab(cut_corners(x, y, 33.0, 24.0, 9.0), z - 2.2, 2.0, 0.4) + dents(p, 7.0, 0.5, 4), PLATE)
    # The housing on it, its sides leaning in.
    lean = cut_corners(x, y, 30.0, 21.0, 8.0) + 0.45 * (z - 4.0)
    c.add(np.maximum(lean * 0.9, np.abs(z - 5.2) - 2.6), PLATE)
    for s in (-1, 1):
        lit_glass(c, box(p, (0, s * 8.8, 8.0), (21.5, 6.0, 4.6), 1.2))
    # A spine between the slabs, and three square bars bent over both.
    c.add(box(p, (0, 0, 9.0), (25.0, 1.9, 5.0), 0.4), PLATE)
    over = np.maximum(np.maximum(np.abs(y) - 19.0, z - 15.6), (np.abs(y) + z - 29.0) * ROOT)
    inner = np.maximum(np.maximum(np.abs(y) - 15.6, z - 12.9), (np.abs(y) + z - 25.6) * ROOT)
    for at in (-14.5, 0.0, 14.5):
        c.add(np.maximum(np.maximum(np.maximum(over, -inner), np.abs(x - at) - 1.7), 5.0 - z), IRON)
    for a in (-1, 1):
        # Fins at both ends.
        for i in range(3):
            c.add(box(p, (a * (25.4 + 2.2 * i), 0, 7.0), (0.6, 9.0 - i, 3.4 - 0.7 * i), 0.2), PLATE)
        for b in (-1, 1):
            c.add(nut(x, y, (a * 26.0, b * 18.4), np.abs(z - 5.2) - 3.2), EDGE)
    return c.done()


def far_ceiling(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    c.add(np.maximum(cut_corners(x, y, 32.0, 23.0, 9.0) + 0.3 * (z - 2.0), np.abs(z - 4.0) - 3.8), PLATE)
    glass = np.maximum(np.maximum(np.abs(y) - 18.0, z - 14.6), (np.abs(y) + z - 27.6) * ROOT)
    c.add(np.maximum(np.maximum(glass, np.abs(x) - 22.0), 1.0 - z), PLATE)
    return c.done()


def wall(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    c.add(slab(cut_corners(x, y, 35.0, 15.5, 7.0), z - 1.6, 1.4, 0.3) + dents(p, 7.0, 0.5, 6), PLATE)
    prism = np.maximum(np.maximum(np.abs(y) - 9.2, z - 13.2), (np.abs(y) + z - 17.4) * ROOT)
    lit_glass(c, np.maximum(np.maximum(prism, np.abs(x) - 21.0), 2.0 - z))
    for s in (-1, 1):
        # The two ends: blocks whose fronts slope away from the glass, the upper one the longer.
        block = cut_corners(x - s * 25.5, y, 6.8, 13.4, 4.5)
        front = (z - 16.2) * 0.86 + (s * x - 20.0) * 0.5 * (0.7 if s < 0 else 1.1)
        c.add(np.maximum(np.maximum(block, front), 1.0 - z), PLATE)
        for i in range(3):
            c.add(np.maximum(np.maximum(np.maximum(block - 0.9, front - 0.9), 1.0 - z), np.abs(x - s * (22.4 + 3.0 * i)) - 0.55), PLATE)
        # A band across the glass by each end, and a rail down each side of it.
        c.add(np.maximum(np.maximum(prism - 1.5, np.abs(x - s * 7.2) - 1.5), 2.0 - z), IRON)
        c.add(box(p, (0, s * 11.4, 5.0), (21.0, 1.5, 3.6), 0.4), PLATE)
        for t in (-1, 1):
            c.add(nut(x, y, (s * 15.0, t * 13.6), np.abs(z - 3.2) - 1.4, 1.5), EDGE)
    return c.done()


def far_wall(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    c.add(np.maximum(cut_corners(x, y, 35.0, 15.5, 7.0), np.abs(z - 1.6) - 1.6), PLATE)
    prism = np.maximum(np.maximum(np.abs(y) - 11.5, z - 13.8), (np.abs(y) + z - 19.0) * ROOT)
    c.add(np.maximum(np.maximum(prism, np.abs(x) - 22.0), 1.0 - z), PLATE)
    for s in (-1, 1):
        block = cut_corners(x - s * 25.5, y, 7.4, 14.0, 4.5)
        front = (z - 16.8) * 0.86 + (s * x - 20.0) * 0.5 * (0.7 if s < 0 else 1.1)
        c.add(np.maximum(np.maximum(block, front), 1.0 - z), PLATE)
    return c.done()


ITEMS = lamp_set(ceiling, wall, far_ceiling=far_ceiling, far_wall=far_wall, dye=PAINT, rust=0.24)
