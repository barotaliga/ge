# The warden's skeleton: the bones, which of them move each point of the sculpt, and the solver that
# turns a posture (where the hips, the feet, the hands and what it carries are) into a matrix a
# bone, arms and legs by two-bone inverse kinematics. The sculpt's frame (body.py), centimetres.
#
# ge:summary The warden figure's skeleton: bones, skin weights a part, postures solved by IK
# ge:keywords player-figure warden rig skeleton bones skin-weights inverse-kinematics posture solver
# ge:skill assets

import numpy as np

import body
from arms import GRIP, SLANT
from sdf import smooth, unit

MIRROR = np.array([1, -1, 1], dtype=np.float64)


def _at(p, side):
    return np.asarray(p, dtype=np.float64) * (MIRROR if side == "r" else 1)


# name: (parent, joint)
BONES = {
    "root": (None, (0, 0, 0)),
    "pelvis": ("root", (0, 0, 98)),
    "spine": ("pelvis", (-1, 0, 108)),
    "chest": ("spine", (-1, 0, 122)),
    "neck": ("chest", (-1.5, 0, 149)),
    "head": ("neck", (-1, 0, 157)),
    "cloth_f": ("pelvis", (14, 0, 100)),
    "cloth_b": ("pelvis", (-14, 0, 100)),
}
for _s in "lr":
    BONES.update({
        "pauld_" + _s: ("chest", _at(body.SHOULDER, _s)),
        "upper_" + _s: ("chest", _at(body.SHOULDER, _s)),
        "fore_" + _s: ("upper_" + _s, _at(body.ELBOW, _s)),
        "hand_" + _s: ("fore_" + _s, _at(body.WRIST, _s)),
        "thigh_" + _s: ("pelvis", _at(body.HIP, _s)),
        "shin_" + _s: ("thigh_" + _s, _at(body.KNEE, _s)),
        "foot_" + _s: ("shin_" + _s, _at(body.ANKLE, _s)),
        "tass_" + _s: ("pelvis", _at((4, 15, 99), _s)),
    })
BONES["gun"] = ("root", (0, 0, 0))
BONES["axe"] = ("root", (0, 0, 0))


def joint(name):
    return np.asarray(BONES[name][1], dtype=np.float64)


# ---- the skin ----


def weights(part, p):
    """The bones that move points `p` (N x 3) of a part: {bone: N weights}, summing to 1."""
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    one = np.ones(len(p))
    side = part.name[-1] if part.name[-2:] in ("_l", "_r") else ""
    q = p * MIRROR if side == "r" else p
    if part.name in ("gun", "axe"):
        return {part.name: one}
    if part.name == "helm":
        return {"head": one}
    if part.name == "pelt":
        up = smooth(149, 157, z)
        return {"chest": 1 - up * 0.5, "neck": up * 0.5}
    if part.name == "cuirass":
        up = smooth(106, 121, z)
        return {"chest": up, "spine": 1 - up}
    if part.name.startswith("pauldron"):
        return {"pauld_" + side: one}
    if part.name in ("arm_left", "arm_right"):
        return {"fore_l" if part.name == "arm_left" else "fore_r": one}
    if part.name.startswith("fist"):
        return {"hand_" + side: one}
    if part.name == "belt":
        return {"pelvis": one}
    if part.name in ("cloth_front", "cloth_back"):
        down = smooth(100, 90, z)
        return {"pelvis": 1 - down, "cloth_f" if part.name == "cloth_front" else "cloth_b": down}
    if part.name.startswith("tasset"):
        return {"tass_" + side: one}
    if part.name.startswith("greave"):
        return {"shin_" + side: one}
    if part.name.startswith("boot"):
        up = smooth(9, 17, z)
        return {"foot_" + side: 1 - up, "shin_" + side: up}
    out = {}
    if part.name == "gambeson":
        a, b = body.SHOULDER, body.ELBOW
        t = np.zeros(len(p))
        arm = np.zeros(len(p))
        bend = np.zeros(len(p))
        for s, sgn in (("l", 1), ("r", -1)):
            q = p * np.array([1, sgn, 1])
            t = (q - a) @ unit(b - a)
            nearer = body.trunk(q) - body.limb(q, a, b, 8.8, 6.6)  # above 0: the sleeve's, not the flank's
            arm = smooth(-6, 7, t) * smooth(-3.0, 3.5, nearer) * (q[:, 1] > 0)
            bend = smooth(24, 32, t) * arm
            out["upper_" + s] = arm - bend
            out["fore_" + s] = bend
        rest = np.clip(1 - sum(out.values()), 0, 1)
        up = smooth(106, 121, z)
        out["chest"], out["spine"] = rest * up, rest * (1 - up)
        return out
    if part.name in ("trousers", "mail"):
        left = smooth(-4, 4, y)
        hip = smooth(97, 82, z) if part.name == "trousers" else smooth(100, 78, z) * 0.62
        knee = smooth(56, 45, z) if part.name == "trousers" else 0 * z
        out["pelvis"] = 1 - hip
        for s, w in (("l", left), ("r", 1 - left)):
            out["thigh_" + s] = w * hip * (1 - knee)
            out["shin_" + s] = w * hip * knee
        return out
    raise ValueError(part.name)


# ---- the solver ----


def turn(yaw=0.0, pitch=0.0, roll=0.0):
    """A rotation in degrees: yaw to the left, pitch the nose up, roll the right side down."""
    a, b, c = np.radians((yaw, -pitch, roll))
    z = np.array([[np.cos(a), -np.sin(a), 0], [np.sin(a), np.cos(a), 0], [0, 0, 1]])
    y = np.array([[np.cos(b), 0, np.sin(b)], [0, 1, 0], [-np.sin(b), 0, np.cos(b)]])
    x = np.array([[1, 0, 0], [0, np.cos(c), -np.sin(c)], [0, np.sin(c), np.cos(c)]])
    return z @ y @ x


def mat(r, t=(0, 0, 0)):
    m = np.eye(4)
    m[:3, :3], m[:3, 3] = r, t
    return m


def about(r, pivot, to=None):
    """A turn round a bind joint that then carries the joint to `to`."""
    pivot = np.asarray(pivot, dtype=np.float64)
    return mat(r, (pivot if to is None else np.asarray(to)) - r @ pivot)


def axes(x, y):
    """Columns: x, y made square to it, and their cross."""
    x = np.asarray(x, dtype=np.float64)
    x = x / np.linalg.norm(x)
    y = np.asarray(y, dtype=np.float64)
    y = y - x * (x @ y)
    y = y / np.linalg.norm(y)
    return np.stack([x, y, np.cross(x, y)], 1)


def blend(rs, ws):
    """Rotations mixed by weight, made square again."""
    m = sum(r * w for r, w in zip(rs, ws))
    u, _, vt = np.linalg.svd(m)
    if np.linalg.det(u @ vt) < 0:
        u[:, 2] = -u[:, 2]
    return u @ vt


def axis_turn(axis, a):
    k = np.array([[0, -axis[2], axis[1]], [axis[2], 0, -axis[0]], [-axis[1], axis[0], 0]])
    return np.eye(3) + np.sin(a) * k + (1 - np.cos(a)) * (k @ k)


def hand_bind(side):
    """The hand's frame at rest: x out of the wrist, z the thumb's side, y left of both."""
    x = body.WRIST - body.ELBOW
    r = axes(x, (0.1, 0.75, 0.65))
    if side == "r":
        r = np.stack([r[:, 0] * MIRROR, -r[:, 1] * MIRROR, r[:, 2] * MIRROR], 1)
    return r


# Where a grip lies in that frame, whose y is out of the back of the left hand and the palm of the right.
GRIP_AT = {"l": np.array(GRIP["l"]), "r": np.array(GRIP["r"]) * (1, -1, 1)}
# The hand from the grip's own frame, whose z runs along what is held: it lies aslant in the palm.
SLANTED = {s: turn(0, a, 0) for s, a in SLANT.items()}


def two_bone(a, goal, l1, l2, pole):
    """The middle joint and the end reached, bent toward `pole`."""
    d = goal - a
    n = np.linalg.norm(d)
    far = (l1 + l2) * 0.995
    near = abs(l1 - l2) + 0.35 * min(l1, l2)
    if n > far or n < near:
        goal = a + d / max(n, 1e-6) * np.clip(n, near, far)
        d = goal - a
        n = np.linalg.norm(d)
    u = d / n
    k = (l1 * l1 - l2 * l2 + n * n) / (2 * n)
    h = np.sqrt(max(l1 * l1 - k * k, 0))
    w = pole - u * (u @ pole)
    if np.linalg.norm(w) < 1e-5:
        w = np.cross(u, (0, 1, 0))
    return a + u * k + w / np.linalg.norm(w) * h, goal


# The way an elbow and a knee point at rest (the left side's), where the sculpt puts their cops.
ELBOW_OUT = np.array([-0.68, 0.55, 0.48])
KNEE_OUT = np.array([1.0, 0.12, 0.0])


# A wrist's easy bend in degrees, how much further it goes down a blow, away from the thumb, and how
# much of what is past that is still bent.
EASY, BLOW, GIVE = 25.0, 22.0, 0.3


def limb_turns(j0, j1, j2, p0, p1, p2, out_way, hinge_fallback):
    """The turns of a limb's two bones from its rest joints to its posed ones, by its hinge."""
    out = []
    n0 = np.cross(out_way, j2 - j0)
    n1 = np.cross(p1 - p0, p2 - p1)
    if np.linalg.norm(n1) < 1.0:
        n1 = hinge_fallback
    for a, b, c, d in ((j0, j1, p0, p1), (j1, j2, p1, p2)):
        out.append(axes(d - c, n1) @ axes(b - a, n0).T)
    return out


def grounded(pel, bone, angle, step):
    """A cloth's swing, taken back towards the body until its hem clears the floor."""
    head = (pel @ np.append(joint(bone), 1))[:3]
    for _ in range(60):
        hem = head + pel[:3, :3] @ turn(0, angle, 0) @ np.array([4.0 * step, 0, -43])
        if hem[2] > 2.0 or angle * step < -8:
            break
        angle -= 3 * step
    return angle


def eased(q, axe, ch):
    """The axe's place with the wrist that swings it bent no further than a wrist goes: past
    that the axe gives way and turns with the hand."""
    sh, eb, wr = (joint(b + "r") for b in ("upper_", "fore_", "hand_"))
    a = (ch @ np.append(sh, 1))[:3]
    pole = ch[:3, :3] @ np.asarray(q["er"], dtype=np.float64)
    r0, p0 = turn(*q["gr_axe"][3:]), np.asarray(q["gr_axe"][:3], dtype=np.float64)
    spot = (axe @ np.append(p0, 1))[:3]
    first, k = axe[:3, :3], float(q["hr_axe"][0]) * (1 - float(q["limp"][0]))
    r = first
    for _ in range(12):
        hand = r @ r0 @ SLANTED["r"]
        mid, end = two_bone(a, spot - hand @ GRIP_AT["r"], np.linalg.norm(eb - sh), np.linalg.norm(wr - eb), pole)
        u = (end - mid) / np.linalg.norm(end - mid)
        x = (first @ r0 @ SLANTED["r"])[:, 0]
        bend = np.arccos(np.clip(x @ u, -1, 1))
        n = np.cross(x, u)
        n = n / max(np.linalg.norm(n), 1e-6)
        down = max(np.cross(n, x) @ (first @ r0 @ SLANTED["r"])[:, 2], 0)
        over = max(bend - np.radians(EASY + BLOW * down), 0) * (1 - GIVE) * k
        r = blend([r, axis_turn(n, over) @ first], [0.4, 0.6])
    return mat(r, spot - r @ p0)


def solve(q):
    """A posture's numbers (moves.py) made a matrix a bone, each taking the figure at rest to where
    the bone is."""
    m = {"root": np.eye(4)}
    pel = about(turn(*q["pelr"]), joint("pelvis"), joint("pelvis") + q["pel"])
    m["pelvis"] = pel
    s = np.asarray(q["spr"], dtype=np.float64)
    m["spine"] = pel @ about(turn(*(s * 0.45)), joint("spine"))
    m["chest"] = ch = m["spine"] @ about(turn(*(s * 0.55)), joint("chest"))
    # The head: `look` of 1 holds it to the world, 0 leaves it on the neck.
    look = float(q["look"][0])
    want = turn(*q["head"])
    r = blend([ch[:3, :3] @ want, want], [1 - look, look])
    nk = blend([ch[:3, :3], r], [0.55, 0.45])
    at = lambda b, j: (b @ np.append(joint(j), 1))[:3]  # noqa: E731
    m["neck"] = about(nk, joint("neck"), at(ch, "neck"))
    m["head"] = about(r, joint("head"), at(m["neck"], "head"))
    # What it carries: held to the chest, to the world but hung from the chest, or lying free.
    mid = at(ch, "chest") + ch[:3, :3] @ np.array([0, 0, 8.0])
    for w in ("gun", "axe"):
        r0, p0 = turn(*q[w + "r"]), np.asarray(q[w], dtype=np.float64)
        k = np.asarray(q[w + "in"], dtype=np.float64)
        k = k / k.sum()
        rs = [ch[:3, :3] @ r0, r0, r0]
        ps = [mid + ch[:3, :3] @ p0, mid + p0, p0]
        m[w] = mat(blend(rs, k), sum(p * a for p, a in zip(ps, k)))
    if float(q["hr_axe"][0]) > 0 and float(q["limp"][0]) < 1:
        m["axe"] = eased(q, m["axe"], ch)
    # The arms.
    for side in "lr":
        sh, eb, wr = (joint(b + side) for b in ("upper_", "fore_", "hand_"))
        a = at(ch, "upper_" + side)
        spots, turns, ks = [], [], []
        for w in ("gun", "axe"):
            k = float(q["h" + side + "_" + w][0])
            if k > 0:
                r0, p0 = turn(*q["g" + side + "_" + w][3:]), np.asarray(q["g" + side + "_" + w][:3])
                hr = m[w][:3, :3] @ r0 @ SLANTED[side]
                spots.append((m[w] @ np.append(p0, 1))[:3] - hr @ GRIP_AT[side])
                turns.append(hr)
                ks.append(k)
        rest = max(0.0, 1 - sum(ks))
        if rest > 0 or not ks:
            free = float(q["h" + side + "_free"][0])  # 1: the hand's place is the world's own
            r0, p0 = turn(*q["h" + side + "r"]), np.asarray(q["h" + side], dtype=np.float64)
            spots.append((1 - free) * (mid + ch[:3, :3] @ p0) + free * p0)
            turns.append(blend([ch[:3, :3] @ r0, r0], [1 - free, free]))
            ks.append(max(rest, 1e-3))
        ks = np.array(ks) / sum(ks)
        goal, hr = sum(p * k for p, k in zip(spots, ks)), blend(turns, ks)
        pole = ch[:3, :3] @ np.asarray(q["e" + side], dtype=np.float64)
        mid_j, end = two_bone(a, goal, np.linalg.norm(eb - sh), np.linalg.norm(wr - eb), pole)
        ru, rf = limb_turns(sh, eb, wr, a, mid_j, end, _at(ELBOW_OUT, side), ch[:3, :3] @ np.array([0, -1.0, 0]))
        limp = float(q["limp"][0])
        rh = blend([hr @ hand_bind(side).T, rf], [1 - limp, limp])
        # The forearm takes half the wrist's twist.
        u = (end - mid_j) / np.linalg.norm(end - mid_j)
        rel = rh @ rf.T
        tw = np.arctan2(np.array([rel[2, 1] - rel[1, 2], rel[0, 2] - rel[2, 0], rel[1, 0] - rel[0, 1]]) @ u,
                        1 + np.trace(rel))
        rf = axis_turn(u, np.clip(tw, -1.3, 1.3)) @ rf
        m["upper_" + side] = about(ru, sh, a)
        m["fore_" + side] = about(rf, eb, mid_j)
        m["hand_" + side] = about(rh, wr, end)
        half = blend([ch[:3, :3], ru], [0.62, 0.38])
        m["pauld_" + side] = about(half, sh, a)
    # A weapon clutched in the right hand of a falling body: laid in the fist as it is held alive.
    clutch = float(q["clutch"][0])
    if clutch > 0:
        w = q["holds"]
        r0, p0 = turn(*q["gr_" + w][3:]), np.asarray(q["gr_" + w][:3], dtype=np.float64)
        hr = m["hand_r"][:3, :3] @ hand_bind("r")
        rw = hr @ (r0 @ SLANTED["r"]).T
        spot = (m["hand_r"] @ np.append(joint("hand_r"), 1))[:3]
        r = blend([m[w][:3, :3], rw], [1 - clutch, clutch])
        m[w] = mat(r, (1 - clutch) * m[w][:3, 3] + clutch * (spot + hr @ GRIP_AT["r"] - rw @ p0))
    # The legs.
    swing = {}
    for side in "lr":
        hp, kn, an = (joint(b + side) for b in ("thigh_", "shin_", "foot_"))
        a = at(pel, "thigh_" + side)
        f = np.asarray(q["f" + side], dtype=np.float64)
        pole = np.asarray(q["k" + side], dtype=np.float64)
        mid_j, end = two_bone(a, f[:3], np.linalg.norm(kn - hp), np.linalg.norm(an - kn), pole)
        rt, rs = limb_turns(hp, kn, an, a, mid_j, end, _at(KNEE_OUT, side), np.cross((0, 0, -1.0), pole) * -1)
        m["thigh_" + side], m["shin_" + side] = about(rt, hp, a), about(rs, kn, mid_j)
        limp = float(q["limp"][0])
        m["foot_" + side] = about(blend([turn(*f[3:]), rs @ turn(0, -28, 0)], [1 - limp, limp]), an, end)
        d = pel[:3, :3].T @ (mid_j - a)
        swing[side] = np.degrees(np.arctan2(d[0], max(-d[2], 1e-3)))
        out = np.degrees(np.arctan2(d[1] * (1 if side == "l" else -1), max(-d[2], 1e-3)))
        sw = pel[:3, :3] @ turn(0, 0.62 * max(swing[side], -8), (1 if side == "l" else -1) * 0.5 * np.clip(out - 4, 0, 60))
        m["tass_" + side] = about(sw, joint("tass_" + side), at(pel, "tass_" + side))
    # The cloths hang down in the world, pushed out by the thighs under them.
    hang = pel[:3, :3].T @ np.array([0, 0, -1.0])
    lean = np.degrees(np.arctan2(hang[0], -hang[2])) if hang[2] < 0.2 else 0.0
    lean = np.clip(lean, -70, 70)
    fl = max(lean, 0.72 * max(swing.values()), -6) + float(q["flap"][0])
    bl = min(lean, 0.72 * min(swing.values()), 6) - float(q["flap"][1])
    fl, bl = (grounded(pel, "cloth_f", fl, 1), grounded(pel, "cloth_b", bl, -1))
    m["cloth_f"] = about(pel[:3, :3] @ turn(0, fl, 0), joint("cloth_f"), at(pel, "cloth_f"))
    m["cloth_b"] = about(pel[:3, :3] @ turn(0, bl, 0), joint("cloth_b"), at(pel, "cloth_b"))
    return m
