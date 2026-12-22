# The sculpting tools of the player figures' builders: shapes as signed distances over numpy points,
# joined, cut and offset, and a closed mesh drawn round one (surface nets, every vertex pulled onto
# the surface). A shape is a function of points (N x 3, cm) giving distances; a PART gives a
# distance and a material a point, so the same function makes the mesh and paints its texture.
#
# ge:summary Signed-distance sculpting for the figure builders: shapes, joins, noise, surface nets
# ge:keywords player-figure sculpt sdf signed-distance surface-nets noise blender builder numpy
# ge:skill assets

import numpy as np

F = np.float32
FAR = 1e3


def v(*a):
    return np.array(a, dtype=F)


def unit(a):
    a = np.asarray(a, dtype=F)
    return a / np.linalg.norm(a)


def dot(p, a):
    return p[:, 0] * a[0] + p[:, 1] * a[1] + p[:, 2] * a[2]


def length(p):
    return np.sqrt(np.einsum("ij,ij->i", p, p))


def smooth(lo, hi, x):
    t = np.clip((x - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


# A local frame: its origin and three axes (rows); `into` turns points into it.
class Frame:
    def __init__(self, at, x=(1, 0, 0), y=None, z=(0, 0, 1)):
        x = unit(x)
        if y is None:
            y = unit(np.cross(z, x))
        else:
            y = unit(np.asarray(y, dtype=F) - x * np.dot(x, y))
        self.at = np.asarray(at, dtype=F)
        self.r = np.stack([x, y, np.cross(x, y)]).astype(F)

    def into(self, p):
        return (p - self.at) @ self.r.T

    def out(self, q):
        return np.asarray(q, dtype=F) @ self.r + self.at


# ---- shapes ----


def ball(p, c, r):
    return length(p - v(*c)) - r


def egg(p, c, r):
    q = p - v(*c)
    r = v(*r)
    k0 = length(q / r)
    k1 = np.maximum(length(q / (r * r)), 1e-6)
    return k0 * (k0 - 1) / k1


def limb(p, a, b, ra, rb):
    a, b = v(*a), v(*b)
    ab = b - a
    q = p - a
    t = np.clip(dot(q, ab) / np.dot(ab, ab), 0, 1)
    return length(q - t[:, None] * ab) - (ra + (rb - ra) * t)


def box(p, c, half, r=0.0):
    q = np.abs(p - v(*c)) - (v(*half) - r)
    return length(np.maximum(q, 0)) + np.minimum(q.max(axis=1), 0) - r


def rod(p, a, b, r, bevel=0.0):
    """A flat-ended cylinder from a to b."""
    a, b = v(*a), v(*b)
    ab = b - a
    l = np.linalg.norm(ab)
    n = ab / l
    q = p - (a + b) / 2
    h = dot(q, n)
    rad = np.sqrt(np.maximum(np.einsum("ij,ij->i", q, q) - h * h, 0))
    dx, dy = rad - (r - bevel), np.abs(h) - (l / 2 - bevel)
    return np.hypot(np.maximum(dx, 0), np.maximum(dy, 0)) + np.minimum(np.maximum(dx, dy), 0) - bevel


def ring(p, c, big, small, axis=2):
    q = p - v(*c)
    o = [k for k in range(3) if k != axis]
    return np.hypot(np.hypot(q[:, o[0]], q[:, o[1]]) - big, q[:, axis]) - small


def oval_tube(p, c, rx, ry, half_z, r=0.6):
    """A solid upright oval drum: rx, ry its half widths."""
    q = p - v(*c)
    k = np.hypot(q[:, 0] / rx, q[:, 1] / ry)
    d = (k - 1) * min(rx, ry)
    h = np.abs(q[:, 2]) - half_z
    a, b = d + r, h + r
    return np.hypot(np.maximum(a, 0), np.maximum(b, 0)) + np.minimum(np.maximum(a, b), 0) - r


def poly(p2, pts):
    """A closed polygon's distance in a plane (p2: N x 2)."""
    pts = np.asarray(pts, dtype=F)
    d = np.full(len(p2), 1e9, dtype=F)
    s = np.ones(len(p2), dtype=F)
    n = len(pts)
    for i in range(n):
        a, b = pts[i], pts[i - 1]
        e = b - a
        w = p2 - a
        t = np.clip((w[:, 0] * e[0] + w[:, 1] * e[1]) / np.dot(e, e), 0, 1)
        q = w - t[:, None] * e
        d = np.minimum(d, q[:, 0] ** 2 + q[:, 1] ** 2)
        c1 = p2[:, 1] >= a[1]
        c2 = p2[:, 1] < b[1]
        c3 = e[0] * w[:, 1] > e[1] * w[:, 0]
        flip = (c1 & c2 & c3) | (~c1 & ~c2 & ~c3)
        s = np.where(flip, -s, s)
    return s * np.sqrt(d)


def slab(d2, h, half, r=0.0):
    """A plane shape's distance `d2` pushed `half` either way along `h`, its edges rounded by r."""
    a, b = d2 + r, np.abs(h) - half + r
    return np.hypot(np.maximum(a, 0), np.maximum(b, 0)) + np.minimum(np.maximum(a, b), 0) - r


# ---- joins ----


def join(a, b, k=0.0):
    if k <= 0:
        return np.minimum(a, b)
    h = np.maximum(k - np.abs(a - b), 0) / k
    return np.minimum(a, b) - h * h * k * 0.25


def cut(a, b, k=0.0):
    """a without b."""
    return -join(-a, b, k)


def both(a, b, k=0.0):
    return -join(-a, -b, k)


class Clay:
    """A part being built: the nearest surface so far and its material. With `fine` off, what is
    marked `fine=True` is left out: the mesh is made from the plain shape and the paint read off the
    whole one."""

    fine = True

    def __init__(self, p):
        self.p = p
        self.d = np.full(len(p), FAR, dtype=F)
        self.m = np.zeros(len(p), dtype=np.int16)

    def add(self, d, mat, k=0.0, fine=False):
        if fine and not Clay.fine:
            return self
        nearer = d < self.d
        self.m = np.where(nearer, mat, self.m).astype(np.int16)
        self.d = join(self.d, d, k)
        return self

    def carve(self, d, mat=None, k=0.0, fine=False):
        if fine and not Clay.fine:
            return self
        if mat is not None:
            self.m = np.where(-d > self.d, mat, self.m).astype(np.int16)
        self.d = cut(self.d, d, k)
        return self

    def dye(self, where, mat):
        self.m = np.where(where, mat, self.m).astype(np.int16)
        return self

    def done(self):
        return self.d, self.m


# ---- noise ----


def _hash(i, j, k, seed):
    n = (i * 374761393 + j * 668265263 + k * 1274126177 + seed * 974634777) & 0xFFFFFFFF
    n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((n ^ (n >> 16)) & 0xFFFF).astype(F) / 65535.0


def noise(p, scale, seed=0):
    """Smooth value noise, 0..1, a cell `scale` cm (a number or one an axis)."""
    q = p / np.asarray(scale, dtype=F) + 1000.0
    i = np.floor(q).astype(np.int64)
    f = (q - i).astype(F)
    f = f * f * (3 - 2 * f)
    out = 0
    for dx in (0, 1):
        wx = f[:, 0] if dx else 1 - f[:, 0]
        for dy in (0, 1):
            wy = f[:, 1] if dy else 1 - f[:, 1]
            for dz in (0, 1):
                wz = f[:, 2] if dz else 1 - f[:, 2]
                out = out + wx * wy * wz * _hash(i[:, 0] + dx, i[:, 1] + dy, i[:, 2] + dz, seed)
    return out


def cloud(p, scale, seed=0, octaves=4):
    s, a, total = 0, 1.0, 0
    for o in range(octaves):
        s = s + a * noise(p, np.asarray(scale, dtype=F) / 2**o, seed + o * 17)
        total += a
        a *= 0.5
    return s / total


# ---- the surface ----


def slope(f, p, e=0.05):
    """The unit normal of distance function `f` at points `p`."""
    n = np.zeros_like(p)
    for s in ((1, -1, -1), (-1, -1, 1), (-1, 1, -1), (1, 1, 1)):
        s = v(*s)
        n += s * f(p + s * e)[:, None]
    return n / np.maximum(length(n), 1e-9)[:, None]


def settle(f, p, steps=3, reach=1.0):
    """Points pulled onto the surface of `f`."""
    for _ in range(steps):
        d = f(p)
        p = p - slope(f, p) * np.clip(d, -reach, reach)[:, None]
    return p


def meet(f, p, n, out=1.2, reach=6.0):
    """Where a ray from `out` above each point, straight down its normal `n`, first meets the surface
    of `f`; a ray that meets nothing within `reach` below leaves the point where it was."""
    q = p + n * out
    gone = np.zeros(len(p), dtype=F)
    live = np.ones(len(p), dtype=bool)
    for _ in range(40):
        d = f(q[live])
        i = np.flatnonzero(live)
        q[i] -= n[i] * np.maximum(d, 0)[:, None] * 0.9
        gone[i] += np.maximum(d, 0) * 0.9
        live[i] = (d > 0.02) & (gone[i] < out + reach)
        if not live.any():
            break
    missed = gone >= out + reach
    q[missed] = p[missed]
    return q


def surface(f, lo, hi, h):
    """The surface of distance function `f` in a box as (points, quads), a cell `h` cm, wound
    counter-clockwise seen from outside. The grid is met coarsely first and evaluated only near the
    surface."""
    lo, hi = np.asarray(lo, dtype=F), np.asarray(hi, dtype=F)
    n = np.ceil((hi - lo) / h).astype(int) + 1
    n = (n + 3) // 4 * 4 + 1
    coarse = [np.arange(0, n[k], 4) for k in range(3)]
    g = np.stack(np.meshgrid(*coarse, indexing="ij"), -1).reshape(-1, 3)
    cd = f(lo + g.astype(F) * h).reshape([len(c) for c in coarse])
    near = np.abs(cd) < 4 * h * 2.0
    m = np.zeros(cd.shape, dtype=bool)
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                m |= np.roll(near, (dx, dy, dz), (0, 1, 2))
    big = np.repeat(np.repeat(np.repeat(cd, 4, 0), 4, 1), 4, 2)[: n[0], : n[1], : n[2]]
    big = np.where(big > 0, FAR, -FAR).astype(F)
    mk = np.repeat(np.repeat(np.repeat(m, 4, 0), 4, 1), 4, 2)[: n[0], : n[1], : n[2]]
    at = np.argwhere(mk)
    d = np.empty(len(at), dtype=F)
    for i in range(0, len(at), 400000):
        d[i : i + 400000] = f(lo + at[i : i + 400000].astype(F) * h)
    big[mk] = d
    inside = big < 0
    # A vertex a cell the surface passes through: the mean of its edges' crossings.
    total = np.zeros(tuple(n - 1) + (3,), dtype=F)
    count = np.zeros(tuple(n - 1), dtype=np.int32)
    eye = np.eye(3, dtype=int)
    sl = lambda a, b: slice(a, None if b == 0 else b)  # noqa: E731
    for ax in range(3):
        o = [k for k in range(3) if k != ax]
        a = big[tuple(slice(0, -1) if k == ax else slice(None) for k in range(3))]
        b = big[tuple(slice(1, None) if k == ax else slice(None) for k in range(3))]
        x = (a < 0) != (b < 0)
        t = np.where(x, a / np.where(x, a - b, 1), 0)
        for i in (0, 1):
            for j in (0, 1):
                s = [slice(None)] * 3
                s[o[0]], s[o[1]] = sl(i, i - 1), sl(j, j - 1)
                xs, ts = x[tuple(s)], t[tuple(s)]
                count += xs
                total[..., ax] += np.where(xs, ts, 0)
                total[..., o[0]] += xs * i
                total[..., o[1]] += xs * j
    live = count > 0
    number = np.full(live.shape, -1, dtype=np.int64)
    number[live] = np.arange(live.sum())
    cell = np.argwhere(live)
    pts = lo + (cell + total[live] / count[live][:, None]) * h
    quads = []
    for ax in range(3):
        o = [(ax + 1) % 3, (ax + 2) % 3]
        a = inside[tuple(slice(0, -1) if k == ax else slice(1, -1) for k in range(3))]
        b = inside[tuple(slice(1, None) if k == ax else slice(1, -1) for k in range(3))]
        for turn, sel in ((False, a & ~b), (True, ~a & b)):
            e = np.argwhere(sel)
            if not len(e):
                continue
            e[:, o[0]] += 1
            e[:, o[1]] += 1
            c = [e - eye[o[0]] - eye[o[1]], e - eye[o[1]], e, e - eye[o[0]]]
            q = np.stack([number[x[:, 0], x[:, 1], x[:, 2]] for x in c], 1)
            quads.append(q[:, ::-1] if turn else q)
    return settle(f, pts.astype(F), 2, h), np.concatenate(quads)
