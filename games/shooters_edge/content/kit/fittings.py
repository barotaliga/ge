# What the things a player picks up are put together from, over kit/sdf.py: the materials a point can
# be of (item_coat.py paints them), an item (`Part`), and the pieces several share: turned shapes and
# cords, the glass vial that holds an ember, straps, buckles, rolls of linen. In a sculpt's frame: x
# toward the front, y left, z up, centimetres, standing on z = 0.
#
# ge:summary Pieces the pick-up items' sculpts share: materials, an item, vial, strap, buckle, linen
# ge:keywords item pickup sculpt sdf vial strap buckle linen lathe tube material-list Part
# ge:skill original-assets assets

import numpy as np

from sdf import Frame, limb, noise, poly, ring, smooth, unit, v
from shapes import band

(IRON, PLATE, QUILT, TROUSER, LEATHER, STRAP, FUR, BRASS, MAIL, GLOW, WRAP, DARK, COWL, SOLE,
 GUNMETAL, EDGE, GLASS, WAX, WOOD) = range(1, 20)


class Part:
    """One item: its shape `f` (points to distances and materials) in the box `lo`..`hi`, sculpted a
    `cell` cm fine and kept at about `keep` triangles. `sheet`: which set of pictures it is painted
    on, and `share` how much more of it than its size asks. `dye`: its paint and cloth; `burns`: the
    cool and the hot of what glows in it, its tongues `roil` cm long; `rust`: how rusty under paint."""

    def __init__(self, name, f, lo, hi, cell, keep, sheet="", share=1.0, dye=None, burns=None, roil=3.6, rust=0.03):
        self.name, self.f, self.cell, self.keep, self.sheet, self.share = name, f, cell, keep, sheet, share
        self.lo, self.hi = np.asarray(lo, dtype=np.float32), np.asarray(hi, dtype=np.float32)
        self.dye = None if dye is None else np.asarray(dye, dtype=np.float32)
        self.burns, self.roil, self.rust = burns, roil, rust


def lathe(p, at, pts, r=0.0):
    """A profile of (radius, height) turned about an upright axis through `at`."""
    q = p - v(*at)
    return poly(np.stack([np.hypot(q[:, 0], q[:, 1]), q[:, 2]], 1), pts) - r


def tube(p, pts, r):
    """A round cord or bar through `pts`."""
    d = np.full(len(p), 1e3, dtype=np.float32)
    for a, b in zip(pts[:-1], pts[1:]):
        d = np.minimum(d, limb(p, a, b, r, r))
    return d


def arc(f, n):
    """`n` + 1 points of a curve f(0..1)."""
    return [f(i / n) for i in range(n + 1)]


def lying(p, at, axis):
    """The points in the frame of a thing laid down along `axis` (its own z), its foot at `at`."""
    z = unit(axis)
    x = v(0, 0, 1) if abs(z[2]) < 0.9 else v(1, 0, 0)
    x = unit(x - z * float(np.dot(x, z)))
    return Frame(at, x=x, z=z).into(p)


def vial(c, q, h, r, claws=4, wax=True):
    """The one vessel every healing item carries, `h` high and `r` wide, standing on its own z = 0:
    an iron cup with claws, glass filled to three quarters, an iron collar and a wax-dipped stop."""
    s = h / 26.0
    rr = np.hypot(q[:, 0], q[:, 1])
    z = q[:, 2]
    glass = lathe(q, (0, 0, 0), [(0, 2.4 * s), (r - 1.2 * s, 2.4 * s), (r - 0.2 * s, 5 * s), (r, 9 * s), (r, 13 * s), (r * 0.86, 15.6 * s),
                                 (r * 0.44, 18.2 * s), (r * 0.36, 19.4 * s), (r * 0.36, 22.4 * s), (0, 22.4 * s)], 0.25 * s)
    c.add(glass, GLASS)
    c.dye((glass < 0.4 * s) & (z < 15.0 * s) & (np.abs(glass - c.d) < 1e-3), GLOW)
    cup = lathe(q, (0, 0, 0), [(0, 0.3), (r + 0.5 * s, 0.3), (r + 0.9 * s, 1.4 * s), (r + 0.4 * s, 2.6 * s), (r + 0.7 * s, 3.8 * s),
                               (r + 0.3 * s, 4.4 * s), (0, 4.4 * s)], 0.25 * s)
    c.add(cup, IRON)
    a = np.arctan2(q[:, 1], q[:, 0])
    k = np.pi * 2 / claws
    side = ((a + k / 2) % k - k / 2) * rr
    claw = np.maximum(np.abs(side) - (1.5 * s - 0.09 * (z - 4 * s)), np.maximum(z - 16.6 * s, 3 * s - z))
    c.add(band(glass, claw, 0.75 * s, 0.25 * s, under=0.8 * s), IRON)
    c.add(ring(q, (0, 0, 17.4 * s), r * 0.62, 0.62 * s), IRON)
    c.add(ring(q, (0, 0, 21.8 * s), r * 0.40, 0.62 * s), BRASS)
    if wax:
        run = 2.2 * s * smooth(0.45, 0.8, noise(np.stack([a * 1.3, a * 0, a * 0 + 3], 1), 0.8, 4))
        c.add(np.maximum(lathe(q, (0, 0, 0), [(0, 20 * s), (r * 0.42, 20.2 * s), (r * 0.42, 22.6 * s), (r * 0.30, 23 * s), (r * 0.33, 25.4 * s),
                                              (0, 25.9 * s)], 0.3 * s), 22.2 * s - run - z), WAX)
    return c


def strap(c, body, across, half, thick=0.7, mat=LEATHER):
    """A strap over a surface: `across` is the distance from its middle line."""
    c.add(band(body, np.abs(across) - half, thick, 0.25, under=0.6), mat)
    return c


def buckle(c, q, w=3.2, h=2.6, mat=BRASS):
    """A square buckle in the plane of q's first two axes, facing its third."""
    out = np.maximum(np.maximum(np.abs(q[:, 0]) - w, np.abs(q[:, 1]) - h), np.abs(q[:, 2]) - 0.6)
    inn = np.maximum(np.abs(q[:, 0]) - w + 0.95, np.abs(q[:, 1]) - h + 0.95)
    c.add(np.maximum(out, -inn), mat)
    c.add(limb(q, (0, -h + 0.4, 0.4), (0, h - 0.2, 0.5), 0.42, 0.36), mat)
    return c


def linen(c, q, r, half, turns=4):
    """A roll of linen along q's y: its layers show at the ends."""
    rr = np.hypot(q[:, 0], q[:, 2])
    a = np.arctan2(q[:, 2], q[:, 0])
    lay = rr - (a + np.pi) / (2 * np.pi) * (r / turns)
    end = np.abs(q[:, 1]) - half + 0.35 * np.abs(np.sin(np.pi * lay / (r / turns))) - 0.5 * (noise(q, 3.0, 9) - 0.5)
    d = np.maximum(rr - r - 0.25 * np.sin(q[:, 1] * 0.9 + 2 * np.sin(a)) - 0.4 * (noise(q, 5.0, 8) - 0.5), end)
    c.add(d + 0.3, WRAP)
    return d
