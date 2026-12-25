# The warden's sculpt: every part of the figure as a signed distance (content/kit/sdf.py) with a material a
# point, in the sculpt's frame: x forward, y left, z up, centimetres, the soles at z = 0, 188 cm
# tall, the arms held 50 degrees below level. `PARTS` lists them with the box each is meshed in,
# its cell, how many triangles it keeps and the bones that move it (rig.py).
#
# ge:summary The warden figure's sculpt: helm, cuirass, pelt, pauldrons, limbs, belt, cloth and boots as SDFs
# ge:keywords player-figure warden sculpt armour helm cuirass pauldron greave boot cloth belt sdf
# ge:skill assets

import numpy as np

from arms import Arms
from sdf import (Clay, Frame, ball, both, box, cloud, cut, dot, egg, join, length, limb, noise,
                 poly, rod, smooth, unit, v)
from shapes import band, barrel, dents, keyed, rolled

(IRON, PLATE, QUILT, TROUSER, LEATHER, STRAP, FUR, BRASS, MAIL, GLOW, WRAP, DARK, COWL, SOLE,
 GUNMETAL, WOOD, EDGE, SACK) = range(1, 19)

# The joints the sculpt is built round (the left side; the right is its mirror).
SHOULDER = v(0, 22.5, 144)
ELBOW = v(-1, 41.5, 122)
WRIST = v(3, 58.5, 102)
HIP = v(0, 10.5, 93)
KNEE = v(1.5, 13.5, 50)
ANKLE = v(-2, 15, 10)


WORN = 60.0  # a plate `under` which the body fills: a lump to the mesh, a plate to the eye


def rivets(clay, p, spots, r, mat=BRASS):
    for s in spots:
        clay.add(ball(p, s, r), mat)


TRUNK = [
    (84, 0.0, 13.0, 18.2), (94, 0.0, 13.4, 18.2), (106, 0.5, 12.8, 16.8), (116, 0.8, 13.8, 18.6),
    (130, 0.5, 16.4, 23.2), (141, -0.8, 15.6, 23.0), (148, -1.5, 12.4, 17.5), (156, -0.5, 8.5, 9.0),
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


# ---- the torso ----


def gambeson(p):
    """The quilted coat under the plate, and the sackcloth sleeves out of its shoulders."""
    q = p * v(1, 1, 1)
    q[:, 1] = np.abs(p[:, 1])
    body = trunk(p)
    arm = limb(q, SHOULDER + v(0, -3, 0), ELBOW + v(0, 1, -1), 10.6, 9.4)
    t = dot(q - SHOULDER, unit(ELBOW - SHOULDER))
    if Clay.fine:
        fold = np.where(p[:, 1] > 0, ARMS.folds(p, 1), ARMS.folds(p, -1))
        arm = arm - 0.40 * fold * smooth(0, 6, t)
    d = join(body, arm, 5.0)
    d = np.maximum(d, 100 - p[:, 2])
    m = np.where((arm < body) & (t > 5.5), SACK, QUILT).astype(np.int16)
    return d, m


def breast(p):
    """What the breastplate is beaten to: two breasts pressed out, the shoulder blades behind."""
    x, z = p[:, 0], p[:, 2]
    q = p.copy()
    q[:, 1] = np.abs(p[:, 1])
    d = trunk(p) - 1.6 - 1.4 * smooth(9, 0, q[:, 1]) * smooth(2, 9, x) * smooth(108, 128, z)
    d = join(d, egg(q, (7.0, 9.6, 131.5), (11.8, 11.4, 9.8)), 4.0)
    return join(d, egg(q, (-8.6, 10.2, 134), (9.6, 10.5, 11.0)), 5.0)


def cuirass(p):
    c = Clay(p)
    y, z, x = np.abs(p[:, 1]), p[:, 2], p[:, 0]
    q = p.copy()
    q[:, 1] = y
    base = breast(p) + dents(p, 7.0, 0.8, 11)
    hole = np.hypot(np.hypot((q[:, 0] + 0.5) / 1.05, z - 143.5), 0) - 10.8
    hole = np.where(y > 13, hole, np.maximum(hole, 13 - y))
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


def pelt(p):
    """A wolf's pelt over both shoulders and the upper back, high round the neck, drawn shut on the
    breast by a strap between two iron discs."""
    c = Clay(p)
    x, z = p[:, 0], p[:, 2]
    q = p.copy()
    q[:, 1] = np.abs(p[:, 1])
    if Clay.fine:
        fall = noise(p, (2.2, 2.2, 7.0), 31) * 2.2 + noise(p, (1.1, 1.1, 3.6), 32) * 1.2
    else:
        fall = 1.8 + 1.2 * (noise(p, (5.0, 5.0, 11.0), 34) - 0.5)
    hem = np.interp(x, [-14, 2, 14], [125.0, 134.0, 137.5]).astype(np.float32) + 5.0 * noise(p, (3.6, 3.6, 40), 33)
    top = z - 152.0 + 0.24 * x
    coat = both(breast(p) - 1.6 - fall, np.maximum(hem - z, top), 1.5)
    ring = np.hypot(np.hypot((x + 1.6) / 11.6, q[:, 1] / 14.2) - 1, 0) * 11.8
    ring = np.hypot(ring, (z - 149.6 + 0.24 * x) * 0.85) - 3.4 - fall
    c.add(join(coat, ring, 3.0) * 0.85, FUR)
    base = breast(p) - 3.6
    c.add(band(base, np.maximum(np.maximum(np.abs(z - 141.5) - 1.3, q[:, 1] - 9.5), -x), 0.6, 0.25, 2.5), STRAP)
    disc = np.maximum(np.hypot(q[:, 1] - 9.0, z - 141.5) - 2.9, -x)
    c.add(band(base - 0.6, disc, 0.8, 0.35, 2.5), IRON)
    c.add(band(base - 1.4, np.maximum(np.hypot(q[:, 1] - 9.0, z - 141.5) - 1.0, -x), 0.6, 0.3), BRASS, fine=True)
    return c.done()


def pauldron(p, side):
    """Three broad lames over a shoulder, a keel over the first and a rim standing up at the neck."""
    q = p * v(1, side, 1)
    c = Clay(p)
    f = Frame((0, 25.5, 145.5), x=(1, 0, 0), z=(0, 0.40, 0.92)).into(q)
    x, y, z = f[:, 0], f[:, 1], f[:, 2]
    for i in (2, 1, 0):
        r = (16.8 - 1.5 * i, 15.6 - 1.0 * i, 12.6 - 0.6 * i)
        at = (0, 5.0 * i, -5.0 * i)
        s = egg(f, at, r) + dents(p, 8.0, 0.5, 21 + i + (side > 0) * 5)
        # Each comes to a blunt point outward and lies over the next.
        e = np.maximum(at[2] + 0.4 + 0.016 * x**2 - z, -11.0 + at[1] - y)
        c.add(band(s, e, 0.9, 0.35, WORN), PLATE if i == 0 else IRON)
        c.add(rolled(s - 0.1, e + 0.6, 1.15), EDGE)
        for xx in (-9.0, 9.0):
            c.add(ball(f, (xx, at[1] + 5.0, at[2] + 7.6 - 0.3 * i), 0.95), BRASS, fine=True)
    s = egg(f, (0, 0, 0), (16.8, 15.6, 12.6))
    c.add(band(s - 0.6, np.maximum(np.abs(x) - 2.0, np.maximum(1.5 - z, -y - 10)), 1.1, 0.4, WORN), IRON)
    for yy, zz in ((-4.0, 13.1), (4.5, 13.0), (10.5, 10.1)):
        c.add(ball(f, (0, yy, zz), 1.5), EDGE)
    rim = np.maximum(np.abs(x) - 11.0 + 0.10 * np.maximum(z - 9, 0) ** 2, np.abs(y + 10.2 + 0.18 * (z - 8)) - 0.8)
    c.add(np.maximum(rim, np.maximum(z - 15.5 + 0.03 * x**2, 5.0 - z)) - 0.3, IRON)
    return c.done()


# ---- the arms (the left as built; the right mirrored) ----


# The held weapons' own arms (arms.py), on his joints; `BACK` the way the arm's back faces.
BACK = (0.1, 0.75, 0.65)
ARMS = Arms(SHOULDER, ELBOW, WRIST, BACK)


def bracer(p, side):
    d, iron = ARMS.bracer(p, side)
    return d, np.where(iron, IRON, LEATHER).astype(np.int16)


def fist(p, side):
    d, iron = ARMS.glove(p, side)
    return d, np.where(iron, IRON, LEATHER).astype(np.int16)


# ---- the hips and the legs ----


def trousers(p):
    y, z = np.abs(p[:, 1]), p[:, 2]
    q = p.copy()
    q[:, 1] = y
    thigh = limb(q, HIP + v(0, 0.3, -1), KNEE + v(-0.5, 0, 4), 11.6, 8.8)
    shin = limb(q, KNEE + v(-0.8, 0, 2), ANKLE + v(-0.5, 0, 16), 8.2, 6.9)
    d = join(thigh, shin, 3.0)
    # Folds hanging from the hip and bunched over the boot and behind the knee.
    fold = np.sin(z * 0.55 + 2.2 * np.sin(np.arctan2(q[:, 1] - 12, q[:, 0]) * 2) + 3 * noise(q, 9.0, 51))
    d = d - 0.6 * fold * (0.35 + 0.65 * smooth(70, 45, z)) - 0.4 * noise(q, (4.0, 4.0, 9.0), 52)
    seat = both(np.maximum(trunk(p) + 0.8, z - 101), 88 - z, 5.0)
    d = join(d, seat, 4.0)
    return np.maximum(d, z - 100), np.full(len(p), TROUSER, dtype=np.int16)


def mail(p):
    """A skirt of mail from the belt to the upper thigh, open at the front for the loincloth."""
    z = p[:, 2]
    r = barrel(p, z, [(76, 0, 20.2, 26.6), (88, 0, 17.6, 23.4), (102, 0.2, 13.8, 18.4)])
    r = r - 0.6 * np.sin(np.arctan2(p[:, 1], p[:, 0]) * 9) * smooth(100, 82, z)
    # Pressed flat beneath the cloth behind, which would otherwise be pierced by a fold.
    r = r + 1.8 * smooth(14.0, 11.5, np.abs(p[:, 1])) * smooth(-4, -10, p[:, 0]) * smooth(94, 89, z)
    hem = 79.0 + 1.6 * np.sin(np.arctan2(p[:, 1], p[:, 0]) * 7) + 2.0 * noise(p, 4, 61)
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
    # A pair of pouches before and behind either hip, and a roll behind.
    for at, half, turn in (((10.0, 16.5, 97.5), (3.6, 2.7, 4.8), (0.55, 0.85, 0)), ((10.0, -16.5, 97.5), (3.6, 2.7, 4.8), (0.55, -0.85, 0)),
                           ((-9.0, 17.8, 97.8), (3.6, 2.5, 4.5), (-0.5, 0.85, 0)), ((-9.0, -17.8, 97.8), (3.6, 2.5, 4.5), (-0.5, -0.85, 0))):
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
    low, wide = (52.0, 12.0) if back else (55.0, 9.0)
    t = np.clip((99 - z) / (99 - low), 0, 1)
    sheet = s * x - (17.0 + 4.6 * t) - 1.1 * np.sin(y * 0.62 + 0.6 + 2.2 * back) * (0.3 + 0.9 * t) + 0.018 * y * y * (1 - t)
    hem = low + 3.5 * noise(p, (50, 2.6, 50), 81 + back) + 0.030 * y * y + 2 * back
    e = np.maximum(np.maximum(hem - z, z - 101), np.abs(y) - wide - 1.6 * t + 0.8 * noise(p, (50, 50, 3), 83))
    # A long tear up from the hem.
    tear = np.abs(y - (2.5 - 6 * back) - 0.12 * (z - 60)) - 0.040 * (low + 14 - z)
    e = np.maximum(e, -np.maximum(tear, z - low - 14))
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
    r = np.interp(z, [-38, -30, -14, -4], [7.0, 7.2, 9.1, 8.7]).astype(np.float32)
    s = np.hypot(x * 0.93 + 0.3, y) - r - 0.9 * smooth(4, 0, np.abs(y)) * smooth(0, 4, x) + dents(p, 5.0, 0.6, 101 if side > 0 else 102)
    e = np.maximum(np.maximum(-31.5 - z, z + 4.5 - 1.8 * smooth(6, 0, np.abs(y))), -x - 1.0)
    c.add(band(s, e, 0.8, 0.3), IRON)
    c.add(rolled(s, e + 0.4, 0.85), EDGE)
    for zz in (-11, -25):
        c.add(np.maximum(np.abs(z - zz) - 1.3, np.abs(s - 0.2) - 0.6), STRAP)
        c.add(box(f, (-7.0 if zz == -11 else -6.0, 4.6, zz), (1.0, 1.5, 1.5), 0.4), BRASS)
    # The cop: a domed plate with a keel and a fan at its outer side, a lame above and below.
    k = egg(f, (1.8, 0, 1.8), (9.6, 9.1, 8.6)) - 0.9 * smooth(3, 0, np.abs(y)) + dents(p, 4.0, 0.5, 103)
    ke = np.maximum(-x - 0.5, np.abs(z - 1.8) - 6.6)
    c.add(band(k, ke, 0.8, 0.35), IRON)
    c.add(rolled(k, ke + 0.5, 0.95), EDGE)
    fan = np.hypot(np.hypot(x + 0.5, z - 1.8), 0) - 5.6 - 0.6 * np.abs(np.sin(np.arctan2(z - 1.8, x + 0.5) * 3))
    c.add(band(y - 9.4 + 0.03 * (x**2), fan, 0.7, 0.3), IRON)
    c.add(ball(f, (-0.5, 10.2, 1.8), 1.4), BRASS)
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
                        [x + "_" + t if x in ("hand", "shin", "foot", "thigh", "fore", "upper", "pauld") else x for x in bones]))
    return out


PARTS = [
    Part("helm", helm, (-17, -15, 150), (18, 15, 189), 0.4, 1000, ["head"]),
    Part("gambeson", gambeson, (-21, -55, 99), (21, 55, 158), 0.8, 760, ["spine", "chest", "upper_l", "upper_r", "fore_l", "fore_r"]),
    Part("cuirass", cuirass, (-23, -28, 98), (25, 28, 153), 0.6, 1000, ["chest", "spine"]),
    Part("pelt", pelt, (-27, -30, 118), (25, 30, 166), 0.6, 760, ["chest", "neck"]),
    *pair("pauldron", pauldron, (-20, 9, 124), (20, 50, 166), 0.5, 640, ["pauld"]),
    Part("arm_left", lambda p: bracer(p, 1), (-17, 26, 83), (20, 74, 139), 0.45, 360, ["fore_l"]),
    Part("arm_right", lambda p: bracer(p, -1), (-17, -74, 83), (20, -26, 139), 0.45, 360, ["fore_r"]),
    *pair("fist", fist, (-14, 45, 76), (23, 83, 117), 0.22, 520, ["hand"]),
    Part("trousers", trousers, (-22, -29, 20), (20, 29, 102), 0.8, 760, ["pelvis", "thigh_l", "thigh_r", "shin_l", "shin_r"]),
    Part("mail", mail, (-24, -31, 74), (24, 31, 103), 0.6, 380, ["pelvis", "thigh_l", "thigh_r"]),
    Part("belt", belt, (-25, -26, 88), (21, 27, 112), 0.5, 700, ["pelvis"]),
    Part("cloth_front", lambda p: cloth(p, 0), (10, -17, 49), (30, 17, 103), 0.5, 200, ["pelvis", "cloth_f"]),
    Part("cloth_back", lambda p: cloth(p, 1), (-30, -18, 46), (-10, 18, 103), 0.5, 220, ["pelvis", "cloth_b"]),
    *pair("tasset", tasset, (-14, 2, 68), (22, 32, 104), 0.5, 260, ["pelvis", "thigh"]),
    *pair("greave", greave, (-14, 1, 14), (18, 27, 64), 0.5, 420, ["shin"]),
    *pair("boot", boot, (-14, 5, -1), (24, 29, 27), 0.5, 480, ["foot", "shin"]),
]
GUN = Part("gun", gun, (-37, -7, -13), (60, 7, 14), 0.45, 1100, ["gun"])
AXE = Part("axe", axe, (-16, -5, -30), (22, 5, 58), 0.45, 520, ["axe"])
