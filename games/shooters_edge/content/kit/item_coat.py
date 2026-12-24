# The surface of the things a player picks up: what any point of a sculpt is made of and what use did
# to it, worked out from the sculpt itself (its material, how sharp it is there, how open it lies)
# and noise. A colour, how rough and how metal it is, the light it gives off, and a height in
# centimetres for what the sculpt is too coarse to hold: rings, weave, grain, chips, scratches.
# Nothing is drawn by hand or read from a picture. The palette is kit/palette.py's, the warden's own.
#
# ge:summary The pick-up items' surface from their sculpt: colour, roughness, metal, height, ember
# ge:keywords item pickup health armour texture paint wear rust chip mail weave leather wood glass ember pbr
# ge:skill original-assets assets textures

import numpy as np

import fittings as s
from light import openness, sharpness
from palette import BARE, DULL, MUD, RUST, SOOT, mix, tone
from sdf import cloud, meet, noise, slope, smooth, unit

F = np.float32

PLAIN = tone((0.090, 0.070, 0.048))  # paint and cloth nobody dyed
# The coal and the flame: the fire behind the warden's visor.
COAL, FLAME = tone((0.95, 0.11, 0.010)), tone((1.0, 0.36, 0.055))


class Coat:
    """The surface at N points, filled in a material at a time."""

    def __init__(self, n):
        self.rgb = np.zeros((n, 3), dtype=F)
        self.rough = np.full(n, 0.8, dtype=F)
        self.metal = np.zeros(n, dtype=F)
        self.high = np.zeros(n, dtype=F)
        self.glow = np.zeros((n, 3), dtype=F)


def scratches(p, mid, seed):
    """0..1 on long thin scratches running a few ways across."""
    out = np.zeros(len(p), dtype=F)
    for i, d in enumerate(((0.3, 0.8, 0.5), (0.7, -0.5, 0.5), (0.1, 0.4, -0.9))):
        d = unit(d)
        q = p - np.outer(p @ d, d) * 0.965
        line = np.abs(noise(q, 1.1, seed + 7 + i) - 0.5)
        out = np.maximum(out, smooth(0.030, 0.008, line) * smooth(0.50, 0.64, cloud(p, 6.0, seed + 11 + i, 2)))
    return out


def coat(part, p, n, m, sharp, sky):
    c = Coat(len(p))
    seed = sum(map(ord, part.name)) % 97
    big, mid = cloud(p, 13.0, seed), cloud(p, 4.5, seed + 1)
    fine, grit = noise(p, 0.9, seed + 2), noise(p, 0.4, seed + 3)
    ridge = smooth(0.10, 0.75, sharp + 0.5 * (mid - 0.5))
    groove = smooth(0.05, 0.7, -sharp + 0.3 * (mid - 0.5))
    scratch = scratches(p, mid, seed)
    dye = PLAIN if part.dye is None else part.dye
    coal, flame = part.burns or (COAL, FLAME)

    def metal(on, base, bright, rusty, rough=0.58):
        worn = np.clip(0.45 * (mid[on] - 0.40) + 0.14 * (fine[on] - 0.5) + 0.75 * ridge[on] + 0.45 * scratch[on], 0, 1)
        r = smooth(0.50, 0.72, big[on] * 0.55 + mid[on] * 0.45 + 0.20 * groove[on] - 0.18 * ridge[on] + rusty)
        r = r * (0.55 + 0.45 * grit[on])
        rgb = mix(mix(base, bright, worn), RUST * (0.55 + 0.6 * fine[on])[:, None], 0.85 * r)
        c.rgb[on] = mix(rgb, SOOT, 0.55 * groove[on])
        c.rough[on] = np.clip(rough - 0.16 * worn + 0.10 * (mid[on] - 0.5) + 0.45 * r + 0.25 * groove[on], 0.32, 0.95)
        c.metal[on] = np.clip(1 - 0.85 * r - 0.35 * groove[on], 0, 1)
        c.high[on] = 0.030 * (fine[on] - 0.5) * (1 - ridge[on]) - 0.045 * scratch[on] + 0.055 * r * grit[on]

    for k in np.unique(m):
        on = m == k
        q = p[on]
        if k == s.IRON:
            metal(on, DULL * 1.35, BARE * 1.35, 0.04)
        elif k == s.EDGE:
            metal(on, DULL * 2.6, BARE * 1.75, -0.06, 0.50)
        elif k == s.GUNMETAL:
            metal(on, tone((0.060, 0.062, 0.070)), BARE * 1.3, -0.10, 0.50)
        elif k == s.BRASS:
            metal(on, tone((0.300, 0.165, 0.045)), tone((0.720, 0.470, 0.170)), -0.30, 0.44)
            c.rgb[on] = mix(c.rgb[on], tone((0.050, 0.062, 0.036)), 0.55 * groove[on] + 0.22 * smooth(0.55, 0.75, big[on]))
        elif k == s.MAIL:
            # Rings, each row set over by half: a wire's round top and the dark between.
            a = np.arctan2(q[:, 1], q[:, 0]) * 17.0
            limb = np.abs(q[:, 1]) > 27  # down the arms the rows run round the sleeve
            a = np.where(limb, np.arctan2(q[:, 2] - 48, q[:, 0]) * 9.0, a) / 1.7
            row = np.where(limb, np.abs(q[:, 1]) * 1.05, q[:, 2]) / 1.45
            u = np.hypot((a + 0.5 * (np.floor(row) % 2)) % 1.0 - 0.5, (row % 1.0 - 0.5) * 0.92)
            wire = smooth(0.20, 0.04, np.abs(u - 0.36))
            metal(on, DULL * 2.1, BARE * 1.5, 0.00, 0.54)
            c.rgb[on] = mix(SOOT * 0.8, c.rgb[on], wire)
            c.metal[on] *= wire
            c.rough[on] = np.maximum(c.rough[on], 0.85 * (1 - wire))
            c.high[on] = 0.34 * wire
        elif k in (s.LEATHER, s.STRAP, s.SOLE):
            base = tone((0.105, 0.050, 0.023)) if k == s.LEATHER else tone((0.062, 0.034, 0.020))
            crease = smooth(0.07, 0.0, np.abs(cloud(q, 2.6, seed + 21, 3) - 0.5))
            rgb = base * (0.62 + 0.70 * mid[on] + 0.22 * (grit[on] - 0.5))[:, None]
            rgb = mix(rgb, tone((0.195, 0.108, 0.055)), 0.50 * ridge[on] + 0.22 * scratch[on])
            c.rgb[on] = mix(rgb, SOOT, 0.30 * crease + 0.55 * groove[on])
            c.rough[on] = np.clip(0.60 - 0.16 * ridge[on] + 0.18 * (mid[on] - 0.5) + 0.20 * groove[on], 0.35, 0.95)
            c.high[on] = 0.050 * (grit[on] - 0.5) - 0.085 * crease - 0.040 * scratch[on]
        elif k == s.WOOD:
            # Boards run upright; their grain is long and thin, split here and there.
            g = cloud(q * tone((1, 1, 0.09)), 1.5, seed + 71, 3)
            split = smooth(0.035, 0.0, np.abs(cloud(q * tone((1, 1, 0.05)), 3.4, seed + 72, 2) - 0.5))
            rgb = tone((0.170, 0.090, 0.042)) * (0.45 + 0.95 * g + 0.25 * (mid[on] - 0.5))[:, None]
            rgb = mix(rgb, tone((0.260, 0.165, 0.090)), 0.45 * ridge[on] + 0.25 * scratch[on])
            c.rgb[on] = mix(rgb, SOOT, 0.55 * split + 0.55 * groove[on])
            c.rough[on] = np.clip(0.78 - 0.12 * ridge[on] + 0.12 * split, 0.4, 0.95)
            c.high[on] = 0.09 * (g - 0.5) - 0.10 * split
        elif k == s.WRAP:
            u, w = q @ unit((0.10, 0.98, 0.08)), q @ unit((0.65, -0.1, 0.75))
            weave = np.sin(u * 5.2) * np.sin(w * 5.2)
            rgb = tone((0.430, 0.345, 0.225)) * (0.58 + 0.62 * mid[on] + 0.09 * weave)[:, None]
            old = smooth(0.56, 0.68, cloud(q, 5.0, seed + 41)) * smooth(0.62, 0.50, big[on])
            rgb = mix(rgb, tone((0.150, 0.026, 0.014)), 0.62 * old)
            c.rgb[on] = mix(rgb, SOOT * 2, 0.45 * groove[on])
            c.rough[on] = 0.95
            c.high[on] = 0.070 * weave
        elif k == s.DARK:
            c.rgb[on] = tone((0.010, 0.009, 0.008))
            c.rough[on] = 0.95
        elif k == s.GLASS:
            c.rgb[on] = mix(tone((0.050, 0.016, 0.008)), tone((0.120, 0.085, 0.055)), 0.55 * smooth(0.55, 0.8, mid[on]))
            c.rough[on] = 0.10 + 0.30 * smooth(0.55, 0.8, mid[on])
        elif k == s.WAX:
            c.rgb[on] = tone((0.120, 0.014, 0.010)) * (0.7 + 0.7 * mid[on])[:, None]
            c.rough[on] = 0.38 + 0.2 * fine[on]
            c.high[on] = 0.05 * fine[on]
        elif k == s.GLOW:
            # A fire seen in thick glass: slow tongues over coals, dying toward the edge the eye skims.
            roil = cloud(q * tone((1, 1, 0.55)), part.roil, seed + 31, 3)
            hot = smooth(0.40, 0.74, roil)
            c.glow[on] = mix(tone(coal) * 0.42, tone(flame), hot) * (0.55 + 0.45 * hot)[:, None]
            if part.burns:
                c.rgb[on] = mix(tone(coal) * 0.32, tone(flame) * 0.62, hot)
            else:
                c.rgb[on] = mix(tone((0.30, 0.040, 0.010)), tone((0.62, 0.22, 0.050)), hot)
            c.rough[on] = 0.10 + 0.05 * mid[on]
        elif k == s.PLATE:
            # Paint over iron, chipped along every edge and worn off in patches.
            chip = smooth(0.42, 0.50, 0.55 * ridge[on] + 0.42 * smooth(0.55, 0.72, cloud(q, 3.2, seed + 61)) + 0.55 * scratch[on]
                          + 0.25 * smooth(0.60, 0.74, cloud(q, 1.3, seed + 62)))
            metal(on, DULL * 1.6, BARE * 1.4, part.rust)
            if part.dye is not None:
                l = 0.92 + 0.75 * (mid[on] - 0.45) + 0.25 * (fine[on] - 0.5) - 0.60 * groove[on] - 0.55 * smooth(0.42, 0.72, big[on])
                paint = dye * np.clip(l, 0.18, 1.6)[:, None]
                c.rgb[on] = mix(paint, c.rgb[on], chip)
                c.metal[on] *= chip
                dull = 0.52 + 0.22 * (mid[on] - 0.5) + 0.2 * groove[on]
                c.rough[on] = dull + (c.rough[on] - dull) * chip
                c.high[on] = c.high[on] * chip + 0.085 * (1 - chip)
        elif k in (s.QUILT, s.COWL, s.TROUSER):
            u, w = q @ unit((0.15, 0.75, 0.65)), q @ unit((0.2, -0.65, 0.75))
            weave = np.sin(u * 4.6) * np.sin(w * 4.6)
            l = 0.95 + 0.9 * (mid[on] - 0.45) + 0.10 * weave + 0.4 * ridge[on] - 0.65 * groove[on] - 0.5 * smooth(0.45, 0.72, big[on])
            c.high[on] = 0.050 * weave
            if k == s.QUILT:
                # Sewn in upright channels, stuffed, a row of stitches down each seam.
                a = np.arctan2(q[:, 1], q[:, 0]) * 4.2
                x = np.abs((a % 1.0) - 0.5) * 2
                stitch = smooth(0.80, 0.90, x) * smooth(0.25, 0.45, np.abs((q[:, 2] * 0.55 % 1.0) - 0.5))
                l = l - 0.45 * smooth(0.72, 0.98, x) + 0.35 * stitch
                c.high[on] += 0.75 * np.sqrt(np.clip(1 - x * x, 0, 1))
            c.rgb[on] = dye * np.clip(l, 0.15, 1.8)[:, None]
            c.rough[on] = 0.95
    # What has stood on the ground carries some of it.
    low = smooth(16, 1, p[:, 2] + 9 * (mid - 0.5)) * smooth(0.34, 0.66, mid) * (m != s.GLOW)
    c.rgb = mix(c.rgb, MUD * (0.8 + 0.7 * fine)[:, None], 0.60 * low)
    c.rough = c.rough + (0.92 - c.rough) * 0.70 * low
    c.metal = c.metal * (1 - 0.80 * low)
    # Ember light caught by what stands round it is the mesh's own light in a game; the colour keeps
    # only how open a point lies, and only some of that, for a look that draws nothing else.
    c.rgb = np.where((m == s.GLOW)[:, None], c.rgb, c.rgb * (0.50 + 0.50 * smooth(0.03, 0.75, sky))[:, None])
    return c


def look(part, p, n_mesh, solid):
    """The surface at points on the low mesh: (Coat, the sculpt's normals there, openness 0..1)."""
    f = lambda q: part.f(q)[0]  # noqa: E731
    q = meet(f, p, n_mesh)
    n = slope(f, q, 0.12)
    m = part.f(q)[1]
    sky = openness(solid, q, n)
    return coat(part, q, n, m, sharpness(f, q), sky), n, sky
