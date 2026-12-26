# The warden's arms: the very pair the held weapons are held by (../../models/view/arm_sculpt.py and
# hand_sculpt.py), so who sees him sees the arms he sees himself. The sackcloth sleeve, the laced
# bracer with its iron splints and the glove with its studded knuckles are the same sculpts and the
# same leather; only the pose is his own: a right fist round a grip, a left hand under a fore-end.
#
# The sculpts' frame is a right arm's: +Y down the arm, +Z its back, the thumb at -X. The figure is
# built on its left side and mirrored, so here a left arm is that right one mirrored once.
#
# ge:summary The warden's sleeves, bracers and gloved fists: the held weapons' own arm sculpts
# ge:keywords player-figure warden arms bracer glove fist sleeve knuckles shared sculpt sdf
# ge:skill assets held-weapons

import functools

import numpy as np

import arm_sculpt
import hand_pose as hp
import hand_sculpt as hs
from sdf import Clay, F, Frame, both, v

HAND = 1.34  # a figure is seen from across a hall, so his hands are larger than life
STOUT = 1.36  # and his forearms stouter
HILT = 1.9  # the grip his right fist is closed on, cm from its middle
FORE = 2.35  # half the width of the fore-end that lies in his left
PALM = 1.42  # how deep the palm's skin lies under the back of the hand
# What he holds runs aslant across the palm, from the heel of the hand to the root of the forefinger,
# as in any strong hold: square to it, the wrist would have to bend. Degrees, by his side.
SLANT = {"r": 0.0, "l": 30.0}
# Where it lies in the hand's own frame (down the arm, out of its back, the thumb's way): the grip's
# middle in the right, the underside of the fore-end in the left.
GRIP = {"r": (7.0 * HAND, -(PALM + HILT) * HAND, -0.70 * HAND), "l": (7.0 * HAND, -PALM * HAND, -0.70 * HAND)}
THUMB = {"r": (26, 46, 70, 26, 34), "l": (40, 30, 60, 12, 14)}  # where the thumb is first looked for


def into(frame, p, side):
    """Points on the figure in the sculpts' frame; `side` 1 his left."""
    f = frame.into(p * v(1, side, 1))
    return np.stack((-f[:, 2], f[:, 0], f[:, 1]), 1)


def way(frame, n, side):
    f = (n * v(1, side, 1)) @ frame.r.T
    return np.stack((-f[:, 2], f[:, 0], f[:, 1]), 1)


@functools.lru_cache(None)
def fist(side):
    """The hand closed on what it holds: the right round an upright grip, the left under a fore-end,
    the fingers up its far side and the thumb up the near one."""
    at = np.eye(4)[:3]
    g = np.array(GRIP[side]) / HAND
    mid = np.array((-g[2], g[0], g[1]))
    t = np.radians(SLANT[side])

    def gap(p):
        q = p - mid
        across = q[:, 0] * np.sin(t) + q[:, 1] * np.cos(t)
        if side == "r":
            return np.hypot(across, q[:, 2]) - HILT
        e = np.stack((np.abs(across) - FORE, np.maximum(q[:, 2], -9.0 - q[:, 2])), 1) + 1.0
        return np.linalg.norm(np.maximum(e, 0), axis=1) + np.minimum(e.max(1), 0) - 1.0

    fingers = [hp.close(i, at, gap, 0.0) for i in range(4)]
    thumb, _ = hp.place_thumb(at, gap, fingers, THUMB[side])
    hold = hp.Hold(at, fingers, thumb)
    return hold, hs.shape(hold), functools.partial(hs.dress, hold)


class Arms:
    """The arms on the figure's own joints. Each piece's function gives the distance and whether the
    point is iron; `leather` and `cloth` its colour, as the held arms are painted."""

    def __init__(self, shoulder, elbow, wrist, back):
        self.fore = arm_sculpt.Fore(float(np.linalg.norm(wrist - elbow)))
        self.at_fore = Frame(elbow, x=wrist - elbow, y=back)
        self.at_hand = Frame(wrist, x=wrist - elbow, y=back)
        self.at_upper = Frame(shoulder, x=elbow - shoulder, y=back)

    def bracer(self, p, side):
        q = self._stout(into(self.at_fore, p, side))
        if not Clay.fine:
            return self._form(q), np.zeros(len(p), dtype=bool)
        d = self.fore.pieces(q)[0]
        return d.min(0), np.isin(d.argmin(0), (2, 4))

    @staticmethod
    def _stout(q):
        return (q * v(1 / STOUT, 1, 1 / STOUT)).astype(F)

    def _form(self, q):
        """The bracer and the sleeve stuffed into it, for the mesh: no folds and no straps, which
        would eat the few triangles it has."""
        h, y = self.fore.inner(q, 0), q[:, 1]
        lo, hi = self.fore.lo, self.fore.hi
        sleeve = both(h - 0.45, np.maximum(-3.4 - y, y - lo - 1.0), 3.0)
        return np.minimum(sleeve, both(h - arm_sculpt.THICK - 0.15, np.abs(y - (lo + hi) / 2) - (hi - lo) / 2 - 0.1, 0.7))

    def glove(self, p, side):
        q = into(self.at_hand, p, side).astype(F) / HAND
        hold, shape, _ = fist("l" if side > 0 else "r")
        return shape(q) * HAND, np.minimum(hs._buckle(q), hs._studs(q, hold.studs)) < 0.05

    def folds(self, p, side):
        return arm_sculpt._folds(into(self.at_upper, p, side).astype(F), 11)

    def paint(self, piece, p, n, side):
        """The linear colour of points of `piece` ("arm", "fist", "sleeve"): the mean over a texel's
        width, for the held arms' stitches are finer than the figure's picture."""
        frame = {"arm": self.at_fore, "fist": self.at_hand, "sleeve": self.at_upper}[piece]
        q, m = into(frame, p, side).astype(F), way(frame, n, side).astype(F)
        if piece == "fist":
            q = q / HAND
        elif piece == "arm":
            q = self._stout(q)
        a = np.cross(m, np.where(np.abs(m[:, 1:2]) < 0.8, v(0, 1, 0), v(1, 0, 0)))
        a /= np.maximum(np.linalg.norm(a, axis=1, keepdims=True), 1e-6)
        b = np.cross(m, a)
        out = 0
        for x, y in ((-0.1, -0.1), (0.1, -0.1), (-0.1, 0.1), (0.1, 0.1)):
            r = (q + a * x + b * y).astype(F)
            if piece == "arm":
                out = out + self.fore.dress(r, m)[1]
            elif piece == "fist":
                out = out + fist("l" if side > 0 else "r")[2](r, m)[1]
            else:
                s = np.arctan2(r[:, 0], r[:, 2]) * arm_sculpt.ROUND
                out = out + arm_sculpt._sleeve(r, r[:, 1], s, None)[1]
        return out / 4
