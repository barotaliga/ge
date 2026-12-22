# What an armourer's and a leatherworker's parts are made with, over kit/sdf.py: an upright body of
# oval sections, a plate lying on any surface, its rolled edge, and dents.
#
# ge:summary Sculpting parts for the content builders: oval bodies, plates on a surface, rolled edges
# ge:keywords sculpt sdf plate band rolled-edge barrel dents armour builder blender
# ge:skill assets

import numpy as np

from sdf import Clay, noise, smooth


def keyed(z, keys):
    """Each column of `keys` (rows: z, then values) read at z, eased between the rows."""
    k = np.asarray(keys, dtype=np.float32)
    i = np.clip(np.searchsorted(k[:, 0], z) - 1, 0, len(k) - 2)
    t = np.clip((z - k[i, 0]) / (k[i + 1, 0] - k[i, 0]), 0, 1)
    t = t * t * (3 - 2 * t) * 0.6 + t * 0.4
    return [k[i, c] + (k[i + 1, c] - k[i, c]) * t for c in range(1, k.shape[1])]


def barrel(q, z, keys, power=2.4):
    """An upright body of oval sections: rows of z, centre x, half depth x, half width y."""
    cx, rx, ry = keyed(z, keys)
    a, b = np.abs(q[:, 0] - cx) / rx, np.abs(q[:, 1]) / ry
    k = (a**power + b**power) ** (1 / power)
    return (k - 1) * np.minimum(rx, ry) * 0.92


def band(surface, edge, thick, r=0.25, under=None):
    """A plate lying on a surface: `surface` is the distance to it, `edge` below 0 inside the
    plate's outline; it stands `thick` proud and reaches as far under, or `under` where it is worn
    tight and nothing sees its back."""
    away = np.abs(surface) - thick if under is None else np.maximum(surface - thick, -surface - under)
    a, b = away + r, edge + r
    return np.hypot(np.maximum(a, 0), np.maximum(b, 0)) + np.minimum(np.maximum(a, b), 0) - r


def rolled(surface, edge, r):
    return np.hypot(surface, edge) - r


def dents(p, scale, depth, seed):
    return depth * smooth(0.6, 0.85, noise(p, scale, seed)) if Clay.fine else 0.0
