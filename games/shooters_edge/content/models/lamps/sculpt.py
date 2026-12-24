# The lamps' sculpt: what hangs where a map has light and nothing that gives it, as signed distances
# with a material a point (kit/sdf.py), in the sculpt's frame: the wall or the ceiling it is bolted to
# is z = 0 and z leads out into the room; on a wall -x is up. Centimetres; 2.5 cm is one game unit.
#
# THE IDEA. A ship's lamp: thick glass in an iron cage, bolted flat, so nobody walks into it and a
# stray shot only rings on it. On a ceiling a round one; on a wall an upright one under a hood. One
# of each with a warm bulb behind its glass and one with a cold tube.
#
# ge:summary The lamps' sculpt: a round ceiling lamp and a hooded wall lamp, caged glass, warm and cold
# ge:keywords lamp fitting ceiling-lamp wall-lamp bulkhead cage glass sculpt sdf
# ge:skill original-assets assets

import numpy as np

from fittings import BRASS, EDGE, GLASS, GLOW, GUNMETAL, IRON, Part, lathe
from sdf import Clay, ball, egg
from shapes import dents

# What burns behind the glass: its dimmer and its brighter parts.
WARM = ((0.95, 0.60, 0.27), (1.0, 0.86, 0.62))
COLD = ((0.52, 0.72, 0.88), (0.88, 0.97, 1.0))


def lit_glass(c, d):
    """Glass that is lit all over."""
    c.add(d, GLASS)
    c.dye(np.abs(d - c.d) < 1e-3, GLOW)


def ceiling(p):
    """A round lamp flat on a ceiling: a stepped iron dish, a low dome of glass, six ribs over it."""
    c = Clay(p)
    r, a = np.hypot(p[:, 0], p[:, 1]), np.arctan2(p[:, 1], p[:, 0])
    dish = lathe(p, (0, 0, 0), [(0, 0.3), (30.0, 0.3), (30.0, 2.4), (27.6, 3.6), (26.4, 6.2), (23.6, 6.8), (0, 6.8)], 0.3)
    c.add(dish + dents(p, 7.0, 0.5, 4), IRON)
    dome = egg(p, (0, 0, 5.0), (22.0, 22.0, 12.5))
    lit_glass(c, np.maximum(dome, 5.0 - p[:, 2]))
    k = np.pi / 3
    side = np.abs((a + k / 2) % k - k / 2) * r
    rib = np.hypot(dome - 1.0, side) - 1.15
    c.add(np.maximum(rib, 4.5 - p[:, 2]), IRON)
    # A hoop halfway up the dome and a boss where the ribs meet.
    c.add(np.hypot(dome - 1.0, p[:, 2] - 12.6) - 1.0, IRON)
    c.add(lathe(p, (0, 0, 0), [(0, 16.6), (3.6, 16.6), (3.0, 19.0), (0, 19.8)], 0.3), EDGE)
    for i in range(6):
        w = (i + 0.5) * k
        c.add(ball(p, (27.8 * np.cos(w), 27.8 * np.sin(w), 3.4), 1.7), BRASS)
    return c.done()


def wall(p):
    """An upright lamp flat on a wall: a rounded plate, long glass, three hoops, a hood at its top."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]

    def upright(half, r):
        """How far outside an upright rounded bar's outline, seen from the front."""
        return np.hypot(np.maximum(np.abs(x) - half, 0), y) - r

    plate = np.maximum(upright(16.0, 15.5), np.abs(z - 1.6) - 1.3)
    c.add(plate + dents(p, 7.0, 0.5, 6), IRON)
    c.add(np.maximum(upright(15.5, 12.6), np.abs(z - 3.6) - 2.2) - 0.3, GUNMETAL)
    q = np.stack([np.maximum(np.abs(x) - 14.0, 0), y, (z - 4.0) * 0.92], 1)
    glass = np.sqrt((q * q).sum(1)) - 9.6
    lit_glass(c, np.maximum(glass, 4.4 - z))
    # The cage: a spine along the glass and three hoops across it.
    c.add(np.maximum(np.hypot(glass - 1.0, y) - 1.0, 4.0 - z), IRON)
    for at in (-13.0, 0.0, 13.0):
        c.add(np.maximum(np.hypot(glass - 1.0, x - at) - 1.05, 3.6 - z), IRON)
    # The hood over its top end: a plate bent round the glass, open toward the floor.
    hood = np.abs(np.hypot(np.maximum(np.abs(x) - 14.0, 0), y) - 14.2) - 0.9
    c.add(np.maximum(np.maximum(hood, x + 15.0), np.maximum(-z, z - 15.4 - 0.25 * (x + 26))), IRON)
    for s in (-1, 1):
        for at in (-14.0, 14.0):
            c.add(ball(p, (at, s * 13.6, 2.9), 1.6), BRASS)
    return c.done()


def part(name, f, lo, hi, burns):
    return Part(name, f, lo, hi, 0.62, 1500, burns=burns, roil=16.0, rust=0.02)


ITEMS = [part(f"lamp_{at}_{kind}", f, lo, hi, burns)
         for at, f, lo, hi in (("ceiling", ceiling, (-33, -33, -1), (33, 33, 22)),
                               ("wall", wall, (-36, -19, -1), (36, 19, 22)))
         for kind, burns in (("warm", WARM), ("cold", COLD))]
