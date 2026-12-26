# The lamps' sculpt: what hangs where a map has light and nothing that gives it, as signed distances
# with a material a point (kit/sdf.py), in the sculpt's frame: the wall or the ceiling it is bolted to
# is z = 0 and z leads out into the room; on a wall -x is up. Centimetres; 2.5 cm is one game unit.
#
# THE IDEA. A ship's lamp: thick glass in an iron cage, bolted flat, so nobody walks into it and a
# stray shot only rings on it. On a ceiling a round one; on a wall an upright one under a hood. One
# of each with a warm bulb behind its glass and one with a cold tube. For a castle a torch: an iron
# plate and arm, and a stave leaning out of its ring with a pitched head the renderer's fire burns on.
#
# ge:summary The lamps' sculpt: a round ceiling lamp and a hooded wall lamp, caged glass, warm and cold
# ge:keywords lamp fitting ceiling-lamp wall-lamp bulkhead cage glass sculpt sdf
# ge:skill original-assets assets

from functools import partial

import numpy as np

from fittings import BRASS, DARK, EDGE, GLASS, GLOW, IRON, PLATE, WOOD, Part, lathe, lying
from sdf import Clay, ball, egg, limb, noise
from shapes import dents



def smoked(*parts):
    """What burns, seen through smoked glass: dark by itself, so that the room's light on it adds little
    to its own, which the game turns up by as much (client/hung_lamps.hpp's `kLampGlow`)."""
    return tuple(tuple(0.3 * k for k in part) for part in parts)


# What burns behind the glass: its dimmer and its brighter parts.
WARM = smoked((0.95, 0.52, 0.19), (1.0, 0.77, 0.45))
EMBER = smoked((0.55, 0.13, 0.02), (1.0, 0.52, 0.12))
COLD = smoked((0.52, 0.72, 0.88), (0.88, 0.97, 1.0))


def lit_glass(c, d):
    """Glass that is lit all over."""
    c.add(d, GLASS)
    c.dye(np.abs(d - c.d) < 1e-3, GLOW)


def ceiling(p, plain=False):
    """A round lamp flat on a ceiling: a stepped iron dish, a low dome of glass, six ribs over it.
    `plain`: as it reads from across a room, without its hoop, boss and bolts."""
    c = Clay(p)
    r, a = np.hypot(p[:, 0], p[:, 1]), np.arctan2(p[:, 1], p[:, 0])
    dish = lathe(p, (0, 0, 0), [(0, 0.3), (30.0, 0.3), (30.0, 2.4), (27.6, 3.6), (26.4, 6.2), (23.6, 6.8), (0, 6.8)], 0.3)
    c.add(dish + dents(p, 7.0, 0.5, 4), PLATE)
    dome = egg(p, (0, 0, 5.0), (22.0, 22.0, 12.5))
    lit_glass(c, np.maximum(dome, 5.0 - p[:, 2]))
    k = np.pi / 3
    side = np.abs((a + k / 2) % k - k / 2) * r
    rib = np.hypot(np.maximum(dome - 0.6, 0), side) - 1.3  # seated: no gap under it to keep triangles
    c.add(np.maximum(rib, 4.5 - p[:, 2]), PLATE)
    if plain:
        return c.done()
    # A hoop halfway up the dome and a boss where the ribs meet.
    c.add(np.hypot(np.maximum(dome - 0.6, 0), p[:, 2] - 12.6) - 1.2, PLATE)
    c.add(lathe(p, (0, 0, 0), [(0, 16.6), (3.6, 16.6), (3.0, 19.0), (0, 19.8)], 0.3), PLATE)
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
    c.add(plate + dents(p, 7.0, 0.5, 6), PLATE)
    c.add(np.maximum(upright(15.5, 12.6), np.abs(z - 3.6) - 2.2) - 0.3, PLATE)
    q = np.stack([np.maximum(np.abs(x) - 14.0, 0), y, (z - 4.0) * 0.92], 1)
    glass = np.sqrt((q * q).sum(1)) - 9.6
    lit_glass(c, np.maximum(glass, 4.4 - z))
    # The cage: a spine along the glass and three hoops across it.
    c.add(np.maximum(np.hypot(glass - 1.0, y) - 1.0, 4.0 - z), PLATE)
    for at in (-13.0, 0.0, 13.0):
        c.add(np.maximum(np.hypot(glass - 1.0, x - at) - 1.05, 3.6 - z), PLATE)
    # The hood over its top end: a plate bent round the glass, open toward the floor.
    hood = np.abs(np.hypot(np.maximum(np.abs(x) - 14.0, 0), y) - 14.2) - 0.9
    c.add(np.maximum(np.maximum(hood, x + 15.0), np.maximum(-z, z - 15.4 - 0.25 * (x + 26))), PLATE)
    for s in (-1, 1):
        for at in (-14.0, 14.0):
            c.add(ball(p, (at, s * 13.6, 2.9), 1.6), BRASS)
    return c.done()


def torch(p):
    """A torch on a wall: a plate, an arm with a ring, a stave leaning out, its head bound in pitch."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    plate = np.maximum(np.hypot(np.maximum(np.abs(x - 26.0) - 8.0, 0), y) - 5.5, np.abs(z - 0.9) - 0.8)
    c.add(plate + dents(p, 5.0, 0.4, 3), IRON)
    for at in (17.5, 34.5):
        c.add(ball(p, (at, 0, 1.9), 1.3), EDGE)
    foot, top = np.array([34.0, 0, 7.0]), np.array([-1.0, 0, 27.0])
    way = (top - foot) / np.linalg.norm(top - foot)
    q = lying(p, foot, way)
    r = np.hypot(q[:, 0], q[:, 1])
    long = float(np.linalg.norm(top - foot))
    # The stave, rough-hewn, and the iron that holds it: two rings, each on its arm from the plate.
    c.add(limb(p, tuple(foot), tuple(top), 1.7, 2.3) + dents(p, 3.0, 0.35, 8), WOOD)
    for along, start in ((7.0, 31.0), (17.0, 20.5)):
        c.add(np.maximum(r - 3.3, np.abs(q[:, 2] - along) - 1.2), IRON)
        hold = foot + way * along
        c.add(limb(p, (start, 0, 1.2), (float(hold[0]), 0, float(hold[2]) - 2.6), 1.0, 0.9), IRON)
    # The head: cloth wound and pitched, burnt black, its cracks still red; an iron cup under it.
    h = q[:, 2] - (long - 4.0)
    wound = 0.5 * np.sin(h * 1.9 + 1.4 * np.arctan2(q[:, 1], q[:, 0]))
    head = lathe(q, (0, 0, long - 4.0), [(0, -6.0), (3.0, -6.0), (4.4, -2.0), (4.6, 2.5), (3.2, 6.0), (0, 7.0)], 0.5)
    head = head - 0.35 * wound + 1.0 * (noise(p, 2.6, 5) - 0.5)
    c.add(head, DARK)
    c.dye((np.abs(head - c.d) < 1e-3) & (noise(p, 2.2, 11) > 0.56) & (h > -3.0), GLOW)
    c.add(np.maximum(r - 4.5, np.abs(h + 5.4) - 1.1), IRON)
    return c.done()


def pair(name, f, lo, hi, cell, keep, far, burns, roil, rust):
    """A thing near by and the same seen from across a room (`<name>_far`): a few triangles that the
    near one's detail is baked on."""
    return [Part(name, f, lo, hi, cell, keep, burns=burns, roil=roil, rust=rust),
            Part(name + "_far", partial(ceiling, plain=True) if f is ceiling else f, lo, hi, cell, far, share=0.4, burns=burns, roil=roil, rust=rust)]


ITEMS = [each
         for at, f, lo, hi in (("ceiling", ceiling, (-33, -33, -1), (33, 33, 22)),
                               ("wall", wall, (-36, -19, -1), (36, 19, 22)))
         for kind, burns in (("warm", WARM), ("cold", COLD))
         for each in pair(f"lamp_{at}_{kind}", f, lo, hi, 0.62, 1300, 300, burns, 16.0, 0.50)]
ITEMS += pair("torch_wall", torch, (-12, -7, -1), (43, 7, 36), 0.42, 1000, 260, EMBER, 3.0, 0.06)
