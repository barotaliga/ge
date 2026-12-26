# The warden's animations: every frame a player figure must have (../SPEC.md), as postures. A
# family is a few keys (what changes from its base posture, at a frame) with a smooth curve drawn
# through them, or a function of the frame for the walks and stands that go round; rig.py's solver
# makes each a matrix a bone. Written from what the game needs of each family (its name, its length,
# when the shot leaves, what the last frame is held for) and nothing else.
#
# ge:summary The warden figure's animations: stands, runs, shots, axe swings, pains and deaths
# ge:keywords player-figure warden animation frames run stand pain death shot axe-swing keyframes
# ge:skill assets

import numpy as np

# A posture: lengths in cm in the figure's frame (x ahead, y left, z up), turns as (yaw left, pitch
# up, roll right side down) in degrees.
GUN = {
    "pel": (-2, 0, -7), "pelr": (-16, -2, 0),       # the hips moved from rest, and turned
    "spr": (4, -9, 0),                               # the back's bend over the hips
    "head": (4, -2, 0), "look": (1,),
    "fl": (18, 16, 10, 2, 0, 0), "fr": (-19, -20, 10, -40, 0, 0),  # the ankles and the feet's turns
    "kl": (1, 0.22, 0), "kr": (0.85, -0.6, 0),
    "gun": (17, -15.5, -4), "gunr": (3, 0, 0), "gunin": (0, 1, 0),
    "axe": (-21, -9, -16), "axer": (-90, 34, 0), "axein": (1, 0, 0),  # slung across the back
    "gr_gun": (-0.6, 0, -3.4, 0, 14, 0), "gl_gun": (25, 0, -2.7, -90, -10, -90),
    "gr_axe": (0, 0, 0, 0, 0, 0), "gl_axe": (0, 1.7, -16, 0, 0, 0),
    "hr_gun": (1,), "hl_gun": (1,), "hr_axe": (0,), "hl_axe": (0,),
    "hr": (20, -26, -30), "hrr": (0, -30, 0), "hr_free": (0,),
    "hl": (24, 24, -22), "hlr": (0, 10, 0), "hl_free": (0,),
    "er": (-0.5, -0.75, -0.55), "el": (-0.3, 0.8, -0.6),
    "flap": (0, 0), "limp": (0,),  # limp 1: hands and feet hang as their limbs do
    "clutch": (0,),  # 1: the weapon goes where the right hand does, not the hand where it is
}
AXE = dict(
    GUN,
    pel=(-3, 0, -8), pelr=(24, -3, 0), spr=(-6, -10, 0), head=(-2, -2, 0),
    fl=(-17, 17, 10, 40, 0, 0), fr=(18, -14, 10, -6, 0, 0), kl=(0.85, 0.6, 0), kr=(1, -0.2, 0),
    gun=(-23, -2, -2), gunr=(90, 48, 90), gunin=(1, 0, 0),
    axe=(25, -30, -14), axer=(16, 6, 10), axein=(0, 1, 0),
    hr_gun=(0,), hl_gun=(0,), hr_axe=(1,), hl_axe=(0,),
    hl=(25, 22, -9), hlr=(-40, 40, 20), el=(-0.2, 0.8, -0.6), er=(-0.2, -0.5, -1),
)


def with_(base, **k):
    return dict(base, **k)


def plus(base, **k):
    """A posture with numbers added to it."""
    return dict(base, **{n: tuple(np.asarray(base[n], dtype=float) + np.asarray(v, dtype=float)) for n, v in k.items()})


def curve(keys, frames, hold=True):
    """Postures at frames 0.. from `keys` {frame: posture}: a cubic through each number that does not
    overshoot its keys."""
    at = sorted(keys)
    out = []
    names = keys[at[0]].keys()
    t = np.array(at, dtype=float)
    vals = {n: np.array([np.asarray(keys[k][n], dtype=float) for k in at]) for n in names}
    slopes = {}
    for n, y in vals.items():
        m = np.zeros_like(y)
        if len(at) > 1:
            d = (y[1:] - y[:-1]) / (t[1:] - t[:-1])[:, None]
            m[0], m[-1] = d[0], d[-1] * (0 if hold else 1)
            for i in range(1, len(at) - 1):
                a, b = d[i - 1], d[i]
                m[i] = np.where(a * b > 0, 2 * a * b / np.where(a + b == 0, 1, a + b), 0)
        slopes[n] = m
    for f in range(frames):
        i = int(np.clip(np.searchsorted(t, f, side="right") - 1, 0, max(len(at) - 2, 0)))
        if len(at) == 1 or f >= t[-1]:
            out.append({n: y[-1].copy() for n, y in vals.items()})
            continue
        h = t[i + 1] - t[i]
        u = np.clip((f - t[i]) / h, 0, 1)
        p = {}
        for n, y in vals.items():
            m = slopes[n]
            p[n] = ((2 * u**3 - 3 * u**2 + 1) * y[i] + (u**3 - 2 * u**2 + u) * h * m[i]
                    + (-2 * u**3 + 3 * u**2) * y[i + 1] + (u**3 - u**2) * h * m[i + 1])
        out.append(p)
    return out


# ---- standing ----


def stand(base, n, axe=False):
    out = []
    for i in range(n):
        a = 2 * np.pi * i / n
        s, c = np.sin(a), np.cos(a)
        q = plus(base, pel=(0.3 * c, 0.5 * s, -0.7 + 0.7 * c), spr=(0.8 * s, 0.9 * c, 0), head=(1.5 * s, -0.6 * c, 0))
        if axe:
            b = 2 * a
            q = plus(q, pel=(0, 1.4 * s, 0), axe=(1.0 * c, 0.8 * s, 1.4 * np.sin(b)), axer=(3 * s, 4 * c, 3 * s),
                     hl=(1.2 * s, 0, 1.4 * c), spr=(2.2 * s, 0, 1.0 * s), head=(-3 * s, 0, 0))
        else:
            q = plus(q, gun=(0, 0, 0.5 * c), gunr=(0.5 * s, 0.6 * c, 0))
        out.append(q)
    return out


# ---- running: six frames round, a stride of each leg ----


def stride(u):
    """One foot over a cycle, u 0..1 from its landing: ahead of the hip, the ankle's height, the
    foot's pitch."""
    keys = np.array([
        # u, ahead, height, pitch
        (0.00, 40, 13, 16), (0.12, 26, 10, 0), (0.28, -8, 10, -4), (0.42, -42, 17, -42), (0.55, -48, 36, -72),
        (0.70, -14, 47, -46), (0.85, 32, 36, -4), (1.00, 40, 13, 16)])
    return [np.interp(u, keys[:, 0], keys[:, k]) for k in (1, 2, 3)]


def run(base, axe=False):
    out = []
    for i in range(6):
        u = i / 6 + 0.06
        a = 2 * np.pi * u
        lx, lz, lp = stride(u % 1)
        rx, rz, rp = stride((u + 0.5) % 1)
        # Two landings a round: the hips sink into each and float between them.
        bob = -5.5 * np.cos(2 * (a - 0.75))
        twist = np.cos(a - 0.2)  # 1: the left leg reaches ahead, so the hips turn right
        q = with_(base, pel=(3, 1.6 * np.sin(a), -9 + bob), pelr=(-13 * twist + (4 if axe else -6), -9, 3.0 * np.sin(a)),
                  fl=(lx, 7.5, lz, 2, lp, 0), fr=(rx, -7.5, rz, -4, rp, 0), kl=(1, 0.12, 0.1), kr=(1, -0.12, 0.1),
                  head=(0, -1 - 0.10 * bob, 0), flap=(8 + 6 * np.sin(2 * a), 26 + 9 * np.sin(2 * a + 1)))
        if axe:
            q = plus(with_(q, spr=(22 * twist, -12, -3 * np.sin(a))),
                     axe=(5 - 9 * twist, -3, 4 + 0.3 * bob - 3 * twist), axer=(6 * twist, 10 - 12 * twist, 6),
                     hl=(-13 * twist * -1 - 6, 0, 6 * twist), hlr=(0, 14 * twist, 0))
        else:
            q = plus(with_(q, spr=(14 * twist + 2, -11, -3 * np.sin(a))),
                     gun=(-2, 2.0 * np.sin(a), -5 + 0.45 * bob), gunr=(9 + 5 * twist, -7 + 0.5 * bob, -7 + 5 * np.sin(a)))
        out.append(q)
    return out


# ---- shots: the round leaves on the first frame ----


def shot(kick, rise, n, twist=0.0):
    aim = plus(GUN, gun=(2, 0.5, 4), spr=(0, -2, 0))
    hit = plus(aim, gun=(-9 * kick, 0, 3.0 * kick), gunr=(2 * twist, rise, 3 * twist), spr=(-7 * kick, 10 * kick, 0),
               pel=(-4 * kick, 0, -1.5 * kick), head=(0, 4 * kick, 0))
    back = plus(aim, gun=(-12 * kick, -0.5, 1.5 * kick), gunr=(0, 1.25 * rise, 0), spr=(-9 * kick, 13 * kick, 0),
                pel=(-6 * kick, 0, -3 * kick), head=(0, 3 * kick, 0))
    settle = plus(aim, gun=(-3 * kick, 0, -1), gunr=(0, -1.5, 0), spr=(-2, 1, 0), pel=(-2 * kick, 0, -1.5 * kick))
    return curve({0: hit, 1: back, 3: settle, n - 1: plus(GUN, gun=(0.5, 0, 1))}, n)


def shaking(n, back, rise, side):
    out = []
    for i in range(n):
        s = 1 if i % 2 == 0 else -1
        out.append(plus(GUN, gun=(-3 + back * s, 0.6 * side * s, 3 + 0.6 * s), gunr=(1.4 * side * s, rise + 1.2 * s, 2.5 * side * s),
                        spr=(-2 - 1.5 * s, 3 + 1.8 * s, 0), pel=(-2 - 0.8 * s, 0, -2.5), head=(0.8 * s, 1.0 * s, 0)))
    return out


# ---- the axe: the blow lands on the third frame ----


def swing(up, high, blow, after):
    return curve({0: up, 1: high, 2: blow, 3: after, 5: AXE}, 6)


def swings():
    a = AXE
    overhead = swing(
        plus(a, axe=(-14, 6, 34), axer=(0, 32, 0), spr=(-16, 8, 0), pel=(-2, 0, 2), hl=(4, 0, 12)),
        plus(a, axe=(-20, 10, 46), axer=(-4, 48, 0), spr=(-22, 14, 0), pel=(-3, 0, 3), hl=(8, 0, 16)),
        plus(a, axe=(16, 20, -13), axer=(10, -84, 0), spr=(20, -22, 0), pel=(9, 0, -9), hl=(-22, 4, -16)),
        plus(a, axe=(4, 26, -26), axer=(16, -118, 0), spr=(26, -30, 0), pel=(9, 0, -12), hl=(-30, 6, -18)))
    across = swing(
        plus(a, axe=(-20, -10, 14), axer=(-70, 10, 50), spr=(-34, 2, 0), pel=(-3, 0, 0), hl=(6, -8, 6)),
        plus(a, axe=(-26, -12, 16), axer=(-96, 4, 62), spr=(-46, 2, 0), pel=(-4, 0, -1), hl=(8, -12, 8)),
        plus(a, axe=(10, 22, 6), axer=(24, -52, 66), spr=(16, -8, 0), pel=(6, 0, -5), hl=(-24, 6, -8)),
        plus(a, axe=(-8, 46, 0), axer=(86, -56, 70), spr=(42, -10, 0), pel=(5, 0, -6), hl=(-34, 8, -12)))
    backhand = swing(
        plus(a, axe=(-10, 38, 14), axer=(100, 14, -60), spr=(36, 0, 0), pel=(-2, 0, 0), hl=(-16, 4, -12)),
        plus(a, axe=(-14, 44, 18), axer=(120, 10, -70), spr=(46, 2, 0), pel=(-3, 0, 0), hl=(-20, 6, -14)),
        plus(a, axe=(12, 8, 8), axer=(-6, -46, -66), spr=(-6, -8, 0), pel=(6, 0, -5), hl=(-6, 6, 4)),
        plus(a, axe=(-10, -18, 6), axer=(-70, -40, -70), spr=(-34, -4, 0), pel=(4, 0, -5), hl=(4, 2, 12)))
    both = {"hl_axe": (1,)}
    heave = swing(
        plus(with_(a, **both), axe=(-22, 20, 36), axer=(-6, 60, 0), spr=(-10, 12, 0), pel=(-3, 0, 3)),
        plus(with_(a, **both), axe=(-28, 24, 44), axer=(-10, 86, 0), spr=(-12, 20, 0), pel=(-5, 0, 4), head=(0, 4, 0)),
        plus(with_(a, **both), axe=(14, 24, -11), axer=(-6, -80, 0), spr=(14, -30, 0), pel=(12, 0, -14)),
        plus(with_(a, **both), axe=(2, 24, -24), axer=(-6, -112, 0), spr=(16, -40, 0), pel=(12, 0, -20)))
    return {"axatt": overhead, "axattb": across, "axattc": backhand, "axattd": heave}


# ---- pain ----


def pains():
    g = GUN
    pain = curve({
        0: plus(g, spr=(16, 14, 8), head=(24, 10, 10), pel=(-5, 2, -3), gun=(-6, 4, -8), gunr=(14, -16, -10), look=(-0.6,)),
        1: plus(g, spr=(24, 18, 12), head=(30, 14, 14), pel=(-9, 3, -6), gun=(-9, 6, -12), gunr=(20, -24, -14), look=(-0.7,)),
        3: plus(g, spr=(10, -8, 6), head=(8, -8, 4), pel=(-7, 1, -9), gun=(-4, 3, -8), gunr=(8, -14, -6), look=(-0.4,)),
        5: plus(g, spr=(2, -2, 0), pel=(-2, 0, -2), gun=(0, 0, -1), gunr=(1, -2, 0))}, 6)
    a = AXE
    axpain = curve({
        0: plus(a, spr=(-18, 12, -8), head=(-24, 10, -8), pel=(-5, -2, -3), axe=(-8, -4, -10), axer=(-14, 10, 10), hl=(-6, 4, 12), look=(-0.6,)),
        1: plus(a, spr=(-28, 17, -12), head=(-32, 14, -12), pel=(-9, -3, -6), axe=(-12, -6, -16), axer=(-24, 16, 16), hl=(-10, 8, 18), look=(-0.7,)),
        3: plus(a, spr=(-10, -8, -5), head=(-8, -8, 0), pel=(-7, -1, -9), axe=(-4, -2, -8), axer=(-8, 6, 6), hl=(-6, 2, 4), look=(-0.4,)),
        5: plus(a, spr=(-2, -2, 0), pel=(-2, 0, -2), axe=(0, 0, -1))}, 6)
    return {"pain": pain, "axpain": axpain}


# ---- deaths: the last frame is held, so each ends lying still inside the box's footprint ----

LET_GO = {"hr_gun": (0,), "hl_gun": (0,), "hr_axe": (0,), "hl_axe": (0,), "look": (0,)}
DOWN = dict(LET_GO, hr_free=(1,), hl_free=(1,), limp=(1,), flap=(0, 0))


def falls():
    out = {}
    g, a = GUN, AXE
    # A: struck in the chest, thrown on the back, the arms flung wide.
    lie = with_(g, pel=(-10, 0, -80), pelr=(-6, 86, 4), spr=(0, 4, 3), head=(26, 8, 0), **DOWN,
                fl=(56, 27, 11, 0, 0, 0), fr=(70, -16, 11, 0, 0, 0), kl=(0.2, 0.7, 0.8), kr=(0.1, -0.6, 0.5),
                gun=(30, -46, 7), gunr=(-38, 4, 84), gunin=(0, 0, 1), axe=(-36, 52, 4), axer=(60, 0, 90), axein=(0, 0, 1),
                hr=(-62, -54, 7), hrr=(-128, -4, 100), hl=(-44, 58, 7), hlr=(70, -4, 80), er=(0, -0.6, -0.8), el=(0, 0.6, -0.8))
    out["deatha"] = curve({
        0: plus(g, spr=(10, 20, 6), head=(6, 24, 6), look=(-0.7,), pel=(-6, 0, -2), gun=(-2, -2, 2), gunr=(-4, 12, 0), flap=(16, 0)),
        2: plus(with_(g, **LET_GO), spr=(16, 30, 6), head=(0, 26, 0), pel=(-18, 0, -9), pelr=(4, 22, 0),
                fl=(10, 0, 9, 0, 30, 0), hr=(-16, -26, 28), hl=(-10, 30, 26), hlr=(40, 40, 0), hrr=(-50, 40, 0), flap=(26, 0),
                gun=(6, -20, 6), gunr=(-30, 34, 30)),
        5: with_(lie, pel=(-14, 0, -52), pelr=(-4, 58, 2), spr=(4, 16, 4), head=(8, -14, 0), fl=(44, 22, 28, 20, 50, 0), fr=(40, -14, 11, -20, 40, 0),
                 hr=(-28, -58, 74), hl=(-18, 60, 70), gun=(28, -46, 46), gunr=(-40, 10, 60), limp=(0.4,),
                 axe=(-42, 24, 24), axer=(10, -20, 40)),
        7: with_(lie, pel=(-10, 0, -82), pelr=(-6, 82, 4), spr=(0, 14, 3), head=(14, -20, 0), fl=(58, 24, 28, 30, 74, 0),
                 hr=(-60, -52, 26), hl=(-42, 58, 24)),
        8: with_(lie, pel=(-10, 0, -78), head=(20, 12, 0)),
        10: lie}, 11)
    # B: bent over the wound and down on the face.
    lie = with_(g, pel=(6, 0, -83), pelr=(8, -88, -4), spr=(6, 4, 2), head=(38, 34, 0), **DOWN,
                fl=(-58, 17, 11, 0, 0, 0), fr=(-72, -13, 11, 0, 0, 0), kl=(0.2, 0.8, -0.7), kr=(0, -0.3, -1),
                gun=(28, -46, 7), gunr=(24, 2, -86), gunin=(0, 0, 1), hr=(74, -44, 7), hrr=(24, 0, -96),
                hl=(38, 44, 7), hlr=(38, -4, 90), er=(-0.4, -0.8, 0.4), el=(-0.6, 0.8, 0.3))
    out["deathb"] = curve({
        0: plus(g, spr=(-10, -22, -4), head=(0, -20, 0), look=(-0.5,), pel=(-8, 0, -8), gun=(-8, 4, -10), gunr=(16, -20, -10)),
        2: plus(with_(g, **LET_GO), spr=(-8, -44, -4), pel=(-6, 0, -26), pelr=(8, -16, 0), hl=(-14, -14, -6), hr=(-14, 16, -4),
                gun=(8, -2, -30), gunr=(24, -34, -40)),
        4: with_(lie, pel=(4, 0, -54), pelr=(8, -46, -2), spr=(0, -20, 0), head=(6, 24, 0), fl=(-26, 16, 14, 14, -40, 0), fr=(-38, -14, 13, -20, -50, 0),
                 kl=(1, 0.3, -0.4), kr=(1, -0.3, -0.4), hr=(58, -36, 34), hl=(46, 34, 28), hrr=(0, 20, -40), hlr=(0, 20, 40), gun=(32, -42, 24), gunr=(28, -20, -70)),
        6: with_(lie, pelr=(8, -84, -4), spr=(4, 12, 2), head=(24, 28, 0), fl=(-58, 17, 26, 26, -96, 0), fr=(-72, -13, 20, -14, -92, 0)),
        8: lie}, 9)
    # C: the long one: to the knees, swaying, then over on the left side.
    kneel = with_(g, pel=(-6, 0, -43), pelr=(-6, 4, 0), spr=(2, -14, 4), head=(8, -26, 6), **LET_GO,
                  fl=(-44, 14, 12, 8, -78, 0), fr=(-44, -15, 12, -10, -78, 0), kl=(1, 0.25, -0.3), kr=(1, -0.25, -0.3),
                  gun=(30, -34, 7), gunr=(-30, 2, -84), gunin=(0, 0, 1), hr=(18, -28, -34), hrr=(-10, -50, 0), limp=(0.3,),
                  hl=(18, 3, -10), hlr=(-70, 10, 0), flap=(30, 0))
    lie = with_(kneel, pel=(-14, -12, -80), pelr=(10, -8, -80), spr=(6, -26, 0), head=(-6, -24, 6), **DOWN,
                fl=(-32, -58, 9, 0, 0, 0), fr=(-44, -48, 21, 0, 0, 0), kl=(1, 0, 0.05), kr=(1, 0, 0.25),
                hr=(38, 26, 9), hrr=(20, 0, -90), hl=(44, 50, 7), hlr=(-10, -14, -60), er=(0.3, -0.7, 0.6), el=(0.8, 0.2, -0.4))
    out["deathc"] = curve({
        0: plus(g, spr=(-8, 12, -4), head=(-10, 14, 0), look=(-0.6,), pel=(-6, 0, -4), gun=(-5, 2, -6), gunr=(8, -8, -10)),
        2: plus(with_(g, **LET_GO), spr=(-4, -18, 2), pel=(-4, 0, -18), hl=(-10, -20, 6), hr=(-4, 4, -8), gun=(4, -4, -28), gunr=(-16, -20, -40)),
        5: kneel,
        7: plus(kneel, spr=(4, 6, 4), pelr=(0, 2, 2), head=(0, 12, 0), pel=(-2, 0, 1)),
        9: plus(kneel, spr=(-4, -12, -12), pelr=(4, -6, -12), pel=(0, 2, -2), head=(0, -8, -8)),
        11: with_(lie, pel=(-10, -4, -62), pelr=(8, -8, -50), fl=(-44, -14, 12, 4, -70, -30), fr=(-44, -24, 14, 0, -70, -40),
                  hr=(38, 4, 34), hl=(34, 44, 30), spr=(2, -22, -8), limp=(0.6,)),
        13: with_(lie, head=(-6, -14, -8), spr=(6, -20, 5)),
        14: lie}, 15)
    # D: hit low. The left knee goes, he props himself on the upright gun with both hands and bows over
    # it; it slides from under him and he goes down along it, the right leg still folded.
    prop = with_(g, pel=(-8, 2, -42), pelr=(-14, -8, 4), spr=(-6, -20, 0), head=(-4, -34, 4), look=(0,),
                 fl=(-46, 16, 12, 14, -78, 0), fr=(20, -20, 10, -22, 0, 0), kl=(1, 0.3, -0.3), kr=(1, -0.45, 0.1),
                 gun=(33, -9, 37), gunr=(0, 76, 0), gunin=(0, 0, 1), flap=(24, 0),
                 # The hands go round it: one at the neck of the stock, one high under the barrels.
                 gr_gun=(-2, 0, 1, 20, -88, 0), gl_gun=(31, 0, -2.7, -90, -10, -90))
    lie = with_(g, pel=(-4, 4, -82), pelr=(-34, -84, 10), spr=(-10, 2, -6), head=(-34, 24, 0), **dict(DOWN, flap=(0, -60)),
                fl=(-66, 40, 10, 0, 0, 0), fr=(-34, -40, 10, 0, 0, 0), kl=(0.1, 0.6, -0.8), kr=(0.3, -1, 0.1),
                gun=(44, 6, 7), gunr=(-16, 0, 86), gunin=(0, 0, 1), hr=(70, -26, 7), hrr=(-20, 0, -90),
                hl=(18, 34, 6), hlr=(-60, 0, 90), er=(-0.4, -0.8, 0.4), el=(-0.6, 0.8, 0.3))
    out["deathd"] = curve({
        0: plus(g, pel=(-4, 3, -12), pelr=(-4, -8, -8), spr=(-8, -14, -8), head=(-6, -16, -4), look=(-0.5,), gun=(-3, 3, -8), gunr=(2, 6, 0),
                fl=(-14, 0, 4, 0, -24, 0)),
        2: plus(prop, pel=(-3, 0, 5), spr=(8, 16, 4), head=(10, 26, 6), gun=(-1, 0, 3), gunr=(0, -10, 0)),
        4: plus(prop, spr=(0, -12, 0), head=(0, -8, 0), pel=(2, 0, 0)),
        5: plus(with_(prop, hl_gun=(0,), limp=(0.3,), hl=(26, 30, 24), hl_free=(1,)), pel=(4, 0, -10), pelr=(-6, -22, 2), gun=(8, 2, -12), gunr=(-6, -40, 20)),
        7: with_(lie, pel=(-4, 4, -80), pelr=(-32, -78, 8), spr=(-10, 8, -6), head=(-30, 32, 0), fl=(-64, 40, 20, 20, -90, 0)),
        8: lie}, 9)
    # E: driven a step back, he sinks and reaches behind him for the ground; the arm holds, then folds,
    # and he rolls off it onto his back, the knees still up.
    lie = with_(g, pel=(-4, 2, -80), pelr=(14, 84, -4), spr=(6, 2, 6), head=(-34, 4, 0), **DOWN,
                fl=(34, 30, 11, 0, 0, 0), fr=(46, 6, 12, 0, 0, 0), kl=(0.1, 0.75, 0.8), kr=(0, 0.35, 1),
                gun=(44, -34, 7), gunr=(-70, 2, 84), gunin=(0, 0, 1), axe=(-70, -58, 4), axer=(20, 0, 90), axein=(0, 0, 1),
                hr=(-20, -50, 7), hrr=(-60, 0, 90), hl=(-24, 18, 32), hlr=(-60, 0, 0), er=(0, -0.8, -0.2), el=(-0.2, 0.9, -0.2))
    out["deathe"] = curve({
        0: plus(g, pel=(-10, 3, -7), pelr=(12, 8, -4), spr=(12, 8, 4), head=(6, 6, 0), look=(-0.4,), fl=(-40, 6, 4, 0, -20, 0),
                gun=(4, 0, -4), gunr=(4, 12, 4), er=(-0.5, 0.45, 0.05), flap=(20, 0)),
        2: with_(g, pel=(-26, 5, -42), pelr=(30, 30, -10), spr=(16, 2, -6), head=(-10, -10, 0), **LET_GO,
                 fl=(-2, 24, 11, 24, 6, 0), fr=(16, -16, 10, -28, 6, 0), kl=(0.8, 0.6, 0.5), kr=(1, -0.4, 0.4),
                 hl=(-66, 34, 16), hlr=(150, -30, 60), hl_free=(1,), el=(-0.5, 0.7, 0), hr=(6, -28, -6), hrr=(-20, 10, 0), flap=(30, 0)),
        4: with_(lie, pel=(-10, 3, -76), pelr=(24, 54, -18), spr=(10, -10, -6), head=(-16, -26, 0), fl=(30, 30, 11, 20, 4, 0), fr=(44, -4, 11, -10, 4, 0),
                 hl=(-60, 38, 9), hlr=(150, -10, 60), el=(-0.6, 0.7, -0.2), hr=(4, -46, 34), limp=(0.4,), gun=(34, -38, 24), gunr=(-50, 20, 60),
                 axe=(-58, -30, 26), axer=(-20, 10, 60)),
        6: with_(lie, spr=(4, 8, 6), pelr=(16, 80, -8), head=(-24, -14, 0), hl=(-44, 34, 20)),
        8: lie}, 9)
    # With the axe out: spitted, down backwards over the heels, the axe falling beside.
    lie = with_(a, pel=(-8, 0, -80), pelr=(20, 84, 0), spr=(-6, 4, 0), head=(-30, 6, 0), **DOWN,
                fl=(38, 26, 12, 0, 0, 0), fr=(66, -4, 11, 0, 0, 0), kl=(0.2, 0.3, 1), kr=(0.1, -0.7, 0.4),
                gun=(-60, 56, 7), gunr=(70, 2, 84), gunin=(0, 0, 1), axe=(34, -46, 4), axer=(150, 0, 90), axein=(0, 0, 1),
                hr=(-22, -58, 7), hrr=(-70, 0, 92), hl=(-60, 42, 8), hlr=(120, -4, 90), er=(0, -0.6, -0.8), el=(0, 0.6, -0.8))
    out["axdeth"] = curve({
        0: plus(a, spr=(-14, 20, -6), head=(-8, 20, 0), look=(-0.7,), pel=(-6, 0, -3), axe=(-10, -6, 8), axer=(-20, 24, 0), hl=(-4, 6, 16)),
        2: plus(with_(a, **LET_GO), spr=(-10, 26, -4), pelr=(0, 26, 0), pel=(-16, 0, -20), head=(0, 20, 0), hr=(-10, -20, 30), hl=(-16, 24, 26),
                axe=(4, -18, 0), axer=(20, -30, 30), flap=(26, 0)),
        4: with_(lie, pel=(-12, 0, -58), pelr=(20, 56, 0), spr=(-4, 14, 0), head=(-6, -12, 0), hr=(-10, -60, 62), hl=(-40, 50, 70),
                 fl=(34, 24, 14, 26, 30, 0), axe=(34, -46, 34), axer=(90, -60, 60), gun=(-54, 34, 40), gunr=(80, 20, 80), limp=(0.4,)),
        6: with_(lie, spr=(-6, 12, 0), head=(-20, -18, 0), fr=(62, -8, 26, -40, 76, 0)),
        8: lie}, 9)
    # The right hand clutches its weapon while the body goes down and lets it go near the floor: a
    # body that turns limp a third of the way through (../SPEC.md) falls with it in the hand.
    for name, last in {"axdeth": 3, "deatha": 4, "deathb": 3, "deathc": 5, "deathd": 3, "deathe": 3}.items():
        for i, q in enumerate(out[name]):
            q["holds"] = "axe" if name == "axdeth" else "gun"
            q["clutch"] = (1.0 if i <= last else 0.45 if i == last + 1 else 0.0,)
    return out


def frames():
    """Every frame in the order the game counts them: [(name, posture)]."""
    made = {"axrun": run(AXE, True), "rockrun": run(GUN), "stand": stand(GUN, 5), "axstnd": stand(AXE, 12, True)}
    made.update(pains())
    made.update(falls())
    made.update({"nailatt": shaking(2, 1.6, 2.0, 1), "light": shaking(2, 0.7, 3.5, -1), "rockatt": shot(1.15, 9, 6), "shotatt": shot(0.85, 13, 6, 1.0)})
    made.update(swings())
    order = ("axrun rockrun stand axstnd axpain pain axdeth deatha deathb deathc deathd deathe nailatt light "
             "rockatt shotatt axatt axattb axattc axattd").split()
    return [(f"{n}{i + 1}", q) for n in order for i, q in enumerate(made[n])]
