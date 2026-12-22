# The vitals' sculpt: what heals a player and what armours him, each item a few parts as signed
# distances with a material a point (kit/sdf.py), in the sculpt's frame: x toward the front, y left,
# z up, centimetres, standing on z = 0 with its middle over the origin; 2.5 cm is one game unit.
#
# THE IDEA. Everything here could have come off the warden (../../players/warden). What heals is his
# EMBER, the fire behind his visor, kept in glass and carried by a surgeon: iron, leather, linen.
# What armours is his harness, a layer more at each step: scales, mail, plate, all of it. No cross
# and no letter: glass that burns says health, a shape a body fits in says armour, and how much is
# said by the shape (one vial, a tool, a roll, a bag, a coffer, a heart in a cage of ribs; sleeves,
# one shoulder, two shoulders and a skirt).
#
# ge:summary The health and armour items' sculpt: vial, stim, dressing, satchel, coffer, heart, armours
# ge:keywords item pickup health armour armor-shard health-pack stim mega-health vial satchel sculpt sdf
# ge:keywords mail cuirass harness lamellar ember glass
# ge:skill original-assets assets

import numpy as np

from sdf import (Clay, Frame, ball, both, box, cut, dot, egg, join, length, limb, noise, poly, ring,
                 rod, smooth, unit, v)
from shapes import band, barrel, dents, rolled

(IRON, PLATE, QUILT, TROUSER, LEATHER, STRAP, FUR, BRASS, MAIL, GLOW, WRAP, DARK, COWL, SOLE,
 GUNMETAL, WOOD, EDGE, GLASS, WAX) = range(1, 20)


class Part:
    def __init__(self, name, f, lo, hi, cell, keep):
        self.name, self.f, self.cell, self.keep = name, f, cell, keep
        self.lo, self.hi = np.asarray(lo, dtype=np.float32), np.asarray(hi, dtype=np.float32)


# ---- shared pieces ----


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


# ---- what heals ----


def health_shard(p):
    c = Clay(p)
    vial(c, p, 26.0, 5.6)
    # A cord round the neck, its ends hanging.
    c.add(ring(p, (0, 0, 18.4), 3.4, 0.55), STRAP)
    c.add(tube(p, [(3.2, 1.2, 18.4), (5.0, 2.6, 16.8), (5.9, 3.0, 13.0), (6.2, 3.8, 10.4)], 0.5), STRAP)
    c.add(tube(p, [(3.2, 0.6, 18.4), (5.4, 0.2, 16.9), (6.3, -0.4, 14.6)], 0.5), STRAP)
    return c.done()


def stim(p):
    c = Clay(p)
    r = np.hypot(p[:, 0], p[:, 1])
    a = np.arctan2(p[:, 1], p[:, 0])
    # The foot that keeps the needle off the ground: a ring on three bowed legs.
    c.add(ring(p, (0, 0, 1.3), 8.2, 1.2), IRON)
    for i in range(3):
        t = i * 2 * np.pi / 3 + 0.5
        d = np.array([np.cos(t), np.sin(t)])
        c.add(tube(p, [(*(d * 8.2), 1.3), (*(d * 8.6), 6.0), (*(d * 6.6), 11.0), (*(d * 3.6), 13.6)], 1.05), IRON, 0.6)
    c.add(limb(p, (0, 0, 2.4), (0, 0, 13), 0.25, 0.75), EDGE)
    c.add(lathe(p, (0, 0, 0), [(0, 10.6), (1.8, 10.8), (3.0, 12.4), (6.2, 13.2), (6.6, 14.6), (6.2, 16.6), (0, 16.6)], 0.3), IRON)
    # The glass between two collars, three bars down it.
    glass = lathe(p, (0, 0, 0), [(0, 15), (5.0, 15), (5.0, 30.5), (0, 30.5)], 0.2)
    c.add(glass, GLASS)
    c.dye((np.abs(glass - c.d) < 1e-3) & (p[:, 2] < 28), GLOW)
    k = 2 * np.pi / 3
    side = ((a - 0.5 + k / 2) % k - k / 2) * r
    c.add(band(glass, np.maximum(np.abs(side) - 1.3, np.abs(p[:, 2] - 23) - 8), 1.0, 0.3, under=0.6), IRON)
    c.add(lathe(p, (0, 0, 0), [(0, 29.6), (6.4, 29.6), (6.9, 31), (6.4, 33.4), (3.0, 34.2), (0, 34.2)], 0.3), IRON)
    c.add(ring(p, (0, 0, 31.4), 6.8, 0.55), BRASS)
    # The spring round its rod, drawn back, and the grip across the top.
    c.add(limb(p, (0, 0, 33), (0, 0, 46), 1.35, 1.35), EDGE)
    pitch = 2.7
    turn = ((p[:, 2] - 34.6 - a / (2 * np.pi) * pitch + pitch / 2) % pitch) - pitch / 2
    coil = np.hypot(r - 3.5, turn * 0.95) - 0.72
    c.add(np.maximum(coil, np.abs(p[:, 2] - 38.6) - 4.4), GUNMETAL)
    c.add(lathe(p, (0, 0, 0), [(0, 43), (4.4, 43), (4.6, 44.2), (2.6, 45.4), (0, 45.4)], 0.2), IRON)
    grip = limb(p, (0, -9.2, 47.4), (0, 9.2, 47.4), 2.15, 2.15) - 0.28 * np.abs(np.sin(p[:, 1] * 1.5 + p[:, 0] * 0.35))
    c.add(grip, LEATHER, 0.4)
    for s in (-1, 1):
        c.add(rod(p, (0, s * 9.4, 47.4), (0, s * 12.0, 47.4), 2.7, 0.7), IRON)
    return c.done()


def health_small(p):
    c = Clay(p)
    q = p - v(0, 0, 10.6)
    roll = linen(c, q, 10.6, 19.5)
    # The loose end laid out in front of it.
    y, x, z = p[:, 1] + 2.5, p[:, 0], p[:, 2]
    tail = np.maximum(np.abs(z - 1.0 - 1.1 * np.sin((x - 8) * 0.32) * smooth(8, 14, x)) - 0.75, np.maximum(np.abs(y - 0.06 * x) - 12.5 + 1.2 * noise(p, 2.5, 3), np.maximum(-x, x - 23 + 2.0 * noise(p, 2.0, 6))))
    c.add(tail, WRAP, 0.8)
    for s in (-1, 1):
        strap(c, roll, p[:, 1] - s * 10.5, 2.3, 0.85)
    # The vial strapped on top of it, aslant.
    f = lying(p, (0.5, -13.5, 25.2), (0.10, 1, 0))
    vial(c, f, 27.0, 4.6)
    for s in (-1, 1):
        yy = np.abs(p[:, 1] - s * 10.5) - 2.3
        loop = np.hypot(p[:, 0] - 0.3, p[:, 2] - 24.6) - 6.4
        c.add(np.maximum(np.maximum(np.abs(loop) - 0.8, yy), 17 - p[:, 2]), LEATHER, 0.6)
    b = Frame((10.9, 10.5, 13.4), x=(0, 1, 0), z=(1, 0, 0.27)).into(p)
    buckle(c, b, 3.4, 2.6)
    b = Frame((10.9, -10.5, 13.4), x=(0, 1, 0), z=(1, 0, 0.27)).into(p)
    buckle(c, b, 3.4, 2.6)
    return c.done()


def health_medium(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    bulge = 1.8 * smooth(30, 0, np.abs(y)) + 1.0 * (noise(p, 9.0, 2) - 0.5)
    half_y = 25.5 - 0.10 * (z - 17) * smooth(14, 34, z)
    bag = np.maximum(np.abs(x) - 11.0 - bulge + 0.12 * np.maximum(z - 20, 0), np.maximum(np.abs(y) - half_y, np.abs(z - 17.5) - 16.8))
    a = np.stack([np.abs(x) - 11.0 - bulge + 0.12 * np.maximum(z - 20, 0), np.abs(y) - half_y, np.abs(z - 17.5) - 16.8], 1) + 4.0
    bag = length(np.maximum(a, 0)) + np.minimum(a.max(1), 0) - 4.0
    c.add(bag, LEATHER)
    # Seams proud of the bag down both ends, the iron-shod corners at the foot.
    c.add(band(bag, np.abs(np.abs(x) - 8.0) - 0.7, 0.7, 0.3, under=0.4), STRAP)
    foot = np.maximum(z - 6.0 - 3.5 * smooth(17, 25, np.abs(y)), 13 - np.abs(y))
    c.add(band(bag, foot, 0.9, 0.3, under=0.6), IRON)
    # The flap over the front, its tongue buckled down between the vials.
    lip = 15.0 + 0.011 * y * y
    lip = np.where(np.abs(y) < 5.0, 9.5, lip)
    flap = np.maximum(np.maximum(lip - z, -x - 9), np.abs(y) - 24.0)
    c.add(band(bag, flap, 1.4, 0.4, under=0.4), LEATHER)
    c.add(band(bag - 0.9, np.maximum(np.abs(flap + 1.0) - 0.8, 0.5 - x), 0.9, 0.3, under=0.4), STRAP)
    b = Frame((14.3, 0, 13.5), x=(0, 1, 0), z=(1, 0, 0.02)).into(p)
    buckle(c, b, 4.2, 3.0)
    for s in (-1, 1):
        f = p - v(16.4, s * 14.2, 1.2)
        vial(c, f, 28.0, 4.9)
        loop = np.hypot(x - 16.0, y - s * 14.2) - 6.0
        c.add(np.maximum(np.maximum(np.abs(loop) - 0.75, np.abs(z - 9.5) - 2.2), 10 - x), STRAP)
    # A roll of linen buckled on top.
    q = p - v(-0.5, 0, 41.0)
    roll = linen(c, q, 7.6, 18.0)
    for s in (-1, 1):
        strap(c, roll, y - s * 9.5, 1.9, 0.8, STRAP)
        c.add(np.maximum(np.maximum(np.abs(y - s * 9.5) - 1.9, np.abs(np.abs(x + 0.5) - 8.0) - 0.7), np.abs(z - 37.5) - 4.0), STRAP)
    # The shoulder strap's iron rings and its folded ends.
    for s in (-1, 1):
        c.add(ring(p, (0, s * 27.4, 29.0), 3.0, 0.85, axis=0), IRON)
        c.add(tube(p, [(0, s * 28.8, 26.4), (0.5, s * 30.0, 18), (1.0, s * 29.4, 9), (1.5, s * 31, 2)], 1.0) - 0.0, STRAP)
    return c.done()


def health_large(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    # The coffer: boards bound in iron, wider at the top.
    flare = 0.07 * z
    hx, hy = 16.5 + flare, 34.0 + flare
    a = np.stack([np.abs(x) - hx, np.abs(y) - hy, np.abs(z - 15.0) - 14.0], 1) + 1.2
    case = length(np.maximum(a, 0)) + np.minimum(a.max(1), 0) - 1.2
    board = 0.45 * smooth(0.55, 0.15, np.abs((z / 7.0) % 1.0 - 0.5) * 2 - 0.45 + 0.0) * 0 + 0.55 * smooth(0.35, 0.0, np.abs((z + 1.2) % 7.0 - 3.5) * 0 + np.minimum((z + 1.2) % 7.0, 7.0 - (z + 1.2) % 7.0))
    c.add(case + board, WOOD)
    inside = np.maximum(np.maximum(np.abs(x) - hx + 2.6, np.abs(y) - hy + 2.6), 20.0 - z)
    c.carve(inside, DARK)
    for yy in (0, 22.5):
        w = np.abs(np.abs(y) - yy) - 2.3
        c.add(band(case, np.maximum(w, z - 29.0), 1.0, 0.3, under=0.8), IRON)
    corner = np.maximum(np.maximum(hx - 5.5 - np.abs(x), hy - 6.0 - np.abs(y)), z - 29)
    c.add(band(case, corner, 1.2, 0.4, under=0.8), IRON)
    c.add(band(case, np.abs(z - 27.6) - 1.7, 1.3, 0.4, under=1.4), IRON)
    c.add(band(case, np.abs(z - 2.6) - 1.7, 1.3, 0.4, under=1.0), IRON)
    for yy in (-31, -22.5, 0, 22.5, 31):
        for zz in (6.8, 23.0):
            c.add(ball(p, (hx_at(zz) + 0.9, yy, zz), 1.05), BRASS)
            c.add(ball(p, (-hx_at(zz) - 0.9, yy, zz), 1.05), BRASS)
    # Five vials in a rack down the middle, linen packed at both ends.
    rack = box(p, (0, 0, 27.0), (12, 25.0, 1.3), 0.4)
    c.add(rack, STRAP)
    for i in range(5):
        k = i - 2
        f = p - v(0.0, k * 10.0, 21.0 + (1.6 if k % 2 == 0 else 0.0))
        vial(c, f, 29.0, 4.5)
    for s in (-1, 1):
        q = Frame((0, s * 29.0, 28.5), x=(0, 1, 0), z=(0, 0, 1)).into(p)
        linen(c, q, 5.6, 12.5, 3)
    # The bail: an iron bow over the glass with a wrapped grip.
    bow = arc(lambda t: (0, -38.2 * np.cos(np.pi * t), 26.0 + 36.0 * np.sin(np.pi * t) ** 0.6), 16)
    c.add(tube(p, bow, 1.5), IRON)
    grip = limb(p, (0, -11, 62.0), (0, 11, 62.0), 2.5, 2.5) - 0.3 * np.abs(np.sin(y * 1.4 + x * 0.4))
    c.add(grip, LEATHER, 0.5)
    for s in (-1, 1):
        c.add(rod(p, (-3.0, s * 37.6, 25.5), (3.0, s * 37.6, 25.5), 3.2, 0.8), IRON)
    return c.done()


def hx_at(z):
    return 16.5 + 0.07 * z


def heart_vessel(p, swell=0.0):
    """The glass at the middle of the mega health: a heart's outline, two lobes and a point."""
    k = 1.0 + swell
    d = egg(p, (0.5, 8.0, 56.5), (12.5 * k, 11.5 * k, 13.5 * k))
    d = join(d, egg(p, (1.0, -8.5, 58.0), (12.0 * k, 11.0 * k, 12.0 * k)), 2.5)
    d = join(d, egg(p, (1.5, 0.5, 45.0), (12.0 * k, 13.0 * k, 15.0 * k)), 6.0)
    d = join(d, egg(p, (2.0, 2.5, 34.0), (6.5 * k, 6.0 * k, 9.0 * k)), 9.0)
    return d


def rib(t, zz, rx, ry, drop):
    """A rib's middle line from the spine (0) out, round and down to the breastbone (1)."""
    w = np.pi * (1 - t)
    return (-1.5 + rx * np.cos(w), ry * np.sin(w) ** 0.8, zz + 3.0 * np.sin(np.pi * t) * (1 - t) - drop * t ** 1.15)


def health_mega(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    heart = heart_vessel(p)
    c.add(heart, GLOW)
    # Iron veins cast round the glass.
    vein = np.abs(np.sin(0.16 * z + 0.9 * np.sin(np.arctan2(y, x) * 2 + 0.06 * z) + 0.7)) * 5.0
    c.add(band(heart, vein - 1.0, 0.9, 0.3, under=0.8), IRON)
    # Its neck, as every vial's: glass, an iron collar, a brass ring and the wax-dipped stop.
    c.add(lathe(p, (0.5, 0, 0), [(0, 60), (8.6, 62), (6.6, 68), (4.8, 71), (4.4, 77.5), (0, 77.5)], 0.6), GLASS)
    c.add(ring(p, (0.5, 0, 69.5), 6.4, 1.3), IRON)
    c.add(ring(p, (0.5, 0, 76.5), 5.0, 1.2), BRASS)
    turn = np.arctan2(y, x - 0.5)
    run = 4.5 * smooth(0.45, 0.8, noise(np.stack([turn * 1.3, turn * 0, turn * 0 + 5], 1), 0.8, 4))
    c.add(np.maximum(lathe(p, (0.5, 0, 0), [(0, 72), (5.2, 72.5), (5.2, 78.6), (3.8, 79.4), (4.2, 86.5), (0, 87.6)], 0.5),
                     78.0 - run - z), WAX)
    # The spine at the back: iron bones on a rod.
    for i in range(9):
        zz = 11 + i * 8.6
        xx = -19.5 - 3.0 * np.sin(np.pi * (zz - 8) / 74)
        q = p - v(xx, 0, zz)
        c.add(box(q, (0, 0, 0), (3.4, 4.6, 2.9), 1.0), IRON)
        c.add(limb(q, (-2.5, 0, 0.5), (-7.5, 0, -1.8), 1.7, 0.9), IRON, 0.8)
    c.add(tube(p, arc(lambda t: (-19.5 - 3.0 * np.sin(np.pi * t), 0, 8 + 74 * t), 8), 2.0), DARK)
    # Five pairs of ribs, down and round to the breastbone; the lowest hang open.
    for zz, rx, ry, drop, end in ((82, 14.5, 17.5, 13, 1.0), (73.5, 20.0, 24.0, 17, 1.0), (63.5, 23.0, 28.5, 19, 1.0),
                                  (52.0, 22.5, 29.5, 19, 0.80), (40.5, 20.5, 26.5, 17, 0.64)):
        pts = arc(lambda t: rib(t * end, zz, rx, ry, drop), 16)
        # A rib is a blade, deeper than it is thick.
        q = np.stack([p[:, 0], np.abs(y), z / 2.6], 1)
        c.add(tube(q, [(a, b, h / 2.6) for a, b, h in pts], 1.25), IRON, 0.8)
        if end < 1:
            e = pts[-1]
            c.add(ball(np.stack([p[:, 0], np.abs(y), z], 1), e, 2.7), BRASS)
    # The breastbone: a short plate the upper ribs are riveted to.
    sb = Frame((18.6, 0, 57.5), x=(0, 1, 0), z=(1, 0, 0.17)).into(p)
    plate = poly(sb[:, :2], [(-6.6, 14.5), (-3.6, 17.0), (3.6, 17.0), (6.6, 14.5), (4.4, 6), (5.6, -8), (0, -18.0), (-5.6, -8), (-4.4, 6)])
    c.add(np.maximum(plate, np.abs(sb[:, 2] - 0.7 + 0.03 * sb[:, 0] ** 2) - 1.4) , PLATE)
    for yy, zz in ((0, 69), (0, 56.5), (0, 45)):
        c.add(ball(p, (20.9 - (zz - 57.5) * 0.17, yy, zz), 1.35), BRASS)
    # The foot: a ring on three claws, the spine let into it; the heart hangs in a sling of chain.
    c.add(ring(p, (-2, 0, 2.2), 19.0, 2.1), IRON)
    for t in (np.pi, 0.95, -0.95):
        d = np.array([np.cos(t), np.sin(t)])
        c.add(tube(p, [(-2 + 19 * d[0], 19 * d[1], 2.2), (-2 + 20.5 * d[0], 20.5 * d[1], 8), (-2 + 13 * d[0], 13 * d[1], 14), (0, 0, 19)], 1.7), IRON, 1.0)
    c.add(lathe(p, (1.5, 2.5, 0), [(0, 16), (3.0, 16.5), (6.5, 21), (8.0, 27.5), (7.2, 28.4), (0, 28.4)], 0.4), IRON)
    return c.done()


# ---- what armours ----


def scale_plate(c, q, lean):
    """One scale of lamellar, standing on its q z = 0: rounded above, square below, holed for its
    lacing, bent across."""
    y, z = q[:, 1], q[:, 2]
    out = np.where(z > 19, np.hypot(y, (z - 19) * 1.0) - 8.2, np.maximum(np.abs(y) - 8.2, -z))
    face = q[:, 0] - 0.028 * -(y**2) - 1.1 * smooth(3.5, 0, np.abs(y))
    c.add(np.maximum(np.maximum(out, np.abs(face) - 0.95), -1e3), PLATE)
    c.add(rolled(face, out + 0.5, 0.95), EDGE)
    for s in (-1, 1):
        for zz in (5.0, 9.0, 18.5):
            c.carve(np.maximum(np.hypot(y - s * 4.6, z - zz) - 0.85, np.abs(face) - 3), DARK, fine=True)
        c.add(np.maximum(np.maximum(np.abs(y - s * 4.6) - 0.7, np.abs(z - 7.0) - 2.4), np.abs(face - 1.0) - 0.55), STRAP)


def armour_shard(p):
    c = Clay(p)
    # Three scales fanned out, one before the other, and a fourth fallen in front.
    for i, (turn, x, yy) in enumerate(((0.42, -4.2, 6.6), (0.0, -0.6, 0.0), (-0.42, 3.0, -6.6))):
        f = Frame((x, yy, 1.0 + 0.6 * abs(yy) * 0.2), x=(0.97, 0.0, 0.22), y=(0, np.cos(turn), -np.sin(turn)), z=(0, np.sin(turn), np.cos(turn)))
        scale_plate(c, f.into(p), 0)
    # The thong they are strung on, knotted, its ends out in front.
    for zz in (5.2, 9.0):
        c.add(tube(p, [(-3.4, 17.0, zz + 1.6), (0.6, 9, zz), (2.6, 0, zz - 0.6), (6.0, -8, zz), (5.2, -17.0, zz + 1.6)], 0.85), LEATHER)
    c.add(ball(p, (5.8, -16.6, 8.6), 2.2), LEATHER)
    c.add(tube(p, [(5.8, -16.8, 8.4), (9, -17.5, 4.0), (13, -15.5, 1.0), (17, -16.2, 0.9)], 0.8), LEATHER)
    c.add(tube(p, [(5.8, -16.6, 8.4), (10, -14, 4.6), (12, -9.5, 1.0), (15.5, -7.5, 0.9)], 0.8), LEATHER)
    return c.done()


TORSO = [(0, 0.0, 15.0, 21.0), (12, 0.0, 14.5, 20.0), (22, 0.2, 13.8, 18.8), (36, 0.6, 16.0, 22.0), (48, 0.2, 16.2, 23.5),
         (57, -0.8, 13.6, 20.5), (64, -1.5, 9.5, 12.0), (70, -1.5, 8.5, 9.5)]


def torso(p, up=0.0, k=1.0):
    q = p - v(0, 0, up)
    return barrel(q / k, q[:, 2] / k, TORSO, 2.3) * k


def hollow(d, thick, *open_ends):
    """A shell `thick` deep under the surface `d`, open where any of `open_ends` is below 0."""
    s = np.maximum(d, -d - thick)
    for e in open_ends:
        s = np.maximum(s, -e)
    return s


def armour_light(p):
    c = Clay(p)
    x, y, z = p[:, 0], np.abs(p[:, 1]), p[:, 2]
    q = p.copy()
    q[:, 1] = y
    body = torso(p, 2.0)
    arm = limb(q, (-0.5, 17, 54), (-0.5, 38, 43), 10.5, 9.0)
    whole = join(body, arm, 5.0) + 0.7 * (noise(p, 7.0, 3) - 0.5)
    cuff = 41.5 - (y * 0.88 + (54 - z) * 0.46 + 0.0) + 3.0
    a = np.arctan2(p[:, 1], x)
    ragged = 7.0 + 2.6 * np.abs(((a * 2.6) % 1.0) - 0.5) * 2 + 2.2 * noise(p, 6.0, 14)
    neck = np.maximum(np.hypot(x + 0.5, y * 0.92) - 9.2, 58 - z)
    end = np.maximum(np.maximum(ragged - z, -cuff), z - 61)
    # The quilted coat under it: longer at the hem, the sleeves and the neck.
    under = np.maximum(whole + 1.1, np.maximum(2.2 - z, -(cuff + 2.6)))
    under = np.maximum(under, z - 63)
    c.add(under, QUILT)
    c.carve(np.maximum(whole + 3.2, np.maximum(-1e3, 6 - z) * 0 + (56 - z) * 0 - 0.0) + np.where(z > 54, 0, 1e3) + np.maximum(0, np.hypot(x + 0.5, y) - 9.5), DARK)
    hole = np.maximum(np.hypot(x + 0.8, y * 0.95) - 7.6, 56 - z)
    c.carve(hole, DARK)
    slv = dot(q - v(-0.5, 41.5, 41.2), unit((0, 21, -11)))
    c.carve(np.maximum(np.maximum(limb(q, (-0.5, 17, 54), (-0.5, 48, 37.8), 8.2, 6.8), -slv - 4.0), 30 - y), DARK)
    # The mail.
    c.add(band(whole, np.maximum(end, -neck), 0.9, 0.35, under=1.2), MAIL)
    # The collar, stuffed and stitched; the leather yoke over the shoulders; the belt.
    col = np.hypot(np.hypot((x + 0.8) / 1.0, y * 0.95) - 9.6, (z - 62.6 + 0.10 * x) * 0.62) - 2.5
    c.add(col - 0.25 * np.abs(np.sin(a * 9)), QUILT, 0.8)
    yoke = np.maximum(np.maximum(52.5 - z + 0.18 * np.maximum(y - 14, 0) + 3.5 * smooth(10, 0, y), y - 27.5), np.maximum(-neck, z - 61))
    c.add(band(whole - 0.6, yoke, 1.0, 0.35, under=0.8), LEATHER)
    c.add(rolled(whole - 0.9, yoke + 0.9, 0.75), STRAP)
    c.add(band(body - 0.4, np.abs(z - 23.5 + 0.05 * x) - 2.7, 1.3, 0.4, under=1.2), LEATHER)
    b = Frame((16.6, 0, 22.9), x=(0, 1, 0), z=(1, 0, 0)).into(p)
    buckle(c, b, 4.2, 3.4)
    c.add(tube(p, [(16.4, -4.0, 22.6), (17.4, -6.8, 18.0), (16.8, -7.2, 11.0)], 1.25), LEATHER)
    return c.done()


def lames(c, base, along, starts, wide, out, mat, edge=EDGE):
    """Plates lapped down a limb: each from `starts[i]` for `wide`, standing a little less proud."""
    for i, s in enumerate(starts):
        e = np.abs(along - s - wide / 2) - wide / 2
        e = np.maximum(e, out)
        c.add(band(base + 0.55 * i, e, 0.95, 0.35, under=1.5), mat if i % 2 == 0 else IRON)
        c.add(rolled(base + 0.55 * i - 0.3, np.maximum(along - s - wide + 0.5, out), 0.8), edge)


def plate_body(c, p, up, keel, low_mat=IRON):
    """Breast and back plate round an empty chest, with their arm holes, neck and belly lame."""
    x, y, z = p[:, 0], np.abs(p[:, 1]), p[:, 2] - up
    q = p - v(0, 0, up)
    q[:, 1] = y
    base = torso(p, up) - 1.4 - keel * smooth(7, 0, y) * smooth(4, 12, x) * smooth(14, 36, z) * smooth(62, 48, z)
    base = join(base, egg(q, (8.0, 9.5, 44.0), (11.5, 11.5, 11.0)), 5.0) + dents(p, 8.0, 0.8, 21)
    hole = np.hypot((q[:, 0] + 0.5) / 1.0, z - 51.5) - 9.8
    hole = np.where(y > 12, hole, np.maximum(hole, 12 - y))
    neck = z - 61.0 - 0.02 * y * y * 0 + 0.20 * x
    hem = 21.0 - 5.0 * smooth(16, 0, y) * smooth(-2, 6, x) - z
    edge = np.maximum(np.maximum(hem, -hole), neck)
    # The dark inside, and the padding at the neck and arm holes.
    c.add(np.maximum(np.maximum(base + 1.2, z - 60.0 + 0.2 * x), 7.5 - z), DARK)
    low = torso(p, up) - 0.8 + dents(p, 7.0, 0.6, 22)
    for i, (a, b) in enumerate(((13.5, 23.5), (6.5, 15.0))):
        dip = 3.0 * smooth(16, 0, y) * smooth(-2, 6, x)
        e = np.maximum(a - dip - z, z - b)
        c.add(band(low - 0.9 * i, e, 0.95, 0.35, under=1.5), low_mat)
        c.add(rolled(low - 0.9 * i - 0.2, e + 0.6, 0.85), EDGE)
    c.add(band(base, edge, 1.2, 0.4, under=1.8), PLATE)
    c.add(rolled(base + 0.1, edge + 0.7, 1.35), EDGE)
    return base, edge, z, y


def pauldron(c, p, side, up, big, lams, stand=0.0):
    """A shoulder's plates: a dome and `lams` lames down the arm; `stand` a fence raised by the neck."""
    q = p.copy()
    q[:, 1] = q[:, 1] * side
    q = q - v(0, 0, up)
    dome = egg(q, (-0.5, 20.5, 51.0), (12.6 * big, 16.5 * big, 13.0 * big))
    dome = dome - 0.8 * smooth(3.0, 0, np.abs(q[:, 0] + 0.5)) + dents(p, 6.0, 0.9, 31 + side)
    along = dot(q - v(-0.5, 15.0, 62.0), unit((0, 0.74, -0.67)))
    inner = 13.0 - q[:, 1]
    low = 40.0 - q[:, 2] - 4 * big
    first = np.maximum(np.maximum(along - 8.2 * big, inner), low)
    # What the plates are lined with fills the dome, so nothing is modelled that nobody sees.
    c.add(np.maximum(np.maximum(np.maximum(dome + 0.8, dome + 1.05 * lams + 0.4 - 1.05 * lams * smooth(20 * big, 6 * big, along)), inner + 0.8), low + 0.8), DARK)
    for i in range(lams, 0, -1):
        s = (4.6 + 4.4 * i) * big
        e = np.maximum(np.maximum(np.abs(along - s) - 3.6 * big, inner), low)
        c.add(band(dome + 1.05 * i, e, 1.05, 0.35, under=1.8), IRON if i % 2 else PLATE)
        c.add(rolled(dome + 1.05 * i - 0.2, np.maximum(along - s - 3.1 * big, np.maximum(inner, low)), 0.8), EDGE)
    c.add(band(dome - 0.4, first, 1.3, 0.45, under=2.2), PLATE)
    c.add(rolled(dome - 0.6, first + 0.5, 1.1), EDGE)
    for t in (-0.7, 0.0, 0.7):
        at = -0.5 + 12.6 * big * np.sin(t)
        c.add(np.maximum(np.hypot(q[:, 0] - at, along - 5.0 * big) - 1.05, np.abs(dome - 1.0) - 1.0), BRASS)
    if stand > 0:
        f = np.abs(q[:, 1] - 15.0 + 0.10 * (q[:, 2] - 62)) - 1.0
        out = np.maximum(np.hypot(q[:, 0] + 0.5, (q[:, 2] - 62) * 0.95) - 12.0 * stand, 60 - q[:, 2])
        c.add(np.maximum(f, out), PLATE, 0.8)
        c.add(rolled(f + 1.0, out, 1.2), EDGE)


def armour_medium(p):
    c = Clay(p)
    up = 1.0
    base, edge, z, y = plate_body(c, p, up, 2.2)
    x = p[:, 0]
    # A gorget round the neck, one shoulder of plate, a buckled strap over the other.
    g = np.hypot((x + 1.0 + 0.0) / 1.0, p[:, 1] * 0.92) - 10.4 + 0.10 * (z - 60)
    c.add(band(g, np.maximum(58.5 - z - 0.15 * x, z - 67.5 + 0.12 * x), 0.95, 0.35, under=0.8), IRON)
    c.add(rolled(g, z - 67.3 + 0.12 * x, 1.1), EDGE)
    pauldron(c, p, 1, up, 1.0, 3)
    s = np.abs(p[:, 1] + 15.5) - 3.4
    c.add(band(base - 0.9, np.maximum(np.maximum(s, 45 - z), z - 61.5), 1.1, 0.35, under=0.8), LEATHER)
    b = Frame((13.4, -15.5, 53.0 + up), x=(0, 1, 0), z=(0.80, -0.1, 0.60)).into(p)
    buckle(c, b, 4.4, 3.2)
    # Straps at the flank.
    for zz in (27, 35):
        c.add(band(base - 0.5, np.maximum(np.abs(z - zz) - 1.7, np.abs(x + 0.5) - 6.0), 1.0, 0.3, under=0.6), STRAP)
    return c.done()


def armour_heavy(p):
    c = Clay(p)
    up = 13.0
    base, edge, z, y = plate_body(c, p, up, 3.0)
    x = p[:, 0]
    # The tall collar that covers a jaw.
    g = np.hypot((x + 1.0) / 1.06, p[:, 1] * 0.92) - 11.4 - 0.10 * (z - 60) - 1.2 * smooth(6, 0, y) * smooth(0, 9, x)
    top = z - 75.0 - 0.28 * x
    c.add(band(g, np.maximum(58.0 - z - 0.15 * x, top), 1.1, 0.4, under=0.8), IRON)
    c.add(rolled(g, top + 0.4, 1.35), EDGE)
    c.add(band(g - 0.9, np.maximum(58.0 - z - 0.2 * x, z - 65.5 - 0.1 * x), 1.1, 0.4, under=0.8), PLATE)
    c.add(rolled(g - 0.9, z - 65.4 - 0.1 * x, 1.1), EDGE)
    for s in (-1, 1):
        pauldron(c, p, s, up, 1.22, 3, 1.0)
    # The skirt of mail, and over it the tassets hung on straps and the cloth between them.
    skirt = barrel(p, p[:, 2], [(0, 0.0, 20.5, 27.5), (14, 0.0, 17.5, 24.0), (24, 0, 15.0, 21.0)], 2.2)
    a = np.arctan2(p[:, 1], x)
    c.add(np.maximum(np.maximum(skirt, -skirt - 2.5), np.maximum(3.0 + 1.6 * np.abs(((a * 2.2) % 1) - 0.5) * 2 - p[:, 2], p[:, 2] - 23)), MAIL)
    cloth = np.maximum(np.maximum(y - 7.4 + 0.05 * p[:, 2], np.maximum(1.2 + 1.8 * noise(p, 4, 6) - p[:, 2], p[:, 2] - 22)), 2 - x)
    c.add(band(skirt - 1.2 - 0.6 * np.sin(p[:, 1] * 0.9), cloth, 0.7, 0.25, under=0.7), COWL)
    for i, (hi, lo) in enumerate(((20.5, 12.5), (14.0, 5.5))):
        e = np.maximum(np.maximum(lo - p[:, 2], p[:, 2] - hi), np.abs(np.abs(a) - 0.98) * 21 - 9.4 + 0.12 * (hi - p[:, 2]))
        c.add(band(skirt - 2.2 + 0.6 * (1 - i), e, 1.1, 0.4, under=1.0), PLATE if i == 0 else IRON)
        c.add(rolled(skirt - 2.4 + 0.6 * (1 - i), e + 0.7, 1.05), EDGE)
    c.add(band(skirt - 1.0, np.abs(p[:, 2] - 21.5) - 2.0, 1.2, 0.4, under=1.0), LEATHER)
    b = Frame((18.4, 0, 21.4), x=(0, 1, 0), z=(1, 0, 0)).into(p)
    buckle(c, b, 4.2, 3.2)
    return c.done()


ITEMS = [
    Part("health_shard", health_shard, (-9, -9, -1), (9, 9, 28), 0.45, 900),
    Part("stim", stim, (-12, -14, -1), (12, 14, 51), 0.5, 1700),
    Part("health_small", health_small, (-14, -23, -1), (27, 23, 34), 0.6, 1900),
    Part("health_medium", health_medium, (-16, -34, -1), (25, 34, 51), 0.65, 2600),
    Part("health_large", health_large, (-22, -44, -1), (22, 44, 67), 0.75, 3400),
    Part("health_mega", health_mega, (-33, -33, -1), (27, 33, 94), 0.75, 3800),
    Part("armour_shard", armour_shard, (-12, -24, -1), (21, 24, 33), 0.55, 1400),
    Part("armour_light", armour_light, (-22, -50, -1), (24, 50, 78), 0.75, 2600),
    Part("armour_medium", armour_medium, (-24, -34, -1), (26, 44, 78), 0.75, 3000),
    Part("armour_heavy", armour_heavy, (-30, -48, -1), (32, 48, 95), 0.8, 4000),
]
