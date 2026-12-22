# How a sculpt lies to the light, worked out from its distances alone: how open each point is to the
# sky, how sharp it is there, and a colour as a screen shows it.
#
# ge:summary Openness by marched rays and sharpness by curvature at a sculpt's points; sRGB
# ge:keywords ambient-occlusion openness sharpness edge-wear curvature srgb paint bake
# ge:skill assets textures

import numpy as np

F = np.float32


def srgb(x):
    x = np.clip(x, 0, 1)
    return np.where(x <= 0.0031308, 12.92 * x, 1.055 * x ** (1 / 2.4) - 0.055)


class Solid:
    """Which cells of a grid lie inside any of `parts`."""

    def __init__(self, parts, cell=0.9):
        lo = np.min([p.lo for p in parts], 0) - 3
        hi = np.max([p.hi for p in parts], 0) + 3
        self.lo, self.cell = np.asarray(lo, dtype=F), cell
        n = np.ceil((hi - lo) / cell).astype(int) + 1
        self.full = np.zeros(n, dtype=bool)
        for part in parts:
            i0 = np.maximum(np.floor((np.asarray(part.lo) - lo) / cell).astype(int), 0)
            i1 = np.minimum(np.ceil((np.asarray(part.hi) - lo) / cell).astype(int) + 1, n)
            g = np.stack(np.meshgrid(*[np.arange(i0[k], i1[k]) for k in range(3)], indexing="ij"), -1)
            d = part.f(self.lo + g.reshape(-1, 3).astype(F) * cell)[0].reshape(g.shape[:3])
            box = tuple(slice(i0[k], i1[k]) for k in range(3))
            self.full[box] |= d < 0.1

    def inside(self, p):
        i = np.rint((p - self.lo) / self.cell).astype(int)
        ok = np.all((i >= 0) & (i < self.full.shape), axis=1)
        i = np.where(ok[:, None], i, 0)
        return self.full[i[:, 0], i[:, 1], i[:, 2]] & ok


def rays(n):
    """`n` directions evenly over the sphere."""
    k = np.arange(n) + 0.5
    z = 1 - 2 * k / n
    a = np.pi * (1 + 5**0.5) * k
    r = np.sqrt(1 - z * z)
    return np.stack([r * np.cos(a), r * np.sin(a), z], 1).astype(F)


def openness(solid, p, n, count=48, reach=26.0, floor=False):
    """The share of the sky (0..1) each point sees within `reach` cm, weighted by its slope."""
    seen, total = np.zeros(len(p), dtype=F), np.zeros(len(p), dtype=F)
    start = p + n * 1.5
    for d in rays(count):
        w = np.maximum(n @ d, 0)
        use = w > 0.02
        s = start[use]
        free = np.ones(len(s), dtype=F)
        t = 0.6
        while t < reach:
            hit = solid.inside(s + d * t)
            free = np.where(hit, np.minimum(free, 0.35 * t / reach), free)
            t += 0.9 + 0.09 * t
        seen[use] += w[use] * free
        total += w
    return seen / np.maximum(total, 1e-6)


def sharpness(f, q):
    """How the distance bends round each point, at two sizes: above 0 on a ridge, below in a groove."""
    sharp = np.zeros(len(q), dtype=F)
    d0 = f(q)
    for e, w in ((0.45, 0.6), (1.1, 0.4)):
        lap = -6 * d0
        for a in range(3):
            o = np.zeros(3, dtype=F)
            o[a] = e
            lap = lap + f(q + o) + f(q - o)
        sharp += w * lap / e
    return sharp
