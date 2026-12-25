# The axe's builder (held weapon 1), in the forge style (../../STYLE.md): the warden's bearded axe. A
# wooden haft, its grip wound with leather like every gun's, rope under the head, a black iron wedge
# of a blade ground bright along its edge with a plate riveted on each cheek, a square spike behind.
# It takes no ammunition, so it carries no paint. Built upright (+Z up, the edge toward -Y), then
# turned to how a hand holds it low and ready: spun until the blade's face shows and its edge is to
# the left, leant forward and in toward the middle of the view, and turned round into the kit's
# frame (the edge toward +Y, away from the eye). At rest the head stands in the lower half of the
# view, right of the middle, and the hand is under the picture (`WeaponLook::offset_m`).
#
# THE CLIP `fire` is the blow, led by the arm: the axe and the arm turn together about the right
# shoulder, raised into view to the right, then brought down and across to strike low on the left,
# and back to rest by the time the next blow may fall (refire 0.5 s); the body turns into the blow
# and the shoulder goes down and back with it, so the sleeve's cut end stays out of the picture.
# The wrist stays as it holds; the elbow bends by IK.
#
# ge:summary The axe's Blender builder: the bearded axe's haft, grip, blade, plates and spike, the blow's clip
# ge:keywords shooters-edge axe melee bearded-axe forge builder blender shaft blade spike clip
# ge:skill held-weapons original-assets
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, ".."), os.path.join(HERE, "..", "..")]

from mathutils import Matrix  # noqa: E402

import ge_asset  # noqa: E402
import forge  # noqa: E402
import weapon_kit as wk  # noqa: E402

SIZE = 0.74  # drawn as a 0.75 m axe, built as a 0.55 m one
UP = (math.pi / 2, 0, 0)  # a hull along Y stood up along Z: its z is then minus Y

# Held low and ready: spun so the blade's face shows, leant forward and in toward the view's middle.
HOLD = (Matrix.Rotation(math.pi, 4, "Z") @ Matrix.Rotation(0.34, 4, "Y") @
        Matrix.Rotation(0.32, 4, "X") @ Matrix.Rotation(1.15, 4, "Z"))


# The edge from its horn to its beard (y, z), and how deep the stone has ground it back from there.
EDGE = [(-0.141, 0.772), (-0.155, 0.730), (-0.163, 0.680), (-0.164, 0.630), (-0.158, 0.580),
        (-0.146, 0.532), (-0.127, 0.498)]
GROUND = (0.004, 0.017, 0.023, 0.025, 0.023, 0.017, 0.004)
NICKS = {7: 0.0026, 16: 0.0017, 24: 0.0034, 25: 0.0012, 34: 0.0020}  # which step, how deep, m


def edge_lines(light):
    """The edge and the line its bevel starts at, as smooth curves: [(y, z)] each, horn to beard."""
    per = 1 if light else 7
    outer, inner = [], []
    for i in range(len(EDGE) - 1):
        a, b, c, d = (EDGE[min(max(i + k, 0), len(EDGE) - 1)] for k in (-1, 0, 1, 2))
        for step in range(per):
            t = step / per
            p = [0.5 * (2 * b[k] + (c[k] - a[k]) * t + (2 * a[k] - 5 * b[k] + 4 * c[k] - d[k]) * t * t +
                        (3 * b[k] - a[k] - 3 * c[k] + d[k]) * t ** 3) for k in (0, 1)]
            deep = GROUND[i] + (GROUND[i + 1] - GROUND[i]) * t
            nick = 0.0 if light else NICKS.get(i * per + step, 0.0)
            outer.append((p[0] + nick, p[1]))
            inner.append((p[0] + deep, p[1] + (0.640 - p[1]) * 0.03))
    outer.append(EDGE[-1])
    inner.append((EDGE[-1][0] + GROUND[-1], EDGE[-1][1] + (0.640 - EDGE[-1][1]) * 0.03))
    return outer, inner


def head_width(y, z):
    """The blade's thickness at a point of its outline: the socket's cheeks, then a wedge that thins
    outward to where its bevel starts."""
    k = min(1.0, max(0.0, (math.hypot(y, z - 0.640) - 0.050) / 0.090))
    return 0.034 + (0.0105 - 0.034) * k ** 0.80


def parts(kit):
    s = forge.Forge(kit)
    # Black from the fire, and bright where the stone has been.
    black = wk.surface("black_steel", forge.IRON, mottle=0.30, mottle_scale=30, wear=forge.BARE,
                       wear_amount=0.75, wear_width=0.0035, chip_scale=80, cavity=0.60, rough=0.42,
                       metal=1.0, bare=(0.24, 1.0), scratch=0.6, dents=0.0024,
                       rust=(forge.RUST, 0.45), grime=0.50)
    ground = wk.surface("ground_steel", (0.44, 0.425, 0.40), mottle=0.22, mottle_scale=60,
                        streak=0.30, streak_axis="Y", streak_scale=900.0, wear=(0.66, 0.64, 0.60),
                        wear_amount=0.60, wear_width=0.0016, chip_scale=160, cavity=0.40, rough=0.27,
                        metal=1.0, bare=(0.15, 1.0), scratch=0.9, rust=(forge.RUST, 0.16),
                        grime=0.22)
    s.hull("shaft", [(0.206, 0, 0, 0.0125, 0.0170, 0.006), (0.360, 0.001, 0, 0.0118, 0.0160, 0.006),
                     (0.500, 0, 0, 0.0132, 0.0174, 0.006), (0.740, 0, 0, 0.0135, 0.0180, 0.006)],
           s.timber("Z"), rot=UP)
    rings = [(0.012, 0, 0, 0.0150, 0.0200, 2.6)]
    for i in (0, 14) if kit.light else range(15):
        grow = 0.0010 * math.sin(i * 1.3)
        rings.append((0.018 + i * 0.0135, 0, 0, 0.0155 + grow, 0.0205 + grow, 2.6))
    kit.loft("grip", rings, s.wound, sides=20, rot=UP)
    s.hull("butt", [(-0.006, 0, 0, 0.0170, 0.0220, 0.007), (0.014, 0, 0, 0.0190, 0.0240, 0.008)],
           s.steel, rot=UP)
    s.hull("grip_ring", [(0.208, 0, 0, 0.0180, 0.0230, 0.008), (0.222, 0, 0, 0.0180, 0.0230, 0.008)],
           s.iron, bevel=0.0018, rot=UP)
    s.lashing("cord", 0.524, 0.566, 0, 0.0170, 0.0184, 0.006, rot=UP)
    # The head: the socket, the wedge, the spike.
    s.hull("socket", [(0.572, 0, 0, 0.0215, 0.0290, 0.009), (0.728, 0, 0, 0.0215, 0.0290, 0.009)],
           s.iron, rot=UP)
    outer, inner = edge_lines(kit.light)
    kit.prism("blade", [(-0.022, 0.600), (-0.022, 0.704), (-0.055, 0.708), (-0.092, 0.728)] + inner +
              [(-0.104, 0.556), (-0.078, 0.584), (-0.050, 0.596)], 0.034, black, bevel=0.0,
              width_at=head_width)
    lip = set(inner)
    kit.prism("edge", outer + inner[::-1], 0.0105, ground, bevel=0.0,
              width_at=lambda y, z: 0.0105 if (y, z) in lip else 0.0009)
    # The langets: a strap of the head's iron down each side of the haft, so a blow does not break it.
    for side in (-1, 1):
        kit.prism("langet_%d" % side, [(-0.0080, 0.420), (0.0, 0.408), (0.0080, 0.420),
                                       (0.0080, 0.580), (-0.0080, 0.580)], 0.0040, s.iron,
                  x=side * 0.0148, bevel=0.0010)
        for z in (0.430, 0.500):
            s.rivet("langet_rivet_%d_%d" % (side, int(z * 1000)), (side * 0.0168, 0, z),
                    "X" if side > 0 else "-X")
    for side in (-1, 1):
        kit.prism("cheek_%d" % side, [(0.012, 0.610), (0.012, 0.690), (0.004, 0.698),
                                      (-0.044, 0.698), (-0.062, 0.684), (-0.062, 0.616),
                                      (-0.044, 0.602), (0.004, 0.602)], 0.012, s.iron,
                  x=side * 0.0195, bevel=0.0018)
        axis = "X" if side > 0 else "-X"
        for y, z in ((0.000, 0.626), (0.000, 0.674), (-0.046, 0.650)):
            s.rivet("cheek_rivet_%d_%d" % (side, int(z * 1000)), (side * 0.0255, y, z), axis)
    kit.prism("spike", [(0.026, 0.622), (0.058, 0.630), (0.120, 0.646), (0.120, 0.654),
                        (0.058, 0.670), (0.026, 0.678)], 0.030, s.steel, bevel=0.0014,
              width_at=lambda y, _z: 0.030 if y < 0.03 else 0.030 - 0.026 * (y - 0.03) / 0.09)


def hold(kit):
    # The right hand round the grip, the knuckles out to the right and forward (the built frame:
    # right is -X, away -Y, before HOLD turns it round); its elbow out to the right and down.
    kit.hand("r", centre=(0.0, 0.0, 0.115 * SIZE), axis=(0, 0, 1), knuckles=(-1, -0.55, 0),
             grip_r=0.019 * SIZE, pole=(1.0, -0.3, -1.0))
    # The axe swings with the arm about the right shoulder, and the body (the torso) carries both.
    kit.groups["body"]["pivot"] = "shoulder_r"
    kit.groups["body"]["parent"] = "torso"
    kit.clip("fire", {
        # About the shoulder (x right, y away, z up): raised and drawn out to the right, then
        # brought down and across to strike low on the left, the elbow reaching through it, and back.
        "body": [
            (0.00, (0, 0, 0), (0, 0, 0)),
            (0.09, (0.05, -0.02, 0.15), (0.26, 0.10, -0.14)),
            (0.18, (-0.10, 0.10, 0.19), (-0.24, -0.24, 0.34)),
            (0.25, (-0.16, 0.10, 0.16), (-0.34, -0.38, 0.46)),
            (0.35, (-0.07, 0.04, 0.04), (-0.15, -0.17, 0.20)),
            (0.48, (0, 0, 0), (0, 0, 0)),
        ],
        # The body turns into the blow: back to the right on the draw, round to the left and down
        # through the strike.
        "torso": [
            (0.00, (0, 0, 0), (0, 0, 0)),
            (0.09, (0.01, -0.02, 0.01), (0.02, 0, -0.10)),
            (0.20, (-0.02, -0.05, -0.11), (-0.03, 0, 0.13)),
            (0.32, (-0.01, -0.01, -0.04), (-0.02, 0, 0.07)),
            (0.48, (0, 0, 0), (0, 0, 0)),
        ],
    })


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "axe")
    kit.size = SIZE
    parts(kit)
    hold(kit)
    kit.finish("axe", out, turn=HOLD)
