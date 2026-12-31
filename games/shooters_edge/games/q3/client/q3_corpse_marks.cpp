// WHERE THE BONES AND THE FLESH ARE in the figures of Quake III Arena that are not built like a man
// (client/figures/fallen_makeup.hpp), in the format engine/ragdoll/marks.hpp reads: the eye on two
// hands, and the monk in his robe. The points are in the figure's own units, its three parts joined
// as they stand at rest (x forward, y up, z to its right). Every other figure's bones are found by
// its shape.
//
// ge:summary Quake III Arena's hand-marked figures: orbb's and xaero's bones, joints and flesh
// ge:keywords corpse-marks ragdoll marks skeleton q3 orbb xaero
// ge:skill assets shooter
// ge:test tests/shooters_edge_fallen_test.cpp
#include "shooters_edge/games/q3/client/q3_corpse_marks.hpp"

#include <string_view>

#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

namespace {

constexpr std::string_view kOrbb = R"(ragdoll-marks 1
name q3-orbb
pose stand1
height 71.9
forward 1 0 0
stands no
part pelvis   -        pelvis     - machine 1 22 -3   3 12 -3
part head     pelvis   head       - flesh   7 9 -3   21 6 -3 thick 7
part arm.r    pelvis   upper_arm  r flesh   3 22 8   3 4 11
part fore.r   arm.r    forearm    r flesh   3 4 11   1 -17 10.5
part hand.r   fore.r   hand       r flesh   1 -17 10.5   14 -21 15
part arm.l    pelvis   upper_arm  l flesh   3 22 -13   3 4 -14.5
part fore.l   arm.l    forearm    l flesh   3 4 -14.5   1 -17 -14
part hand.l   fore.l   hand       l flesh   1 -17 -14   14 -21 -18
part antenna  pelvis   tail       - machine -2 21 -7   -5 47 -6 flex -8 8 side -8 8 strong 3
)";

constexpr std::string_view kXaero = R"(ragdoll-marks 1
name q3-xaero
pose stand1
height 59.64
forward 1.00 0.00 0.00
stands yes
part pelvis - pelvis - flesh -1.92 7.43 -1.36 -1.64 11.20 -1.44
part belly pelvis belly - flesh -1.64 11.20 -1.44 -1.50 18.09 -1.07
part chest belly chest - flesh -1.50 18.09 -1.07 -1.31 27.03 -0.59
part neck chest neck - flesh -1.31 27.03 -0.59 -0.85 29.63 -0.30
part head neck head - flesh -0.85 29.63 -0.30 1.08 35.20 0.68
part arm.r chest upper_arm r flesh -5 24 3  -12.5 20.5 9
part fore.r arm.r forearm r flesh -12.5 20.5 9  -5.5 20 9
part hand.r fore.r hand r flesh -5.5 20 9  -1 20 6
part thigh.r pelvis thigh r flesh -4.74 7.49 0.97 -6.78 -6.07 8.99
part shin.r thigh.r shin r flesh -6.78 -6.07 8.99 -7.72 -19.41 1.25
part foot.r shin.r foot r flesh -7.72 -19.41 1.25 -3.69 -23.24 7.59
part arm.l chest upper_arm l flesh 3 24 -7.5  7 17 -5
part fore.l arm.l forearm l flesh 7 17 -5  8 19 5
part hand.l fore.l hand l flesh 8 19 5  9.5 20 9.5
part thigh.l pelvis thigh l flesh 0.91 7.36 -3.69 11.03 -5.03 -1.51
part shin.l thigh.l shin l flesh 11.03 -5.03 -1.51 8.39 -19.67 -3.92
part foot.l shin.l foot l flesh 8.39 -19.67 -3.92 16.14 -23.24 -3.59
part claw1 chest limb - machine -4 18 -9  -14 21 -16 strong 1.5
part claw2 claw1 limb - machine -14 21 -16  -15 4 -16
)";

}  // namespace

std::string_view q3_corpse_marks(std::string_view model) {
  if (model == "orbb") return kOrbb;
  if (model == "xaero") return kXaero;
  return kHumanMarks;
}

}  // namespace shooters_edge::client
