# The arm behind the hand, sculpted as signed distances (cm): a forearm in a leather bracer splinted
# with iron over a sackcloth sleeve, and the sleeve of the upper arm.
#
# Each piece stands in its own frame: +Y from the joint nearer the shoulder to the next one, +X the
# little finger's side and +Z the hand's back, a right arm's (the left is its mirror). Everything on
# it is told by three numbers of a point: `s`, the way round the arm (cm on an arm ROUND thick, 0 on
# the back, minus toward the thumb), `y`, the way along it, and `h`, how far it stands out of the
# plain form.
#
# The eye sees the thumb's side and the inside of a forearm that holds a gun up: the buckles and the
# lacing are there. The splints lie along the back, where a blow would land.
#
# ge:summary The held weapons' arm: a laced leather bracer with iron splints, a creased cloth sleeve
# ge:keywords arm forearm bracer splint lacing buckle strap sleeve cloth folds sculpt sdf builder
# ge:skill held-weapons assets

import numpy as np

import sdf
from hand_sculpt import GREASE, HIDE, IRON, RUBBED, THREAD, _hill, _stitches
from sdf import F, both, join, smooth, v

CLOTH = v(0.205, 0.165, 0.112)
SHADE = v(0.060, 0.046, 0.030)
CORD = v(0.150, 0.105, 0.060)
RUST = v(0.085, 0.032, 0.012)
ROUND = 3.5
THICK = 0.42  # the bracer's leather over the form
SPLINTS = (-4.9, -2.45, 0.0, 2.45, 4.9)  # where the splints lie, cm round from the back
BUCKLED = -7.6  # and the buckles, on the thumb's side
LACED = 11.6  # and the lacing's slit, on the inside


def _ways(p, half_x, half_z):
    """`s`, `h` of points on a form whose half widths at each point are `half_x` and `half_z`."""
    x, z = p[:, 0] / half_x, p[:, 2] / half_z
    k = np.sqrt(x * x + z * z) + 1e-6
    slope = np.sqrt((x / half_x) ** 2 + (z / half_z) ** 2) + 1e-6
    return np.arctan2(x, z) * ROUND, k * (k - 1) / slope


def _folds(p, seed):
    """Cloth pushed together along the arm: folds that run round it and die out, -1 to 1."""
    way = sdf.cloud(np.stack((p[:, 0], p[:, 1] + 0.45 * p[:, 0], p[:, 2]), 1), (5.5, 1.5, 5.5), seed, 2)
    return np.clip(1 - np.abs(way - 0.5) * 7, -1, 1)


class Fore:
    """The forearm, `long` cm from the elbow to the wrist."""

    def __init__(self, long):
        self.long = long
        self.lo, self.hi = long * 0.37, long - 0.55  # the bracer's ends
        self.straps = (self.lo + 2.9, self.hi - 2.7)

    def bounds(self):
        return np.array((-6.2, -4.0, -6.0)), np.array((6.2, self.long + 0.6, 6.0))

    def _form(self, p):
        t = np.array((-3, 0, 5, 12, 20, 27, 30)) * self.long / 27
        half_x = np.interp(p[:, 1], t, (3.6, 4.3, 4.5, 4.0, 3.35, 3.05, 3.0)).astype(F)
        half_z = np.interp(p[:, 1], t, (3.5, 4.1, 4.1, 3.55, 2.85, 2.55, 2.5)).astype(F)
        return _ways(p, half_x, half_z)

    def pieces(self, p):
        """The distance to each piece: sleeve, leather, iron, strap, buckle, cord."""
        p = p.astype(F)
        s, h = self._form(p)
        y = p[:, 1]
        lo, hi = self.lo, self.hi
        mid, half = (lo + hi) / 2, (hi - lo) / 2
        # The sleeve is stuffed into the bracer: it swells before the edge.
        swell = 0.50 * _hill(y - (lo - 1.3), 1.2) + 0.12
        sleeve = both(h - swell - 0.30 * _folds(p, 7), np.maximum(-3.4 - y, y - lo - 1.0), 3.6)
        # The leather: open at the wrist, its two ends turned over.
        leather = both(h - THICK, np.abs(y - mid) - half, 0.10)
        for end in (lo + 0.15, hi - 0.15):
            leather = join(leather, np.hypot(y - end, h - THICK) - 0.20, 0.06)
        leather = np.maximum(leather, -both(h + 0.25, hi - 2.2 - y, 0.3))
        wide = self._half(y) / ROUND  # a way round here, for one on an arm ROUND thick
        slit = ((s - LACED + np.pi * ROUND) % (2 * np.pi * ROUND) - np.pi * ROUND) * wide
        inner = np.abs(y - mid) - half + 0.9
        leather = np.maximum(leather, -both(np.abs(slit) - 0.20, np.maximum(inner, 0.12 - h), 0.05))
        # Iron along the back, a rivet at each end.
        iron = np.full(len(p), 99, dtype=F)
        for at in SPLINTS:
            end = half - 0.95 - 0.10 * abs(at)
            x = (s - at) * wide
            q = np.maximum(np.abs(x) - 0.58, np.abs(y - mid) - end)
            iron = np.minimum(iron, sdf.slab(q, h - THICK - 0.10 + 0.05 * x * x, 0.20, 0.08))
            for e in (mid - end + 0.55, mid + end - 0.55):
                rivet = np.sqrt(x * x + (y - e) ** 2 + (2.0 * (h - THICK - 0.28)) ** 2) - 0.27
                iron = np.minimum(iron, rivet * 0.7)
        # Two straps over it all, and what shuts them.
        under = np.minimum(both(h - THICK, np.abs(y - mid) - half), join(iron, iron + 0.02, 0.05))
        strap, buckle = np.full(len(p), 99, dtype=F), np.full(len(p), 99, dtype=F)
        for at in self.straps:
            off = np.abs(y - at)
            strap = np.minimum(strap, both(under - 0.17, off - 0.66, 0.10))
            q = (s - BUCKLED) * wide
            up = h - THICK - 0.24
            frame = np.maximum(np.abs(q) - 0.66, off - 0.98)
            hole = np.maximum(np.abs(q) - 0.36, off - 0.68)
            buckle = np.minimum(buckle, np.maximum(sdf.slab(frame, up, 0.17, 0.08), -hole))
            tongue = np.hypot(y - at, up - 0.12) - 0.10
            buckle = np.minimum(buckle, np.maximum(tongue, np.abs(q) - 0.60))
            # The keeper its end is tucked through, and the end itself, a little loose.
            loop = both(np.abs(q + 1.75) - 0.27, np.maximum(off - 0.80, np.abs(up) - 0.13), 0.08)
            strap = np.minimum(strap, loop)
            tail = both(off - 0.60, np.maximum(np.abs(q + 1.8) - 1.5, np.abs(up + 0.04 * q) - 0.10), 0.08)
            strap = np.minimum(strap, tail)
        # The cord crossed over the slit from eyelet to eyelet.
        cord = np.full(len(p), 99, dtype=F)
        near = np.abs(slit) < 1.6
        if near.any():
            a, b, c = slit[near], y[near], h[near]
            step = 1.35
            best = np.full(len(a), 99, dtype=F)
            for sign in (-1, 1):
                t = (b - lo - 1.2) / step
                i = np.clip(np.floor(t), 0, np.floor((hi - lo - 2.4) / step) - 1)
                u = np.clip(t - i, 0, 1)
                way = np.where(i % 2 == 0, 1, -1) * sign
                x = way * (u * 2 - 1) * 0.62
                rise = THICK + 0.12 + 0.10 * (1 - (u * 2 - 1) ** 2) * (1.6 if sign > 0 else 0.6)
                d = np.sqrt(((a - x) * 0.75) ** 2 + (b - lo - 1.2 - (i + u) * step) ** 2 +
                            (c - rise) ** 2) - 0.135
                best = np.minimum(best, d)
            cord[near] = best
        return np.stack((sleeve, leather, iron, strap, buckle, cord)), (s, y, h, slit)

    def plain(self, p):
        """The form without what lies thin on it: what the game's own mesh follows."""
        p = p.astype(F)
        _, h = self._form(p)
        y = p[:, 1]
        mid, half = (self.lo + self.hi) / 2, (self.hi - self.lo) / 2
        d = both(h - 0.12 - 0.50 * _hill(y - (self.lo - 1.3), 1.2) - 0.30 * _folds(p, 7),
                 np.maximum(-3.4 - y, y - self.lo - 1.0), 3.6)
        d = np.minimum(d, both(h - THICK - 0.10, np.abs(y - mid) - half - 0.12, 0.12))
        for at in self.straps:
            d = np.minimum(d, both(h - THICK - 0.28, np.abs(y - at) - 0.68, 0.10))
        return d

    def rings(self):
        """Where the game's mesh has its rings along the arm, and which lie inside the open end."""
        lo, hi, (a, b) = self.lo, self.hi, self.straps
        rows = [-3.3, -2.7, -1.4, 0.6, 2.8, 5.0, 6.8, lo - 1.4, lo - 0.25, lo - 0.1, lo + 0.4]
        for at in (a, b):
            rows += [at - 0.76, at - 0.60, at + 0.60, at + 0.76]
            rows += [(a + b) / 2] if at == a else []
        return rows + [hi - 0.4, hi + 0.08], [(hi + 0.08, 0.10), (hi - 1.9, 0.25)]

    def inner(self, p, deep):
        return self._form(p.astype(F))[1] + deep

    def _half(self, y):
        t = np.array((-3, 0, 5, 12, 20, 27, 30)) * self.long / 27
        return np.interp(y, t, (3.55, 4.2, 4.3, 3.78, 3.1, 2.8, 2.75))

    def shape(self, p):
        return self.pieces(p)[0].min(0)

    def dress(self, p, n):
        d, (s, y, h, slit) = self.pieces(p)
        own = np.abs(d).argmin(0)
        high, rgb, rough, metal = _sleeve(p, y, s, own != 0)
        lo, hi = self.lo, self.hi
        blot = sdf.cloud(p, 1.7, 51, 4)
        fleck = sdf.cloud(p, 0.24, 53, 3)
        # The leather: stitched along both ends and the slit, eyelets, soft creases across it.
        hide = np.isin(own, (1, 3))
        strap = own == 3
        ends = np.minimum(np.abs(y - lo - 0.62), np.abs(y - hi + 0.62))
        sides = np.abs(np.abs(slit) - 1.15) + 9 * (np.abs(y - (lo + hi) / 2) > (hi - lo) / 2 - 0.6)
        thread = _hill(ends, 0.055) * _stitches(s, 0.36) + _hill(sides, 0.055) * _stitches(y, 0.36)
        dark = 0.45 * _hill(ends, 0.11) + 0.45 * _hill(sides, 0.11)
        across = np.abs(y - np.array(self.straps)[:, None]).min(0)
        thread = np.where(strap, _hill(across - 0.48, 0.05) * _stitches(s, 0.34), thread)
        dark = np.where(strap, 0.4 * _hill(across - 0.48, 0.10) + 0.5 * _hill(across - 0.66, 0.07), dark)
        dark = np.maximum(dark, 0.9 * smooth(0.10, -0.30, h) * (own == 1))
        eye = np.hypot(np.abs(slit) - 0.62, ((y - lo - 1.2 + 0.675) % 1.35) - 0.675)
        dark = np.maximum(dark, (own == 1) * smooth(0.26, 0.20, eye))
        crease = 1 - np.abs(sdf.cloud(p, (3.4, 0.75, 3.4), 57, 2) - 0.5) * 8
        crease = np.clip(crease, 0, 1) * (own == 1)
        dark += 0.45 * crease
        rub = np.clip(0.9 * _hill(np.minimum(np.abs(y - lo - 0.1), np.abs(y - hi + 0.1)), 0.24) +
                      0.40 * smooth(0.45, 0.75, blot) + 0.55 * strap * _hill(across - 0.6, 0.12), 0, 1)
        rub *= smooth(0.34, 0.62, 0.5 * blot + 0.5 * fleck + 0.2 * rub)
        base = HIDE * np.where(strap, 0.62, 0.86)[:, None] * (0.70 + 0.60 * blot)[:, None]
        skin = base + (RUBBED - base) * (0.62 * rub)[:, None]
        skin += (GREASE - skin) * (0.80 * np.clip(dark, 0, 1))[:, None]
        thread = np.clip(thread, 0, 1)
        skin += (THREAD * (0.7 + 0.6 * fleck)[:, None] - skin) * (0.75 * thread)[:, None]
        bumps = 0.03 * thread - 0.045 * crease - 0.03 * _hill(ends, 0.10) + 0.014 * (sdf.noise(p, 0.14, 5) - 0.5)
        rgb = np.where(hide[:, None], skin, rgb)
        high = np.where(hide, bumps, high)
        rough = np.where(hide, np.clip(0.58 - 0.12 * rub + 0.25 * dark + 0.3 * (blot - 0.5), 0.32, 0.95), rough)
        # Iron: dark, bright where it is rubbed, rusted by the rivets and the leather's edge.
        iron = np.isin(own, (2, 4))
        bright = smooth(0.50, 0.72, 0.55 * fleck + 0.45 * smooth(THICK + 0.18, THICK + 0.32, h))
        red = smooth(0.52, 0.66, 0.6 * blot + 0.4 * fleck) * (own == 2)
        steel = IRON * (0.38 + 0.75 * bright)[:, None]
        steel += (RUST - steel) * (0.62 * red)[:, None]
        rgb = np.where(iron[:, None], steel, rgb)
        rough = np.where(iron, np.clip(0.52 - 0.16 * bright + 0.35 * red, 0.25, 0.95), rough)
        high = np.where(iron, 0.022 * (fleck - 0.5) + 0.02 * red * (fleck - 0.4), high)
        metal = np.where(iron, 1 - 0.8 * red, metal)
        twist = _stitches(y * 0.8 + slit * 1.4, 0.17)
        rgb = np.where((own == 5)[:, None], CORD * (0.45 + 0.75 * twist)[:, None], rgb)
        high = np.where(own == 5, 0.02 * twist, high)
        rough = np.where(own == 5, 0.9, rough)
        return high.astype(F), rgb.astype(F), rough.astype(F), metal.astype(F)


class Upper:
    """The upper arm's sleeve, `long` cm from the shoulder to the elbow."""

    def __init__(self, long):
        self.long = long

    def bounds(self):
        return np.array((-6.6, -2.2, -6.6)), np.array((6.6, self.long + 4.4, 6.6))

    def _form(self, p):
        r = np.interp(p[:, 1], (0, self.long / 2, self.long), (4.9, 4.7, 4.25)).astype(F)
        return _ways(p, r, r * 0.95)

    def shape(self, p):
        p = p.astype(F)
        s, h = self._form(p)
        y = p[:, 1]
        return both(h - 0.10 - 0.32 * _folds(p, 11), np.maximum(-1.2 - y, y - self.long - 3.2), 3.4)

    plain = shape

    def rings(self):
        return [-1.1, -0.4, 1.5] + list(np.linspace(4.5, self.long - 2, 7)) + \
            [self.long + x for x in (0.5, 2.0, 3.0)], []

    def dress(self, p, n):
        s, _ = self._form(p.astype(F))
        return _sleeve(p.astype(F), p[:, 1].astype(F), s, np.zeros(len(p), dtype=bool))


def tube(form, sides):
    """The game's mesh of an arm: rings of `sides` points on its plain form, closed at both ends.
    Returns points, triangles, normals and each corner's place on the one flat chart it is (cm), cut
    along the little finger's side, which the eye sees least."""
    turn = np.pi / 2 + 2 * np.pi * np.arange(sides + 1) / sides
    out = np.stack((np.sin(turn), np.zeros(sides + 1), np.cos(turn)), 1)
    outer, inner = form.rings()
    rows, walls = [], []
    for y, wall in [(y, form.plain) for y in outer] + \
                   [(y, lambda p, deep=deep: form.inner(p, deep)) for y, deep in inner]:
        r = np.full(sides + 1, 8.0)
        for _ in range(60):
            r = np.maximum(r - 0.8 * wall(out * r[:, None] + (0, y, 0)), 0.05)
        rows.append(out * r[:, None] + (0, y, 0))
        walls.append(wall)
    ends = [np.repeat(row.mean(0)[None], sides + 1, 0) for row in (rows[0], rows[-1])]
    ends[0][:, 1] -= 0.12
    rows = [ends[0]] + rows + [ends[1]]
    way = np.cumsum([0] + [np.linalg.norm(b - a, axis=1).mean() for a, b in zip(rows, rows[1:])])
    points, normals = [], []
    for k, row in enumerate(rows):
        points.append(row[:-1])
        if k in (0, len(rows) - 1):
            n = np.repeat(np.array(((0, -1.0 if k == 0 else 1.0, 0),)), sides, 0)
        else:
            n = sdf.slope(walls[k - 1], row[:-1], 0.08) * (1 if k <= len(outer) else -1)
        normals.append(n)
    tris, chart = [], []
    for k in range(len(rows) - 1):
        for i in range(sides):
            j = (i + 1) % sides
            a, b, c, d = k * sides + i, k * sides + j, (k + 1) * sides + j, (k + 1) * sides + i
            at = [(ROUND * 2 * np.pi * x / sides, way[y]) for x, y in ((i, k), (i + 1, k), (i + 1, k + 1), (i, k + 1))]
            if k > 0:
                tris.append((a, b, c))
                chart.append((at[0], at[1], at[2]))
            if k < len(rows) - 2:
                tris.append((a, c, d))
                chart.append((at[0], at[2], at[3]))
    return np.concatenate(points), np.array(tris), np.concatenate(normals), np.array(chart)


def _sleeve(p, y, s, other):
    """Sackcloth: coarse threads over and under, darker in its folds, stained."""
    pitch = 0.30
    a, b = y / pitch, s / pitch
    over = (np.floor(a) + np.floor(b)) % 2
    way = np.where(over > 0, np.sin(np.pi * (a % 1.0)), np.sin(np.pi * (b % 1.0)))
    fold = _folds(p, 7)
    blot = sdf.cloud(p, 2.4, 61, 4)
    fleck = sdf.cloud(p, 0.30, 63, 2)
    lit = (0.55 + 0.45 * way) * (0.72 + 0.56 * blot) * (0.8 + 0.4 * fleck)
    rgb = CLOTH * lit[:, None]
    dark = smooth(-0.2, -1.0, fold) * 0.45 + 0.5 * smooth(0.58, 0.72, blot)
    rgb = rgb + (SHADE - rgb) * (np.clip(dark, 0, 1) * 0.7)[:, None]
    return 0.035 * way, rgb, np.full(len(p), 0.95, dtype=F), np.zeros(len(p), dtype=F)
