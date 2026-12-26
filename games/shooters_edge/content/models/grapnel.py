# THE GRAPNEL AND ITS CHAIN, the same on the gun (view/grapple), in other players' hands (arms) and in
# the air (shots): a square iron shank with a spear's point to bite with, four flat claws forged back
# from under it, a ring behind that the chain is shackled to; and the chain, oval links of round iron,
# each a quarter turn from the last.
#
# ge:summary The grapnel and its chain, shared by the held grapple, the carried one and the one in flight
# ge:keywords grapnel hook claws fluke chain links shackle grapple forge builder blender
# ge:skill original-assets held-weapons
import math

import weapon_kit as wk

# A claw's outline, (along the shank from where the point begins, out from the axis), once round.
CLAW = ((0.004, 0.006), (0.012, 0.026), (0.006, 0.052), (-0.014, 0.074), (-0.046, 0.088), (-0.036, 0.074),
        (-0.030, 0.071), (-0.022, 0.052), (-0.022, 0.034), (-0.032, 0.020), (-0.046, 0.006))


def claw(s, name, at, turn, size, mat, rough):
    """One claw stood out from the axis at `at` along the direction `turn` (rad) in X, Z: a flat iron,
    thick at the root and hammered thin at its tip."""
    import bmesh
    x, y, z = at
    c, d = math.cos(turn), math.sin(turn)
    bm = bmesh.new()
    sides = []
    for t in (-0.5, 0.5):
        row = []
        for along, out in CLAW:
            thick = size * (0.0150 - 0.0085 * out / 0.088)
            row.append(bm.verts.new((x + c * out * size - d * thick * t, y + along * size, z + d * out * size + c * thick * t)))
        sides.append(row)
    n = len(CLAW)
    bm.faces.new(sides[0])
    bm.faces.new(list(reversed(sides[1])))
    for k in range(n):
        bm.faces.new((sides[0][k], sides[1][k], sides[1][(k + 1) % n], sides[0][(k + 1) % n]))
    bmesh.ops.triangulate(bm, faces=bm.faces, quad_method="BEAUTY", ngon_method="BEAUTY")
    bmesh.ops.join_triangles(bm, faces=bm.faces, angle_face_threshold=0.01, angle_shape_threshold=3.0)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    s.kit._add(name, bm, mat, 0.0 if rough else 0.0016)


def grapnel(s, name, at, size=1.0, shank=0.150, far=False):
    """Its point forward (+Y), the point's root at `at`; `shank` long behind it, before `size`. `far`: seen
    from a way off, its claws' and bands' edges sharp and its ring as a light build's."""
    x, y, z = at
    rough = s.kit.light

    def ring(d, half, cut=0.35):
        return (y + d * size, x, z, half * size, half * size, half * cut * size)

    s.hull(name + "_shank", [ring(-shank, 0.0085), ring(-0.030, 0.0105), ring(0.004, 0.0120)], s.iron,
           bevel=0.0 if rough else 0.0012)
    s.hull(name + "_point", [ring(0.0, 0.0150), ring(0.010, 0.0160), ring(0.030, 0.0105), ring(0.066, 0.0010)],
           s.steel, bevel=0.0 if rough else 0.0010)
    for i in range(4):
        claw(s, "%s_claw%d" % (name, i), (x, y, z), math.pi / 4 + i * math.pi / 2, size, s.steel if i % 2 else s.iron, rough or far)
    # What holds the claws to the shank: two iron rings shrunk on.
    for i, d in enumerate((-0.040, -0.054)):
        s.hull("%s_band%d" % (name, i), [ring(d - 0.0045, 0.0165, 0.6), ring(d + 0.0045, 0.0165, 0.6)],
               s.brass if i else s.dark, bevel=0.0 if rough or far else 0.0010)
    link(s, name + "_ring", (x, y - (shank + 0.010) * size, z), (0, 1, 0), 0.0, 0.034 * size, 0.0052 * size, wide=0.8, light=rough or far)


def link(s, name, at, along, turn, long, wire, wide=0.62, mat=None, light=None):
    """One oval link of a chain, its middle at `at`, its length along `along` (in the Y, Z plane), lying
    flat at `turn` 0 and turned about its length by it (rad); `long` outside, `wire` its iron's radius."""
    ay, az = along[1], along[2]
    reach = math.hypot(ay, az)
    ay, az = ay / reach, az / reach
    c, d = math.cos(turn), math.sin(turn)
    half, across = long / 2 - wire, long * wide / 2 - wire
    light = s.kit.light if light is None else light
    turns = 8 if light else 12
    points = []
    for k in range(turns + 1):
        a = 2 * math.pi * (k + 0.5) / turns
        u = half * math.copysign(abs(math.sin(a)) ** 0.8, math.sin(a))
        v = across * math.copysign(abs(math.cos(a)) ** 0.8, math.cos(a))
        side, up = v * c, v * d  # across: along X, and square to X and to the chain
        points.append((at[0] + side, at[1] + ay * u - az * up, at[2] + az * u + ay * up))
    if light:  # a square wire, turned smooth: twelve links must stay under a rocket's triangles
        import bmesh
        bm = bmesh.new()
        wk._sweep(bm, [(wk.Vector(p), wire, wire) for p in points], 4)
        s.kit._add(name, bm, mat or s.steel, 0.0, angle=100.0)
    else:
        s.kit.cable(name, points, wire, mat or s.steel, sides=6)


def chain(s, name, start, end, count, wire, mat=None, light=None):
    """`count` links from `start` to `end`, x the same at both; each reaches into the next."""
    way = [b - a for a, b in zip(start, end)]
    pitch = math.sqrt(sum(w * w for w in way)) / count
    for i in range(count):
        at = [a + w * (i + 0.5) / count for a, w in zip(start, way)]
        link(s, "%s%d" % (name, i), at, way, (i % 2) * math.pi / 2, pitch + 3.4 * wire, wire, mat=mat, light=light)
