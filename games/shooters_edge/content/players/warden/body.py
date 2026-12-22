# The warden's sculpt: every part of the figure as a signed distance (sdf.py) with a material a
# point, in the sculpt's frame: x forward, y left, z up, centimetres, the soles at z = 0, 188 cm
# tall, the arms held 50 degrees below level. `PARTS` lists them with the box each is meshed in,
# its cell, how many triangles it keeps and the bones that move it (rig.py).
#
# ge:summary The warden figure's sculpt: helm, cuirass, pauldrons, limbs, belt, cloth and boots as SDFs
# ge:keywords player-figure warden sculpt armour helm cuirass pauldron greave boot cloth belt sdf
# ge:skill assets

import numpy as np

from sdf import (Clay, Frame, ball, both, box, cloud, cut, dot, egg, join, length, limb, noise,
                 poly, rod, smooth, unit, v)

(IRON, PLATE, QUILT, TROUSER, LEATHER, STRAP, FUR, BRASS, MAIL, GLOW, WRAP, DARK, COWL, SOLE,
 GUNMETAL, WOOD, EDGE) = range(1, 18)

# The joints the sculpt is built round (the left side; the right is its mirror).
SHOULDER = v(0, 21, 144)
ELBOW = v(-1, 40, 122)
WRIST = v(3, 57, 102)
HIP = v(0, 10.5, 93)
KNEE = v(1.5, 13.5, 50)
ANKLE = v(-2, 15, 10)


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


WORN = 60.0  # a plate `under` which the body fills: a lump to the mesh, a plate to the eye


def rolled(surface, edge, r):
    return np.hypot(surface, edge) - r


def rivets(clay, p, spots, r, mat=BRASS):
    for s in spots:
        clay.add(ball(p, s, r), mat)


def dents(p, scale, depth, seed):
    return depth * smooth(0.6, 0.85, noise(p, scale, seed)) if Clay.fine else 0.0


TRUNK = [
    (84, 0.0, 12.5, 17.5), (94, 0.0, 13.0, 17.5), (106, 0.5, 12.0, 15.5), (116, 0.8, 13.0, 17.0),
    (130, 0.5, 15.5, 21.0), (141, -0.8, 14.5, 20.5), (148, -1.5, 11.0, 15.0), (156, -0.5, 7.0, 7.5),
]


def trunk(p):
    return barrel(p, p[:, 2], TRUNK)


# ---- the head ----


def helm(p):
    c = Clay(p)
    y, z = np.abs(p[:, 1]), p[:, 2]
    q = p.copy()
    q[:, 1] = y
    dome = egg(p, (-0.8, 0, 171.5), (13.2, 11.0, 14.0))
    drum = barrel(p, z, [(150, 0.5, 9.0, 8.4), (158, 0.2, 11.2, 9.8), (166, -0.4, 12.6, 10.6),
                         (174, -0.8, 13.0, 10.9)], 2.2)
    drum = both(drum, np.maximum(153.5 - z, z - 173), 1.0)
    shell = join(dome, drum, 1.5)
    shell = np.maximum(shell, 153.5 - z - 0.10 * p[:, 0])
    # The face: a wedge of two plates meeting on a ridge, raked back above and below the slit.
    n = unit((0.80, 0.60, 0.06))
    n2 = unit((0.80, 0.56, -0.30))
    wedge = np.maximum(dot(q - v(15.0, 0, 167), n), dot(q - v(14.9, 0, 161), n2))
    wedge = both(wedge, np.maximum(z - 172.5, 152.0 - z), 0.8)
    wedge = np.maximum(np.maximum(wedge, -p[:, 0] - 1), y - 10.3)
    base = join(shell, wedge, 1.2) + dents(p, 6.0, 0.55, 3)
    c.add(base, IRON)
    # The brow: a heavy plate over the eyes, dipping to a point on the nose and swept back.
    lo = 170.6 - 1.6 * smooth(5, 0, y) + 0.16 * y
    c.add(band(base, np.maximum(np.maximum(lo - z, z - lo - 4.6 + 0.05 * y), -p[:, 0] - 4), 1.05, 0.4), PLATE)
    # The keel from the brow over the crown to the nape.
    c.add(band(base, np.maximum(y - 1.5, np.maximum(170.5 - z, 160 - z)), 1.5, 0.5), IRON, 0.5)
    # The eye slit, sloping down to the nose, dark within, the embers behind it.
    slit = np.abs(z - (167.7 + 0.13 * y)) - (0.95 + 0.05 * y)
    slit = np.maximum(np.maximum(slit, np.maximum(1.15 - y, y - 8.6)), 2.0 - p[:, 0])
    c.carve(slit, DARK, fine=True)
    core = egg(p, (0.5, 0, 168), (9.4, 8.2, 4.5))
    core = np.maximum(core, 1.0 - p[:, 0])
    c.add(core, DARK, fine=True)
    c.add(egg(q, (8.6, 3.9, 168.2), (1.3, 1.9, 0.8)), GLOW, fine=True)
    # The nose bar running down into the jaw's ridge.
    c.add(band(wedge, np.maximum(y - 1.25 - 0.05 * (170 - z), np.maximum(z - 171, 156.5 - z)), 0.8, 0.3), IRON)
    # Breath slots, four a side, raked with the jaw.
    for i in range(4):
        yy = 2.9 + 1.75 * i
        s = np.maximum(np.abs(y - yy + 0.12 * (z - 160)) - 0.42, np.abs(z - 160.2 - 0.35 * i) - 2.7 + 0.35 * i)
        c.carve(np.maximum(s, -p[:, 0] + 2), DARK, fine=True)
    # The rolled hem of the jaw and the hinge discs the face plate turns on.
    c.add(rolled(base - 0.1, z - 154.2 + p[:, 0] * -0.10, 0.75), EDGE)
    c.add(rod(q, (-1.5, 9.4, 167.2), (-1.5, 11.9, 167.2), 2.4, 0.5), IRON)
    c.add(ball(q, (-1.5, 11.9, 167.2), 0.9), BRASS, fine=True)
    spots = []
    for yy in (3.0, 6.2, 9.0):
        spots.append((yy, 172.9 + 0.16 * yy))
    for yy, zz in spots:
        c.add(np.maximum(np.maximum(np.hypot(y - yy, z - zz) - 0.6, np.abs(base - 1.05) - 0.5), -p[:, 0]), BRASS, fine=True)
    # An old axe bite across the left of the crown.
    g = Frame((3, 7, 183), x=(0.6, 0.55, -0.35), z=(-0.3, 0.5, 0.8)).into(p)
    c.carve(np.maximum(np.abs(g[:, 1]) - 0.35 * (1 - np.abs(g[:, 0]) / 6), np.abs(g[:, 0]) - 5), IRON, fine=True)
    return c.done()


def cowl(p):
    """The heavy cloth wound round the neck, its folds and its loose end over the left breast."""
    c = Clay(p)
    a = np.arctan2(p[:, 1], p[:, 0])
    for i, (zz, rx, ry, r, tilt) in enumerate(((150.2, 11.4, 13.6, 3.4, 0.10), (153.6, 10.0, 11.4, 3.0, -0.07),
                                                (147.0, 12.6, 15.8, 2.7, 0.02))):
        lift = tilt * p[:, 1] - 0.16 * p[:, 0] + 0.7 * np.sin(2 * a + i * 1.7)
        rad = np.hypot((p[:, 0] + 0.8) / rx, p[:, 1] / ry)
        d = np.hypot((rad - 1) * min(rx, ry), (p[:, 2] - zz - lift) * 0.9) - r
        d += 0.45 * np.sin(5 * a + p[:, 2] * 0.9 + i) * 0.5 + 0.35 * np.sin(11 * a - p[:, 2] * 1.3 + 2 * i) * 0.5
        c.add(d, COWL, 0.8)
    return c.done()


# ---- the torso ----


def gambeson(p):
    """The quilted coat under the plate: the trunk, the shoulders and the sleeves to the elbow."""
    y = np.abs(p[:, 1])
    q = p.copy()
    q[:, 1] = y
    d = trunk(p)
    arm = limb(q, SHOULDER + v(0, -3, 0), ELBOW + v(0, 1, -1), 8.8, 6.6)
    t = np.clip(dot(q - SHOULDER, unit(ELBOW - SHOULDER)), 0, 31)
    # Rolls of quilting round the sleeve, the cloth gathered at the elbow.
    arm = arm - 0.55 * np.abs(np.sin(t * 0.62)) - 0.5 * noise(q, 4.0, 5)
    d = join(d, arm, 5.0)
    d = np.maximum(d, 100 - p[:, 2])
    m = np.full(len(p), QUILT, dtype=np.int16)
    return d, m


def cuirass(p):
    c = Clay(p)
    y, z, x = np.abs(p[:, 1]), p[:, 2], p[:, 0]
    q = p.copy()
    q[:, 1] = y
    base = trunk(p) - 1.6 - 1.4 * smooth(9, 0, y) * smooth(2, 9, x) * smooth(108, 128, z)
    # Two breasts pressed into the plate, the shoulder blades behind.
    base = join(base, egg(q, (6.5, 8.6, 131.5), (11.2, 10.2, 9.8)), 4.0)
    base = join(base, egg(q, (-8.0, 9.0, 134), (9.2, 9.5, 11.0)), 5.0)
    base = base + dents(p, 7.0, 0.8, 11)
    hole = np.hypot(np.hypot((q[:, 0] + 0.5) / 1.05, z - 143.5), 0) - 10.8
    hole = np.where(y > 11, hole, np.maximum(hole, 11 - y))
    neck = 1.0 * (z - 147.5 - 0.10 * y) + 0.13 * x
    # The upper plate ends in a shallow point; the lower one comes out from under it.
    hem = 119.5 - 4.5 * smooth(13, 0, y) * smooth(-2, 4, x) - z
    edge = np.maximum(np.maximum(hem, -hole), neck)
    low = trunk(p) - 1.0 - 0.8 * smooth(8, 0, y) * smooth(2, 9, x) + dents(p, 6.0, 0.6, 12)
    lowedge = np.maximum(103.5 - 3.0 * smooth(10, 0, y) * smooth(-2, 4, x) - z, z - 124)
    c.add(band(low, lowedge, 0.8, 0.3), IRON)
    # A lame across the belly.
    c.add(band(low - 0.6, np.abs(z - 111.5 + 3.0 * smooth(12, 0, y) * smooth(-2, 4, x)) - 3.0, 0.75, 0.3), IRON)
    c.add(rolled(low, lowedge + 0.5, 0.75), EDGE)
    c.add(band(base, edge, 1.0, 0.35), PLATE)
    c.add(rolled(base + 0.1, edge + 0.6, 1.15), EDGE)
    # A bar of plain iron riveted over an old hole on the right breast.
    f = Frame((13.5, -8.5, 131), x=(0.25, 0.85, 0.45), z=(1, 0.1, 0)).into(p)
    c.add(band(base - 0.8, np.maximum(np.abs(f[:, 0]) - 5.2, np.maximum(np.abs(f[:, 1]) - 2.3, -x)), 0.8, 0.25), IRON)
    for s in (-4, 4):
        c.add(np.maximum(np.hypot(f[:, 0] - s, f[:, 1]) - 0.62, np.maximum(np.abs(base - 1.6) - 0.5, -x)), BRASS, fine=True)
    for yy, zz in ((4, 119.6), (8.5, 121.2), (13, 122.6), (17, 122.8)):
        c.add(np.maximum(np.hypot(y - yy, z - zz) - 0.62, np.abs(base - 1.0) - 0.5), BRASS, fine=True)
    # Gouges raked across the left breast.
    for i in range(3):
        g = Frame((15, 9.5 + i * 2.2, 131 - i * 0.7), x=(0, 0.42, 0.9), z=(1, 0, 0)).into(p)
        w = 0.42 * (1 - (g[:, 0] / (7.5 - i)) ** 2)
        c.carve(np.maximum(np.maximum(np.abs(g[:, 1]) - w, 0.25 - base), -x), IRON, fine=True)
    return c.done()


def strap(p):
    """A bandolier from the right shoulder to the left hip, its shells in loops across the front."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    base = trunk(p) - 1.6 - 1.4 * smooth(9, 0, np.abs(y)) * smooth(2, 9, x) * smooth(108, 128, z)
    q = p.copy()
    q[:, 1] = np.abs(y)
    base = join(base, egg(q, (6.5, 8.6, 131.5), (11.2, 10.2, 9.8)), 4.0)
    base = join(base, egg(q, (-8.0, 9.0, 134), (9.2, 9.5, 11.0)), 5.0) - 1.3
    n = unit((0, 0.80, 0.62))
    line = dot(p - v(0, 0, 127), n)
    along = dot(p - v(0, 0, 127), unit((0, 0.62, -0.80)))
    edge = np.maximum(np.abs(line) - 2.9, np.maximum(z - 150, 100 - z))
    c.add(band(base, edge, 0.65, 0.3), STRAP)
    front = x > 0
    for i in range(-3, 6):
        a = along - i * 3.3 - 1.0
        s = np.hypot(a, base - 1.35) - 1.12
        s = np.where(front, np.maximum(s, np.abs(line - 0.3) - 3.4), 50)
        c.add(s, BRASS)
        s = np.where(front, np.maximum(np.hypot(a, base - 1.35) - 1.35, np.abs(line + 0.4) - 1.1), 50)
        c.add(s, STRAP)
    return c.done()


def pauldron_left(p):
    """Three lames over the left shoulder and a plate raised against the neck."""
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    f = Frame((0, 23, 145), x=(1, 0, 0), z=(0, 0.42, 0.91)).into(p)
    for i in range(3):
        r = (15.4 - 1.3 * i, 14.4 - 1.2 * i, 13.0 - 1.0 * i)
        at = (0, 5.2 * i, -4.6 * i)
        s = egg(f, at, r) + dents(p, 5.0, 0.6, 21 + i)
        drop = f[:, 2] - at[2]
        e = np.maximum(-drop - 0.6 * i - 0.010 * f[:, 0] ** 2, at[1] - 11.5 + 0.8 * i - f[:, 1])
        c.add(band(s, e, 0.75, 0.3, WORN), PLATE if i == 0 else IRON)
        c.add(rolled(s, e + 0.5, 0.95), EDGE)
        for xx in (-8.5, 8.5):
            c.add(ball(f, (xx, at[1] + 4.5, at[2] + 8.6 - 0.5 * i), 0.85), BRASS, fine=True)
    # The neck plate.
    s = np.hypot(np.hypot(x + 0.5, (y - 4) * 0.72), 0) - 14.6
    top = 160.5 - 0.10 * (x - 2) ** 2 * 0.35
    e = np.maximum(np.maximum(z - top, 149 - z), 11.0 - y)
    e = np.maximum(e, np.abs(x) - 10.5)
    s2 = s - 0.10 * (z - 150)
    c.add(band(s2, e, 0.8, 0.3, 2.0), PLATE)
    c.add(rolled(s2, np.where(z > 150, e + 0.4, 5), 0.95), EDGE)
    # A spine of iron down the first lame.
    s = egg(f, (0, 0, 0), (15.4, 14.4, 13.0))
    c.add(band(s - 0.4, np.maximum(np.abs(f[:, 0]) - 1.7, np.maximum(-f[:, 2] + 1, -f[:, 1] - 8)), 1.0, 0.4, WORN), IRON)
    # One corner of the last lame is broken away.
    c.carve(ball(f, (10.0, 16.5, -13.0), 5.2) + 1.2 * noise(p, 1.8, 9), EDGE)
    return c.done()


def mantle(p):
    """A pelt thrown over the right shoulder, held by a leather cap."""
    c = Clay(p)
    q = p.copy()
    q[:, 1] = -p[:, 1]
    x, y, z = q[:, 0], q[:, 1], q[:, 2]
    f = Frame((0, 21, 145), x=(1, 0, 0), z=(0, 0.36, 0.93)).into(q)
    fall = noise(q, (2.2, 2.2, 7.0), 31) * 2.6 + noise(q, (1.1, 1.1, 3.6), 32) * 1.3
    if not Clay.fine:
        fall = 2.2 + 1.6 * (noise(q, (4.0, 4.0, 11.0), 34) - 0.5)
    d = egg(f, (0, 1.0, -2.0), (14.5, 14.5, 11.5)) - fall + 1.0
    under = trunk(p) - 2.6
    d = join(d, both(egg(f, (0, -9, 1), (15.0, 9.5, 8.0)) - fall, -under - 6), 4.0)
    ragged = f[:, 2] + 7.5 + 3.8 * noise(q, (3.2, 3.2, 40), 33)
    d = both(d, -ragged, 0.6)
    c.add(d * 0.8, FUR)
    cap = egg(f, (0, 2.0, 0.6), (11.4, 11.0, 11.4))
    e = np.maximum(-f[:, 2] + 3.0, -10.5)
    c.add(band(cap - 1.2, e, 0.7, 0.3), LEATHER)
    c.add(rolled(cap - 1.2, e + 0.3, 0.75), STRAP)
    c.add(ball(f, (0, 2.0, 13.2), 2.0), BRASS)
    for a in np.arange(0, 6.28, 0.785):
        c.add(ball(f, (9.6 * np.cos(a), 2.0 + 9.3 * np.sin(a), 6.6), 0.7), BRASS, fine=True)
    return c.done()


# ---- the arms (the left as built; the right mirrored) ----


def fore(q):
    """Points in the forearm's frame: x from the elbow to the wrist, y the back of the arm, z up
    the thumb's side."""
    f = Frame(ELBOW, x=WRIST - ELBOW, y=(0.1, 0.75, 0.65))
    return f.into(q)


FORE = float(np.linalg.norm(WRIST - ELBOW))


def sleeve(f):
    t = f[:, 0]
    r = np.interp(t, [-4, 3, 10, FORE - 3, FORE + 2], [6.2, 6.6, 6.4, 4.3, 3.9]).astype(np.float32)
    return np.hypot(f[:, 1] * 1.04, f[:, 2]) - r


def arm_right(p):
    """The right forearm: a steel vambrace, a couter over the elbow."""
    q = p * v(1, -1, 1)
    f = fore(q)
    c = Clay(p)
    t = f[:, 0]
    s = sleeve(f)
    c.add(np.maximum(s, np.maximum(-t - 5, t - FORE - 1)), QUILT)
    s2 = s - 1.0 + dents(p, 4.0, 0.5, 41)
    e = np.maximum(5.0 - 2.0 * smooth(-2, 6, f[:, 1]) - t, t - FORE + 1.0)
    c.add(band(s2, e, 0.7, 0.25, 3.0), IRON)
    c.add(rolled(s2, e + 0.3, 0.85), EDGE)
    c.add(band(s2 - 0.7, np.maximum(np.abs(f[:, 2] - 0.0) - 1.3, np.maximum(-f[:, 1], np.maximum(6 - t, t - FORE + 3))), 0.7, 0.3, 3.0), IRON)
    for tt in (9.5, 17.5):
        c.add(band(s2 - 0.8, np.abs(t - tt) - 1.0, 0.45, 0.2, 3.0), STRAP)
    # The couter sits where the elbow points: behind and out.
    g = np.stack([t, (f[:, 1] - f[:, 2]) * 0.7071, (f[:, 1] + f[:, 2]) * 0.7071], 1)
    k = egg(g, (-1.0, 2.2, 0), (6.8, 6.6, 7.2)) + dents(p, 3.5, 0.4, 42)
    c.add(band(k, np.maximum(-g[:, 1] + 1.0, -9), 0.7, 0.3, WORN), IRON)
    c.add(rolled(k, -g[:, 1] + 1.4, 0.85), EDGE)
    c.add(ball(g, (-1.0, 8.9, 0), 1.3), BRASS)
    return c.done()


def arm_left(p):
    """The left forearm: a leather bracer over linen wraps, a strap at the elbow."""
    f = fore(p)
    c = Clay(p)
    t = f[:, 0]
    s = sleeve(f)
    c.add(np.maximum(s, np.maximum(-t - 5, t - FORE + 1)), QUILT)
    turn = np.arctan2(f[:, 2], f[:, 1]) / 6.2832
    roll = np.abs(((t * 0.42 + turn) % 1.0) - 0.5) * 2
    w = s - 0.55 - 0.45 * roll
    c.add(np.maximum(w, np.maximum(FORE - 7.5 - t, t - FORE - 1.6)), WRAP)
    c.add(np.maximum(w, np.maximum(-t - 1, t - 5.5)), WRAP)
    s2 = s - 1.1
    e = np.maximum(4.2 - t, t - FORE + 6.0)
    c.add(band(s2, e, 0.65, 0.3, 3.0), LEATHER)
    c.add(rolled(s2, e + 0.3, 0.7), STRAP)
    for tt in (7.5, 12.0, 16.5):
        c.add(band(s2 - 0.75, np.abs(t - tt) - 0.95, 0.4, 0.2, 3.0), STRAP)
        c.add(box(f, (tt, 4.0, 5.2), (1.3, 1.0, 0.8), 0.3), BRASS)
    # Iron splints along the back of the arm.
    for a in (-0.75, 0.0, 0.75):
        g = np.abs(np.arctan2(f[:, 2], f[:, 1]) - a) * 5.5 - 1.0
        c.add(band(s2 - 0.9, np.maximum(g, np.maximum(5.5 - t, t - FORE + 7.5)), 0.6, 0.25, 3.0), IRON)
    return c.done()


# A fist closed round a grip: the grip's axis is the hand frame's z, 7.4 cm past the wrist.
GRIP = 7.6
HAND = 1.12  # the fists stand a little larger than life, to be read from across a room


def fist(p, side):
    q = p * v(1, side, 1)
    f = Frame(WRIST, x=WRIST - ELBOW, y=(0.1, 0.75, 0.65)).into(q) / HAND
    c = Clay(p)
    x, y, z = f[:, 0], f[:, 1], f[:, 2]
    # The back of the hand and the palm, the fingers folded over in front.
    palm = box(f, (4.6, 1.6, 0.0), (4.2, 2.6, 4.5), 1.6)
    c.add(limb(f, (-1.5, 0, 0), (2.5, 0.8, 0), 3.7, 3.6), LEATHER)
    c.add(palm, LEATHER, 1.5)
    for i in range(4):
        zz = 3.7 - 2.45 * i
        k = 1.36 - 0.07 * abs(i - 1)
        reach = 8.8 - 0.35 * abs(i - 1)
        a, b, e, g = (reach - 1.2, 2.9, zz), (reach + 1.4, 0.3, zz), (reach - 0.2, -2.4, zz), (reach - 3.4, -2.5, zz)
        fin = join(limb(f, a, b, k, k), join(limb(f, b, e, k, k * 0.95), limb(f, e, g, k * 0.95, k * 0.85), 0.2), 0.2)
        c.add(fin, LEATHER, 0.25)
    thumb = join(limb(f, (2.6, -0.5, 4.2), (6.0, -3.4, 5.0), 1.75, 1.6), limb(f, (6.0, -3.4, 5.0), (9.0, -3.6, 3.2), 1.55, 1.3), 0.4)
    c.add(thumb, LEATHER, 0.4)
    # A plate over the back of the hand with studs on the knuckles, the cuff's hem.
    back = box(f, (4.2, 3.3, 0.0), (3.4, 1.3, 4.2), 0.7)
    c.add(back, IRON if side < 0 else STRAP)
    for i in range(4):
        c.add(ball(f, (8.4, 4.2, 3.7 - 2.45 * i), 1.05), IRON)
    c.add(np.maximum(np.abs(np.hypot(y, z) - 4.3) - 0.75, np.abs(x + 0.8) - 1.3) - 0.2, STRAP)
    d, m = c.done()
    return d * HAND, m


# ---- the hips and the legs ----


def trousers(p):
    y, z = np.abs(p[:, 1]), p[:, 2]
    q = p.copy()
    q[:, 1] = y
    thigh = limb(q, HIP + v(0, 0.3, -1), KNEE + v(-0.5, 0, 4), 10.6, 8.0)
    shin = limb(q, KNEE + v(-0.8, 0, 2), ANKLE + v(-0.5, 0, 16), 7.6, 6.2)
    d = join(thigh, shin, 3.0)
    # Folds hanging from the hip and bunched over the boot and behind the knee.
    fold = np.sin(z * 0.55 + 2.2 * np.sin(np.arctan2(q[:, 1] - 12, q[:, 0]) * 2) + 3 * noise(q, 9.0, 51))
    d = d - 0.75 * fold * (0.35 + 0.65 * smooth(70, 45, z)) - 0.9 * noise(q, (4.0, 4.0, 9.0), 52)
    seat = both(np.maximum(trunk(p) + 0.8, z - 101), 88 - z, 5.0)
    d = join(d, seat, 4.0)
    return np.maximum(d, z - 100), np.full(len(p), TROUSER, dtype=np.int16)


def mail(p):
    """A skirt of mail from the belt to the upper thigh, open at the front for the loincloth."""
    z = p[:, 2]
    r = barrel(p, z, [(78, 0, 17.6, 23.6), (88, 0, 15.8, 21.0), (102, 0.2, 13.2, 17.2)])
    r = r - 0.6 * np.sin(np.arctan2(p[:, 1], p[:, 0]) * 9) * smooth(100, 82, z)
    hem = 80.5 + 1.6 * np.sin(np.arctan2(p[:, 1], p[:, 0]) * 7) + 2.0 * noise(p, 4, 61)
    e = np.maximum(hem - z, z - 101)
    return band(r, e, 0.6, 0.2), np.full(len(p), MAIL, dtype=np.int16)


def belt(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    tilt = z - 101.0 + 0.05 * y + 0.03 * x
    s = barrel(p, z, [(90, 0, 15.0, 19.6), (101, 0.2, 14.2, 18.2), (110, 0.4, 14.0, 17.8)])
    c.add(band(s, np.abs(tilt) - 3.1, 0.9, 0.35), LEATHER)
    for sgn in (-1, 1):
        c.add(rolled(s - 0.6, tilt - sgn * 2.7, 0.45), STRAP)
    # The buckle: an oblong iron plate, a brass bar down either end, a rivet at each corner.
    plate = box(np.stack([x - 15.6, y, tilt], 1), (0, 0, 0), (1.3, 5.6, 3.5), 0.5)
    c.add(plate, IRON)
    c.add(box(np.stack([x - 16.6, np.abs(y), tilt], 1), (0, 3.2, 0), (0.7, 0.7, 3.7), 0.3), BRASS)
    c.add(ball(np.stack([x, np.abs(y), np.abs(tilt)], 1), (17.0, 4.8, 2.5), 0.5), BRASS, fine=True)
    # Pouches on both hips and a roll behind.
    for at, half, turn in (((9.5, 16.0, 97.5), (3.4, 2.6, 4.6), (0.55, 0.85, 0)), ((1.5, 20.6, 97.5), (3.6, 2.6, 4.8), (0, 1, 0)),
                           ((8.5, -17.0, 97.5), (3.8, 2.8, 5.0), (0.55, -0.85, 0)), ((-8.5, -17.5, 98), (3.4, 2.4, 4.2), (-0.5, -0.85, 0))):
        f = Frame(at, x=(-turn[1], turn[0], 0) if turn[1] > 0 else (turn[1], -turn[0], 0), z=(0, 0, 1)).into(p)
        body = box(f, (0, 0, 0), half, 1.3) - 0.5 * noise(p, 3, 71)
        c.add(body, LEATHER)
        flap = np.maximum(box(f, (0, 0, 0.6), (half[0] + 0.5, half[1] + 0.5, half[2] + 0.2), 1.4), 0.2 - f[:, 2])
        c.add(flap, STRAP)
        c.add(ball(np.abs(f) * v(1, 1, 0) + f * v(0, 0, 1), (0, half[1] + 0.5, 0.9), 0.85), BRASS, fine=True)
    c.add(rod(p, (-16.5, -9, 104.0), (-16.5, 9, 104.0), 4.2, 0.8) - 0.4 * noise(p, 2.5, 72), COWL)
    for yy in (-5.5, 5.5):
        c.add(np.maximum(np.abs(y - yy) - 0.9, np.abs(np.hypot(x + 16.5, z - 104.0) - 4.5) - 0.45), STRAP)
    return c.done()


def cloth(p, back):
    """The torn cloth hanging from the belt, before (0) or behind (1)."""
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    s = -1.0 if back else 1.0
    low, wide = (52.0, 11.5) if back else (56.0, 8.6)
    t = np.clip((99 - z) / (99 - low), 0, 1)
    sheet = s * x - (15.6 + 3.4 * t) - 1.1 * np.sin(y * 0.62 + 0.6 + 2.2 * back) * (0.3 + 0.9 * t) + 0.018 * y * y * (1 - t)
    hem = low + 5.5 * noise(p, (50, 2.6, 50), 81 + back) + 5.0 * np.abs(np.sin(y * 0.36 + 1.1)) + 2 * back
    e = np.maximum(np.maximum(hem - z, z - 101), np.abs(y) - wide - 1.6 * t + 0.8 * noise(p, (50, 50, 3), 83))
    # A long tear up from the hem.
    tear = np.abs(y - (2.5 - 6 * back) - 0.12 * (z - 60)) - 0.055 * (low + 21 - z)
    e = np.maximum(e, -np.maximum(tear, z - low - 21))
    d = band(sheet, e, 0.75, 0.3)
    return d * 0.85, np.full(len(p), TROUSER, dtype=np.int16)


def tasset(p, side):
    """The lames hung from the belt over the thigh: bare iron, as all the leg armour is."""
    q = p * v(1, side, 1)
    c = Clay(p)
    f = Frame((3.5, 15.5, 96), x=(0.78, -0.62, 0), z=(-0.10, -0.12, 1)).into(q)
    # x across the plate, y outward, z up.
    out = np.hypot(f[:, 0] * 0.55, f[:, 1] + 14.0) - 21.0
    for i in range(3):
        z0 = -1.0 - 7.2 * i
        half = 8.6 - 0.9 * i
        s = out - 0.7 * (2 - i) + 0.05 * (f[:, 2] - z0) + dents(p, 4.0, 0.5, 91 + i)
        e = np.maximum(np.abs(f[:, 2] - z0 + 0.012 * f[:, 0] ** 2 * (1 if i < 2 else 3.2)) - 4.4, np.abs(f[:, 0]) - half)
        e = np.maximum(e, -f[:, 1] - 4)
        c.add(band(s, e, 0.65, 0.25), IRON)
        c.add(rolled(s, e + 0.35, 0.72), EDGE)
        for xx in (-half + 2, half - 2):
            c.add(np.maximum(np.hypot(f[:, 0] - xx, f[:, 2] - z0 - 2.2) - 0.65, np.abs(s - 0.7) - 0.45), BRASS, fine=True)
    return c.done()


def shin_frame(q):
    return Frame(KNEE, x=(1, 0.10, 0), z=KNEE - ANKLE).into(q)


def greave(p, side):
    """The knee cop and the greave, strapped behind the calf."""
    q = p * v(1, side, 1)
    f = shin_frame(q)
    c = Clay(p)
    x, y, z = f[:, 0], f[:, 1], f[:, 2]
    r = np.interp(z, [-38, -30, -14, -4], [6.5, 6.6, 8.4, 8.0]).astype(np.float32)
    s = np.hypot(x * 0.93 + 0.3, y) - r - 0.9 * smooth(4, 0, np.abs(y)) * smooth(0, 4, x) + dents(p, 5.0, 0.6, 101 if side > 0 else 102)
    e = np.maximum(np.maximum(-31.5 - z, z + 4.5 - 1.8 * smooth(6, 0, np.abs(y))), -x - 1.0)
    c.add(band(s, e, 0.8, 0.3), IRON)
    c.add(rolled(s, e + 0.4, 0.85), EDGE)
    for zz in (-11, -25):
        c.add(np.maximum(np.abs(z - zz) - 1.3, np.abs(s - 0.2) - 0.6), STRAP)
        c.add(box(f, (-7.0 if zz == -11 else -6.0, 4.6, zz), (1.0, 1.5, 1.5), 0.4), BRASS)
    # The cop: a domed plate with a keel and a fan at its outer side, a lame above and below.
    k = egg(f, (1.8, 0, 1.8), (8.8, 8.3, 8.2)) - 0.9 * smooth(3, 0, np.abs(y)) + dents(p, 4.0, 0.5, 103)
    ke = np.maximum(-x - 0.5, np.abs(z - 1.8) - 6.6)
    c.add(band(k, ke, 0.8, 0.35), IRON)
    c.add(rolled(k, ke + 0.5, 0.95), EDGE)
    fan = np.hypot(np.hypot(x + 0.5, z - 1.8), 0) - 5.6 - 0.6 * np.abs(np.sin(np.arctan2(z - 1.8, x + 0.5) * 3))
    c.add(band(y - 8.6 + 0.03 * (x**2), fan, 0.7, 0.3), IRON)
    c.add(ball(f, (-0.5, 9.4, 1.8), 1.4), BRASS)
    return c.done()


def boot(p, side):
    q = p * v(1, side, 1)
    f = Frame(ANKLE + v(0, 0, -10), x=(0.985, 0.17, 0), z=(0, 0, 1)).into(q)
    c = Clay(p)
    x, y, z = f[:, 0], f[:, 1], f[:, 2]
    # The shaft, then the foot: the instep falling to a square, heavy toe.
    shaft = limb(f, (-0.8, 0, 8), (0.5, -0.8, 24), 6.4, 7.0)
    shaft = np.maximum(shaft - 0.4 * np.sin(z * 0.9 + noise(p, 6, 111) * 5) * smooth(20, 12, z), z - 23)
    outline = poly(f[:, :2], [(-8.6, -3.6), (-7.0, -5.0), (3, -5.6), (12, -6.4), (18.6, -4.6), (20.2, -0.6),
                              (18.4, 4.0), (12, 6.0), (2, 5.4), (-6.6, 5.0), (-8.8, 3.2)])
    top = np.interp(x, [-9, 0, 5, 12, 20], [11.5, 13.5, 11.0, 7.6, 5.6]).astype(np.float32)
    foot = np.maximum(outline + 0.6, z - top)
    foot = both(outline + 0.5, z - top, 5.5)
    foot = np.maximum(foot, 1.5 - z)
    c.add(join(shaft, foot, 3.0), LEATHER)
    c.add(np.maximum(outline - 0.5, np.abs(z - 1.5) - 1.5) - 0.2, SOLE)
    c.add(np.maximum(np.maximum(outline - 0.5, np.abs(z - 2.0) - 2.0), x + 2.0) - 0.2, SOLE)
    # The iron toe, the straps over the instep, the cuff.
    toe = foot - 0.8 + dents(p, 3.0, 0.4, 112)
    c.add(band(toe, np.maximum(12.0 + 0.05 * y * y - x, 2.6 - z), 0.65, 0.3, WORN), IRON)
    c.add(rolled(toe, np.maximum(12.0 + 0.05 * y * y - x + 0.4, 2.6 - z), 0.75), EDGE)
    whole = join(shaft, foot, 3.0)
    for n0, at in (((1, 0, 0.15), 6.8), ((0.75, 0, 0.75), 11.5)):
        w = np.abs(dot(f, unit(n0)) - at) - 1.2
        c.add(band(whole - 0.5, np.maximum(w, 3.0 - z), 0.6, 0.25, WORN), STRAP)
    c.add(box(f, (7.0, 6.3, 6.4), (1.6, 0.9, 1.5), 0.4), BRASS)
    c.add(band(shaft - 0.7, np.abs(z - 20.8) - 2.0, 0.8, 0.5, WORN), STRAP)
    return c.done()


# ---- what it carries when a server names no weapon: its own gun and its own axe ----
# The gun's frame: x down the barrels, z up, the origin in the rear grip. The axe's: z up the haft
# to the head, x to the blade's edge, the origin where the hand closes.


def gun(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    side = np.stack([x, z], 1)
    # The stock, the grip and the fore-end in old walnut.
    stock = poly(side, [(-34, 2.0), (-34, -8.5), (-29, -8.0), (-9, 0.5), (-4, 1.0), (-4, 6.5), (-14, 6.0)])
    c.add(both(stock, np.abs(y) - 2.2, 1.5), WOOD)
    c.add(np.maximum(both(stock - 0.3, np.abs(y) - 2.4, 1.5), x + 31.5), IRON)
    grip = limb(p * v(1, 1.25, 1), (0.8, 0, 2), (-2.2, 0, -8.6), 2.1, 2.3)
    c.add(grip, WOOD, 0.8)
    fore = poly(side, [(14, 4.0), (14, -1.4), (18, -3.0), (32, -2.6), (35, 0.0), (35, 4.0)])
    ribs = 0.35 * smooth(0.2, 0.8, np.abs(np.sin(x * 0.95)))
    c.add(both(fore, np.abs(y) - 3.1, 1.6) + ribs, WOOD)
    # The receiver: a riveted box with a sloped back, its cover painted.
    rec = poly(side, [(-6, 1.0), (-6, 6.0), (-2, 9.4), (17, 9.4), (17, 1.0), (4, 0.2)])
    c.add(both(rec, np.abs(y) - 3.0, 0.7), GUNMETAL)
    c.add(box(p, (7.0, 0, 9.6), (7.0, 2.4, 0.9), 0.5), EDGE)
    for xx in (-3, 2, 12, 15):
        for zz in (2.4, 7.4):
            c.add(ball(np.stack([x, np.abs(y), z], 1), (xx, 3.0, zz), 0.55), EDGE, fine=True)
    c.carve(box(p, (6.5, -3.4, 6.0), (4.2, 1.0, 1.7), 0.3), DARK, fine=True)
    c.add(rod(p, (4.0, -3.0, 6.0), (4.0, -5.4, 6.0), 0.75, 0.2), EDGE)
    # Two barrels over and under inside a pierced jacket, bound with wire, a square brake ahead.
    for zz, r in ((7.2, 1.55), (3.2, 1.35)):
        tube = rod(p, (16, 0, zz), (56, 0, zz), r, 0.2)
        c.add(np.maximum(tube, -rod(p, (50, 0, zz), (60, 0, zz), r - 0.55)), GUNMETAL)
    jacket = np.maximum(np.hypot(y, z - 7.2) - 2.75, np.abs(x - 31.5) - 14.5)
    holes = 99.0 if not Clay.fine else np.minimum(np.hypot((x + 1.2) % 5.6 - 2.8, y) - 1.2, np.hypot((x + 4.0) % 5.6 - 2.8, z - 7.2) - 1.2)
    c.add(np.maximum(jacket, -np.maximum(holes, np.abs(x - 31.5) - 12)), IRON)
    for xx in (20, 39, 47.5):
        c.add(np.maximum(box(p, (xx, 0, 5.2), (1.1, 2.7, 4.6), 0.8), -99), EDGE)
    wire = np.hypot(np.maximum(np.abs(z - 5.2) - 2.0, 0), y) - 2.2
    wire = np.hypot(wire, (x - 40.8 + 0.6) % 1.2 - 0.6) - 0.6
    c.add(np.maximum(wire, np.abs(x - 43.6) - 2.4), BRASS)
    brake = box(p, (54.5, 0, 7.2), (3.6, 2.5, 2.5), 0.6)
    brake = np.maximum(brake, -box(np.stack([(x - 52.2) % 2.4 - 1.2, y, z], 1), (0, 0, 7.2), (0.55, 4, 1.5)))
    c.add(np.maximum(brake, -rod(p, (48, 0, 7.2), (62, 0, 7.2), 1.0)), IRON)
    # The drum under the receiver.
    c.add(rod(p, (8.5, -3.0, -4.6), (8.5, 3.0, -4.6), 6.0, 0.9), IRON)
    c.add(rod(p, (8.5, -3.5, -4.6), (8.5, 3.5, -4.6), 2.2, 0.4), BRASS)
    for a in np.arange(0, 6.28, 1.0472):
        c.add(limb(np.stack([x, np.abs(y), z], 1), (8.5, 3.0, -4.6), (8.5 + 4.8 * np.cos(a), 3.0, -4.6 + 4.8 * np.sin(a)), 0.5, 0.5), EDGE, fine=True)
    # The trigger guard, the sights.
    c.add(np.maximum(np.hypot(np.hypot(x - 2.6, z + 1.2) - 2.6, y) - 0.5, z - 0.5), EDGE)
    c.add(box(p, (47.5, 0, 11.0), (0.5, 0.35, 1.3), 0.2), EDGE)
    return c.done()


def axe(p):
    c = Clay(p)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    bend = x - 0.9 * np.sin(z * 0.06) - 0.4
    haft = np.hypot(bend / 1.75, y / 1.35) - 1.0
    haft = np.maximum(haft * 1.35, np.maximum(-z - 26, z - 52)) - 0.15
    c.add(haft, WOOD)
    roll = np.abs((z * 0.45 + np.arctan2(y, x) / 6.2832) % 1.0 - 0.5) * 2
    for lo, hi in ((-20, 8), (26, 33)):
        c.add(np.maximum(haft - 0.35 - 0.3 * roll, np.maximum(lo - z, z - hi)), STRAP)
    c.add(ball(p, (-0.4, 0, -26), 2.3), IRON)
    # The bearded blade: thick at the eye, drawn out to an edge, a notch bitten from it.
    side = np.stack([x, z], 1)
    blade = poly(side, [(-2.8, 48.5), (-2.8, 40.0), (2.6, 39.5), (6.5, 36.0), (9.0, 28.5), (15.5, 25.0), (18.6, 33.0),
                        (19.4, 42.0), (18.0, 50.5), (15.0, 55.5), (7.0, 49.8), (2.6, 48.8)])
    thick = np.interp(x, [-3, 2, 6, 14, 19.5], [2.6, 2.4, 1.15, 0.75, 0.06]).astype(np.float32)
    head = np.maximum(blade, (np.abs(y) - thick) * 0.95)
    head = np.maximum(head, -(np.hypot(x - 20.0, z - 36.0) - 1.6))
    c.add(head - 0.12, IRON)
    c.dye((x > 15.0) & (head < 0.6), EDGE)
    c.add(both(box(p, (-0.2, 0, 44.2), (3.4, 2.7, 4.0), 0.8), -99.0 + 0 * x), IRON)
    spike = np.hypot(y, z - 44.4) - 1.9 * np.clip((x + 13.5) / 10.5, 0, 1)
    c.add(np.maximum(spike * 0.95, np.maximum(-x - 13.4, x + 2.6)), IRON)
    for zz in (41.8, 46.6):
        c.add(ball(np.stack([x, np.abs(y), z], 1), (-0.2, 2.7, zz), 0.6), BRASS, fine=True)
    return c.done()


class Part:
    def __init__(self, name, f, lo, hi, cell, keep, bones):
        self.name, self.f, self.lo, self.hi, self.cell = name, f, lo, hi, cell
        self.keep, self.bones = keep, bones


def pair(name, f, lo, hi, cell, keep, bones):
    """A part both sides wear: `f(p, side)`, side 1 the left."""
    out = []
    for s, t in ((1, "l"), (-1, "r")):
        a, b = (lo[1], hi[1]) if s > 0 else (-hi[1], -lo[1])
        out.append(Part(f"{name}_{t}", lambda p, s=s: f(p, s), (lo[0], a, lo[2]), (hi[0], b, hi[2]), cell, keep,
                        [x + "_" + t if x in ("hand", "shin", "foot", "thigh", "fore", "upper") else x for x in bones]))
    return out


PARTS = [
    Part("helm", helm, (-17, -15, 150), (18, 15, 189), 0.4, 1000, ["head"]),
    Part("cowl", cowl, (-18, -21, 140), (17, 21, 162), 0.6, 420, ["chest", "neck"]),
    Part("gambeson", gambeson, (-20, -52, 99), (20, 52, 158), 0.8, 760, ["spine", "chest", "upper_l", "upper_r", "fore_l", "fore_r"]),
    Part("cuirass", cuirass, (-22, -26, 98), (24, 26, 153), 0.6, 1000, ["chest", "spine"]),
    Part("strap", strap, (-24, -26, 98), (26, 26, 152), 0.5, 420, ["chest", "spine"]),
    Part("pauldron_left", pauldron_left, (-18, 6, 128), (18, 46, 164), 0.5, 680, ["upper_l", "chest"]),
    Part("mantle", mantle, (-20, -44, 126), (20, -4, 166), 0.6, 520, ["upper_r", "chest"]),
    Part("arm_left", arm_left, (-12, 30, 90), (14, 66, 134), 0.45, 420, ["fore_l"]),
    Part("arm_right", arm_right, (-13, -66, 90), (14, -28, 134), 0.45, 440, ["fore_r"]),
    *pair("fist", fist, (-9, 48, 84), (17, 76, 112), 0.35, 460, ["hand"]),
    Part("trousers", trousers, (-22, -29, 20), (20, 29, 102), 0.8, 760, ["pelvis", "thigh_l", "thigh_r", "shin_l", "shin_r"]),
    Part("mail", mail, (-22, -28, 76), (22, 28, 103), 0.6, 360, ["pelvis", "thigh_l", "thigh_r"]),
    Part("belt", belt, (-25, -26, 88), (21, 27, 112), 0.5, 700, ["pelvis"]),
    Part("cloth_front", lambda p: cloth(p, 0), (8, -16, 50), (26, 16, 103), 0.5, 200, ["pelvis", "cloth_f"]),
    Part("cloth_back", lambda p: cloth(p, 1), (-26, -18, 46), (-8, 18, 103), 0.5, 220, ["pelvis", "cloth_b"]),
    *pair("tasset", tasset, (-14, 2, 68), (22, 32, 104), 0.5, 260, ["pelvis", "thigh"]),
    *pair("greave", greave, (-14, 1, 14), (18, 27, 64), 0.5, 420, ["shin"]),
    *pair("boot", boot, (-14, 5, -1), (24, 29, 27), 0.5, 480, ["foot", "shin"]),
]
GUN = Part("gun", gun, (-37, -7, -13), (60, 7, 14), 0.45, 1100, ["gun"])
AXE = Part("axe", axe, (-16, -5, -30), (22, 5, 58), 0.45, 520, ["axe"])
