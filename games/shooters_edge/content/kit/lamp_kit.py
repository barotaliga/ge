# What every set of lamps is made with, over kit/fittings.py: the glass that burns, warm or cold, the
# torch the sets of a castle share, and the ten things a set holds (../models/lamps/SPEC.md). In a
# lamp's frame: the wall or the ceiling it is bolted to is z = 0 and z leads out into the room; on a
# wall -x is up. Centimetres; 2.5 cm is one game unit.
#
# ge:summary What the sets of lamps share: burning glass, warm and cold, the torch, a set's ten things
# ge:keywords lamp fitting torch glass glow set far-model sculpt sdf lamp-kit
# ge:skill original-assets assets

from functools import partial

import numpy as np

from fittings import DARK, EDGE, GLASS, GLOW, IRON, WOOD, Part, lathe, lying
from sdf import Clay, ball, limb, noise
from shapes import dents


def smoked(*parts):
    """What burns, seen through smoked glass: dark by itself, so that the room's light on it adds little
    to its own, which the game turns up by as much (client/world/hung_lamps.hpp's `kLampGlow`)."""
    return tuple(tuple(0.3 * k for k in part) for part in parts)


# What burns behind the glass: its dimmer and its brighter parts.
WARM = smoked((0.95, 0.52, 0.19), (1.0, 0.77, 0.45))
EMBER = smoked((0.55, 0.13, 0.02), (1.0, 0.52, 0.12))
COLD = smoked((0.52, 0.72, 0.88), (0.88, 0.97, 1.0))


def lit_glass(c, d):
    """Glass that is lit all over."""
    c.add(d, GLASS)
    c.dye(np.abs(d - c.d) < 1e-3, GLOW)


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


def outlined(near, far, p):
    """What is seen from across a room: `far`'s outline, painted with `near`'s detail."""
    return near(p) if Clay.fine else far(p)


def lamp_set(ceiling, wall, torch=torch, far_ceiling=None, far_wall=None, dye=None, wall_dye=None, rust=0.5):
    """A set's ten things: a ceiling's and a wall's lamp, each warm and cold, and a torch, each with
    the same seen from across a room (`_far`): a few triangles the near one's detail is painted on. `far_ceiling`, `far_wall`: their outlines alone."""
    out = []

    def pair(name, f, far, lo, hi, cell, keep, few, **how):
        out.append(Part(name, f, lo, hi, cell, keep, **how))
        out.append(Part(name + "_far", partial(outlined, f, far), lo, hi, cell, few, share=0.4, **how))

    for at, f, far, lo, hi, paint in (("ceiling", ceiling, far_ceiling or ceiling, (-36, -36, -1), (36, 36, 22), dye),
                                      ("wall", wall, far_wall or wall, (-36, -22, -1), (36, 22, 22), wall_dye or dye)):
        for kind, burns in (("warm", WARM), ("cold", COLD)):
            pair(f"lamp_{at}_{kind}", f, far, lo, hi, 0.62, 1300, 300, burns=burns, roil=16.0, dye=paint, rust=rust)
    pair("torch_wall", torch, torch, (-14, -8, -1), (43, 8, 36), 0.42, 1000, 260, burns=EMBER, roil=3.0, rust=0.06)
    return out
