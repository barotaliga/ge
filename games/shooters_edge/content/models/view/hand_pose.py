# The bones of the one pair of hands every held weapon shares, and how they close on what they hold.
# The hand's own frame (cm): the wrist at the origin, +Y toward the fingers, +Z out of its back, the
# thumb on the -X side: the right hand. A left hand is solved as a right one on the mirrored weapon.
#
# A hold is found, not drawn: the palm is pressed onto the weapon's own surface, then every finger
# closes joint by joint until it lies on it, as a hand does. What a finger may not do (bend back,
# pass through a guard) it does not do here either.
#
# ge:summary The held weapons' hands: bones, joint ranges, and fingers closed onto the real surface
# ge:keywords hand glove fingers knuckles thumb grasp grip trigger pose joints contact bvh builder
# ge:skill held-weapons assets

import math

import numpy as np

# A fighter's, in a thick glove: a palm as broad as it is long, short heavy fingers. Where each finger
# leaves the hand, its three bones, its thickness at the knuckle, the two joints and the tip.
KNUCKLE = np.array([(-3.25, 8.45, 0.10), (-0.62, 8.75, 0.36), (1.88, 8.25, 0.18), (4.12, 7.35, -0.26)])
ROOT = np.array([(-1.85, 1.7, -0.05), (-0.58, 1.6, 0.14), (0.80, 1.5, 0.10), (1.95, 1.4, -0.17)])
BONES = ((3.95, 2.45, 1.45), (4.30, 2.70, 1.50), (4.05, 2.55, 1.45), (3.35, 2.05, 1.35))
THICK = ((1.36, 1.28, 1.19, 1.08), (1.40, 1.32, 1.23, 1.12), (1.34, 1.26, 1.17, 1.07),
         (1.22, 1.13, 1.05, 0.96))
SPLAY = (4.0, 0.5, -3.0, -7.0)  # deg toward the thumb, open
BEND = ((-8, 92), (0, 108), (0, 72))  # deg, each joint's range
# As a fist closes the joints turn together, in these shares.
SHARE = (1.0, 1.05, 0.62)
THUMB_AT = np.array((-2.40, 2.0, -0.85))
THUMB = (4.35, 2.95, 1.80)
THUMB_THICK = (1.95, 1.62, 1.45, 1.22)
PRESS = 0.22  # how deep leather and flesh give under a hold, cm


def turn(axis, deg):
    """The matrix that turns a column by `deg` about `axis`."""
    a = np.asarray(axis, float)
    x, y, z = a / np.linalg.norm(a)
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    k = np.array(((0, -z, y), (z, 0, -x), (-y, x, 0)))
    return np.eye(3) * c + (1 - c) * np.outer((x, y, z), (x, y, z)) + s * k


class Chain:
    """A finger as it stands: its four joints (the last is the middle of its round tip), each bone's
    axes (columns: across, along, out of its back), its thicknesses."""

    def __init__(self, at, first, bones, bends, thick, axis=(1.0, 0, 0)):
        self.joints, self.axes, self.thick, self.bends = [np.asarray(at, float)], [], thick, bends
        self.at, self.first, self.long = np.asarray(at, float), first, bones
        r = first
        for length, bend in zip(bones, bends):
            r = r @ turn(axis, -bend)
            self.axes.append(r)
            self.joints.append(self.joints[-1] + r[:, 1] * length)
        self.joints = np.array(self.joints)

    def beads(self, bone, n=5):
        """Points along `bone` and the thickness at each."""
        t = np.linspace(0.12 if bone == 0 else 0.0, 1.0, n)[:, None]
        p = self.joints[bone] * (1 - t) + self.joints[bone + 1] * t
        return p, (self.thick[bone] * (1 - t) + self.thick[bone + 1] * t)[:, 0]


def finger(i, bends, splay=0.0, lift=0.0):
    first = turn((0, 0, 1), SPLAY[i] + splay) @ turn((0, 1, 0), lift)
    return Chain(KNUCKLE[i], first, BONES[i], bends, THICK[i])


def thumb(out, drop, roll, bend1, bend2):
    """`out`: deg the thumb's root bone stands from the fingers' way toward its own side; `drop`: deg
    it comes down in front of the palm; `roll`: deg it is turned to face the fingers."""
    way = turn((0, 0, 1), out) @ turn((1, 0, 0), -drop)
    first = way @ turn((0, 1, 0), roll)
    return Chain(THUMB_AT, first, THUMB, (0.0, bend1, bend2), THUMB_THICK)


class Hold:
    """How one hand holds: `at` (hand frame to the weapon's, 3 x 4, cm), the four fingers, the
    thumb."""

    def __init__(self, at, fingers, thumb_):
        self.at, self.fingers, self.thumb = at, fingers, thumb_


def outward(at, p):
    return p @ at[:, :3].T + at[:, 3]


# The palm's beads that press on a handle: under the four knuckles, the heel, the ball of the thumb.
PALM = np.array([(-2.9, 7.0, -0.15), (-0.5, 7.1, -0.05), (1.7, 6.7, -0.1), (3.5, 5.9, -0.3),
                 (-1.1, 5.0, -0.10), (1.3, 4.8, -0.05), (3.1, 3.5, -0.60), (2.7, 2.4, -0.55)])
PALM_R = np.array((1.42, 1.45, 1.42, 1.36, 1.28, 1.32, 1.80, 1.80))


def press_palm(at, gap, y=7.0):
    """`at` moved along the palm's own normal until the palm lies on the weapon, `PRESS` deep."""
    at = at.copy()
    n = at[:, 2]
    at[:, 3] += n * 5.0
    for _ in range(80):
        free = (gap(outward(at, PALM)) - PALM_R).min() + PRESS
        if free < 0.01:
            break
        at[:, 3] -= n * max(free * 0.8, 0.01)
    return at


def close(i, at, gap, splay, lift=0.0, until=(1.0, 1.0, 1.0)):
    """Finger `i` closed from straight until each bone lies on the weapon or its joint is at its end;
    a bone that lies on it stays, and the ones past it go on."""
    bends = [float(BEND[0][0]), 4.0, 2.0]
    fixed = 0
    step = 1.5
    while fixed < 3:
        trial = list(bends)
        for j in range(fixed, 3):
            trial[j] = min(bends[j] + step * SHARE[j], BEND[j][1] * until[j])
        if trial == bends:
            break
        c = finger(i, trial, splay, lift)
        hit = None
        for j in range(fixed, 3):
            p, r = c.beads(j)
            if (gap(outward(at, p)) - r).min() < -PRESS * 0.55:
                hit = j
                break
        if hit is None:
            bends = trial
        else:  # this bone is down: its joint and those before it stay
            fixed = hit + 1
    return finger(i, bends, splay, lift)


def search(cost, start, spread, rng, rounds=9, tries=70):
    """The parameters with the least `cost`, looked for round `start` in ever narrower rings."""
    best, x = cost(np.array(start, float)), np.array(start, float)
    s = np.array(spread, float)
    for _ in range(rounds):
        for y in x + rng.normal(size=(tries, len(x))) * s:
            c = cost(y)
            if c < best:
                best, x = c, y
        s *= 0.62
    return x, best


def outside(x, lo, hi):
    return max(0.0, lo - x, x - hi)


def on_trigger(at, gap, pad, along, splay):
    """The index finger with its pad on the trigger at `pad` (weapon's frame), its last bone lying
    `along` it, clear of the guard."""
    rng = np.random.default_rng(7)

    def chain(x):
        return finger(0, (x[1], x[2], x[3]), x[0], x[4])

    def cost(x):
        c = chain(x)
        tip = outward(at, (c.joints[2] * 0.35 + c.joints[3] * 0.65)[None])[0]
        way = at[:, :3] @ c.axes[2][:, 1]
        e = 6.0 * np.linalg.norm(tip - pad) ** 2 + 2.0 * (1 - way @ along)
        for j in range(3):
            p, r = c.beads(j, 6)
            d = gap(outward(at, p)) - r
            e += 9.0 * (np.minimum(d + 0.12, 0) ** 2).sum()
        e += 0.02 * (outside(x[1], -5, 80) ** 2 + outside(x[2], 5, 95) ** 2 + outside(x[3], 5, 55) ** 2)
        e += 0.004 * (outside(x[0], -8, 12) ** 2 + outside(x[4], -10, 10) ** 2)
        return e

    x, e = search(cost, (splay, 25, 45, 25, 0), (6, 18, 18, 12, 5), rng)
    return chain(x), e


def place_thumb(at, gap, fingers, like, aim=None):
    """The thumb laid on the weapon near the pose `like` (out, drop, roll, bend, bend), its last bone
    along `aim` (weapon's frame) if one is given, clear of the fingers."""
    rng = np.random.default_rng(11)
    like = np.array(like, float)
    others = []
    for f in fingers[:3]:
        for j in range(3):
            others.append(f.beads(j, 5))
    fp = np.concatenate([o[0] for o in others])
    fr = np.concatenate([o[1] for o in others])

    def cost(x):
        c = thumb(*x)
        e = 0.0
        for j in range(3):
            p, r = c.beads(j, 5)
            d = gap(outward(at, p)) - r
            e += 9.0 * (np.minimum(d + PRESS * 0.7, 0) ** 2).sum()
            near = np.linalg.norm(p[:, None] - fp[None], axis=2) - r[:, None] - fr[None]
            if j:
                e += 6.0 * (np.minimum(near + 0.10, 0) ** 2).max(axis=1).sum()
            if j == 2:  # the pad lies down
                e += 1.6 * np.abs(d[2:] + 0.10).mean() ** 2 + 0.8 * abs(d[4] + 0.05)
        if aim is not None:
            e += 3.0 * (1 - (at[:, :3] @ c.axes[2][:, 1]) @ aim)
        e += (np.array((0.0012, 0.0012, 0.0006, 0.0008, 0.0008)) * (x - like) ** 2).sum()
        e += 0.05 * (outside(x[3], -4, 60) ** 2 + outside(x[4], -12, 75) ** 2 +
                     outside(x[0], 0, 75) ** 2 + outside(x[1], -10, 75) ** 2)
        return e

    x, e = search(cost, like, (12, 12, 14, 12, 14), rng)
    return thumb(*x), e
