# The rocket launcher's builder (held weapon 7), in the forge style (../../STYLE.md): one big
# eight-sided TUBE of blackened iron along the shoulder, plated and strapped, a forged bell behind,
# the rocket's nose standing out in front, an iron ring to aim through on the left. Its outline: the longest and the straightest.
#
# THE CLIP `fire`: the kick with the rocket gone from the muzzle, then a fresh one run forward in the
# 0.8 s between shots.
#
# ge:summary The rocket launcher's Blender builder: the eight-sided tube, the nozzle, the rocket, the clip
# ge:keywords rocket-launcher tube nozzle rocket ring-sight shoulder forge builder blender clip
# ge:skill held-weapons original-assets
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, ".."), os.path.join(HERE, "..", "..")]

from mathutils import Matrix  # noqa: E402

import ge_asset  # noqa: E402
import forge  # noqa: E402
import weapon_kit as wk  # noqa: E402

TUBE_Z = 0.076
HALF = 0.056  # the tube's half width


def parts(kit):
    s = forge.Forge(kit, "rockets")

    def tube(name, y0, y1, half, mat, nose=0.0, tail=0.0):
        s.block(name, y0, y1, TUBE_Z, half, half, mat, cut=half * 0.55, nose=nose, tail=tail)

    tube("tube", -0.330, 0.400, HALF - 0.006, s.dark)
    tube("shell_back", -0.270, -0.080, HALF, s.iron, nose=0.005, tail=0.005)
    tube("shell_front", 0.050, 0.320, HALF, s.iron, nose=0.005, tail=0.005)
    s.slits("vent", -0.232, 0.021, 5, TUBE_Z, HALF, height=0.044, width=0.009)
    s.strap("strap_back", -0.098, TUBE_Z, HALF, HALF, HALF * 0.55, rivets=True)
    s.strap("strap_front", 0.304, TUBE_Z, HALF, HALF, HALF * 0.55, rivets=True)
    s.wrap("wrap", -0.080, 0.008, TUBE_Z, HALF - 0.006, HALF - 0.006, 0.028)
    s.buckle("belt", -0.038, TUBE_Z, HALF - 0.0025, HALF - 0.0025, 0.029, up=0.022)
    # The loading door along the front shell's left, dark behind it, a spare rocket inside.
    kit.box("breech", (0.003, 0.196, 0.056), (-HALF - 0.0004, 0.178, TUBE_Z + 0.002), s.bore, bevel=0.0)
    with kit.group("door", pivot=(-HALF - 0.004, 0.178, TUBE_Z - 0.030)):
        s.plate("door", 0.074, 0.282, TUBE_Z - 0.031, TUBE_Z + 0.033, -HALF - 0.003, cut=0.010,
                both=False)
        for i, y in enumerate((0.112, 0.244)):  # its hinges, forged long and riveted to it
            s.block("hinge%d" % i, y - 0.009, y + 0.009, TUBE_Z - 0.008, 0.0024, 0.026, s.iron,
                    cut=0.002, cx=-HALF - 0.0075, bevel=0.0010)
            s.rivet("hinge_r%d" % i, (-HALF - 0.0099, y, TUBE_Z + 0.009))
        s.block("door_grip", 0.150, 0.206, TUBE_Z + 0.022, 0.004, 0.005, s.steel, cut=0.002,
                cx=-HALF - 0.009, bevel=0.0012)
    with kit.detail(), kit.group("spare"):
        s.rocket("spare_rocket", (0, 0.090, TUBE_Z), 0.0300, 0.170, sides=24)
    s.band("band", 0.026, TUBE_Z, HALF - 0.006, HALF - 0.006, 0.028, width=0.030)
    # A riveted strip down each sloping face of the shells, and rivets round the mouth.
    slope = HALF * 0.725
    for sx in (-1, 1):
        s.seam("seam_back%d" % sx, -0.258, -0.114, sx * slope, TUBE_Z + slope, sx * 0.785, 5)
        s.seam("seam_front%d" % sx, 0.064, 0.290, sx * slope, TUBE_Z + slope, sx * 0.785, 7)
        s.rivet("mouth_s%d" % sx, (sx * (HALF + 0.008), 0.404, TUBE_Z), "X" if sx > 0 else "-X", r=0.006)
        s.rivet("mouth_d%d" % sx, (sx * (HALF + 0.008) * 0.725, 0.404, TUBE_Z + (HALF + 0.008) * 0.725),
                r=0.006, lean=sx * 0.785)
    s.rivet("mouth_t", (0, 0.404, TUBE_Z + HALF + 0.008), "Z", r=0.006)
    s.crest("crest_back", -0.262, -0.090, TUBE_Z + HALF + 0.0015, 0.0230, rivets=5, high=0.013)
    s.crest("crest_front", 0.062, 0.312, TUBE_Z + HALF + 0.0015, 0.0230, rivets=7, high=0.013)
    tube("mouth", 0.380, 0.440, HALF + 0.008, s.dark, nose=0.008)
    kit.tube("mouth_ring", 0.050, 0.043, 0.016, (0, 0.446, TUBE_Z), s.steel, sides=32, bevel=0.0015)
    kit.cyl("mouth_bore", 0.0435, 0.002, (0, 0.4405, TUBE_Z), s.bore, sides=32, bevel=0.0)
    kit.lathe("nozzle", [(0.026, -0.320), (0.046, -0.320), (0.044, -0.332), (0.043, -0.350),
                         (0.048, -0.376), (0.060, -0.398), (0.070, -0.408), (0.070, -0.414),
                         (0.060, -0.414), (0.036, -0.350)], (0, 0, TUBE_Z), s.iron, sides=32,
              bevel=0.0015)
    kit.cyl("nozzle_bore", 0.036, 0.002, (0, -0.349, TUBE_Z), s.bore, sides=24, bevel=0.0)
    s.block("body", -0.090, 0.120, 0.014, 0.026, 0.017, s.dark, cut=0.007, nose=0.008, tail=0.008)
    s.block("shoulder", -0.250, -0.150, 0.012, 0.030, 0.012, s.leather, cut=0.008, nose=0.006,
            tail=0.006)
    s.grip(0.000)
    s.foregrip(0.215, 0.018, length=0.106)
    # The sight on the left: an iron ring on a forged arm, a brass bead to lay on the target.
    s.block("sight_arm", 0.074, 0.098, TUBE_Z + 0.042, 0.026, 0.008, s.iron, cut=0.004, cx=-0.066,
            bevel=0.0018)
    s.block("sight_post", 0.078, 0.094, TUBE_Z + 0.052, 0.006, 0.014, s.iron, cut=0.002, cx=-0.086,
            bevel=0.0014)
    kit.tube("sight_ring", 0.0250, 0.0195, 0.010, (-0.086, 0.086, TUBE_Z + 0.084), s.iron, sides=24,
             bevel=0.0016)
    with kit.detail():
        kit.box("sight_wire", (0.0022, 0.003, 0.022), (-0.086, 0.086, TUBE_Z + 0.0735), s.steel,
                bevel=0.0005)
        kit.lathe("sight_bead", [(0, -0.004), (0.0030, -0.0028), (0.0040, 0), (0.0030, 0.0028),
                                 (0, 0.004)], (-0.086, 0.086, TUBE_Z + 0.085), s.brass, sides=10,
                  bevel=0.0)
    with kit.group("rocket", pivot=(0, 0.44, TUBE_Z)):
        s.rocket("rocket", (0, 0.392, TUBE_Z), 0.0420, 0.170, sides=32)


def hold(kit):
    kit.hand("r", centre=(0, -0.058, -0.072), axis=(0, 0.30, 1), knuckles=(1, 0.35, 0),
             grip_r=0.018, index_curl=0.52)
    kit.anchor("support", (0, 0.215, -0.044))
    kit.hand("l", holds="support", centre=(0, 0.215, -0.044), axis=(0, 0, 1), knuckles=(-1, 0.3, 0), grip_r=0.019,
             index_curl=1.0)
    still = ((0, 0, 0), (0, 0, 0))
    back = ((0, -0.180, 0), (0, 0, 0))
    kit.clip("fire", {
        "body": [(0.00, *still), (0.06, (0, -0.022, 0.008), (0.08, 0, 0)), (0.25, *still),
                 (0.78, *still)],
        "rocket": [(0.00, *still), (0.0167, *back), (0.45, *back), (0.72, *still), (0.78, *still)],
    })
    # The door let down, a rocket laid in through it.
    forge.Forge(kit, "rockets").reload((0, 0.215, -0.044), [
        {"part": "spare", "at": (-0.076, 0.150, TUBE_Z - 0.006), "way": (-0.080, 0.0, -0.010),
         "seat": (-0.020, 0.0, 0.0)}],
        tilt=((0.03, -0.02, -0.03), (0.10, 0.26, -0.04)),
        opens={"door": ((0, 0, 0), (0, -2.0, 0))}, far=(-0.24, 0.10, -0.34))


if __name__ == "__main__":
    data, out = ge_asset.start()
    kit = wk.Kit(data, "rocket_launcher")
    kit.stance = 30.0
    parts(kit)
    hold(kit)
    kit.finish("rocket_launcher", out, turn=Matrix.Rotation(0.06, 4, "Z"))
