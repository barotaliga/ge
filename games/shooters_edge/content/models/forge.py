# forge: the one look of every model Shooter's Edge makes (STYLE.md beside this file), as the
# materials and the shared fittings a builder takes. A Forge wraps a weapon_kit Kit; a builder mixes
# no colour and draws no grip, stock, collar, rivet or round of ammunition of its own, so the set
# stays one smith's, and the warden's (../players/warden), whose iron, brass and leather these are.
#
# The frame is the kit's: +X right, +Y away (the muzzle's way), +Z up, metres. A long gun's grip is
# under the origin, its bore above it.
#
# ge:summary The forge style as code: palette, hulls, plates, straps, fittings, the seven ammunitions
# ge:keywords forge style palette materials iron steel leather wood brass paint hull plate strap
# ge:keywords rivets lashing crest slits band stock grip foregrip collar shell nail rocket cell
# ge:keywords cartridge slug bomb grenade
# ge:keywords ammunition builder blender one-look warden battle-worn
# ge:skill original-assets held-weapons
import math

import bmesh

import weapon_kit as wk

IRON = (0.064, 0.061, 0.062)
DARK = (0.034, 0.032, 0.033)
STEEL = (0.300, 0.290, 0.275)
BARE = (0.420, 0.398, 0.368)  # what paint and blacking wear through to
RUST = (0.150, 0.050, 0.018)
LEATHER = (0.088, 0.047, 0.025)
WOOD = (0.190, 0.098, 0.044)
CORD = (0.330, 0.275, 0.195)
BRASS = (0.430, 0.275, 0.095)
BORE = (0.006, 0.005, 0.005)
AMMO = {"shells": (0.330, 0.036, 0.022), "nails": (0.440, 0.245, 0.036),
        "rockets": (0.070, 0.104, 0.034), "cells": (0.040, 0.105, 0.270),
        "bullets": (0.420, 0.370, 0.270), "slugs": (0.150, 0.035, 0.115),
        "bombs": (0.070, 0.104, 0.034), "mines": (0.055, 0.185, 0.150),
        "charges": (0.055, 0.185, 0.150), "heavy": (0.115, 0.150, 0.200),
        "rifle": (0.215, 0.235, 0.050), "fuel": (0.440, 0.130, 0.018)}
GLOW = {"cells": (0.30, 0.68, 1.0), "bombs": (1.0, 0.36, 0.06), "mines": (1.0, 0.36, 0.06),
        "charges": (1.0, 0.36, 0.06), "fuel": (1.0, 0.42, 0.08)}


class Forge:
    def __init__(self, kit, ammo=None):
        """`ammo` (one of AMMO's, or None) is what the thing takes."""
        self.kit, self.kind = kit, ammo
        kit.uneven = 0.0016
        s = wk.surface
        bare = (0.30, 1.0)
        iron = {"wear": BARE, "wear_width": 0.0042, "chip_scale": 75, "bare": bare, "cavity": 0.75,
                "cast": 0.00012, "cast_scale": 600}
        self.iron = s("iron", IRON, mottle=0.34, mottle_scale=26, wear_amount=0.84, scratch=0.50,
                      dents=0.0022, rust=(RUST, 0.50), rough=0.48, metal=0.7, grime=0.55, **iron)
        self.dark = s("dark", DARK, mottle=0.28, mottle_scale=40, wear_amount=0.66, scratch=0.25,
                      dents=0.0012, rust=(RUST, 0.35), rough=0.55, metal=0.6, grime=0.35, **iron)
        self.steel = s("steel", STEEL, mottle=0.26, mottle_scale=30, streak=0.16, streak_axis="Y",
                       wear=(0.56, 0.54, 0.50), wear_amount=0.45, scratch=0.4, cavity=0.75,
                       rust=(RUST, 0.22), rough=0.34, metal=1.0, bare=(0.20, 1.0), grime=0.55)
        hide = {"mottle": 0.46, "mottle_scale": 55, "wear": (0.215, 0.135, 0.080), "wear_amount": 0.70,
                "wear_width": 0.0034, "chip_scale": 110, "cavity": 0.75, "rough": 0.66,
                "cast": 0.00025, "cast_scale": 620, "scratch": 0.4, "grime": 0.70}
        self.leather = s("leather", LEATHER, **hide)
        # Strips of it wound round what a hand holds: along the grip (Z) and along the gun (Y).
        self.wound = s("wound", LEATHER, wound=(68.0, "Z", 0.0012), **hide)
        self.wood = self.timber("Y")
        self.cord = s("cord", CORD, mottle=0.36, mottle_scale=40, weave=(300.0, "DIAGONAL"), cavity=0.85,
                      rough=0.95, grime=0.65)
        self.brass = s("brass", BRASS, mottle=0.25, wear=(0.62, 0.43, 0.17), wear_amount=0.5,
                       scratch=0.2, cavity=0.7, rough=0.36, metal=1.0, bare=(0.20, 1.0), grime=0.35)
        self.bore = s("bore", BORE, mottle=0.0, cavity=0.0, rough=1.0)
        if ammo:
            self.paint = s("paint_" + ammo, AMMO[ammo], mottle=0.30, mottle_scale=24, wear=BARE,
                           wear_amount=0.40, wear_width=0.0022, chip_scale=90, scratch=0.45,
                           cavity=0.80, rough=0.52, bare=(0.36, 1.0), skin=0.0004, dents=0.0018,
                           flake=(IRON, 0.72), grime=0.60)
            # The same on what is as small as a round of ammunition: less gone.
            self.fresh = s("fresh_" + ammo, AMMO[ammo], mottle=0.25, mottle_scale=60, wear=BARE,
                           wear_amount=0.45, wear_width=0.0014, chip_scale=200, cavity=0.75,
                           rough=0.48, bare=(0.36, 1.0), flake=(IRON, 0.48), grime=0.35)
        if ammo in GLOW:
            self.lamp = s("spark", GLOW[ammo], mottle=0.0, cavity=0.0, glow=0.55, rough=0.3)
            # Lightning shut in a jar: threads of it in dark glass.
            self.core = s("core", (0.020, 0.060, 0.130), mottle=0.45, mottle_scale=60, cavity=0.5,
                          glow=1.0, threads=(GLOW[ammo], 34.0, 1.0), rough=0.12)
            # The same in a cell as big as a box holds: fewer threads and thicker, read from afar.
            self.jar = s("jar", (0.020, 0.060, 0.130), mottle=0.45, mottle_scale=20, cavity=0.5,
                         glow=1.0, threads=(GLOW[ammo], 11.0, 1.0), rough=0.12)

    @staticmethod
    def jarred(glass, threads, fine):
        """Lightning of another colour than its cells' shut in a jar: the glass, the threads and how
        fine they are (more is finer)."""
        return wk.surface("jarred_%d" % fine, glass, mottle=0.45, mottle_scale=1.8 * fine, cavity=0.5,
                          glow=1.0, threads=(threads, fine, 1.0), rough=0.12)

    @staticmethod
    def timber(along):
        """Oiled wood, its grain along an axis: Y for what lies along the gun, Z for a haft."""
        return wk.surface("wood_" + along, WOOD, mottle=0.24, mottle_scale=16, streak=0.55,
                          streak_axis=along, streak_scale=900.0,
                          grain=((0.120, 0.060, 0.027), 420, along), wear=(0.300, 0.180, 0.095),
                          wear_amount=0.45, wear_width=0.004, scratch=0.25, cavity=0.70, rough=0.58,
                          bare=(0.75, 0.0), grime=0.60)

    # ── The casting ──

    def hull(self, name, rings, mat, bevel=0.003, rot=None, lean=(0.0, 0.0)):
        """A casting along Y with its long corners cut: rings (y, cx, cz, half x, half z, cut).
        `lean`: how far forward each ring leans, m a metre to the right and a metre up."""
        bm = bmesh.new()
        rows = []
        for y, cx, cz, hx, hz, cut in rings:
            c = min(cut, hx * 0.95, hz * 0.95)
            pts = [(hx, -hz + c), (hx, hz - c), (hx - c, hz), (-hx + c, hz), (-hx, hz - c),
                   (-hx, -hz + c), (-hx + c, -hz), (hx - c, -hz)]
            rows.append([bm.verts.new((cx + x, y + lean[0] * x + lean[1] * z, cz + z)) for x, z in pts])
        for a, b in zip(rows, rows[1:]):
            for k in range(8):
                n = (k + 1) % 8
                bm.faces.new((a[k], a[n], b[n], b[k]))
        bm.faces.new(rows[0])
        bm.faces.new(list(reversed(rows[-1])))
        if rot is not None:
            self.kit._place(bm, (0, 0, 0), rot)
        return self.kit._add(name, bm, mat, bevel)

    def block(self, name, y0, y1, cz, hx, hz, mat, cut=0.010, cx=0.0, nose=0.0, tail=0.0,
              bevel=0.003):
        """A straight hull from y0 to y1, its front `nose` and its back `tail` metres drawn in."""
        rings = []
        if tail > 0:
            rings.append((y0, cx, cz, hx - tail, hz - tail, max(cut - tail / 2, 0.002)))
        rings.append((y0 + tail, cx, cz, hx, hz, cut))
        rings.append((y1 - nose, cx, cz, hx, hz, cut))
        if nose > 0:
            rings.append((y1, cx, cz, hx - nose, hz - nose, max(cut - nose / 2, 0.002)))
        return self.hull(name, rings, mat, bevel)

    def plate(self, name, y0, y1, z0, z1, x, thick=0.007, cut=0.012, mat=None, rivets=True,
              both=True, rim=0.0055):
        """A plate on the side at `x` (and its mirror), its corners cut: a painted field let into a
        raised iron rim `rim` wide, a brass rivet in each corner (at each end when it is narrow).
        `mat`: what the field is of (None: the paint, or iron where nothing is painted)."""
        c = min(cut, (z1 - z0) * 0.45, (y1 - y0) * 0.45)

        def outline(d):
            k = c - d * 0.59  # the corner's own cut, so the rim is as wide there
            return [(y0 + d + k, z0 + d), (y1 - d - k, z0 + d), (y1 - d, z0 + d + k),
                    (y1 - d, z1 - d - k), (y1 - d - k, z1 - d), (y0 + d + k, z1 - d),
                    (y0 + d, z1 - d - k), (y0 + d, z0 + d + k)]

        for side in ((-1, 1) if both else (math.copysign(1, x),)):
            sx = side * abs(x)
            field = mat or (self.paint if self.kind else self.iron)
            if rim <= 0 or self.kit.light:
                self.kit.prism("%s_%d" % (name, side), outline(0.0), thick, field, x=sx, bevel=0.0018)
            else:
                self.kit.prism("%s_%d" % (name, side), outline(rim * 0.8), thick * 0.72, field, x=sx,
                               bevel=0.0)
                self.ring("%s_rim%d" % (name, side), outline(0.0), outline(rim), thick, sx, self.iron)
            if rivets:
                tall = z1 - z0 >= 0.040
                for k, y in enumerate((y0 + rim + 0.0085, y1 - rim - 0.0085)):
                    for dz in ((-1, 1) if tall else (0,)):
                        self.rivet("%s_r%d_%d_%d" % (name, side, k, dz > 0),
                                   (sx + side * thick * 0.36, y,
                                    (z0 + z1) / 2 + dz * ((z1 - z0) / 2 - rim - 0.0085)),
                                   "X" if side > 0 else "-X")

    def stud(self, name, loc, r):
        """A brass rivet's head as big as a chest's: a six-sided bead, half sunk where it stands."""
        self.kit.lathe(name, [(0, -r * 0.6), (r * 0.9, -r * 0.45), (r, 0), (r * 0.9, r * 0.45), (0, r * 0.6)],
                       loc, self.brass, axis="Z", sides=12, bevel=0.0)

    def ring(self, name, outer, inner, thick, x, mat, bevel=0.0013):
        """A flat ring between two outlines [(y, z)...] of as many points, `thick` across X at `x`."""
        bm = bmesh.new()
        loops = [[bm.verts.new((x + sx * thick / 2, y, z)) for y, z in line]
                 for sx, line in ((-1, outer), (1, outer), (1, inner), (-1, inner))]
        n = len(outer)
        for a, b in zip(loops, loops[1:] + loops[:1]):
            for k in range(n):
                bm.faces.new((a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]))
        return self.kit._add(name, bm, mat, bevel)

    def rivet(self, name, loc, axis="-X", r=0.0046, lean=None):
        """A brass rivet's round head standing out of a face along `axis`, or `lean` rad from
        upright (minus: to the left)."""
        if lean is not None:
            axis = "Z"
        sign = -1 if axis.startswith("-") else 1
        turn = {"Y": (0, 0, 0), "X": (0, 0, -math.pi / 2), "Z": (math.pi / 2, lean or 0, 0)}[axis[-1]]
        with self.kit.detail():
            self.kit.lathe(name, [(0, 0), (r, 0), (r * 0.86, r * 0.42 * sign),
                                  (r * 0.42, r * 0.66 * sign), (0, r * 0.70 * sign)], loc, self.brass,
                           axis[-1], 10, 0.0, turn, closed=True)

    def slits(self, name, y0, step, count, z, x, height=0.026, width=0.008, both=True):
        """Upright slits cut into the side at `x`, as in a helmet's face: dark, each in a low lip."""
        w, h = width / 2, height / 2
        for side in ((-1, 1) if both else (-1,)):
            for i in range(count):
                y = y0 + i * step
                hole = [(y - w, z - h + w * 0.7), (y, z - h), (y + w, z - h + w * 0.7),
                        (y + w, z + h - w * 0.7), (y, z + h), (y - w, z + h - w * 0.7)]
                self.kit.prism("%s_%d_%d" % (name, side, i), hole, 0.0016, self.bore,
                               x=side * abs(x), bevel=0.0)
                if not self.kit.light:
                    lip = [(y + (py - y) * (1 + 0.0050 / width), z + (pz - z) * (1 + 0.0050 / height))
                           for py, pz in hole]
                    self.ring("%s_lip%d_%d" % (name, side, i), lip, hole, 0.0044, side * abs(x),
                              self.iron, bevel=0.0009)

    def strap(self, name, y, cz, hx, hz, cut, width=0.020, cx=0.0, mat=None, rivets=True):
        """An iron strap riveted round the body (hx, hz: the body's own half sizes there)."""
        self.block(name, y - width / 2, y + width / 2, cz, hx + 0.0042, hz + 0.0042, mat or self.iron,
                   cut=cut, cx=cx, bevel=0.0018)
        if rivets:
            for side in (-1, 1):
                self.rivet("%s_s%d" % (name, side), (cx + side * (hx + 0.0042), y, cz),
                           "X" if side > 0 else "-X")
                if hx - cut > 0.012:
                    self.rivet("%s_t%d" % (name, side), (cx + side * (hx - cut) * 0.72, y,
                                                         cz + hz + 0.0042), "Z")

    def lashing(self, name, y0, y1, cz, hx, hz, cut, cx=0.0, strand=0.0052, mat=None, rot=None):
        """Cord wound round the body from y0 to y1, turn against turn, the ends tucked and left
        hanging on the left (`rot`: the turn of a hull stood upright, whose ends hang along it)."""
        mat = mat or self.cord
        if self.kit.light:
            self.hull(name, [(y, cx, cz, hx + 0.003, hz + 0.003, cut) for y in (y0, y1)], mat, bevel=0.0,
                      rot=rot)
            return
        turns = max(2, round((y1 - y0) / strand))
        step = (y1 - y0) / turns
        for i in range(turns):
            loose = 0.0009 * ((i * 5) % 4) / 3
            y = y0 + (i + 0.5) * step
            rings = []
            for t in (-1.0, -0.72, 0.0, 0.72, 1.0):
                up = step * 0.52 * math.sqrt(max(0.0, 1 - t * t)) * 1.5 + 0.0006 + loose
                rings.append((y + t * step * 0.52, cx, cz, hx + up, hz + up, cut + up * 0.4))
            self.hull("%s_%d" % (name, i), rings, mat, bevel=0.0, lean=(0.10, 0.05 - 0.03 * (i % 3)), rot=rot)
        r = step * 0.46
        if rot is not None:
            x = cx - hx - 0.0050
            for k, (dz, drop) in enumerate(((-0.004, 0.046), (0.005, 0.032))):
                self.kit.cable("%s_end%d" % (name, k), [
                    (x + 0.003, -cz + dz, y0 + 0.006), (x - 0.002, -cz + dz * 1.3, y0 - 0.002),
                    (x - 0.001, -cz + dz * 2.0, y0 - drop * 0.55), (x + 0.001, -cz + dz * 1.6, y0 - drop)],
                    r, mat, sides=6)
            return
        for k, (dy, drop) in enumerate(((0.30, 0.040), (0.62, 0.030))):
            y, x = y0 + dy * (y1 - y0), cx - hx - 0.0055
            low = cz - hz * 0.10
            self.kit.cable("%s_end%d" % (name, k), [
                (x + 0.004, y, low + 0.010), (x - 0.001, y + 0.001, low + 0.006),
                (x - 0.0025, y - 0.002, low - drop * 0.45), (x - 0.001, y + 0.003 * (1 - 2 * k), low - drop)],
                r, mat, sides=6)
        self.kit.lathe(name + "_knot", [(0, -0.0052), (0.0048, -0.0032), (0.0062, 0), (0.0048, 0.0032),
                                        (0, 0.0052)], (cx - hx - 0.0050, y0 + 0.46 * (y1 - y0),
                                                       cz - hz * 0.10 + 0.005), mat, sides=8, bevel=0.0)

    def wrap(self, name, y0, y1, cz, hx, hz, cut, cx=0.0, width=0.020, mat=None):
        """A leather strip wound round the body, each turn lapping over the one behind it."""
        mat = mat or self.leather
        if self.kit.light:
            self.block(name, y0, y1, cz, hx + 0.003, hz + 0.003, mat, cut=cut, cx=cx, bevel=0.0)
            return
        turns = max(2, round((y1 - y0) / width))
        step = (y1 - y0) / turns
        for i in range(turns):
            y = y0 + i * step
            more = 0.0007 * ((i * 3) % 2)
            self.hull("%s_%d" % (name, i), [
                (y - step * 0.10, cx, cz, hx + 0.0034 + more, hz + 0.0034 + more, cut + 0.001),
                (y + step * 0.10, cx, cz, hx + 0.0040 + more, hz + 0.0040 + more, cut + 0.001),
                (y + step * 1.02, cx, cz, hx + 0.0012, hz + 0.0012, cut)], mat, bevel=0.0009,
                lean=(0.14, 0.05 if i % 2 else 0.02))

    def buckle(self, name, y, cz, hx, hz, cut, width=0.022, cx=0.0, up=0.0):
        """A leather strap round the body, buckled on the left: an iron buckle at height `up` over the
        middle, its prong, and the strap's tongue hanging out under a keeper."""
        self.block(name, y - width / 2, y + width / 2, cz, hx + 0.0032, hz + 0.0032, self.leather,
                   cut=cut + 0.001, cx=cx, bevel=0.0011)
        if self.kit.light:
            return
        x, z, w = cx - hx - 0.0048, cz + up, width / 2
        self.kit.prism(name + "_tongue", [(y - w * 0.82, z + 0.008), (y - w * 0.82, z - 0.030),
                                          (y, z - 0.040), (y + w * 0.82, z - 0.030),
                                          (y + w * 0.82, z + 0.008)], 0.0030, self.leather, x=x + 0.0002,
                       bevel=0.0010)
        a, b, h = w + 0.0050, w + 0.0002, 0.0125
        self.ring(name + "_buckle", [(y - a, z - h), (y + a, z - h), (y + a, z + h), (y - a, z + h)],
                  [(y - b, z - h + 0.0044), (y + b, z - h + 0.0044), (y + b, z + h - 0.0044),
                   (y - b, z + h - 0.0044)], 0.0058, x - 0.0008, self.steel)
        self.kit.box(name + "_prong", (0.0030, 0.0036, 0.0230), (x - 0.0028, y, z + 0.0005), self.steel,
                     bevel=0.0008)
        self.block(name + "_keeper", y - w - 0.0012, y + w + 0.0012, z - 0.0215, 0.0042, 0.0036,
                   self.leather, cut=0.0012, cx=x + 0.0006, bevel=0.0008)

    def band(self, name, y, cz, hx, hz, cut, width=0.016, cx=0.0):
        """The ammunition's colour round the body (hx, hz: the body's own half sizes there)."""
        self.block(name, y - width / 2, y + width / 2, cz, hx + 0.0040, hz + 0.0040, self.paint,
                   cut=cut, cx=cx, bevel=0.0018)

    def studs(self, name, y, z, x, step=0.016, count=3):
        """A row of rivets along the left side."""
        for i in range(count):
            self.rivet("%s_%d" % (name, i), (-abs(x), y + i * step, z), "-X")

    def collar(self, name, y, z, bore, r, length=0.040, x=0.0, sides=28):
        """What every muzzle ends in: a forged iron collar swelling to its mouth, a steel lip."""
        self.kit.lathe(name, [(bore, y), (r * 0.84, y), (r * 0.96, y + 0.004), (r * 0.96, y + 0.010),
                              (r * 0.84, y + 0.014), (r * 0.88, y + length * 0.60),
                              (r * 1.04, y + length - 0.008), (bore, y + length - 0.008)], (x, 0, z),
                       self.iron, sides=sides, bevel=0.0010)
        self.kit.lathe(name + "_ring", [(bore, y + length - 0.008), (r * 1.06, y + length - 0.008),
                                        (r * 1.02, y + length), (bore, y + length)], (x, 0, z),
                       self.steel, sides=sides, bevel=0.0010)
        self.kit.cyl(name + "_bore", bore * 1.01, 0.002, (x, y + length - 0.018, z), self.bore,
                     sides=sides, bevel=0.0)

    def crest(self, name, y0, y1, z, hx, rivets=4, high=0.0105):
        """What the eye over the stock sees: the painted band of a helmet's brow laid along the top at
        `z`, a row of brass rivets down each side of it, and between them an iron crest, `high` and
        rounded, that swells at the eye's end and runs down thin to the front."""
        kit = self.kit
        self.block(name, y0, y1, z, hx, 0.0036, self.paint if self.kind else self.iron, cut=0.0022,
                   bevel=0.0014)
        for y in (y0, y1):  # an iron binding over each end
            self.block("%s_end%d" % (name, y > y0), y - 0.0045, y + 0.0045, z, hx + 0.0016, 0.0050,
                       self.iron, cut=0.0022, bevel=0.0012)
        for sx in (-1, 1):
            for i in range(rivets):
                y = y0 + (i + 0.5) * (y1 - y0) / rivets
                self.rivet("%s_r%d_%d" % (name, sx, i), (sx * hx * 0.70, y, z + 0.0036), "Z", r=0.0046)
        rings = []
        for t in (0.0, 0.03, 0.08, 0.16, 0.30, 0.50, 0.72, 0.90, 1.0):
            body = min(1.0, 0.22 + 5.6 * t) if t < 0.14 else 1.0 - 0.62 * ((t - 0.14) / 0.86) ** 1.4
            wide = hx * (0.12 + 0.20 * min(1.0, t * 8)) * (1 - 0.35 * t)
            tall = high * body
            rings.append((y0 - 0.006 + t * (y1 - y0 + 0.010), 0, z + 0.0020 + tall * 0.45, wide,
                          0.0022 + tall * 0.55, wide * 0.70))
        self.hull(name + "_crest", rings, self.iron, bevel=0.0010)

    def seam(self, name, y0, y1, x, z, lean, count, width=0.011):
        """An iron strip riveted along a sloping face: its middle at (x, z), `lean` rad from upright
        (minus: facing up and to the left)."""
        self.kit.box(name, (width, y1 - y0, 0.0036), (x, (y0 + y1) / 2, z), self.iron, bevel=0.0010,
                     rot=(0, lean, 0))
        for i in range(count):
            y = y0 + (i + 0.5) * (y1 - y0) / count
            self.rivet("%s_r%d" % (name, i), (x + math.sin(lean) * 0.0018, y, z + math.cos(lean) * 0.0018),
                       lean=lean)

    def tail(self, name, y, z, hx, hz):
        """The plate on a receiver's back, met by the eye when the weapon is held high: iron with
        the ammunition's paint in its field and a rivet at each end."""
        kit = self.kit
        if kit.light:  # behind the stock, and thinner than its picture's texels
            return
        kit.box(name, (2 * hx, 0.0050, 2 * hz), (0, y, z), self.iron, bevel=0.0014)
        with kit.detail():
            kit.box(name + "_field", (hx * 1.1, 0.0016, hz * 1.1), (0, y - 0.0028, z), self.paint if self.kind else self.iron,
                    bevel=0.0)
            for sx in (-1, 1):
                self.rivet("%s_r%d" % (name, sx), (sx * hx * 0.78, y - 0.0025, z), "-Y", r=0.0034)

    # ── The fittings a hand or a shoulder meets ──

    def grip(self, z=0.0):
        """The pistol grip under the body at `z` (its underside), its trigger and guard."""
        k = self.kit
        rings = [(-z - 0.004, 0, -0.034, 0.0170, 0.0220, 2.6)]
        for i in (0, 8) if k.light else range(9):  # ribs a finger apart, the grip leaning back as it goes down
            down = 0.012 + i * 0.0125
            grow = 0.0012 * math.sin(i * 1.3)
            rings.append((down - z, 0, -0.036 - 0.30 * down, 0.0160 + grow, 0.0205 + grow, 2.6))
        # Built lying along Y, then stood up: +Y becomes down, +Z away.
        k.loft("grip", rings, self.wound, sides=20, rot=(-math.pi / 2, 0, 0))
        low = 0.012 + 8 * 0.0125
        k.loft("grip_cap", [(low - z - 0.002, 0, -0.036 - 0.30 * low, 0.0188, 0.0236, 2.6),
                            (low - z + 0.010, 0, -0.039 - 0.30 * low, 0.0180, 0.0226, 2.6)], self.iron,
               sides=16, rot=(-math.pi / 2, 0, 0), bevel=0.0016)
        k.prism("guard", [(-0.022, z - 0.002), (0.044, z - 0.002), (0.044, z - 0.024),
                          (0.030, z - 0.044), (-0.004, z - 0.044), (-0.004, z - 0.037),
                          (0.026, z - 0.037), (0.037, z - 0.021), (0.037, z - 0.008),
                          (-0.022, z - 0.008)], 0.013, self.dark, bevel=0.0014)
        with k.detail():
            k.prism("trigger", [(0.006, z - 0.004), (0.015, z - 0.004), (0.011, z - 0.020),
                                (0.004, z - 0.031), (0.000, z - 0.029), (0.004, z - 0.018)],
                    0.007, self.steel, bevel=0.0009)

    def foregrip(self, y, z, length=0.112):
        """The upright grip under a fore-end at (y, z): leather wound round it, iron at both ends."""
        rings = []
        for i in (0, 8) if self.kit.light else range(9):
            grow = 0.0008 * math.sin(i * 1.7)
            rings.append((-(z - 0.010 - length * i / 8), 0, y, 0.0165 + grow, 0.0190 + grow, 2.3))
        self.kit.loft("foregrip", rings, self.wound, sides=20, rot=(-math.pi / 2, 0, 0))
        low = z - 0.010 - length
        self.kit.loft("foregrip_cap", [(-low - 0.006, 0, y, 0.0205, 0.0230, 2.3),
                                       (-low + 0.006, 0, y, 0.0190, 0.0215, 2.3)], self.iron, sides=16,
                      rot=(-math.pi / 2, 0, 0), bevel=0.0012)
        self.block("foregrip_clamp", y - 0.026, y + 0.026, z - 0.004, 0.020, 0.010, self.iron,
                   cut=0.005, bevel=0.002)

    def stock(self, y, z, length=0.200, drop=0.030, spread=0.040):
        """A wooden shoulder stock back from (y, z): narrow at the wrist and bound there with cord,
        deep at the butt, shod with iron."""
        end = y - length
        wrist = y - length * 0.36
        self.hull("stock", [(end, 0, z - drop - 0.008, 0.0195, 0.056, 0.012),
                            (y - length * 0.70, 0, z - drop * 0.80 - 0.004, 0.0185, 0.042, 0.011),
                            (wrist, 0, z - drop * 0.35, 0.0165, 0.024, 0.009),
                            (y + 0.012, 0, z, 0.0185, 0.0235, 0.009)], self.wood, bevel=0.0035)
        self.lashing("stock_cord", wrist - 0.018, wrist + 0.024, z - drop * 0.30, 0.0168, 0.0245, 0.009)
        self.block("stock_socket", y - 0.018, y + 0.014, z, 0.0215, 0.0265, self.iron, cut=0.010,
                   bevel=0.0022)
        self.block("butt", end - 0.012, end + 0.010, z - drop - 0.008, 0.0220, 0.059, self.iron,
                   cut=0.013, bevel=0.0030)
        for dz in (-0.030, 0.030):
            for side in (-1, 1):
                self.rivet("butt_r%d%d" % (dz > 0, side), (side * 0.0220, end, z - drop - 0.008 + dz),
                           "X" if side > 0 else "-X")

    def rail(self, y0, y1, z, hx=0.012):
        """The flat rail along the top, with its rear notch and front post."""
        self.block("top_rail", y0, y1, z, hx, 0.005, self.dark, cut=0.003, bevel=0.0012)
        with self.kit.detail():
            for sx in (-1, 1):
                self.kit.box("rear_sight_%d" % sx, (0.005, 0.012, 0.013),
                             (sx * 0.0075, y0 + 0.012, z + 0.010), self.steel, bevel=0.0010)
            self.kit.box("front_sight", (0.0045, 0.014, 0.015), (0, y1 - 0.012, z + 0.011),
                         self.steel, bevel=0.0010)

    def gear(self, name, loc, r, teeth, width, mat, axis="Y", bore=0.0, deep=0.12, bevel=0.0008,
             start=0.0):
        """A toothed wheel about `axis` ("X" or "Y") through `loc`, `width` thick, its teeth `deep` of
        its radius; `bore` its hole's radius (0: none), `start` rad to turn it by."""
        if self.kit.light and teeth > 8:
            teeth = max(8, teeth // 3)  # read as a cog from afar
        bm = bmesh.new()
        rim = []
        for i in range(teeth):
            for t, out in ((-0.30, 1.0 - deep), (-0.16, 1.0), (0.16, 1.0), (0.30, 1.0 - deep)):
                a = start + 2 * math.pi * (i + t) / teeth
                rim.append((r * out * math.cos(a), r * out * math.sin(a)))

        def at(along, u, v):
            return bm.verts.new((along, u, v) if axis == "X" else (v, along, u))

        faces = []
        for along in (-width / 2, width / 2):
            edge = [at(along, u, v) for u, v in rim]
            hole = [at(along, bore * u / math.hypot(u, v), bore * v / math.hypot(u, v))
                    for u, v in rim] if bore > 0 else None
            faces.append((edge, hole))
        (back, back_in), (front, front_in) = faces
        n = len(rim)
        for k in range(n):
            m = (k + 1) % n
            bm.faces.new((back[k], back[m], front[m], front[k]))
            if bore > 0:
                bm.faces.new((front[k], front[m], front_in[m], front_in[k]))
                bm.faces.new((back[m], back[k], back_in[k], back_in[m]))
                bm.faces.new((back_in[m], back_in[k], front_in[k], front_in[m]))
        if bore <= 0:
            bm.faces.new(front)
            bm.faces.new(list(reversed(back)))
        self.kit._place(bm, loc)
        return self.kit._add(name, bm, mat, bevel)

    # ── The ammunition, the same in a weapon and in its box ──

    def shell(self, name, loc, r, length, axis="Z", rot=None, sides=16):
        """A shell: red with a brass head, `loc` the middle of its head's end."""
        k = self.kit
        if k.light:  # its two ends out of sight, its head a cap with the primer's step
            k.lathe(name, [(r * 0.92, length * 0.95), (r * 0.92, length * 0.22)], loc, self.fresh,
                    axis=axis, sides=sides, bevel=0.0, rot=rot)
            k.lathe(name + "_head", [(0, length * 0.02), (r * 0.36, length * 0.02), (r * 0.44, 0),
                                     (r, 0), (r * 0.94, length * 0.24)], loc, self.brass, axis=axis,
                    sides=sides, bevel=0.0, rot=rot)
            return
        k.lathe(name, [(0, length), (r * 0.80, length), (r * 0.92, length * 0.95),
                       (r * 0.92, length * 0.22), (0, length * 0.22)], loc, self.fresh, axis=axis,
                sides=sides, bevel=0.0, rot=rot)
        k.lathe(name + "_head", [(0, length * 0.02), (r * 0.30, length * 0.02), (r * 0.34, length * 0.05),
                                 (r * 0.42, length * 0.05), (r * 0.46, 0), (r * 0.92, 0),
                                 (r, length * 0.02), (r, length * 0.06), (r * 0.94, length * 0.09),
                                 (r * 0.94, length * 0.24), (0, length * 0.24)], loc, self.brass,
                axis=axis, sides=sides, bevel=0.0, rot=rot)

    def nail(self, name, loc, r, length, axis="Z", rot=None, sides=12):
        """A nail: a steel shank, a flat head, a four-sided point's length; `loc` the head's end."""
        self.kit.lathe(name, [(0, 0), (r * 2.0, 0), (r * 2.0, r * 0.9), (r, r * 1.2),
                              (r, length - r * 4), (0, length)], loc, self.steel, axis=axis,
                       sides=sides, bevel=0.0, rot=rot)

    def rocket(self, name, loc, r, length, axis="Y", rot=None, sides=24):
        """A rocket's front: a green body, a steel ring, a blunt green nose with a steel tip."""
        k = self.kit
        k.lathe(name, [(0, length * 0.05), (r * 0.94, length * 0.05), (r, length * 0.08),
                       (r, length * 0.42), (0, length * 0.42)], loc, self.fresh,
                axis=axis, sides=sides, bevel=0.0, rot=rot)
        with k.detail():
            k.lathe(name + "_base", [(0, length * 0.02), (r * 0.30, length * 0.02), (r * 0.38, 0),
                                     (r * 0.86, 0), (r * 0.86, length * 0.06), (0, length * 0.06)], loc,
                    self.steel, axis=axis, sides=sides, bevel=0.0, rot=rot)
        k.lathe(name + "_ring", [(0, length * 0.42), (r * 1.06, length * 0.42),
                                 (r * 1.06, length * 0.52), (0, length * 0.52)], loc, self.steel,
                axis=axis, sides=sides, bevel=0.0, rot=rot)
        k.lathe(name + "_nose", [(0, length * 0.52), (r * 0.96, length * 0.52),
                                 (r * 0.80, length * 0.72), (r * 0.42, length * 0.90),
                                 (0, length * 0.90)], loc, self.fresh, axis=axis, sides=sides,
                bevel=0.0, rot=rot)
        k.lathe(name + "_tip", [(0, length * 0.88), (r * 0.44, length * 0.88), (r * 0.30, length),
                                (0, length)], loc, self.steel, axis=axis, sides=sides, bevel=0.0,
                rot=rot)

    def cell(self, name, loc, r, length, axis="Y", rot=None, sides=24):
        """A cell: a lit blue core between two dark caps with brass contacts, a blue ring at each."""
        k = self.kit
        cap = length * 0.17
        glass = self.core if r < 0.05 else self.jar
        k.lathe(name + "_core", [(0, cap), (r * 0.80, cap), (r * 0.80, length - cap),
                                 (0, length - cap)], loc, glass, axis=axis, sides=sides,
                bevel=0.0, rot=rot)
        for part, a, b in (("_foot", 0.0, cap), ("_cap", length - cap, length)):
            k.lathe(name + part, [(0, a), (r * 0.90, a), (r, a + cap * 0.25), (r, b - cap * 0.25),
                                  (r * 0.90, b), (0, b)], loc, self.dark, axis=axis, sides=sides,
                    bevel=0.0, rot=rot)
        k.lathe(name + "_mid", [(r * 0.78, length * 0.45), (r * 0.94, length * 0.45),
                                (r * 0.94, length * 0.55), (r * 0.78, length * 0.55)], loc,
                self.fresh, axis=axis, sides=sides, bevel=0.0, rot=rot)
        k.lathe(name + "_contact", [(0, length), (r * 0.45, length), (r * 0.38, length * 1.06),
                                    (0, length * 1.06)], loc, self.brass, axis=axis, sides=sides,
                bevel=0.0, rot=rot)

    def cartridge(self, name, loc, r, length, axis="Z", rot=None, sides=12):
        """A cartridge: a brass case with a rim and a shoulder, a bone-white bullet; `loc` the rim's
        end."""
        k = self.kit
        rim = [] if k.light else [(r, length * 0.04), (r * 0.80, length * 0.06), (r * 0.92, length * 0.09)]
        k.lathe(name, [(0, 0), (r, 0)] + rim + [(r * 0.90, length * 0.62), (r * 0.62, length * 0.70),
                                                (0, length * 0.70)], loc, self.brass, axis=axis, sides=sides, bevel=0.0, rot=rot)
        k.lathe(name + "_bullet", [(0, length * 0.68), (r * 0.58, length * 0.68), (r * (0.46 if k.light else 0.56), length * 0.80)] +
                ([] if k.light else [(r * 0.34, length * 0.93)]) + [(0, length)], loc, self.fresh, axis=axis,
                sides=sides, bevel=0.0, rot=rot)

    def slug(self, name, loc, r, length, axis="Z", rot=None, sides=16):
        """A slug: a steel dart standing out of a plum-coloured shoe with two brass rings; `loc` the
        shoe's end."""
        k = self.kit
        k.lathe(name, [(0, 0), (r * 0.90, 0), (r, length * 0.03), (r, length * 0.44), (r * 0.80, length * 0.50),
                       (0, length * 0.50)], loc, self.fresh, axis=axis, sides=sides, bevel=0.0, rot=rot)
        for i, t in enumerate((0.09, 0.34)):
            k.lathe("%s_ring%d" % (name, i), [(r * 0.8, length * t), (r * 1.08, length * t),
                                              (r * 1.08, length * (t + 0.06)), (r * 0.8, length * (t + 0.06))],
                    loc, self.brass, axis=axis, sides=sides, bevel=0.0, rot=rot)
        k.lathe(name + "_dart", [(0, length * 0.46), (r * 0.52, length * 0.46), (r * 0.52, length * 0.74),
                                 (r * 0.24, length * 0.90), (0, length)], loc, self.steel, axis=axis,
                sides=sides, bevel=0.0, rot=rot)

    def bomb(self, name, loc, r, length, axis="Y", rot=None, sides=20):
        """A pipe bomb: an iron pipe with a cap screwed on each end, the front one domed and painted,
        the back one flat with its fuse; a painted band about its middle; `loc` the back cap's end."""
        k = self.kit

        def turned(part, profile, mat):
            k.lathe(name + part, [(r * a, length * t) for a, t in profile], loc, mat, axis=axis, sides=sides,
                    bevel=0.0, rot=rot)

        turned("", [(0, 0.10), (0.80, 0.10), (0.80, 0.84), (0, 0.84)], self.steel)
        turned("_back", [(0, 0.02), (0.88, 0.02), (1.0, 0.05), (1.0, 0.21), (0.90, 0.24), (0, 0.24)], self.iron)
        turned("_band", [(0.7, 0.36), (0.90, 0.36), (0.90, 0.58), (0.7, 0.58)], self.fresh)
        turned("_ring", [(0.7, 0.68), (1.0, 0.68), (1.0, 0.76), (0.7, 0.76)], self.steel)
        turned("_nose", [(0, 0.75), (1.0, 0.75), (0.98, 0.84), (0.80, 0.93), (0.45, 0.985), (0, 1.0)],
               self.fresh)

    # ── Loading it ──

    def reload(self, rest, trips, tilt, opens=None, far=(-0.15, 0.06, -0.36)):
        """The `reload` clip: the weapon tilted to the eye, `opens` ({part: (offset, turn)}) opened,
        and the left hand's trips from its hold at `rest` out of sight to `far` and back with fresh
        ammunition, all of it as it was at the end. The hand holds the anchor "support". A trip:

        part   the moving part it brings
        at     where the hand is with the part home (the built frame)
        way    from there, where it comes in from
        takes  it takes the spent one away first; else `part` is a spare kept inside the weapon
               (small until the hand has it, gone again once it is in)
        turn   the hand's own turn while it brings it, for the arm's ease (rad)
        seat   a spare's place when it is in, from its place at rest

        `tilt` is the body's (offset, turn)."""
        def sub(a, b):
            return tuple(x - y for x, y in zip(a, b))

        def add(a, b):
            return tuple(x + y for x, y in zip(a, b))

        self.kit.carried("hand_l", *[t["part"] for t in trips if not t.get("takes")])
        zero, small = (0, 0, 0), 0.02
        hand, clip = [(0.0, zero, zero)], {}
        t = 0.12
        hand.append((t, zero, zero))
        for trip in trips:
            home = sub(trip["at"], rest)
            away, near = sub(far, trip["at"]), trip["way"]
            seat, turn = trip.get("seat", zero), trip.get("turn", zero)
            part = [(0.0, zero, zero, 1.0)]
            if trip.get("takes"):
                hand += [(t + 0.14, home, turn), (t + 0.18, home, turn),
                         (t + 0.26, add(home, near), turn)]
                part += [(t + 0.18, zero, zero, 1.0), (t + 0.26, near, zero, 1.0)]
                t += 0.26
            else:
                part += [(0.02, zero, zero, small), (t + 0.10, add(seat, away), zero, small)]
            t += 0.18
            hand += [(t, add(home, away), turn), (t + 0.05, add(home, away), turn),
                     (t + 0.23, add(home, near), turn), (t + 0.32, home, turn),
                     (t + 0.36, home, turn)]
            size = 1.0 if trip.get("takes") else small
            part += [(t, add(seat, away), zero, size), (t + 0.05, add(seat, away), zero, 1.0),
                     (t + 0.23, add(seat, near), zero, 1.0), (t + 0.32, seat, zero, 1.0)]
            t += 0.36
            if not trip.get("takes"):
                part += [(t, seat, zero, small)]
            clip[trip["part"]] = part
        shut = t
        end = t + 0.26
        hand += [(t + 0.18, zero, zero), (end, zero, zero)]
        for trip in trips:
            part = clip[trip["part"]]
            if not trip.get("takes"):
                part += [(end - 0.04, zero, zero, small)]
            part += [(end, zero, zero, 1.0)]
        clip["support"] = hand
        clip["body"] = [(0.0, zero, zero), (0.16, *tilt), (shut + 0.02, *tilt), (end, zero, zero)]
        for name, there in (opens or {}).items():
            clip[name] = [(0.0, zero, zero), (0.08, zero, zero), (0.22, *there), (shut, *there),
                          (shut + 0.16, zero, zero), (end, zero, zero)]
        self.kit.clip("reload", clip)
