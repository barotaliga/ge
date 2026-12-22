# The warden's paint: the colour of any point of the sculpt, worked out from the sculpt itself (its
# material, its slope, how sharp it is there, how open it lies) and noise: worn edges, chipped
# paint, rust in the hollows, weave, grain, grime from the ground up. Nothing is drawn by hand or
# read from a picture. Shirt and trouser cloth and the painted plates come out as a STEP of their
# colour's ramp (0 the lightest, 15 the darkest), so every player's own colours dye them.
#
# ge:summary The warden figure's texture worked out from its sculpt: wear, rust, weave, team steps
# ge:keywords player-figure warden texture paint wear rust edge-wear team-colour mask ramp ambient-occlusion
# ge:skill assets textures

import numpy as np

import body as b
from sdf import cloud, meet, noise, slope, smooth, unit, v

F = np.float32
PLAIN, SHIRT, PANTS, GLOW = 0, 1, 2, 3
SHIRT_OF = (b.PLATE, b.QUILT, b.COWL)


def srgb(x):
    x = np.clip(x, 0, 1)
    return np.where(x <= 0.0031308, 12.92 * x, 1.055 * x ** (1 / 2.4) - 0.055)


# ---- how open a point lies: the whole figure in cells, and rays marched through them ----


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


# ---- the materials ----


def tone(rgb):
    return np.asarray(rgb, dtype=F)


def mix(a, c, t):
    t = np.asarray(t)[:, None] if np.ndim(t) else t
    return a + (c - a) * t


BARE = tone((0.255, 0.240, 0.222))
DULL = tone((0.062, 0.060, 0.062))
RUST = tone((0.150, 0.050, 0.018))
SOOT = tone((0.020, 0.018, 0.017))
MUD = tone((0.085, 0.062, 0.042))


def colours(part, p, n, m, sharp, sky):
    """Points' colour (linear RGB), their kind (PLAIN, SHIRT, PANTS or GLOW) and, for the dyed,
    their brightness 0..1. `sharp`: above 0 on a ridge, below in a groove."""
    N = len(p)
    rgb = np.zeros((N, 3), dtype=F)
    kind = np.zeros(N, dtype=np.uint8)
    light = np.zeros(N, dtype=F)
    seed = sum(map(ord, part.name)) % 97
    big = cloud(p, 14.0, seed)
    mid = cloud(p, 4.5, seed + 1)
    fine = noise(p, 0.8, seed + 2)
    grit = noise(p, 0.35, seed + 3)
    ridge = smooth(0.10, 0.75, sharp + 0.5 * (mid - 0.5))
    groove = smooth(0.05, 0.7, -sharp + 0.3 * (mid - 0.5))
    # Long scratches, a few ways across.
    scratch = np.zeros(N, dtype=F)
    for i, d in enumerate(((0.3, 0.8, 0.5), (0.7, -0.5, 0.5), (0.1, 0.4, -0.9))):
        d = unit(d)
        q = p - np.outer(p @ d, d) * 0.96
        line = np.abs(noise(q, 0.9, seed + 7 + i) - 0.5)
        scratch = np.maximum(scratch, smooth(0.030, 0.008, line) * smooth(0.52, 0.66, cloud(p, 6.0, seed + 11 + i, 2)))

    def metal(sel, base, bright, rust_share):
        c = mix(base, bright, 0.45 * (mid[sel] - 0.40) + 0.14 * (fine[sel] - 0.5) + 0.75 * ridge[sel] + 0.45 * scratch[sel])
        r = smooth(0.50, 0.72, big[sel] * 0.55 + mid[sel] * 0.45 + 0.20 * groove[sel] - 0.18 * ridge[sel] + rust_share)
        r = r * (0.55 + 0.45 * grit[sel])
        c = mix(c, RUST * (0.6 + 0.8 * fine[sel])[:, None], 0.8 * r)
        c = mix(c, SOOT, 0.72 * groove[sel])
        return c

    for k in np.unique(m):
        s = m == k
        if k in (b.IRON, b.EDGE):
            rgb[s] = metal(s, DULL if k == b.IRON else DULL * 1.5, BARE * (1.0 if k == b.IRON else 1.25), 0.06 if k == b.IRON else -0.04)
        elif k == b.MAIL:
            # Rings: rows a little under a centimetre, every other one set over.
            a = np.arctan2(p[s, 1], p[s, 0]) * 17.0
            row = p[s, 2] * 1.15
            u = np.hypot((a + 0.5 * (np.floor(row) % 2)) % 1.0 - 0.5, (row % 1.0 - 0.5) * 0.9)
            ring = smooth(0.18, 0.10, np.abs(u - 0.33))
            c = mix(SOOT * 1.3, mix(DULL * 1.3, BARE, 0.3 * mid[s] + 0.3 * ridge[s]), ring)
            rgb[s] = mix(c, RUST * 0.7, 0.55 * smooth(0.5, 0.75, big[s]) * ring)
        elif k == b.GUNMETAL:
            rgb[s] = metal(s, tone((0.034, 0.035, 0.040)), tone((0.21, 0.21, 0.22)), -0.10)
        elif k == b.BRASS:
            c = mix(tone((0.20, 0.115, 0.034)), tone((0.52, 0.35, 0.13)), 0.25 + 0.4 * (mid[s] - 0.4) + 0.8 * ridge[s])
            rgb[s] = mix(c, tone((0.045, 0.040, 0.022)), 0.65 * groove[s] + 0.25 * smooth(0.55, 0.75, big[s]))
        elif k in (b.LEATHER, b.STRAP):
            base = tone((0.088, 0.047, 0.025)) if k == b.LEATHER else tone((0.043, 0.026, 0.017))
            crease = smooth(0.07, 0.0, np.abs(cloud(p[s], 2.6, seed + 21, 3) - 0.5))
            c = base * (0.70 + 0.55 * mid[s] + 0.18 * (grit[s] - 0.5))[:, None]
            c = mix(c, tone((0.215, 0.135, 0.080)), 0.55 * ridge[s] + 0.10 * scratch[s])
            rgb[s] = mix(c, SOOT, 0.35 * crease + 0.55 * groove[s])
        elif k == b.FUR:
            strand = noise(p[s], (0.45, 0.45, 5.0), seed + 31) * 0.65 + noise(p[s], (0.25, 0.25, 2.5), seed + 32) * 0.35
            c = mix(tone((0.040, 0.029, 0.021)), tone((0.250, 0.195, 0.135)), smooth(0.25, 0.85, strand + 0.25 * sharp[s]))
            rgb[s] = c * (0.65 + 0.6 * big[s])[:, None]
        elif k == b.WRAP:
            weave = 0.5 + 0.5 * np.sin(p[s] @ unit((0.2, 0.7, 0.68)) * 14.0)
            c = tone((0.330, 0.275, 0.195)) * (0.62 + 0.5 * mid[s] + 0.12 * weave)[:, None]
            c = mix(c, tone((0.115, 0.020, 0.012)), 0.75 * smooth(0.56, 0.68, cloud(p[s], 5.0, seed + 41)))
            rgb[s] = mix(c, SOOT, 0.45 * groove[s])
        elif k == b.WOOD:
            along = v(1, 0, 0) if part.name == "gun" else v(0, 0, 1)
            q = p[s] - np.outer(p[s] @ along, along) * 0.93
            grain = noise(q, 0.55, seed + 51) * 0.6 + noise(q, 0.22, seed + 52) * 0.4
            c = mix(tone((0.060, 0.030, 0.014)), tone((0.225, 0.120, 0.055)), smooth(0.2, 0.85, grain) * 0.8 + 0.25 * ridge[s])
            rgb[s] = mix(c, SOOT, 0.35 * groove[s] + 0.25 * smooth(0.55, 0.75, big[s]))
        elif k == b.SOLE:
            rgb[s] = mix(tone((0.020, 0.017, 0.015)), MUD, smooth(0.35, 0.7, mid[s]))
        elif k == b.DARK:
            rgb[s] = tone((0.006, 0.005, 0.005))
        elif k == b.GLOW:
            r = noise(p[s], 0.7, seed)
            rgb[s] = mix(tone((0.95, 0.17, 0.02)), tone((1.0, 0.62, 0.20)), r)
            kind[s] = GLOW
        elif k == b.PLATE:
            # Paint over iron, chipped along every edge and worn off in patches.
            chip = smooth(0.42, 0.54, 0.55 * ridge[s] + 0.42 * smooth(0.55, 0.72, cloud(p[s], 3.2, seed + 61)) + 0.55 * scratch[s]
                          + 0.25 * smooth(0.60, 0.74, cloud(p[s], 1.3, seed + 62)))
            under = metal(s, DULL * 1.1, BARE, 0.07)
            rgb[s] = mix(under, SOOT, 0.35 * smooth(0.0, 0.5, chip) * smooth(1.0, 0.5, chip))
            paint = chip < 0.5
            kind[np.flatnonzero(s)[paint]] = SHIRT
            light[s] = 0.50 + 0.34 * (mid[s] - 0.45) + 0.12 * (fine[s] - 0.5) + 0.20 * ridge[s] - 0.40 * groove[s] - 0.34 * smooth(0.42, 0.70, big[s])
        elif k in (b.QUILT, b.COWL, b.TROUSER):
            u, w = p[s] @ unit((0.15, 0.75, 0.65)), p[s] @ unit((0.2, -0.65, 0.75))
            weave = 0.5 * np.sin(u * 9.0) * np.sin(w * 9.0)
            l = 0.45 + 0.40 * (mid[s] - 0.45) + 0.07 * weave + 0.08 * (grit[s] - 0.5) + 0.22 * ridge[s] - 0.30 * groove[s]
            if k == b.QUILT:
                # Diamond stitching sunk into the padding.
                a = np.arctan2(p[s, 1] - np.sign(p[s, 1]) * 30, p[s, 0]) if part.name == "gambeson" else u * 0.2
                q1 = np.abs(((a * 4.2 + p[s, 2] * 0.20) % 1.0) - 0.5) * 2
                q2 = np.abs(((a * 4.2 - p[s, 2] * 0.20) % 1.0) - 0.5) * 2
                stitch = np.maximum(smooth(0.80, 0.97, q1), smooth(0.80, 0.97, q2))
                l = l - 0.20 * stitch + 0.10 * (1 - np.maximum(q1, q2))
            if k == b.TROUSER:
                l = l - 0.05
                patch = smooth(0.60, 0.66, cloud(p[s], 7.0, seed + 71, 2))
                l = l - 0.13 * patch
            l = l - 0.30 * smooth(0.45, 0.72, big[s])
            light[s] = l
            kind[s] = PANTS if k == b.TROUSER else SHIRT
            rgb[s] = tone((0.10, 0.08, 0.06)) * (l * 2)[:, None]
    # Mud and soot from the ground up.
    if part.name not in ("gun", "axe"):
        low = smooth(46, 4, p[:, 2] + 16 * (mid - 0.5)) * smooth(0.30, 0.62, mid + 0.35 * smooth(20, 0, p[:, 2]))
        rgb = mix(rgb, MUD * (0.7 + 0.6 * fine)[:, None], 0.75 * low * (kind != GLOW))
        light = light - 0.16 * low
    elif part.name == "axe":
        # A smith's temper drawn into the blade: straw behind the ground edge, then violet, then blue,
        # running out into the dark forged steel at the eye.
        steel = ((m == b.IRON) | (m == b.EDGE)) * (p[:, 0] > 3) * (1 - 0.7 * scratch) * (1 - 0.6 * groove)
        back = p[:, 0] + 2.2 * (mid - 0.5)
        for at, wide, hue, much in ((13.6, 1.5, (0.210, 0.140, 0.060), 0.45), (11.3, 1.3, (0.090, 0.050, 0.080), 0.45),
                                    (8.6, 2.2, (0.045, 0.065, 0.115), 0.55)):
            rgb = mix(rgb, tone(hue) * (0.8 + 0.4 * fine)[:, None], much * steel * np.exp(-(((back - at) / wide) ** 2)))
    return rgb, kind, light


def lit(rgb, kind, light, n_fine, n_mesh, sky, metalness):
    """The light the texture carries itself: how open each point lies, and the detail the mesh is too
    coarse for, seen by a soft light from above and ahead."""
    shade = 0.30 + 0.70 * smooth(0.05, 0.85, sky)
    detail = np.zeros(len(rgb), dtype=F)
    for d, w in (((0.25, 0.15, 0.95), 0.75), ((0.8, 0.45, 0.3), 0.30), ((0.3, -0.85, 0.35), 0.22)):
        d = unit(d)
        detail += w * (n_fine @ d - n_mesh @ d)
    # Metal takes a painted sheen: a band where the plate turns up to the sky.
    up = n_fine[:, 2]
    sheen = metalness * (0.55 * smooth(0.25, 0.75, up) - 0.22 * smooth(0.1, -0.7, up))
    k = shade * np.clip(1 + detail + sheen, 0.25, 2.2)
    rgb = np.where((kind == GLOW)[:, None], rgb, rgb * k[:, None])
    light = np.clip(light * (0.42 + 0.58 * shade) * np.clip(1 + 0.8 * detail + 0.5 * sheen, 0.4, 1.8), 0, 1)
    return rgb, light


# The painted colours taken down to the level of the game's walls: open sky lights a figure to twice
# his picture, which bleached steel painted as bright as steel is.
DEEP = 0.62

METAL_OF = {b.IRON: 1.0, b.EDGE: 1.0, b.PLATE: 0.7, b.BRASS: 1.0, b.GUNMETAL: 0.8, b.MAIL: 0.5}


def look(part, p, n_mesh, solid):
    """What the texture says at points on the low mesh: (sRGB 0..1, kind, step 0..15)."""
    f = lambda q: part.f(q)[0]  # noqa: E731
    q = meet(f, p, n_mesh)
    n = slope(f, q, 0.12)
    m = part.f(q)[1]
    # Sharpness: how the distance bends round the point, at two sizes.
    sharp = np.zeros(len(q), dtype=F)
    d0 = f(q)
    for e, w in ((0.45, 0.6), (1.1, 0.4)):
        lap = -6 * d0
        for a in range(3):
            o = np.zeros(3, dtype=F)
            o[a] = e
            lap = lap + f(q + o) + f(q - o)
        sharp += w * lap / e
    sky = openness(solid, q, n)
    rgb, kind, light = colours(part, q, n, m, sharp, sky)
    metal = np.zeros(len(q), dtype=F)
    for k, a in METAL_OF.items():
        metal[m == k] = a
    metal[(kind == PLAIN) & (m == b.PLATE)] = 1.0
    rgb, light = lit(rgb, kind, light, n, n_mesh, sky, metal)
    # A step of the ramp a tone, the rounding hidden by a fine grain.
    grain = noise(q, 0.21, 5) - 0.5
    step = np.clip(np.rint(0.6 + 15.2 * light + 0.9 * grain), 0, 15).astype(np.uint8)
    out = srgb(rgb)
    out[kind != GLOW] *= DEEP
    return out, kind, step
