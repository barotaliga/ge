# The spoils' sculpt: what the mission packs, Team Arena and Return to Castle Wolfenstein lay down
# beside the powers, the gear and the vitals, each a few parts as signed distances with a material a
# point (kit/sdf.py), in the sculpt's frame: x toward the front, y left, z up, centimetres, standing
# on z = 0 with its middle over the origin; 2.5 cm is one game unit.
#
# THE IDEA. As for the powers, the plainest thing of the warden's world that does the job. Two
# hatchets strike twice; a keg goes up with all round it; a wolf-hound's spiked collar hurts what
# bites; a jack-in-the-box is a gift nobody can guess; a miner's goggles see in the dark. Who comes
# to help is called with a horn, flown off a perch, or let out of a hive that was struck. Of those
# who chose one trait, the scout wears a plumed hat and no more, the guard is an anvil, and the
# third is a mill that never runs out of cartridges. A soldier's kettle hat, his bread and cheese by
# a candle, and a bird roasting over coals need no idea at all.
#
# ge:summary The spoils' sculpt: hatchets, keg, spiked collar, jack-in-the-box, goggles, helpers, traits, food
# ge:keywords item pickup double-damage doubler kamikaze empathy goggles sphere horn hawk hive scout guard
# ge:keywords ammo-regen helmet food sculpt sdf hatchet keg collar jack-in-the-box anvil hat mill
# ge:skill original-assets assets

import numpy as np

from fittings import (BRASS, COWL, DARK, EDGE, GLASS, GLOW, GUNMETAL, IRON, LEATHER, PLATE, SOLE, STRAP, WAX,
                      WOOD, WRAP, Part, arc, buckle, lathe, lying, tube)
from sdf import Clay, Frame, ball, box, cloud, egg, join, limb, noise, poly, ring, rod, slab, smooth, unit, v
from shapes import band, dents


def turned(p):
    """How far from the upright axis, and which way."""
    return np.hypot(p[:, 0], p[:, 1]), np.arctan2(p[:, 1], p[:, 0])


def spoke(a, count, r, at=0.0):
    """The distance along a circle of radius `r` to the nearest of `count` even directions."""
    k = 2 * np.pi / count
    return np.abs((a - at + k / 2) % k - k / 2) * r


# ---- the mission packs' ----


def power_double(p):
    """Two hatchets let into one chopping block, their hafts apart, both bits hot from the blow."""
    c = Clay(p)
    r, a = turned(p)
    z = p[:, 2]
    wide = 22.0 + 1.6 * np.sin(3 * a + 1) + 1.0 * np.sin(5 * a) + 2.2 * smooth(8, 0, z)
    block = np.maximum(r - wide + 1.2 * noise(np.stack([a * 9, a * 0, z * 0.05], 1), 1.0, 4), np.abs(z - 15.5) - 15.0)
    c.add(block - 0.3, WOOD)
    for zz in (5.5, 25.5):
        c.add(np.maximum(np.maximum(r - wide - 1.0, wide - 1.5 - r), np.abs(z - zz) - 1.9), IRON)
        for k in range(6):
            w = k * np.pi / 3 + 0.3
            c.add(ball(p, ((wide.mean() + 1.0) * np.cos(w), (wide.mean() + 1.0) * np.sin(w), zz), 1.2), BRASS)
    for s in (-1, 1):
        # Each in its own frame: the haft up its z, the bit toward its -x, driven in at a lean.
        q = Frame((s * 6.5, s * 1.0, 39.5), x=(-s * 0.10, -s * 0.60, 0.80), z=(s * 0.08, s * 0.80, 0.60)).into(p)
        x, y, h = q[:, 0], q[:, 1], q[:, 2]
        # A bearded head: thick at the eye, drawn down to the edge.
        out = poly(np.stack([x, h], 1), [(5.6, 2.0), (5.6, 10.5), (-3.0, 11.5), (-15.0, 16.0), (-17.0, 8.0), (-15.6, -4.0), (-9.0, 1.0), (-3.0, 2.0)])
        thick = 3.5 * smooth(-17.5, 1.0, x) + 0.35
        head = np.maximum(out, np.abs(y) - thick) - 0.3 + dents(q, 5.0, 0.4, 5)
        c.add(head, IRON)
        c.dye((np.abs(head - c.d) < 1e-3) & (x + 0.8 * (noise(p, 3.0, 3) - 0.5) < -11.5), GLOW)
        haft = np.maximum(np.hypot((x - 0.8 * np.sin(h * 0.075)) / 1.35, y) - 2.0, np.abs(h - 25.0) - 25.5)
        c.add(haft, WOOD)
        wind = 0.35 * np.abs(np.sin(h * 1.1 + 0.5 * np.arctan2(y, x)))
        c.add(np.maximum(np.hypot((x - 0.8 * np.sin(h * 0.075)) / 1.3, y) - 2.6 - wind, np.abs(h - 40.0) - 8.0), LEATHER)
        c.add(np.maximum(np.hypot(x / 1.3, y) - 3.0, np.abs(h - 50.0) - 1.6), IRON)
        c.add(rod(q, (0, 0, 10), (0, 0, 13.6), 3.4, 0.5), EDGE)
    return c.done()


def power_keg(p):
    """A keg stood on end, swollen, light through every seam of it and its cord nearly burnt down."""
    c = Clay(p)
    r, a = turned(p)
    z = p[:, 2]
    wide = 19.0 + 6.5 * (1 - ((z - 29.0) / 28.5) ** 2) + 1.0 * np.sin(2 * a)
    k = 2 * np.pi / 13
    side = spoke(a, 13, r)
    off = np.floor((a + k / 2) / k)
    stave = r - wide - 0.7 * np.sin(off * 2.3) * smooth(26, 10, np.abs(z - 29))
    c.add(np.maximum(r - wide + 2.2, np.abs(z - 27.0) - 24.5), GLOW)
    gap = 0.5 + 1.0 * smooth(20, 4, np.abs(z - 30)) * (0.6 + 0.4 * np.sin(off * 4.1))
    wood = np.maximum(np.maximum(stave, wide - 3.0 - r), np.abs(z - 28.8) - 28.4)
    c.add(np.maximum(wood, gap - np.abs(side - k * r / 2)) - 0.2, WOOD)
    for zz, h in ((6.0, 2.4), (17.5, 1.7), (40.5, 1.7), (51.6, 2.4)):
        c.add(np.maximum(np.abs(r - wide - 0.9) - 1.1, np.abs(z - zz - 0.05 * p[:, 1]) - h), IRON)
        for w in (0.35, 0.60):
            at = 19.0 + 6.5 * (1 - ((zz - 29.0) / 28.5) ** 2) + 2.6
            c.add(ball(p, (at * np.cos(w), at * np.sin(w), zz), 1.1), BRASS)
    c.add(rod(p, (0, 0, 1.5), (0, 0, 53.5), 18.6, 0.4), WOOD)
    # The bung, and the cord out of it, looped once and lit.
    c.add(lathe(p, (0, 0, 0), [(0, 53), (6.4, 53), (6.0, 57.0), (4.2, 59.5), (0, 59.5)], 0.4), BRASS)
    way = [(0, 0, 58)] + arc(lambda t: (6.0 - 6.0 * np.cos(2.35 * np.pi * t), 4.6 * np.sin(2.35 * np.pi * t), 63.0 + 12.0 * t), 14)
    tip = v(*way[-1]) + v(-1.0, -0.6, 5.0)
    way.append(tuple(tip))
    c.add(tube(p, way, 1.35) - 0.3 * np.sin(z * 2.6 + p[:, 0] * 2.0), WRAP, 0.8)
    q = p - tip - v(0, 0, 3.6)
    c.add(egg(q, (0, 0, 0), (3.6, 3.6, 5.4)) - 1.6 * (noise(p, 2.6, 6) - 0.4), GLOW)
    # A rope to carry it by, and the slab it will take along.
    for s in (-1, 1):
        c.add(tube(p, arc(lambda t: (-1.0 + 9.0 * np.cos(np.pi * t), s * (23.5 + 4.5 * np.sin(np.pi * t)), 45.0 - 8.5 * np.sin(np.pi * t)), 9), 1.35)
              - 0.3 * np.sin(p[:, 0] * 1.8 + z * 1.4), WRAP)
    return c.done()


def power_thorns(p):
    """A hound's collar stood on its buckle, long spikes out of it all round, a coal under each."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    mid = 45.0
    q = p - v(0, 0, mid)
    r, a = np.hypot(q[:, 1], q[:, 2]), np.arctan2(q[:, 2], q[:, 1])
    hide = np.maximum(np.abs(r - 22.6) - 1.4, np.abs(x) - 8.6 - 0.5 * np.sin(a * 7)) - 0.4
    c.add(hide + dents(p, 6.0, 0.5, 3), LEATHER)
    c.add(np.maximum(np.abs(r - 20.6) - 1.0, np.abs(x) - 7.4) - 0.3, WRAP)
    for s in (-1, 1):
        c.add(np.hypot(r - 23.4, x - s * 8.6) - 1.4, STRAP)
    n = 13
    for k in range(n):
        w = -np.pi / 2 + (k + 0.5) * 2 * np.pi / n
        d = np.array([0, np.cos(w), np.sin(w)])
        at = np.array([0, 0, mid])
        c.add(rod(p, at + d * 23.0, at + d * 26.0, 5.4, 0.6), IRON)
        c.add(ball(p, at + d * 25.4, 4.3), GLOW)
        # Four claws hold the coal and are drawn together into the spike.
        long = 18.0 if k % 2 else 15.5
        if k in (0, n - 1):
            long = 13.5
        for sx, sw in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            t = np.array([0, -np.sin(w), np.cos(w)]) * sw * 4.3 + np.array([sx * 4.3, 0, 0])
            c.add(limb(p, at + d * 25.0 + t, at + d * 30.5 + t * 0.35, 1.1, 1.5), IRON)
        c.add(limb(p, at + d * 30.0, at + d * (27.0 + long), 2.7, 0.45), EDGE)
    for k in range(n):
        w = -np.pi / 2 + k * 2 * np.pi / n
        for s in (-1, 1):
            if k:
                c.add(ball(p, (s * 5.0, 24.2 * np.cos(w), mid + 24.2 * np.sin(w)), 1.35), BRASS)
    # It stands on its buckle, in a cleft block.
    buckle(c, Frame((0, 0, mid - 25.0), x=(1, 0, 0), y=(0, 1, 0), z=(0, 0, -1)).into(p), 7.6, 4.6)
    c.add(np.maximum(box(p, (0, 0, 9.5), (11.0, 12.5, 9.2), 1.2), 25.8 - r), WOOD)
    for s in (-1, 1):
        c.add(band(box(p, (0, 0, 9.5), (11.0, 12.5, 9.2), 1.2), np.abs(y - s * 8.0) - 1.7, 0.9, 0.2, under=0.7), IRON)
    return c.done()


def power_lucky(p):
    """A box sprung open: a coil up out of it and a wooden head on the coil, grinning light."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    chest = box(p, (0, 0, 17.0), (18.0, 18.0, 15.4), 0.8)
    c.add(chest, PLATE)
    c.carve(np.maximum(np.maximum(np.abs(x), np.abs(y)) - 15.6, 8.0 - z), DARK)
    c.add(np.maximum(np.maximum(np.abs(x), np.abs(y)) - 15.4, np.abs(z - 22.0) - 2.0 - 1.4 * (noise(p, 4.0, 3) - 0.5)), GLOW)
    edges = np.sort(np.abs(np.stack([np.abs(x) - 18.0, np.abs(y) - 18.0, np.abs(z - 17) - 15.4], 1)), 1)
    c.add(np.maximum(np.hypot(edges[:, 0], edges[:, 1]) - 1.6, chest - 1.6), IRON)
    for s in (-1, 1):
        for t in (-1, 1):
            c.add(ball(p, (s * 17.4, t * 17.4, 1.9), 2.4), BRASS)
    # Studs on each side, and a crank to wind it.
    for w in range(4):
        n = v(np.cos(w * np.pi / 2), np.sin(w * np.pi / 2), 0)
        q = np.stack([p @ v(-n[1], n[0], 0), z - 17.0, p @ n - 18.6], 1)
        c.add(np.maximum(np.abs(np.abs(q[:, 0]) + np.abs(q[:, 1]) - 8.5) * 0.7 - 0.8, np.abs(q[:, 2]) - 0.8), BRASS)
    c.add(rod(p, (0, 18, 17), (0, 24.5, 17), 1.7, 0.3), EDGE)
    c.add(limb(p, (0, 24, 17), (6.0, 24.0, 25.0), 1.4, 1.4), EDGE)
    c.add(limb(p, (6.0, 23, 25.0), (6.0, 31.0, 25.0), 2.1, 2.5), WOOD)
    # The lid, thrown back.
    lid = Frame((-18.6, 0, 33.0), x=(0.42, 0, 0.91), z=(-0.91, 0, 0.42)).into(p)
    c.add(box(lid, (17.6, 0, 0), (17.6, 18.0, 1.6), 0.6), PLATE)
    c.add(np.maximum(np.maximum(np.abs(np.maximum(np.abs(lid[:, 0] - 17.6), np.abs(lid[:, 1])) - 16.8) - 1.6, np.abs(lid[:, 2]) - 2.2), -99), IRON)
    for s in (-1, 1):
        c.add(rod(p, (-18.8, s * 10 - 3, 33.0), (-18.8, s * 10 + 3, 33.0), 2.1, 0.4), BRASS)
    # The coil leans as it rises.
    t = np.linspace(0, 1, 74)
    coil = np.stack([3.0 * t ** 1.5 + (9.6 - 3.0 * t) * np.cos(t * 5 * 2 * np.pi), -4.0 * t ** 1.5 + (9.6 - 3.0 * t) * np.sin(t * 5 * 2 * np.pi), 14.0 + 47.0 * t], 1)
    c.add(tube(p, list(coil), 1.45), EDGE)
    # The head: a turned ball, two eyes and a wide mouth cut through to the light in it, a cap with a bell.
    q = p - v(4.0, -4.0, 70.0)
    f = Frame((0, 0, 0), x=(0.98, -0.10, 0.14), z=(-0.16, 0.10, 0.98)).into(q)
    head = egg(f, (0, 0, 0), (11.6, 11.6, 12.4))
    c.add(head, WOOD)
    c.add(np.maximum(head + 1.8, 0 - f[:, 0]), GLOW)
    grin = np.hypot(f[:, 1], f[:, 2] - 4.0) - 11.0
    grin = np.maximum(np.abs(grin) - 1.5 * smooth(9.5, 3.0, np.abs(f[:, 1])), np.maximum(f[:, 2] + 1.8, 0 - f[:, 0]))
    cut = np.maximum(grin, -head - 1.9)
    for s in (-1, 1):
        eye = np.maximum(np.hypot(f[:, 1] - s * 4.4, (f[:, 2] - 2.6) * 0.8) - 1.9, 0 - f[:, 0])
        cut = np.minimum(cut, np.maximum(eye, -head - 1.9))
    c.carve(cut, GLOW)
    c.add(egg(f, (11.8, 0, -0.6), (2.4, 1.8, 1.8)), WAX)
    cap = lathe(f, (0, 0, 0), [(0, 5.6), (11.8, 5.6), (11.0, 9.0), (8.0, 12.4), (0, 14.6)], 0.5)
    c.add(cap, COWL)
    for s in (-1, 1):
        # Two tails to it, one up and one fallen, a bell on each.
        out = [(0, s * 4.0, 11.5), (-1.0, s * 10.0, 17.0 if s > 0 else 14.0), (-2.0, s * 16.0, 17.0 if s > 0 else 10.0), (-2.5, s * 19.0, 12.0 if s > 0 else 2.5)]
        for j, (big, small) in enumerate(((5.6, 4.6), (4.6, 3.2), (3.2, 1.8))):
            c.add(limb(f, out[j], out[j + 1], big, small), COWL, 2.0)
        c.add(ball(f, tuple(np.array(out[-1]) - (0, 0, 3.0)), 2.9), BRASS)
    c.add(ring(f, (0, 0, 6.0), 11.7, 1.3), STRAP)
    c.add(ring(p, (3.0, -4.0, 60.2), 6.2, 2.0), COWL)
    return c.done()


def power_sight(p):
    """A miner's goggles strapped round a hat-maker's block: two short brass tubes, lit from within."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    # The block, on a turned foot.
    block = join(egg(p, (-3.0, 0, 55.0), (17.0, 14.4, 19.5)), egg(p, (2.0, 0, 42.0), (11.0, 10.4, 12.0)), 6.0)
    block = np.maximum(block, 33.0 - z)
    c.add(block, WOOD)
    c.add(lathe(p, (0, 0, 0), [(0, 0.4), (15.5, 0.4), (16.2, 2.6), (14.0, 5.0), (6.0, 7.0), (4.2, 12.0), (5.8, 17.0), (4.2, 22.0), (4.6, 28.0), (9.0, 33.6), (0, 33.6)], 0.4), WOOD)
    c.add(ring(p, (0, 0, 2.6), 15.8, 1.4), IRON)
    c.add(ring(p, (0, 0, 31.6), 7.6, 1.5), BRASS)
    # Straps round and over it.
    c.add(band(block, np.maximum(np.abs(z - 57.0 + 0.10 * x) - 3.0, x - 13.0), 1.3, 0.3, under=0.7), LEATHER)
    c.add(band(block, np.maximum(np.abs(y) - 2.1, np.maximum(60 - z, x - 9)), 1.3, 0.3, under=0.7), STRAP)
    buckle(c, Frame((-6.0, 14.8, 57.8), x=(1, 0, 0), y=(0, 0, 1), z=(0, 1, 0)).into(p), 4.0, 3.9)
    # The mask: leather, padded, shaped to a brow.
    brow = np.maximum(np.hypot(y / 1.55, (z - 57.5) * 1.05) - 10.0 + 1.6 * smooth(4, 0, np.abs(y)) * smooth(57, 48, z), 1.0 - x)
    c.add(band(block, brow, 3.0, 0.8, under=1.0), LEATHER)
    for s in (-1, 1):
        d = unit((1.0, s * 0.16, -0.02))
        at = v(11.5, s * 7.9, 57.5)
        q = lying(p, at, d)
        r, h = np.hypot(q[:, 0], q[:, 1]), q[:, 2]
        wide = 7.4 + 0.10 * h
        c.add(np.maximum(np.maximum(r - wide, wide - 1.6 - r), np.abs(h - 8.5) - 8.5), BRASS)
        for hh in (3.5, 16.0):
            c.add(np.hypot(r - 7.6 - 0.10 * hh, h - hh) - 1.35, IRON if hh > 9 else EDGE)
        a = np.arctan2(q[:, 1], q[:, 0])
        c.add(np.maximum(np.hypot(spoke(a, 14, 8.6), r - 8.3) - 0.9, np.abs(h - 10.0) - 3.2), BRASS)
        c.add(np.maximum(egg(q, (0, 0, 9.0), (7.6, 7.6, 6.4)), 6.0 - h), GLOW)
        # Two bars over each glass.
        c.add(np.maximum(np.hypot(q[:, 0], h - 16.6) - 0.85, r - 8.6), IRON)
    c.add(limb(p, (17.0, -3.0, 57.5), (17.0, 3.0, 57.5), 2.3, 2.3), EDGE)
    # A lamp's oil-can hung at the side feeds them.
    c.add(tube(p, [(18.0, -15.6, 58.0), (12.0, -19.0, 54.0), (4.0, -18.6, 47.0), (1.0, -16.6, 40.0)], 1.2), LEATHER)
    c.add(rod(p, (0.4, -14.4, 25.0), (0.4, -14.4, 40.0), 4.8, 0.9), IRON)
    c.add(ring(p, (0.4, -14.4, 28.0), 4.7, 0.9), BRASS)
    c.add(ring(p, (0.4, -14.4, 37.0), 4.7, 0.9), BRASS)
    c.add(limb(p, (0.4, -10.5, 32.0), (0.4, -4.0, 32.0), 1.4, 1.4), IRON)
    return c.done()


def call_horn(p):
    """An ox-horn as long as an arm, bound in brass, on a forked iron rest; breath burns in its bell."""
    c = Clay(p)
    # Its line: from the mouthpiece low at the back, under and up to the bell in front.
    n = 26
    t = np.linspace(0, 1, n)
    ang = -2.75 + 2.35 * t
    way = np.stack([-8.0 + (33.0 + 5.0 * t) * np.cos(ang) + 6.0 * t, 0 * t + 5.0 * np.sin(t * 3.0), 62.0 + (30.0 + 4.0 * t) * np.sin(ang) + 8.0 * t ** 2], 1)
    fat = 1.9 + 11.0 * t ** 1.55
    best = np.full(len(p), 1e3, dtype=np.float32)
    where = np.zeros(len(p), dtype=np.float32)
    for i in range(n - 1):
        a, b = way[i].astype(np.float32), (way[i + 1] - way[i]).astype(np.float32)
        h = np.clip((p - a) @ b / float(b @ b), 0, 1)
        d = np.linalg.norm(p - a - h[:, None] * b, axis=1)
        d = d - (fat[i] + h * (fat[i + 1] - fat[i]))
        on = d < best
        best = np.where(on, d, best)
        where = np.where(on, (i + h) / (n - 1), where)
    end, out = way[-1], unit(way[-1] - way[-2])
    past = (p - v(*end)) @ out
    horn = np.maximum(best, past) * 0.9
    c.add(horn + 0.35 * np.sin(where * 60) * smooth(0.55, 0.15, where), COWL)
    q = lying(p, tuple(end), tuple(out))
    r, h = np.hypot(q[:, 0], q[:, 1]), q[:, 2]
    c.carve(np.maximum(r - 11.2 - 0.25 * h, np.abs(h + 5.0) - 7.0), DARK)
    c.add(egg(q, (0, 0, -9.0), (9.6, 9.6, 7.0)) - 2.0 * (noise(p, 3.4, 4) - 0.5), GLOW)
    c.add(np.hypot(r - 12.6, h + 0.2) - 1.7, BRASS)
    for at, wide in ((0.90, 0.030), (0.60, 0.016), (0.34, 0.014)):
        c.add(band(horn, (np.abs(where - at) - wide) * 90, 1.3, 0.3, under=0.8), BRASS)
        for k in range(8):
            i = int(at * (n - 1))
            d = unit(way[i + 1] - way[i])
            u = unit(np.cross(d, (0, 1, 0)))
            w = np.cross(d, u)
            f = at * (n - 1) - i
            spot = way[i] * (1 - f) + way[i + 1] * f + (u * np.cos(k * np.pi / 4) + w * np.sin(k * np.pi / 4)) * (fat[i] + 1.4)
            c.add(ball(p, tuple(spot), 1.0), IRON)
    # The mouthpiece, and the strap it is slung by.
    m, d = way[0], unit(way[0] - way[1])
    c.add(limb(p, tuple(m), tuple(m + d * 5.0), 2.0, 1.6), BRASS)
    c.add(rod(p, tuple(m + d * 4.4), tuple(m + d * 6.6), 3.3, 0.5), BRASS)
    c.add(tube(p, [tuple(way[4] + v(0, 2.8, 0)), (-26.0, 9.0, 33.0), (-12.0, 12.0, 24.0), (4.0, 11.0, 30.0), tuple(way[17] + v(0, 7.0, 0))], 1.35), STRAP, 1.0)
    # The rest: two forks on a plank.
    c.add(box(p, (-10.0, 0, 2.6), (27.0, 10.0, 2.3), 0.7), WOOD)
    for xx in (-35.0, 15.0):
        c.add(box(p, (xx, 0, 2.6), (2.2, 10.8, 3.0), 0.5), IRON)
    for i in (6, 17):
        w, f = way[i], fat[i]
        c.add(limb(p, (w[0], 0, 4.0), (w[0], 0, w[2] - f - 5.0), 1.9, 1.7), IRON)
        for s in (-1, 1):
            c.add(tube(p, [(w[0], 0, w[2] - f - 5.0), (w[0], w[1] + s * (f + 1.0), w[2] - f * 0.8), (w[0], w[1] + s * (f + 2.2), w[2] + 1.0)], 1.5), IRON, 1.0)
    return c.done()


def call_hawk(p):
    """A hawk on her block, hooded, her eyes alight through the hood, a wing half lifted to go."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    # The block she sits on, spiked into a stone.
    c.add(lathe(p, (0, 0, 0), [(0, 0.4), (14.6, 0.4), (15.4, 3.0), (12.0, 6.4), (4.4, 8.0), (3.2, 14.0), (3.2, 20.0), (9.4, 25.0), (10.4, 28.0), (10.4, 32.0), (0, 32.6)], 0.4), WOOD)
    c.add(ring(p, (0, 0, 27.4), 10.2, 1.4), IRON)
    c.add(ring(p, (0, 0, 3.0), 15.0, 1.5), IRON)
    c.add(ring(p, (0, 0, 13.6), 3.4, 1.3), BRASS)
    # Body, leaning forward and up; a tail down behind.
    f = Frame((-1.0, 0, 51.0), x=(0.80, 0, -0.60), z=(0.60, 0, 0.80)).into(p)
    body = egg(f, (0, 0, 0), (9.6, 10.6, 17.5))
    neck = egg(p, (9.0, 0, 67.0), (7.2, 7.4, 9.0))
    ruff = 0.55 * np.abs(np.sin(f[:, 2] * 0.85 + 2.2 * np.abs(np.sin(np.arctan2(f[:, 1], f[:, 0]) * 5))))
    whole = join(body, neck, 7.0) - ruff
    c.add(whole, COWL)
    t = Frame((-10.0, 0, 38.0), x=(0.62, 0, -0.78), z=(-0.78, 0, -0.62)).into(p)
    blade = np.abs((t[:, 1] + 1.9) % 3.8 - 1.9)
    fan = np.maximum(np.maximum(np.abs(t[:, 1]) - 4.6 - 0.20 * t[:, 2], np.abs(t[:, 0] - 0.05 * t[:, 1] ** 2 * 0.3) - 1.3 + 0.35 * blade), np.abs(t[:, 2] - 9.0) - 16.0 + 0.10 * t[:, 1] ** 2)
    c.add(fan, COWL, 2.0)
    # Wings: rows of long feathers, one shut along her side, the other half open.
    for s, lift in ((-1, 0.0), (1, 1.0)):
        root = v(3.0, s * 8.6, 61.0)
        for k in range(7):
            g = k / 6.0
            shut = unit((-0.74 - 0.05 * g, -s * 0.05, -0.66 + 0.06 * g))
            wide = unit((-0.62 + 0.52 * g, s * (0.72 + 0.10 * g), -0.42 + 0.98 * g))
            d = unit(shut * (1 - lift) + wide * lift)
            long = (39.0 - 17.0 * g) if not lift else (24.0 + 11.0 * np.sin(np.pi * min(1.0, 0.25 + 0.6 * g)))
            at = root + v(-1.5 * g, s * (1.0 + 0.6 * g + 5.0 * lift * g), 3.0 * g + 7.0 * lift * g)
            up = unit(np.cross(d, (0.35, 0.0, 1.0) if not lift else (1.0, 0.0, 0.1)))
            q = Frame(tuple(at), x=tuple(up), z=tuple(d)).into(p)
            u, w, h = q[:, 0], q[:, 1], q[:, 2]
            if lift:
                u, w = w, u
            half = 3.6 * np.sqrt(np.clip(1 - ((h - long * 0.45) / (long * 0.58)) ** 2, 0.0, 1))
            quill = np.maximum(np.maximum(np.abs(w) - half, np.abs(u) - 0.95 + 0.12 * np.abs(w)), np.abs(h - long / 2) - long / 2)
            c.add(quill, COWL)
        bone = root + (v(-3.0, 0, 3.0) if not lift else v(-2.0, 11.0, 12.5))
        c.add(limb(p, tuple(root - v(0, 0, 3.0)), tuple(bone), 4.6, 3.0), COWL, 2.5)
    # The hood: leather, plumed, stitched, two slits with light behind, the beak out of it.
    head = egg(p, (12.0, 0, 76.0), (8.4, 7.4, 7.8))
    c.add(head, LEATHER)
    c.add(np.maximum(np.hypot(np.abs(y) - 0.0, head) - 0.75, 70.0 - z), STRAP)
    for s in (-1, 1):
        q = p - v(15.4, s * 6.0, 77.2)
        slit = np.maximum(np.hypot((q[:, 2] - 0.30 * q[:, 0]) * 1.5, q[:, 0] * 0.75) - 2.2, -head - 1.6)
        c.carve(slit, GLOW)
    beak = tube(p, [(18.0, 0, 75.4), (22.6, 0, 75.0), (24.6, 0, 72.6), (24.4, 0, 69.6)], 1.0)
    c.add(np.minimum(limb(p, (17.4, 0, 75.4), (23.0, 0, 74.4), 3.0, 1.7), limb(p, (23.0, 0, 74.4), (24.4, 0, 69.4), 1.7, 0.5)) + 0 * beak, GUNMETAL, 0.6)
    c.add(ring(p, (10.0, 0, 69.4), 7.2, 1.3), BRASS)
    for s in (-1, 0, 1):
        c.add(limb(p, (10.0, 0, 83.0), (4.0 - 2.0 * abs(s), s * 4.0, 92.0), 1.3, 0.8), WRAP)
    c.add(ball(p, (10.4, 0, 83.4), 1.9), BRASS)
    # Her feet, belled and tied.
    for s in (-1, 1):
        c.add(limb(p, (-1.0, s * 4.6, 42.0), (1.6, s * 5.0, 34.0), 3.6, 1.7), COWL)
        for w in (-0.6, 0.0, 0.6):
            c.add(tube(p, [(1.6, s * 5.0, 34.4), (6.4, s * 5.0 + 6.0 * w, 34.6), (9.8, s * 5.0 + 8.4 * w, 31.6)], 1.15), BRASS)
        c.add(ring(p, (1.2, s * 5.0, 36.0), 1.9, 0.9), STRAP)
        c.add(ball(p, (-1.4, s * 8.0, 35.0), 2.0), BRASS)
        c.add(tube(p, [(0.6, s * 5.4, 36.0), (-7.0, s * 6.0, 33.6), (-11.0, s * 4.0, 28.0), (-11.4, s * 2.0, 18.0)], 0.7), STRAP)
    return c.done()


def call_hive(p):
    """A straw hive on a three-legged stool, cracked by a blow, and what lives in it coming out."""
    c = Clay(p)
    r, a = turned(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    dome = lathe(p, (0, 0, 0), [(0, 26.0), (23.0, 26.0), (24.6, 32.0), (24.4, 42.0), (22.0, 54.0), (16.8, 65.0), (9.0, 73.0), (0, 76.0)], 0.6)
    coil = 1.5 * np.abs(np.sin(np.pi * (z - 26.0 - 2.0 * a / np.pi) / 4.3)) - 0.7
    twist = 0.35 * np.sin(a * 46 + z * 2.0)
    c.add(dome - coil - twist, WRAP)
    # Ties sewn up it.
    c.add(np.hypot(dome - 1.0, spoke(a, 7, r, 0.22)) - 0.8, STRAP)
    # The door, and the crack above it, both alight.
    door = np.maximum(np.where(z > 33.5, np.hypot(y, z - 33.5) - 5.2, np.maximum(np.abs(y) - 5.2, 28.0 - z)), 6 - x)
    crack = np.abs(y - 2.6 * np.sin(z * 0.42) - 0.10 * (z - 46)) - 1.7 * smooth(64, 48, z) * smooth(36.5, 42, z)
    c.carve(np.maximum(np.minimum(door, np.maximum(crack, np.maximum(6 - x, np.abs(z - 50) - 14))), -dome - 3.0), GLOW)
    c.add(np.maximum(np.abs(door) - 1.3, np.maximum(np.abs(dome - 1.4) - 1.5, 27.0 - z)), WOOD)
    # A thatched knob, tied.
    c.add(lathe(p, (0, 0, 0), [(0, 72), (6.0, 72.0), (3.6, 77.6), (4.6, 82.0), (0, 86.0)], 0.5) - 0.5 * np.abs(np.sin(a * 6)), WRAP)
    c.add(ring(p, (0, 0, 77.4), 3.8, 1.3), STRAP)
    # The stool.
    c.add(rod(p, (0, 0, 20.6), (0, 0, 25.6), 29.0, 0.8) + 0.4 * noise(p, 3, 2), WOOD)
    c.add(ring(p, (0, 0, 23.0), 29.0, 1.3), IRON)
    for k in range(3):
        w = k * 2 * np.pi / 3 + np.pi / 3
        d = v(np.cos(w), np.sin(w), 0)
        c.add(limb(p, tuple(d * 17 + v(0, 0, 21)), tuple(d * 25 + v(0, 0, 3.0)), 3.0, 2.3), WOOD)
        c.add(limb(p, tuple(d * 24.4 + v(0, 0, 4.4)), tuple(d * 25.2 + v(0, 0, 2.8)), 2.9, 2.8), IRON)
    # The first of them out: fat, banded, four wings.
    for at, d, big in (((30.0, 13.0, 47.0), (1.0, 0.4, 0.3), 1.0), ((26.5, -10.0, 56.0), (0.8, -0.6, 0.4), 0.9), ((12.0, 14.0, 74.0), (0.3, 0.9, 0.5), 0.85), ((30.0, -14.0, 36.0), (1.0, -0.3, -0.1), 0.8)):
        q = lying(p, at, d) / big
        tail = egg(q, (0, 0, -2.6), (2.7, 2.7, 4.2))
        c.add(tail * big, GLOW)
        c.add(np.maximum(tail - 0.35, np.abs((q[:, 2] + 9.0) % 2.8 - 1.4) - 0.65) * big, SOLE)
        c.add(ball(q, (0, 0, 2.4), 2.3) * big, SOLE)
        for s in (-1, 1):
            w = Frame((1.8, 0, 1.6), x=(0.8, 0, 0.3), y=(0.25, s, -0.35)).into(q)
            c.add(np.maximum(np.hypot(w[:, 0] / 2.2, (w[:, 1] - 4.6) / 4.8) - 1, (np.abs(w[:, 2]) - 0.5)) * big, EDGE)
        # Each hangs on a hair of straw, so it is one piece with the hive.
        foot = unit(np.asarray(at) * v(1, 1, 0)) * (22.6 if at[2] < 60 else 10.0) + v(0, 0, at[2] - 4.0)
        c.add(limb(p, at, tuple(foot), 0.5, 0.5), WRAP)
    return c.done()


# ---- Team Arena's ----


def trait_scout(p):
    """A rider's hat on a wine cask's bung-post, one side pinned up, a plume as long as an arm."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    c.add(lathe(p, (0, 0, 0), [(0, 0.4), (13.6, 0.4), (14.2, 3.0), (11.0, 5.4), (4.6, 7.0), (3.6, 12.0), (5.0, 16.0), (3.6, 20.0), (4.0, 33.0), (0, 33.0)], 0.4), WOOD)
    c.add(ring(p, (0, 0, 2.9), 13.8, 1.3), IRON)
    c.add(ring(p, (0, 0, 16.0), 4.8, 1.2), BRASS)
    q = Frame((0, 0, 30.0), x=(0.98, 0, -0.17), z=(0.17, 0.05, 0.98)).into(p)
    r, a = turned(q)
    h = q[:, 2]
    oval = np.hypot(q[:, 0] / 1.12, q[:, 1])
    # The brim sags before and behind and is turned up hard on the left.
    lift = 2.0 - 5.0 * np.cos(a) ** 2 * (r / 34.0) ** 2 + 1.0 * np.sin(3 * a) * (r / 34) + 19.0 * smooth(0.35, 0.98, np.sin(a)) * smooth(14, 33, r)
    brim = np.maximum(np.abs(h - lift) * 0.72 - 1.0, oval - 31.0 + 5.0 * smooth(0.3, 1.0, np.sin(a)))
    c.add(brim, COWL)
    crown = np.maximum(oval - 14.6 + 0.11 * (h - 2.0), np.abs(h - 11.0) - 11.0) - 0.8
    dint = 5.5 * np.exp(-(q[:, 1] / 4.4) ** 2)
    crown = np.maximum(crown, h - 21.4 + dint)
    c.add(crown, COWL, 1.2)
    c.add(np.maximum(oval - 15.9 + 0.11 * (h - 2.0), np.abs(h - 6.0) - 2.6), LEATHER)
    buckle(c, Frame((16.8, 0, 6.2), x=(0, 1, 0), y=(0, 0, 1), z=(1, 0, 0)).into(q), 3.8, 3.4)
    # The plume: a quill, barbs lying back from it.
    way = np.array(arc(lambda t: (2.0 - 34.0 * t + 4.0 * np.sin(np.pi * t), 16.5 - 3.0 * t, 8.0 + 52.0 * np.sin(np.pi * 0.58 * t) - 10.0 * t * t), 16), dtype=np.float32)
    best, along, side = np.full(len(q), 1e3, np.float32), np.zeros(len(q), np.float32), np.zeros(len(q), np.float32)
    for i in range(16):
        b = way[i + 1] - way[i]
        t = np.clip((q - way[i]) @ b / float(b @ b), 0, 1)
        off = q - way[i] - t[:, None] * b
        d = np.linalg.norm(off, axis=1)
        on = d < best
        best = np.where(on, d, best)
        along = np.where(on, (i + t) / 16.0, along)
        side = np.where(on, off @ unit(np.cross(b, (0, 1, 0))), side)
    far = np.abs(q[:, 1] - 16.5 + 3.0 * along)
    wide = 8.6 * np.sqrt(np.clip(np.sin(np.pi * np.clip(0.10 + 0.90 * along, 0, 1)), 0, 1)) * smooth(0.08, 0.24, along)
    notch = 1.6 * smooth(0.6, 1.0, np.sin(along * 52 - np.abs(side) * 0.7)) * smooth(0.25, 0.4, along)
    vane = np.maximum(np.maximum(np.abs(side) - wide + notch, far - 1.3 + 0.08 * np.abs(side)), best - 12.0)
    c.add(vane - 0.2 * np.sin(np.abs(side) * 1.6 - along * 90), WRAP)
    c.add(best - 1.25 + 0.7 * along, EDGE)
    c.add(ball(q, (2.6, 16.8, 8.0), 3.0), BRASS)
    return c.done()


def trait_guard(p):
    """An anvil on its stump, chained down, its face bright from everything it was hit with."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    r, a = turned(p)
    wide = 23.5 + 1.8 * np.sin(4 * a) + 2.6 * smooth(10, 0, z)
    stump = np.maximum(r - wide + 1.3 * noise(np.stack([a * 9, a * 0, z * 0.05], 1), 1.0, 7), np.abs(z - 15.0) - 14.6)
    c.add(stump, WOOD)
    c.add(np.maximum(np.maximum(r - wide - 1.1, wide - 1.5 - r), np.abs(z - 22.0) - 2.3), IRON)
    for k in range(8):
        w = k * np.pi / 4 + 0.2
        c.add(ball(p, (25.2 * np.cos(w), 25.2 * np.sin(w), 22.0), 1.4), BRASS)
    # The anvil: a spread foot, a waist, the body, the horn one way and the heel the other.
    foot = np.maximum(np.abs(y) - 19.0 + 0.55 * np.clip(z - 32, 0, 14), np.abs(x) - 12.0 + 0.42 * np.clip(z - 32, 0, 14))
    foot = np.maximum(foot, np.abs(z - 36.0) - 7.0)
    waist = np.maximum(np.maximum(np.abs(y) - 11.5 - 0.02 * (z - 46) ** 2, np.abs(x) - 6.4 - 0.012 * (z - 46) ** 2), np.abs(z - 46.0) - 11.0)
    top = np.maximum(np.maximum(np.abs(y + 3.0) - 21.0, np.abs(x) - 9.4), np.abs(z - 61.0) - 6.4)
    heel = np.maximum(np.maximum(y + 14.0, np.abs(x) - 9.4), np.maximum(z - 67.4, 56.0 + 0.55 * np.clip(-y - 16, 0, 20) - z))
    heel = np.maximum(heel, -y - 33.0)
    step = np.maximum(np.maximum(np.abs(y - 20.0) - 5.0, np.abs(x) - 8.2), np.abs(z - 58.0) - 6.0)
    horn = np.maximum(limb(p, (0, 20.0, 57.6), (0, 41.0, 63.0), 7.6, 1.8), z - 64.8)
    body = join(join(foot, waist, 5.0), join(np.minimum(top, heel), step, 1.0), 4.0)
    body = join(body, horn, 3.0) - 0.9 + dents(p, 6.0, 1.1, 8)
    c.add(body, GUNMETAL)
    c.dye((np.abs(body - c.d) < 1e-3) & (z > 66.6), EDGE)
    c.carve(np.maximum(np.maximum(np.abs(y + 27.0), np.abs(x)) - 2.0, 60 - z), DARK)
    # A chain over the foot at each side, stapled into the stump.
    for s in (-1, 1):
        for k in range(7):
            t = k / 6.0
            at = v(s * (13.6 + 7.4 * t), 10.0 - 20.0 * t, 38.0 - 7.5 * t + 1.0)
            d = unit((s * 7.4, -20.0, -7.5))
            u = unit(np.cross(d, (0, 0, 1)))
            q = Frame(tuple(at), x=tuple(d), y=tuple(u if k % 2 else np.cross(d, u))).into(p)
            link = np.hypot(np.hypot(np.maximum(np.abs(q[:, 0]) - 1.7, 0), q[:, 1]) - 1.9, q[:, 2]) - 0.85
            c.add(link, IRON)
        c.add(tube(p, [(s * 19.0, -13.5, 27.0), (s * 19.0, -13.5, 34.0), (s * 22.5, -9.0, 34.0), (s * 22.5, -9.0, 27.0)], 1.3), IRON)
    # A hammer's worth of scars: a leather apron thrown over the heel's side.
    c.add(np.maximum(np.maximum(np.abs(body - 1.0) - 0.9, np.abs(y + 6.0) - 5.4), np.maximum(-x - 4.0, 47.0 + 2.0 * np.sin(y) - z)), LEATHER)
    return c.done()


def trait_feed(p):
    """A hand-mill: a hopper on top, a wheel at its side, and cartridges where flour should come."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    rng = np.random.default_rng(3)
    case = box(p, (0, 0, 30.0), (13.0, 14.0, 14.5), 0.9)
    c.add(case, WOOD)
    for zz in (17.5, 42.5):
        c.add(band(case, np.abs(z - zz) - 1.8, 1.0, 0.25, under=0.8), IRON)
    for s in (-1, 1):
        for t in (-1, 1):
            c.add(limb(p, (s * 10.6, t * 11.6, 17.0), (s * 13.6, t * 14.6, 2.4), 2.5, 2.1), WOOD)
            c.add(ball(p, (s * 13.8, t * 14.8, 2.4), 2.6), IRON)
            for zz in (17.5, 42.5):
                c.add(ball(p, (s * 14.2, t * 9.6, zz), 1.3), BRASS)
    # The hopper: four flaring plates, powder's light down in it.
    m = np.maximum(np.abs(x), np.abs(y))
    flare = 7.0 + 0.62 * (z - 46.0)
    wall = np.maximum(np.maximum(m - flare, flare - 2.2 - m) * 0.85, np.abs(z - 59.0) - 13.5)
    c.add(wall, PLATE)
    c.add(np.maximum(np.maximum(np.abs(m - 23.2) - 1.7, np.abs(z - 72.6) - 1.6), -99), IRON)
    c.add(np.maximum(m - flare + 1.4, np.abs(z - 56.0) - 9.0), DARK)
    for _ in range(26):
        at = v(*(rng.uniform(-13, 13, 2)), 65.5 + rng.uniform(-1.0, 2.5))
        d = unit((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(0.05, 0.9)))
        c.add(rod(p, tuple(at - d * 5), tuple(at + d * 3), 2.0, 0.4), BRASS)
        c.add(limb(p, tuple(at + d * 3), tuple(at + d * 6.4), 1.7, 0.6), GUNMETAL)
    # The wheel on its shaft, its spokes bent, a handle on the rim.
    q = p - v(0, 21.0, 31.0)
    r, a = np.hypot(q[:, 0], q[:, 2]), np.arctan2(q[:, 2], q[:, 0])
    c.add(np.maximum(np.abs(r - 17.0) - 1.9, np.abs(q[:, 1]) - 2.0) - 0.4, IRON)
    c.add(np.maximum(np.maximum(spoke(a + 0.035 * r, 5, r) - 1.5, np.abs(q[:, 1]) - 1.2), r - 16.5), IRON)
    c.add(rod(p, (0, 13, 31), (0, 25.5, 31), 3.4, 0.5), BRASS)
    c.add(limb(p, (12.0, 22, 43.0), (12.0, 32.0, 43.0), 2.2, 2.7), WOOD)
    # The spout, a tray under it, and what it made.
    c.add(np.maximum(np.maximum(np.abs(y) - 6.2, np.abs(z - 28.0 + 0.75 * (x - 13.0)) - 1.6), np.abs(x - 18.0) - 7.0), IRON)
    for s in (-1, 1):
        c.add(np.maximum(np.maximum(np.abs(y - s * 6.0) - 0.9, np.abs(z - 30.0 + 0.75 * (x - 13.0)) - 4.0), np.abs(x - 18.0) - 7.0), IRON)
    for k in range(3):
        at = v(16.0 + 4.0 * k, (-2.5, 2.4, -0.6)[k], 29.4 - 3.0 * k)
        d = unit((1.0, (0.2, -0.3, 0.1)[k], -0.75))
        c.add(rod(p, tuple(at - d * 4), tuple(at + d * 3), 2.0, 0.4), BRASS)
        c.add(limb(p, tuple(at + d * 3), tuple(at + d * 6.2), 1.7, 0.6), GUNMETAL)
    tray = box(p, (22.0, 0, 5.0), (12.0, 13.0, 4.6), 0.6)
    c.add(tray, WOOD)
    c.carve(box(p, (22.0, 0, 8.6), (10.2, 11.2, 5.0), 0.4), DARK)
    for k in range(15):
        at = v(22.0 + rng.uniform(-7, 7), rng.uniform(-8, 8), 6.6 + rng.uniform(0, 3.6))
        d = unit((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-0.2, 0.3)))
        c.add(rod(p, tuple(at - d * 4), tuple(at + d * 3), 2.0, 0.4), BRASS)
        c.add(limb(p, tuple(at + d * 3), tuple(at + d * 6.2), 1.7, 0.6), GUNMETAL)
    return c.done()


# ---- Return to Castle Wolfenstein's ----


def guard_helm(p):
    """A kettle hat put down on its brim, a rib over its crown, its strap loose before it."""
    c = Clay(p)
    q = Frame((0, 0, 9.0), x=(0.985, 0, -0.17), z=(0.17, 0.04, 0.985)).into(p)
    r, a = turned(q)
    h = q[:, 2]
    oval = np.hypot(q[:, 0] / 1.14, q[:, 1])
    skull = egg(q, (0, 0, 4.0), (22.4, 19.4, 24.0)) + dents(p, 6.0, 1.0, 5)
    # Whole under the crown: it lies on its brim, and two walls of thin plate would not survive the
    # cut down to a game's triangles.
    c.add(np.maximum(skull, 2.0 - h), PLATE)
    slope = 5.4 - 0.36 * (oval - 18.0)
    c.add(np.maximum(np.maximum(np.abs(h - slope) * 0.9 - 1.7, oval - 33.0 + 0.8 * smooth(0.7, 0.9, noise(np.stack([a * 4, a * 0, a * 0], 1), 1.0, 3))), 18.0 - oval), PLATE, 1.6)
    c.add(np.hypot(oval - 32.6, h - slope) - 2.1, EDGE)
    c.add(np.maximum(oval - 19.0, np.abs(h - 1.4) - 1.6), LEATHER)
    # The rib, and the band where the crown meets the brim, riveted.
    c.add(band(skull, np.maximum(np.abs(q[:, 1]) - 1.7, 6.0 - h), 2.2, 0.6, under=0.9), IRON)
    c.add(band(skull, np.abs(h - 8.8) - 1.8, 1.0, 0.25, under=0.8), IRON)
    for k in range(14):
        w = 2 * np.pi * (k + 0.5) / 14
        c.add(ball(q, (23.3 * np.cos(w), 20.2 * np.sin(w), 8.8), 1.3), BRASS)
    # The strap.
    way = [(2.0, 19.0, 3.5), (13.0, 25.0, 1.2), (28.0, 21.0, 1.0), (37.0, 9.0, 1.0), (35.0, -5.0, 1.0), (24.0, -18.0, 1.4), (4.0, -19.0, 3.5)]
    d = np.full(len(p), 1e3, dtype=np.float32)
    for s, e in zip(way[:-1], way[1:]):
        s, e = v(*s), v(*e)
        b = e - s
        t = np.clip((p - s) @ b / float(b @ b), 0, 1)
        o = p - s - t[:, None] * b
        d = np.minimum(d, np.maximum(np.hypot(o[:, 0], o[:, 1]) - 0.8, np.abs(o[:, 2] - 1.0) - 1.9))
    c.add(d, STRAP)
    buckle(c, Frame((38.2, 2.0, 2.6), x=(0, 1, 0), y=(0, 0, 1), z=(1, 0, 0)).into(p), 3.2, 2.5)
    return c.done()


def candle(c, q, high):
    """A stub of candle on q's origin, its flame the ember every healing thing burns with."""
    r, a = turned(q)
    run = 1.1 * smooth(0.45, 0.8, noise(np.stack([a * 1.6, a * 0, q[:, 2] * 0.05], 1), 0.7, 4))
    c.add(np.maximum(r - 3.0 - run, np.abs(q[:, 2] - high / 2) - high / 2), WAX)
    c.add(limb(q, (0, 0, high - 1), (0.4, 0, high + 3.0), 0.5, 0.4), DARK)
    c.add(np.minimum(egg(q, (0.4, 0, high + 5.4), (2.7, 2.7, 4.0)), limb(q, (0.4, 0, high + 6.0), (0.9, 0.3, high + 12.6), 2.2, 0.35)), GLOW, 0.8)


def heal_bread(p):
    """A board with half a loaf, a wedge of cheese, a knife stood in the board, and a candle by it."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    board = np.maximum(np.maximum(np.hypot(np.maximum(np.abs(y) - 14, 0), x) - 21.0, np.abs(x) - 19.5), np.abs(z - 2.6) - 2.1) - 0.4
    c.add(board, WOOD)
    c.add(np.maximum(box(p, (0, 36.5, 2.6), (4.6, 5.0, 1.9), 0.8), 2.2 - np.hypot(x, y - 37.6)), WOOD)
    for s in (-1, 1):
        c.add(np.maximum(band(board, np.abs(y - s * 23.0) - 1.6, 0.9, 0.2, under=0.7), 0.4 - z), IRON)
    # The loaf: round, slashed across three times, its near side torn off.
    loaf = egg(p, (-3.0, 11.0, 13.0), (14.5, 18.0, 13.0))
    loaf = np.maximum(loaf, 4.6 - z)
    tear = y + 1.0 - 2.2 * (noise(p, 4.0, 5) - 0.5) - 0.10 * x
    crust = np.maximum(loaf - 0.5 * (noise(p, 5.0, 2) - 0.5), -tear)
    c.add(crust, COWL)
    for yy in (7.0, 14.5, 21.5):
        cut = np.hypot(y - yy - 0.22 * x, loaf + 0.3) - 1.7 * smooth(8, 15, z)
        c.carve(np.where(z > 9, cut, 9), WRAP, 0.6)
    c.dye((np.abs(c.d) < 1.2) & (np.abs(tear) < 1.0) & (loaf < -1.3), WRAP)
    # A slice laid down before it.
    q = Frame((9.0, -8.0, 7.4), x=(0.8, 0.5, 0.10), z=(-0.10, 0.10, 0.98)).into(p)
    slice_ = np.hypot(q[:, 0] / 1.05, q[:, 1]) - 8.6
    c.add(np.maximum(slice_, np.abs(q[:, 2]) - 1.7) - 0.3, COWL)
    c.dye((np.abs(c.d) < 0.6) & (slice_ < -1.0) & (np.abs(q[:, 2] - 1.9) < 0.6), WRAP)
    # The cheese: a wedge with holes, waxed on its back.
    q = Frame((-6.0, -18.0, 5.0), x=(0.90, 0.43, 0)).into(p)
    wedge = np.maximum(np.maximum(np.abs(q[:, 1]) - 7.4 * (q[:, 0] + 9.0) / 18.0 - 0.6, np.hypot(q[:, 0] + 9.0, q[:, 1]) - 19.5), np.abs(q[:, 2] - 5.6) - 5.4)
    c.add(wedge, BRASS)
    c.add(np.maximum(np.maximum(np.abs(np.hypot(q[:, 0] + 9.0, q[:, 1]) - 19.6) - 1.0, np.abs(q[:, 1]) - 8.8), np.abs(q[:, 2] - 5.6) - 5.8), WAX)
    for at, big in (((2.0, 4.6, 8.0), 2.0), ((6.0, -6.4, 5.0), 2.3), ((4.0, 1.5, 11.2), 2.1), ((-2.0, -2.6, 3.6), 1.4), ((-1.6, 0.6, 11.2), 1.3)):
        c.carve(ball(q, at, big), BRASS)
    # The knife, driven in.
    k = Frame((16.0, 6.0, 4.0), x=(0.2, 0.95, 0.20), z=(0.10, -0.22, 0.97)).into(p)
    blade = np.maximum(np.maximum(np.abs(k[:, 0]) - 2.9, np.abs(k[:, 1]) - 0.95 + 0.12 * np.abs(k[:, 0] - 1.0)), np.abs(k[:, 2] - 10.5) - 11.0)
    c.add(blade, EDGE)
    c.add(rod(k, (0, 0, 21.0), (0, 0, 23.0), 2.9, 0.4), BRASS)
    c.add(limb(k, (0, 0, 23.5), (0, 0, 33.5), 2.0, 2.5), WOOD)
    for h in (26.0, 31.0):
        c.add(rod(k, (0, -2.7, h), (0, 2.7, h), 0.9, 0.2), BRASS)
    # The candle, in an iron cup.
    q = p - v(-9.0, -29.5, 4.6)
    c.add(lathe(q, (0, 0, 0), [(0, 0), (5.6, 0), (6.4, 2.4), (5.6, 2.8), (4.4, 1.6), (4.2, 5.0), (0, 5.0)], 0.4), IRON)
    candle(c, q - v(0, 0, 3.0), 13.0)
    return c.done()


def heal_roast(p):
    """A bird roasted whole on an iron pan, its legs tied, over a brazier of coals."""
    c = Clay(p)
    r, a = turned(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    # The brazier: a pierced iron drum on three feet.
    drum = np.maximum(np.maximum(r - 21.0 + 0.10 * (z - 14), 17.6 - 0.10 * (z - 14) - r), np.abs(z - 14.5) - 8.0)
    k = spoke(a, 9, r)
    slots = np.maximum(k - 3.2, np.abs(z - 15.0) - 4.6)
    c.add(np.maximum(drum, -slots) - 0.3, IRON)
    c.add(np.maximum(egg(p, (0, 0, 13.0), (18.6, 18.6, 9.0)) - 2.2 * (noise(p, 4.2, 5) - 0.5), 7.0 - z), GLOW)
    c.add(rod(p, (0, 0, 6.2), (0, 0, 8.6), 20.6, 0.5), IRON)
    for zz in (8.0, 22.4):
        c.add(ring(p, (0, 0, zz), 21.0, 1.4), EDGE)
    for i in range(3):
        w = i * 2 * np.pi / 3 + 0.5
        d = v(np.cos(w), np.sin(w), 0)
        c.add(tube(p, [tuple(d * 19 + v(0, 0, 10)), tuple(d * 24.5 + v(0, 0, 6)), tuple(d * 25.5 + v(0, 0, 1.9))], 1.9), IRON, 1.0)
    # The pan and its handle.
    c.add(lathe(p, (0, 0, 0), [(0, 24.0), (25.0, 24.0), (28.4, 29.6), (26.6, 30.2), (23.6, 26.6), (0, 26.6)], 0.4), GUNMETAL)
    c.add(limb(p, (0, 26.0, 28.0), (0, 40.0, 31.0), 2.1, 1.7), IRON)
    c.add(ring(p, (0, 41.4, 31.4), 2.4, 1.1), IRON)
    c.add(np.maximum(r - 24.6, np.abs(z - 27.0) - 0.8), BRASS)
    # The bird, on its back: breast, two thighs drawn up, wings folded under.
    bird = join(egg(p, (-3.0, 0, 38.0), (18.0, 13.4, 11.6)), egg(p, (-9.0, 0, 42.0), (11.0, 11.4, 10.4)), 5.0)
    bird = bird + 1.5 * np.exp(-(y / 1.4) ** 2) * smooth(40, 46, z) * smooth(4, -4, x)
    for s in (-1, 1):
        bird = join(bird, limb(p, (4.0, s * 10.4, 37.0), (15.0, s * 6.6, 47.0), 7.0, 4.2), 2.4)
        bird = join(bird, limb(p, (-9.0, s * 12.4, 36.0), (3.0, s * 16.0, 33.4), 3.8, 2.8), 1.6)
        bird = join(bird, limb(p, (3.0, s * 16.0, 33.4), (-6.0, s * 17.4, 31.0), 2.8, 1.8), 1.0)
    c.add(bird - 0.5 * (noise(p, 2.2, 4) - 0.5) - 0.8 * (cloud(p, 6.0, 2) - 0.5), COWL)
    for s in (-1, 1):
        c.add(limb(p, (15.0, s * 6.6, 47.0), (22.0, s * 3.6, 53.6), 1.9, 1.7), WRAP)
        for t in (-1, 1):
            c.add(ball(p, (23.0, s * 3.4 + t * 1.6, 54.8 + 0.4 * t), 2.2), WRAP)
    # Tied at the ankles.
    c.add(np.hypot(np.hypot(y / 2.1, (z - 49.6)) - 3.3, x - 18.4) - 0.9, STRAP)
    c.add(tube(p, [(18.8, 0, 46.4), (21.0, 1.6, 42.0), (19.8, 2.8, 38.0)], 0.8), STRAP)
    # Roots round it.
    rng = np.random.default_rng(9)
    for w in (2.2, 2.9, 3.6, 4.3, -0.7, 0.75):
        at = v(20.5 * np.cos(w), 20.5 * np.sin(w), 30.2)
        d = unit((rng.uniform(-1, 1), rng.uniform(-1, 1), 0.1))
        c.add(limb(p, tuple(at - d * 2), tuple(at + d * 3), 3.4, 2.2), WAX if w in (2.9, 4.3, 0.75) else BRASS)
    # And a fork through its breast.
    c.add(limb(p, (-9.0, 0, 50.0), (-19.0, 6.0, 80.0), 1.3, 1.3), EDGE)
    c.add(limb(p, (-17.6, 5.2, 76.0), (-20.6, 7.0, 85.0), 2.3, 2.8), WOOD)
    c.add(rod(p, (-17.3, 5.0, 75.0), (-17.9, 5.35, 76.8), 2.8, 0.4), BRASS)
    c.add(tube(p, [(-6.0, 4.6, 49.0), (-9.2, 3.6, 56.0), (-10.8, 1.1, 55.6), (-12.0, -1.6, 56.0), (-10.4, -4.6, 49.0)], 1.0), EDGE)
    return c.done()


# What each burns in, cool and hot.
VIOLET = ((0.20, 0.020, 0.46), (0.78, 0.44, 1.0))
FUSE = ((0.70, 0.11, 0.006), (1.0, 0.62, 0.17))
THORN = ((0.56, 0.030, 0.10), (1.0, 0.36, 0.42))
FAIR = ((0.52, 0.10, 0.22), (1.0, 0.80, 0.42))  # a fairground's lamps
NIGHT = ((0.020, 0.30, 0.060), (0.42, 0.95, 0.30))
DAWN = ((0.44, 0.27, 0.10), (1.0, 0.90, 0.66))
STOOP = ((0.52, 0.10, 0.010), (1.0, 0.56, 0.14))
HONEY = ((0.56, 0.25, 0.006), (1.0, 0.78, 0.20))

ITEMS = [
    Part("power_double", power_double, (-27, -47, -1), (27, 47, 82), 0.75, 3000, "packs", burns=VIOLET, roil=4.0),
    Part("power_keg", power_keg, (-29, -32, -1), (29, 32, 92), 0.75, 3600, "packs", burns=FUSE, roil=4.0),
    Part("power_thorns", power_thorns, (-14, -45, -1), (14, 45, 92), 0.7, 3800, "packs", burns=THORN),
    Part("power_lucky", power_lucky, (-37, -27, -1), (25, 35, 93), 0.75, 3800, "packs", dye=(0.200, 0.038, 0.024), burns=FAIR, roil=4.0),
    Part("power_sight", power_sight, (-22, -23, -1), (32, 22, 77), 0.7, 3600, "packs", burns=NIGHT),
    Part("call_horn", call_horn, (-46, -20, -1), (46, 20, 70), 0.75, 3400, "packs", dye=(0.150, 0.112, 0.070), burns=DAWN, roil=4.0),
    Part("call_hawk", call_hawk, (-36, -22, -1), (28, 46, 95), 0.7, 4000, "packs", dye=(0.125, 0.078, 0.042), burns=STOOP),
    Part("call_hive", call_hive, (-31, -31, -1), (38, 31, 89), 0.75, 3900, "packs", burns=HONEY),
    Part("trait_scout", trait_scout, (-44, -34, -1), (40, 34, 95), 0.75, 3400, "team", dye=(0.050, 0.095, 0.052)),
    Part("trait_guard", trait_guard, (-29, -36, -1), (29, 46, 72), 0.75, 3000, "team"),
    Part("trait_feed", trait_feed, (-26, -26, -1), (36, 36, 76), 0.7, 4000, "team", dye=(0.052, 0.080, 0.120)),
    Part("guard_helm", guard_helm, (-40, -36, -1), (42, 36, 40), 0.7, 3600, "field", dye=(0.070, 0.080, 0.062)),
    Part("heal_bread", heal_bread, (-23, -38, -1), (23, 43, 41), 0.7, 3600, "field", dye=(0.300, 0.150, 0.050)),
    Part("heal_roast", heal_roast, (-32, -30, -1), (32, 46, 90), 0.75, 3800, "field", dye=(0.270, 0.105, 0.030), roil=4.0),
]
