# The colours everything of ours is painted with, linear: bare and dulled steel, rust, soot, mud. One
# set for the figure, what it carries and what it picks up, so they are of one world.
#
# ge:summary The shared palette of our own content: steel, rust, soot and mud, and mixing them
# ge:keywords palette colour steel rust soot mud paint style warden
# ge:skill assets textures

import numpy as np

F = np.float32


def tone(rgb):
    return np.asarray(rgb, dtype=F)


def mix(a, c, t):
    t = np.asarray(t)[:, None] if np.ndim(t) else t
    return a + (c - a) * t


BARE = tone((0.255, 0.240, 0.222))
DULL = tone((0.062, 0.060, 0.062))
RUST = tone((0.150, 0.050, 0.018))
SOOT = tone((0.020, 0.018, 0.017))
MUD = tone((0.085, 0.062, 0.042))
