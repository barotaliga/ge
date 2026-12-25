# The hand itself: a man's hand in a worn leather glove, sculpted as signed distances round the bones
# hand_pose.py stands (cm, the hand's own frame), and what each point of its leather looks like.
#
# The shapes are a fighter's hand's: a broad palm thick at the thumb's root and the heel and hollow between, knuckles
# that stand up as the fist closes, fingers that thin from joint to joint with soft pads on the
# inside, skin stretched between thumb and palm. The glove is a tight one of brown leather: seams
# along the fingers, a patch sewn over the palm and the fork of the thumb, three rows of stitches on
# the back, a guard of hard leather with iron studs over the knuckles, a strap at the wrist, folds
# where it bends.
#
# ge:summary The held weapons' hand in a leather glove, sculpted round posed bones: shape and leather
# ge:keywords hand glove leather sculpt sdf fingers knuckles palm seam stitch crease builder numpy
# ge:skill held-weapons assets

import numpy as np

import sdf
from sdf import F, both, egg, join, length, limb, smooth, v


def _bone(p, a, b, ra, rb, axes, flat=0.92):
    """A bone's flesh: a tapered limb a little flatter than round, back to front."""
    q = (p - a.astype(F)) @ axes.astype(F)
    l = float(np.linalg.norm(b - a))
    t = np.clip(q[:, 1] / l, 0, 1)
    y = q[:, 1] - t * l
    r = (ra + (rb - ra) * t) * (1 - 0.07 * np.sin(np.pi * t))  # leaner between its joints
    k = np.sqrt((q[:, 0]) ** 2 + (q[:, 2] / flat) ** 2 + y * y)
    return (k - r) * 0.96


def _at(joint, axes, x, y, z):
    return joint + axes @ np.array((x, y, z), float)


def _digit(p, c, pads, is_thumb=False):
    """One finger along its chain `c`."""
    j, ax, r = c.joints, c.axes, c.thick
    d = None
    for k in range(3):
        a = j[k]
        bone = _bone(p, a, j[k + 1], r[k] * 0.99, r[k + 1] * 0.985, ax[k], 0.95)
        # The pad between two joints: soft flesh on the inside, fuller when the finger is bent.
        l = np.linalg.norm(j[k + 1] - a)
        mid = _at(a, ax[k], 0, l * (0.52 if k < 2 else 0.62), -r[k + 1] * 0.30)
        full = pads * (0.80 if k < 2 else 0.86)
        q = (p - mid.astype(F)) @ ax[k].astype(F)
        pad = egg(q, (0, 0, 0), (r[k + 1] * 0.92, l * 0.46 + 0.12, r[k + 1] * full))
        bone = join(bone, pad, 0.25)
        d = bone if d is None else join(d, bone, 0.10)
    for k in (0, 1) if not is_thumb else (1,):  # the flesh folded inside a bent joint
        bend = min(max(c.bends[k + 1], 0), 95) / 95
        if bend < 0.2:
            continue
        a = _at(j[k], ax[k], 0, np.linalg.norm(j[k + 1] - j[k]) * 0.70, -r[k + 1] * 0.55)
        b = _at(j[k + 1], ax[k + 1], 0, np.linalg.norm(j[k + 2] - j[k + 1]) * 0.36, -r[k + 1] * 0.55)
        d = join(d, limb(p, a, b, r[k + 1] * (0.45 + 0.25 * bend), r[k + 1] * (0.45 + 0.20 * bend)), 0.35)
    for k in (1, 2):  # the joints' own bone, seen on the back
        bend = c.bends[k]
        half = ax[k - 1] + ax[k]
        up = half[:, 2] / np.linalg.norm(half[:, 2])
        at = j[k] + up * r[k] * (0.20 + 0.0012 * bend)
        d = join(d, sdf.ball(p, at, r[k] * 0.83), 0.35)
    return d


def shape(hold):
    """The bare form's distance function, and the pieces the leather's look needs."""
    import hand_pose as hp

    fingers, th = hold.fingers, hold.thumb

    def flesh(p):
        p = p.astype(F)
        # The palm: four long bones side by side, thin between, thick at the heel.
        palm = None
        for i in range(4):
            a, b = hp.ROOT[i], hp.KNUCKLE[i]
            d = limb(p, a + (0, 0, -0.10), b + (0, -0.35, -0.24), 1.60, 1.34)
            palm = d if palm is None else join(palm, d, 0.9)
        palm = join(palm, limb(p, (-1.2, 1.3, -0.25), (1.3, 1.2, -0.25), 1.72, 1.72), 0.8)
        # The heel of the hand on the little finger's side, and the pad under the knuckles.
        palm = join(palm, egg(p, (2.70, 3.5, -0.90), (1.70, 2.7, 1.45)), 0.7)
        palm = join(palm, limb(p, (-2.75, 7.2, -0.72), (3.35, 6.3, -0.86), 1.00, 0.95), 0.7)
        # The wrist, wider than it is thick, its end a ball in the arm's bracer: it turns there.
        q = p * np.array((0.63, 1, 0.84), dtype=F)
        wrist = limb(q, (0.05, 2.0, -0.15), (0.0, -0.2, 0.0), 1.95, 1.90) * 0.95
        palm = join(palm, wrist, 1.1)
        # The thumb's root: the long bone in its ball of muscle.
        j = th.joints
        ball_mid = j[0] * 0.42 + j[1] * 0.58
        root = limb(p, j[0], j[1], 1.86, 1.52)
        inner = ball_mid + th.axes[0] @ np.array((0.35, -0.2, -0.45))
        root = join(root, limb(p, (-0.95, 2.4, -1.0), inner, 1.50, 1.42), 0.8)
        palm = join(palm, root, 0.7)
        # The skin between the thumb and the palm: a web, hollow at its free edge.
        k1, k0 = hp.KNUCKLE[0], hp.ROOT[0]
        for t, r in ((0.50, 1.18), (0.72, 0.98), (0.88, 0.80)):
            a = j[0] * (1 - t) + j[1] * t
            b = k0 * (1 - t * 0.86) + k1 * t * 0.86 + (0, 0, -0.25)
            palm = join(palm, limb(p, a, b, r, r), 0.9)
        digits = [_digit(p, c, 0.94) for c in fingers]
        # Every finger leaves the palm over its own knuckle, which stands up as it bends.
        for i, c in enumerate(fingers):
            r = c.thick[0]
            up = smooth(10, 70, np.float32(c.bends[0]))
            head = hp.KNUCKLE[i] + np.array((0, -0.05, 0.14 + 0.22 * up))
            digits[i] = join(digits[i], egg(p, head, (r * 0.86, r * 1.05, r * 0.92)), 0.25)
            # the web at its root
            tendon = limb(p, hp.ROOT[i] + (0, 2.2, 0.85), head + (0, -0.6, 0.42), 0.52, 0.66)
            palm = join(palm, tendon, 0.8)
        # Fingers that lie against each other stay two: a slit between them, for they part when the
        # hand lets go (hand_carry.py).
        lone = digits + [_digit(p, th, 0.96, True)]
        near = np.sort(np.stack(lone), 0)[:2]
        lone = [both(x, 0.5 * (x - np.where(x <= near[0], near[1], near[0])) + SLIT / 2, 0.05)
                for x in lone]
        row = lone[0]
        for x in lone[1:4]:
            row = np.minimum(row, x)
        d = join(palm, row, 0.42)
        d = join(d, lone[4], 0.45)
        # A guard of hard leather over the knuckles.
        return join(d, both(d - GUARD, _guarded(p), 0.12), 0.05)

    # Its iron studs, one behind each knuckle, stand on it.
    at = np.array([(k[0], k[1] - 0.95, 5.0) for k in hp.KNUCKLE])
    for _ in range(60):
        at[:, 2] -= 0.7 * flesh(at)
    hold.studs = at

    def f(p):
        p = p.astype(F)
        d = join(flesh(p), _studs(p, hold.studs), 0.03)
        # The strap that shuts the glove, drawn tight round the wrist, and its buckle on the back.
        q = p[:, 1] - STRAP
        d = join(d, both(d - 0.17, np.abs(q) - 0.62, 0.16), 0.06)
        return join(d, _buckle(p), 0.05)

    return f


SLIT = 0.14  # cm
GUARD = 0.22  # how thick the knuckles' guard is, cm
STRAP = 1.55  # cm from the wrist's joint to the strap's middle
BUCKLE = (0.35, STRAP, 2.46)


def _guarded(p):
    """How far a point is from the knuckles' guard, seen from over the back of the hand (cm)."""
    import hand_pose as hp

    line = np.interp(p[:, 0], hp.KNUCKLE[:, 0], hp.KNUCKLE[:, 1]).astype(F) - 0.95
    return np.maximum(np.maximum(np.abs(p[:, 1] - line) - 0.98, np.abs(p[:, 0] - 0.45) - 4.25), 0.35 - p[:, 2])


def _studs(p, at):
    return np.min([egg(p, a, (0.50, 0.50, 0.42)) for a in at], 0)


def _buckle(p):
    q = p - v(*BUCKLE)
    frame = sdf.slab(np.maximum(np.abs(q[:, 0]) - 0.62, np.abs(q[:, 1]) - 0.92), q[:, 2], 0.17, 0.08)
    hole = np.maximum(np.abs(q[:, 0]) - 0.36, np.abs(q[:, 1]) - 0.66)
    tongue = limb(q, (-0.55, 0, 0.12), (0.62, 0.02, 0.14), 0.11, 0.09)
    return join(np.maximum(frame, -hole), tongue)


# ---- the leather ----

HIDE = v(0.066, 0.036, 0.020)  # the back's
PATCH = v(0.027, 0.017, 0.012)  # sewn over the fork of the thumb and the palm, and the strap
THREAD = v(0.215, 0.150, 0.078)
RUBBED = v(0.215, 0.128, 0.070)
GREASE = v(0.014, 0.009, 0.006)
IRON = v(0.21, 0.20, 0.19)


def _hill(x, w):
    return np.exp(-((x / w) ** 2))


def _along(p, c, k):
    """Where points lie on bone `k` of a chain: across, along and out of its back (cm), its length."""
    q = (p - c.joints[k].astype(F)) @ c.axes[k].astype(F)
    return q[:, 0], q[:, 1], q[:, 2], float(np.linalg.norm(c.joints[k + 1] - c.joints[k]))


def _stitches(s, pitch=0.34):
    """A row of stitches along `s` (cm): 1 on a thread, 0 where it dips under."""
    return smooth(0.30, 0.55, np.abs(((s / pitch) % 1.0) - 0.5) * 2)


def dress(hold, p, n):
    """The glove's leather at points `p` of the hand's surface with normals `n`: how high it stands
    over the plain form (cm), its colour, roughness and metal."""
    import hand_pose as hp

    p = p.astype(F)
    high = np.zeros(len(p), dtype=F)
    dark = np.zeros(len(p), dtype=F)  # in a fold
    rub = np.zeros(len(p), dtype=F)  # where it is worn pale
    thread = np.zeros(len(p), dtype=F)
    # Whose finger is it? Each point belongs to the bone it is nearest to.
    chains = list(hold.fingers) + [hold.thumb]
    off = np.stack([np.min([limb(p, c.joints[k], c.joints[k + 1], c.thick[k], c.thick[k + 1]) for k in range(3)], 0)
                    for c in chains])
    own = off.argmin(0)
    on_digit = off.min(0) < 0.22
    wrinkle = sdf.cloud(p, 0.55, 3, 3) - 0.5
    for i, c in enumerate(chains):
        mine = on_digit & (own == i)
        first = 0 if i < 4 else 1
        for k in range(first, 3):
            x, y, z, l = _along(p, c, k)
            r = c.thick[k] + (c.thick[k + 1] - c.thick[k]) * np.clip(y / l, 0, 1)
            here = mine & (y > -0.6) & (y < l + 1.2)
            inside = smooth(0.15, 0.75, -z / r)
            back = smooth(0.10, 0.75, z / r)
            # A seam down each side, its two edges turned in and sewn over.
            if i < 4:
                s = z + 0.10 * r
                seam = here * smooth(0.55, 0.8, np.abs(x) / r) * smooth(-0.1, 0.4, y)
                high += seam * (0.050 * _hill(np.abs(s) - 0.085, 0.055) - 0.055 * _hill(s, 0.035))
                dark += seam * 0.8 * _hill(s, 0.04)
                thread += seam * _hill(s - 0.02, 0.055) * _stitches(y) * 0.8
            # The folds at each joint: deep across the inside when it is bent, fine across the back
            # when it is straight.
            for j, bend in ((k, c.bends[k]), (k + 1, c.bends[k + 1] if k < 2 else 0.0)):
                if j == 0 or j == 3:
                    continue
                s = y - (0.0 if j == k else l)
                w = s + 0.10 * wrinkle * 2 + 0.05 * np.abs(x)
                bent = min(max(bend, 0), 90) / 90
                for o, deep in ((0.0, 1.0), (0.26, 0.6), (-0.27, 0.6), (0.52, 0.3), (-0.55, 0.3)):
                    fold = here * _hill(w - o, 0.055 + 0.03 * bent)
                    high -= 0.5 * fold * deep * inside * (0.04 + 0.07 * bent)
                    dark += 0.5 * fold * deep * inside * 0.9
                    slack = fold * deep * back * (1 - bent) * 0.5
                    high -= slack * 0.045
                    dark += slack * 0.5
                rub += 0.5 * here * back * _hill(s, 0.62) * (0.45 + 0.5 * bent)
            if k == 2:  # the tip has handled everything
                rub += here * smooth(l * 0.4, l + 0.5, y) * (0.35 + 0.3 * inside)
    body = ~on_digit
    # Three rows of raised stitching on the back, from between the knuckles toward the wrist.
    for i in range(3):
        a = (hp.KNUCKLE[i] + hp.KNUCKLE[i + 1]) / 2 + (0, -1.35, 0)
        b = hp.ROOT[i] * 0.42 + hp.ROOT[i + 1] * 0.58 + (0, 2.0, 0)
        ab = (b - a)[:2]
        l = float(np.linalg.norm(ab))
        t = ((p[:, 0] - a[0]) * ab[0] + (p[:, 1] - a[1]) * ab[1]) / l
        o = ((p[:, 0] - a[0]) * ab[1] - (p[:, 1] - a[1]) * ab[0]) / l
        row = smooth(0.35, 0.7, n[:, 2]) * smooth(-0.15, 0.1, t) * smooth(l + 0.15, l - 0.1, t)
        high += row * (0.075 * _hill(o, 0.075) - 0.03 * _hill(np.abs(o) - 0.17, 0.06))
        dark += row * 0.55 * _hill(np.abs(o) - 0.17, 0.07)
        thread += row * _hill(o, 0.06) * _stitches(t)
    # The patch over the fork of the thumb, a second skin, its edge sewn down.
    j = hold.thumb.joints
    web = (j[1] * 1.05 + hp.KNUCKLE[0] * 0.62 + hp.ROOT[0] * 0.38) / 2

    def forked(q):
        return join(sdf.ball(q, web, 0.5 * np.linalg.norm(j[1] - hp.KNUCKLE[0]) + 1.05),
                    sdf.ball(q, (0.2, 4.5, -3.4), 3.7), 0.8)

    fork = forked(p) + 3.0 * (on_digit & (own < 4))
    patch = smooth(0.03, -0.03, fork)
    high += 0.055 * patch
    dark += 0.75 * _hill(fork - 0.05, 0.05) + 0.25 * _hill(fork + 0.22, 0.10)
    high -= 0.025 * _hill(fork + 0.22, 0.06)
    # Its stitches run along the edge: measured on the axis the edge follows most there.
    way = np.cross(n, sdf.slope(forked, p, 0.1))
    k = np.abs(way).argmax(1)
    at = np.arange(len(p))
    run = p[at, k] / np.maximum(np.abs(way[at, k]), 0.5)
    thread += _hill(fork + 0.22, 0.06) * _stitches(run)
    # Slack leather: long soft folds where the hand meets the thumb and the wrist, across the pull.
    wrist = _hill(p[:, 1] - 2.6, 1.1)
    ripple = sdf.cloud(p, (2.6, 0.42, 1.8), 21, 2)
    ridge = 1 - np.abs(ripple - 0.5) * 5
    high += body * wrist * 0.075 * np.clip(ridge, -0.6, 1)
    dark += body * wrist * 0.55 * smooth(0.1, -0.8, ridge)
    loose = sdf.cloud(p, (0.7, 1.7, 0.9), 33, 3)
    high += body * (1 - wrist) * 0.055 * (loose - 0.5) * 2
    # The knuckles are rubbed pale, and the heel of the hand.
    for i in range(4):
        rub += body * 0.85 * _hill(length(p - (hp.KNUCKLE[i] + (0, 0, 0.98)).astype(F)), 1.20) + \
            on_digit * 0.35 * _hill(length(p - (hp.KNUCKLE[i] + (0, 0, 0.98)).astype(F)), 1.20)
    # The guard, its edge sewn down, worn pale on its corners.
    rim = _guarded(p)
    guard = (rim < 0.05) & (n[:, 2] > -0.2)
    high[guard] *= 0.25
    thread = np.where(guard, _hill(rim + 0.24, 0.05) * _stitches(p[:, 0]), thread)
    dark = np.where(guard, 0.45 * _hill(rim + 0.24, 0.10), dark + 0.5 * _hill(rim - 0.08, 0.08) * (n[:, 2] > 0))
    rub = np.where(guard, 0.75 * _hill(rim, 0.13), rub)
    # The hide's own grain: pebbles and pores.
    grain = sdf.noise(p, 0.13, 5)
    high += 0.012 * (grain - 0.5)
    # The strap and its buckle.
    strap = np.abs(p[:, 1] - STRAP) < 0.63
    edge = np.abs(np.abs(p[:, 1] - STRAP) - 0.44)
    high[strap] *= 0.3
    thread = np.where(strap, _hill(edge, 0.05) * _stitches(np.arctan2(p[:, 0], p[:, 2]) * 2.4), thread)
    dark = np.where(strap, 0.45 * _hill(edge, 0.10) + 0.5 * _hill(np.abs(p[:, 1] - STRAP) - 0.62, 0.06), dark)
    metal = (np.minimum(_buckle(p), _studs(p, hold.studs)) < 0.045).astype(F)

    blot = sdf.cloud(p, 1.6, 41, 4)
    fleck = sdf.cloud(p, 0.22, 43, 3)
    base = HIDE * (0.70 + 0.60 * blot)[:, None]
    base = np.where(((patch > 0.5) | strap | guard)[:, None], PATCH * (0.70 + 0.60 * blot)[:, None], base)
    rub = np.clip(rub, 0, 1) * smooth(0.30, 0.62, 0.55 * blot + 0.45 * fleck + 0.22 * np.clip(rub, 0, 1))
    rub = np.where(strap, 0.25 * smooth(0.55, 0.7, fleck), rub * (1 - 0.35 * patch))
    rgb = base + (RUBBED - base) * (0.70 * rub)[:, None]
    dark = np.clip(dark, 0, 1)
    rgb = rgb + (GREASE - rgb) * (0.80 * dark)[:, None]
    thread = np.clip(thread, 0, 1)
    rgb = rgb + (THREAD * (0.7 + 0.6 * fleck)[:, None] - rgb) * (0.78 * thread)[:, None]
    high += 0.03 * thread
    rough = np.clip(0.56 - 0.10 * rub + 0.25 * dark + 0.30 * (blot - 0.5) + 0.2 * thread, 0.3, 0.95)
    iron = IRON * (0.6 + 0.8 * fleck)[:, None]
    rgb = np.where(metal[:, None] > 0, iron, rgb)
    rough = np.where(metal > 0, 0.38 + 0.3 * (1 - fleck), rough)
    high = np.where(metal > 0, 0, high)
    return high.astype(F), rgb.astype(F), rough.astype(F), metal


def bounds(hold):
    pts = np.concatenate([c.joints for c in hold.fingers] +
                         [hold.thumb.joints, np.array([(-3.4, -1.6, -3.0), (3.4, 0, 3.0)])])
    return pts.min(0) - 2.1, pts.max(0) + 2.1


