// WHERE THE BONES AND THE FLESH ARE in Quake II's figures (client/figures/fallen_makeup.hpp): for
// each one that falls when it dies, its parts by name, each with its joint, its bone and what it is
// made of, in the format engine/ragdoll/marks.hpp reads. The points are the figure's own units in
// the frame `pose` names (x forward, y up, z to its right). What a figure is built with (a gun arm,
// a tank's plates) is `machine`; what it holds is `gear`, let go of. The mission packs' figures
// built on a body here use its marks, and any other player figure's bones are found by its shape.
//
// What is not here keeps the game's own death: what blows up (the fliers, the great bosses).
//
// ge:summary Quake II's figures' corpse marks: each one's bones, joints, flesh, machine and gear
// ge:keywords corpse-marks ragdoll marks skeleton q2 soldier gunner infantry berserk
// ge:keywords bitch brain flipper gladiatr insane medic mutant parasite tank male female cyborg
// ge:skill assets shooter
// ge:test tests/shooters_edge_fallen_test.cpp
#include "shooters_edge/games/q2/client/q2_corpse_marks.hpp"

#include <string_view>

#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

namespace {

constexpr std::string_view kPlayerMale = R"(ragdoll-marks 1
name q2-player-male
pose stand01
height 49.81
forward 1.00 0.00 0.00
stands yes
part pelvis - pelvis - flesh -0.17 1.94 -0.07 0.88 7.66 0.66
part belly pelvis belly - flesh 0.88 7.66 0.66 1.96 11.24 2.39
part chest belly chest - flesh 1.96 11.24 2.39 3.37 15.90 4.64
part neck chest neck - flesh 3.37 15.90 4.64 3.70 18.25 4.70
part head neck head - flesh 3.70 18.25 4.70 4.22 25.70 3.40
part arm.r chest upper_arm r flesh -4.80 17.34 3.94 -6.35 12.51 9.39
part fore.r arm.r forearm r flesh -6.35 12.51 9.39 -3.21 6.15 10.41
part hand.r fore.r hand r flesh -3.21 6.15 10.41 -1.73 3.15 10.89
part thigh.r pelvis thigh r flesh -4.10 2.03 1.45 -4.40 -7.10 8.79
part shin.r thigh.r shin r flesh -4.40 -7.10 8.79 -9.52 -19.47 3.58
part foot.r shin.r foot r flesh -9.52 -19.47 3.58 -9.04 -23.11 9.99
part arm.l chest upper_arm l flesh 9.51 14.17 -1.67 11.42 6.62 2.94
part fore.l arm.l forearm l flesh 11.42 6.62 2.94 9.51 4.11 9.08
part hand.l fore.l hand l flesh 9.51 4.11 9.08 8.61 2.93 11.96
part thigh.l pelvis thigh l flesh 3.76 1.85 -1.59 7.60 -7.40 4.52
part shin.l thigh.l shin l flesh 7.60 -7.40 4.52 8.28 -19.37 -3.03
part foot.l shin.l foot l flesh 8.28 -19.37 -3.03 12.69 -23.11 1.65
)";

constexpr std::string_view kPlayerFemale = R"(ragdoll-marks 1
name q2-player-female
pose stand01
height 48.27
forward 1.00 0.00 0.00
stands yes
part pelvis - pelvis - flesh 0.65 2.76 -0.40 1.28 6.86 1.23
part belly pelvis belly - flesh 1.28 6.86 1.23 0.50 11.00 1.14
part chest belly chest - flesh 0.50 11.00 1.14 -0.52 16.39 1.02
part neck chest neck - flesh -0.52 16.39 1.02 -0.68 17.80 1.39
part head neck head - flesh -0.68 17.80 1.39 -0.71 20.43 3.20
part arm.r chest upper_arm r flesh -2.29 15.53 5.26 -4.53 8.86 8.81
part fore.r arm.r forearm r flesh -4.53 8.86 8.81 -0.01 3.92 7.38
part hand.r fore.r hand r flesh -0.01 3.92 7.38 2.11 1.59 6.71
part thigh.r pelvis thigh r flesh -2.20 2.77 1.23 -3.23 -11.47 10.06
part shin.r thigh.r shin r flesh -3.23 -11.47 10.06 -7.92 -19.74 5.03
part foot.r shin.r foot r flesh -7.92 -19.74 5.03 -7.76 -23.08 9.13
part arm.l chest upper_arm l flesh 7.10 15.38 -0.73 7.72 7.46 -2.06
part fore.l arm.l forearm l flesh 7.72 7.46 -2.06 9.73 2.81 3.45
part hand.l fore.l hand l flesh 9.73 2.81 3.45 10.67 0.63 6.04
part thigh.l pelvis thigh l flesh 3.49 2.74 -2.04 11.41 -11.14 3.79
part shin.l thigh.l shin l flesh 11.41 -11.14 3.79 11.10 -20.04 -2.95
part foot.l shin.l foot l flesh 11.10 -20.04 -2.95 15.98 -23.08 -2.78
)";

constexpr std::string_view kPlayerCyborg = R"(ragdoll-marks 1
name q2-player-cyborg
pose stand01
height 49.84
forward 1.00 0.00 0.00
stands yes
part pelvis - pelvis - flesh 0.11 2.34 0.09 0.99 7.55 0.51
part belly pelvis belly - flesh 0.99 7.55 0.51 1.85 11.51 -0.43
part chest belly chest - flesh 1.85 11.51 -0.43 2.98 16.66 -1.65
part neck chest neck - flesh 2.98 16.66 -1.65 3.54 18.93 -1.56
part head neck head - flesh 3.54 18.93 -1.56 5.34 25.66 -0.32
part arm.r chest upper_arm r flesh -4.88 17.39 3.91 -6.56 12.50 9.32
part fore.r arm.r forearm r flesh -6.56 12.50 9.32 -4.25 8.15 9.30
part hand.r fore.r hand r flesh -4.25 8.15 9.30 -3.16 6.10 9.29
part thigh.r pelvis thigh r flesh -3.81 2.51 1.76 -4.27 -7.36 8.93
part shin.r thigh.r shin r flesh -4.27 -7.36 8.93 -9.38 -19.10 3.79
part foot.r shin.r foot r flesh -9.38 -19.10 3.79 -6.62 -23.18 9.36
part arm.l chest upper_arm l flesh 9.35 14.13 -1.90 11.62 6.91 2.76
part fore.l arm.l forearm l flesh 11.62 6.91 2.76 9.43 4.18 8.68
part hand.l fore.l hand l flesh 9.43 4.18 8.68 8.39 2.90 11.46
part thigh.l pelvis thigh l flesh 4.02 2.16 -1.58 7.85 -7.42 4.56
part shin.l thigh.l shin l flesh 7.85 -7.42 4.56 8.57 -19.03 -2.98
part foot.l shin.l foot l flesh 8.57 -19.03 -2.98 14.29 -23.18 -0.71
)";

constexpr std::string_view kSoldier = R"(ragdoll-marks 1
name q2-soldier
pose stand101
height 55
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   -3 3 0   -2 8 0
part belly    pelvis   belly      - flesh   -2 8 0   0 13 1
part chest    belly    chest      - flesh   0 13 1   1 22 1
part neck     chest    neck       - flesh   1 22 1   4 24 3
part head     neck     head       - flesh   4 24 3   7 30 4
part arm.r    chest    upper_arm  r flesh   -1 20 10   -4 8 12
part fore.r   arm.r    forearm    r flesh   -4 8 12   4 6 8
part hand.r   fore.r   hand       r flesh   4 6 8   7 5 6
part arm.l    chest    upper_arm  l flesh   4 20 -7   4 11 -9.5
part fore.l   arm.l    forearm    l flesh   4 11 -9.5   8 3 -6
part hand.l   fore.l   hand       l flesh   8 3 -6   9 0 -4
part thigh.r  pelvis   thigh      r flesh   -3 3 4   2 -12 4.5
part shin.r   thigh.r  shin       r flesh   2 -12 4.5   -9 -20 4.5
part foot.r   shin.r   foot       r flesh   -9 -20 4.5   -2 -23.5 5
part thigh.l  pelvis   thigh      l flesh   -1 3 -3   8 -8 -5
part shin.l   thigh.l  shin       l flesh   8 -8 -5   3 -20 -5
part foot.l   shin.l   foot       l flesh   3 -20 -5   10 -23 -5
part gun      hand.r   gear       - gear    5 7 7   17 3 -1 thick 4 piece 10 2 0
part pack     chest    gear       - gear    -5 16 -1   -4 25 -2
)";

constexpr std::string_view kInfantry = R"(ragdoll-marks 1
name q2-infantry
pose stand01
height 55
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   0 5 0   0 9 0
part belly    pelvis   belly      - flesh   0 9 0   0 13 0
part chest    belly    chest      - flesh   0 13 0   -1 23 0
part neck     chest    neck       - flesh   -1 23 0   -2 25 0
part head     neck     head       - flesh   -2 25 0   -1.5 30 0
part arm.r    chest    upper_arm  r flesh   -4 21 12   -2 12 15
part fore.r   arm.r    forearm    r flesh   -2 12 15   6 0 20
part arm.l    chest    upper_arm  l flesh   -4 21 -12   -2 12 -18
part fore.l   arm.l    forearm    l flesh   -2 12 -18   2 6 -20
part hand.l   fore.l   hand       l flesh   2 6 -20   4 3 -21
part thigh.r  pelvis   thigh      r flesh   0 4 5   5 -9 7
part shin.r   thigh.r  shin       r flesh   5 -9 7   -2 -18 9
part foot.r   shin.r   foot       r flesh   -2 -18 9   5 -22.5 11
part thigh.l  pelvis   thigh      l flesh   0 4 -4   0 -9 -7
part shin.l   thigh.l  shin       l flesh   0 -9 -7   -3 -19 -7.5
part foot.l   shin.l   foot       l flesh   -3 -19 -7.5   4 -23 -8.5
)";

constexpr std::string_view kGunner = R"(ragdoll-marks 1
name q2-gunner
pose stand01
height 64
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   -1 12 0   -1 17 0
part belly    pelvis   belly      - flesh   -1 17 0   -1 23 0
part chest    belly    chest      - flesh   -1 23 0   0 33 0
part neck     chest    neck       - flesh   0 33 0   1 35 0
part head     neck     head       - flesh   1 35 0   3 40 0
part arm.r    chest    upper_arm  r flesh   -1 30 13   -4 17 13.5
part fore.r   arm.r    forearm    r flesh   -4 17 13.5   7 4 13.5
part arm.l    chest    upper_arm  l machine 0 28 -11   0 14 -17
part fore.l   arm.l    forearm    l machine 0 14 -17   0 -4 -17.5
part thigh.r  pelvis   thigh      r flesh   0 10 5   0 -5 7
part shin.r   thigh.r  shin       r flesh   0 -5 7   -1 -17 7.5
part foot.r   shin.r   foot       r flesh   -1 -17 7.5   6 -23 8.5
part thigh.l  pelvis   thigh      l flesh   0 10 -5   0 -5 -8
part shin.l   thigh.l  shin       l flesh   0 -5 -8   -1 -17 -8.5
part foot.l   shin.l   foot       l flesh   -1 -17 -8.5   6 -23 -9
)";

constexpr std::string_view kBerserk = R"(ragdoll-marks 1
name q2-berserk
pose stand1
height 60
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   0 12 0   0 17 0
part belly    pelvis   belly      - flesh   0 17 0   0 21 0
part chest    belly    chest      - flesh   0 21 0   0 29 0
part neck     chest    neck       - flesh   0 29 0   1 30 0
part head     neck     head       - flesh   1 30 0   3 35 0
part arm.r    chest    upper_arm  r machine -1 28 12   -1 14 13
part fore.r   arm.r    forearm    r machine -1 14 13   1 -7 12.5
part arm.l    chest    upper_arm  l machine 0 29 -7   0 28 -18
part fore.l   arm.l    forearm    l machine 0 28 -18   0 11 -19
part hand.l   fore.l   hand       l machine 0 11 -19   0 -8 -18.5
part thigh.r  pelvis   thigh      r flesh   0 10 4.5   0 -7 5.5
part shin.r   thigh.r  shin       r flesh   0 -7 5.5   -1 -18 6.5
part foot.r   shin.r   foot       r flesh   -1 -18 6.5   4 -23 7
part thigh.l  pelvis   thigh      l flesh   0 10 -4.5   0 -7 -5
part shin.l   thigh.l  shin       l flesh   0 -7 -5   -1 -18 -6
part foot.l   shin.l   foot       l flesh   -1 -18 -6   4 -23 -7
)";

constexpr std::string_view kGladiatr = R"(ragdoll-marks 1
name q2-gladiatr
pose stand1
height 66
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   0 5 0   0 11 0
part belly    pelvis   belly      - flesh   0 11 0   0 17 0
part chest    belly    chest      - flesh   0 17 0   0 31 0
part neck     chest    neck       - flesh   0 31 0   0 34 0
part head     neck     head       - flesh   0 34 0   1 41 0
part cannon   chest    limb       r machine 0 29 13   14 29 18 flex -40 40 side -30 30 piece 4 29 18
part arm.l    chest    upper_arm  l flesh   -1 29 -13   0 21 -20
part fore.l   arm.l    forearm    l flesh   0 21 -20   2 16 -23
part hand.l   fore.l   hand       l machine 2 16 -23   8 7 -27
part thigh.r  pelvis   thigh      r machine 1 7 12   -12 1 15 flex -70 60 side -30 30 marked
part shin.r   thigh.r  shin       r machine -12 1 15   0 -13 17 flex -60 70 side -8 8 marked
part foot.r   shin.r   foot       r machine 0 -13 17   9 -22 17 flex -50 60 marked
part thigh.l  pelvis   thigh      l machine 1 7 -11   -12 1 -14 flex -70 60 side -30 30 marked
part shin.l   thigh.l  shin       l machine -12 1 -14   0 -13 -16 flex -60 70 side -8 8 marked
part foot.l   shin.l   foot       l machine 0 -13 -16   9 -22 -16 flex -50 60 marked
)";

constexpr std::string_view kMedic = R"(ragdoll-marks 1
name q2-medic
pose walk1
height 54
forward 1 0 0
stands no
part pelvis   -        pelvis     - flesh   -13 16 3   -6 17 3
part belly    pelvis   belly      - flesh   -6 17 3   3 19 3
part chest    belly    chest      - flesh   3 19 3   13 23 4
part neck     chest    neck       - flesh   13 23 4   17 24 4
part head     neck     head       - flesh   17 24 4   21 26 5
part arm.r    chest    upper_arm  r flesh   13 24 16   12 11 16 flex -60 70 side -30 40
part fore.r   arm.r    forearm    r machine 12 11 16   18 -7 14 flex -40 80
part arm.l    chest    upper_arm  l machine 12 23 -8   16 12 -13 flex -60 70 side -30 40
part fore.l   arm.l    forearm    l machine 16 12 -13   27 -10 -15 flex -40 80
part thigh.r  pelvis   thigh      r machine -4 12 10   -16 -4 14 flex -70 60 side -30 30
part shin.r   thigh.r  shin       r machine -16 -4 14   -4 -11 14 flex -60 70 side -8 8
part foot.r   shin.r   foot       r machine -4 -11 14   9 -19 14 flex -50 60
part thigh.l  pelvis   thigh      l machine -14 13 -5   -33 -4 -10 flex -70 60 side -30 30
part shin.l   thigh.l  shin       l machine -33 -4 -10   -29 -18 -12 flex -60 70 side -8 8
part foot.l   shin.l   foot       l machine -29 -18 -12   -17 -23 -13 flex -50 60
)";

constexpr std::string_view kBitch = R"(ragdoll-marks 1
name q2-bitch
pose walk01
height 56
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   1 32 0   1 36 0
part belly    pelvis   belly      - flesh   1 36 0   1 40 0
part chest    belly    chest      - flesh   1 40 0   0 48 0
part neck     chest    neck       - flesh   0 48 0   0 50 0
part head     neck     head       - flesh   0 50 0   1 56 0
part arm.r    chest    upper_arm  r flesh   0 46 6   0 39 10
part fore.r   arm.r    forearm    r flesh   0 39 10   1 33 13.5
part hand.r   fore.r   hand       r flesh   1 33 13.5   1 29 16
part arm.l    chest    upper_arm  l machine -1 47 -5   -5 40 -11
part fore.l   arm.l    forearm    l machine -5 40 -11   -4 24 -12
part thigh.r  pelvis   thigh      r flesh   1 31 3.5   1 18 4
part shin.r   thigh.r  shin       r flesh   1 18 4   -1 4 5
part foot.r   shin.r   foot       r flesh   -1 4 5   4 1 5.5
part thigh.l  pelvis   thigh      l flesh   1 31 -3.5   1 18 -4
part shin.l   thigh.l  shin       l flesh   1 18 -4   -1 4 -5
part foot.l   shin.l   foot       l flesh   -1 4 -5   4 1 -5.5
)";

constexpr std::string_view kBrain = R"(ragdoll-marks 1
name q2-brain
pose walk101
height 58
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   -5 6 0   -5 12 0
part belly    pelvis   belly      - flesh   -5 12 0   -4 17 0
part chest    belly    chest      - flesh   -4 17 0   -3 27 0
part neck     chest    neck       - flesh   -3 27 0   -3 29 -1
part head     neck     head       - flesh   -3 29 -1   -3 33 -1
part arm.r    chest    upper_arm  r flesh   -6 24 16   -4 13 20
part fore.r   arm.r    forearm    r flesh   -4 13 20   13 8 24
part hand.r   fore.r   hand       r flesh   13 8 24   24 11 27
part arm.l    chest    upper_arm  l flesh   -6 24 -17   -4 12 -18
part fore.l   arm.l    forearm    l flesh   -4 12 -18   12 -1 -16
part hand.l   fore.l   hand       l flesh   12 -1 -16   24 1 -15
part thigh.r  pelvis   thigh      r machine -5 6 7   -5 -4 10
part shin.r   thigh.r  shin       r machine -5 -4 10   -11 -18 7
part foot.r   shin.r   foot       r machine -11 -18 7   -2 -23 8
part thigh.l  pelvis   thigh      l flesh   -2 6 -5   8 -2 -8
part shin.l   thigh.l  shin       l flesh   8 -2 -8   4 -13 -9
part foot.l   shin.l   foot       l flesh   4 -13 -9   13 -18.5 -9
)";

constexpr std::string_view kTank = R"(ragdoll-marks 1
name q2-tank
pose stand01
height 79
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   0 26 0   0 31 0
part belly    pelvis   belly      - flesh   0 31 0   0 37 0
part chest    belly    chest      - flesh   0 37 0   1 51 0
part neck     chest    neck       - flesh   1 51 0   0 53 0
part head     neck     head       - flesh   0 53 0   2 61 0
part arm.r    chest    upper_arm  r machine -2 49 17   -2 34 19
part fore.r   arm.r    forearm    r machine -2 34 19   20 31 19
part arm.l    chest    upper_arm  l machine 0 47 -19   -1 32 -20
part fore.l   arm.l    forearm    l machine -1 32 -20   22 16 -20
part pack     chest    gear       - gear    -12 47 16   -19 47 20
part thigh.r  pelvis   thigh      r flesh   1 26 9   1 6 11
part shin.r   thigh.r  shin       r flesh   1 6 11   0 -8 11
part foot.r   shin.r   foot       r flesh   0 -8 11   9 -14 13
part thigh.l  pelvis   thigh      l flesh   1 26 -9   1 6 -11
part shin.l   thigh.l  shin       l flesh   1 6 -11   0 -8 -11
part foot.l   shin.l   foot       l flesh   0 -8 -11   9 -14 -13
)";

constexpr std::string_view kMutant = R"(ragdoll-marks 1
name q2-mutant
pose stand101
height 50
forward 1 0 0
stands no
part pelvis   -        pelvis     - flesh   -12 10 0   -3 10 0 thick 10
part belly    pelvis   belly      - flesh   -3 10 0   4 11 0
part chest    belly    chest      - flesh   4 11 0   13 15 0 thick 9
part head     chest    head       - flesh   13 15 0   22 13 -1 thick 9
part tail1    pelvis   tail       - flesh   -14 11 0   -27 14 0
part arm.r    chest    upper_arm  r flesh   8 15 18   12 1 17 flex -60 70 side -30 40
part fore.r   arm.r    forearm    r flesh   12 1 17   24 -16 18 flex -60 70
part hand.r   fore.r   hand       r flesh   24 -16 18   20 -24 20
part thigh.r  pelvis   thigh      r flesh   -4 5 9   -3 -7 9 flex -70 60 side -30 30
part shin.r   thigh.r  shin       r flesh   -3 -7 9   -1 -20 10 flex -60 70 side -8 8
part foot.r   shin.r   foot       r flesh   -1 -20 10   10 -23 12 flex -50 60
part arm.l    chest    upper_arm  l flesh   8 15 -18   12 1 -17 flex -60 70 side -30 40
part fore.l   arm.l    forearm    l flesh   12 1 -17   24 -16 -18 flex -60 70
part hand.l   fore.l   hand       l flesh   24 -16 -18   20 -24 -20
part thigh.l  pelvis   thigh      l flesh   -4 5 -9   -3 -7 -9 flex -70 60 side -30 30
part shin.l   thigh.l  shin       l flesh   -3 -7 -9   -1 -20 -10 flex -60 70 side -8 8
part foot.l   shin.l   foot       l flesh   -1 -20 -10   10 -23 -12 flex -50 60
)";

constexpr std::string_view kInsane = R"(ragdoll-marks 1
name q2-insane
pose stand1
height 50.5
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   1 3 0   1 8 0
part belly    pelvis   belly      - flesh   1 8 0   2 12 0
part chest    belly    chest      - flesh   2 12 0   3 20 0
part neck     chest    neck       - flesh   3 20 0   6 21.5 0
part head     neck     head       - flesh   6 21.5 0   9 25 0
part arm.r    chest    upper_arm  r flesh   2 18 9.5   2 9 12
part fore.r   arm.r    forearm    r flesh   2 9 12   3 4 13
part hand.r   fore.r   hand       r flesh   3 4 13   5 1 12
part arm.l    chest    upper_arm  l flesh   2 18 -9.5   2 9 -12
part fore.l   arm.l    forearm    l flesh   2 9 -12   3 4 -12.5
part hand.l   fore.l   hand       l flesh   3 4 -12.5   5 1 -12
part thigh.r  pelvis   thigh      r flesh   1 3 4   3 -7 6 piece 3 0 5 piece 3 -6 6
part shin.r   thigh.r  shin       r flesh   3 -7 6   -2 -19 6.5
part foot.r   shin.r   foot       r flesh   -2 -19 6.5   4 -23 6.5
part thigh.l  pelvis   thigh      l flesh   1 3 -4   3 -7 -6 piece 2 0 -4 piece 2 -7 -5
part shin.l   thigh.l  shin       l flesh   3 -7 -6   -2 -19 -6.5
part foot.l   shin.l   foot       l flesh   -2 -19 -6.5   4 -23 -6.5
)";

constexpr std::string_view kParasite = R"(ragdoll-marks 1
name q2-parasite
pose stand01
height 29.5
forward 1 0 0
stands no
part pelvis   -        pelvis     - flesh   -14 -4 0   -8 -3 0
part belly    pelvis   belly      - flesh   -8 -3 0   -4 -3 0
part chest    belly    chest      - flesh   -4 -3 0   5 -3 0
part neck     chest    neck       - flesh   5 -3 0   8 -3 0
part head     neck     head       - flesh   8 -3 0   14 -6 0
part arm.r    chest    upper_arm  r machine 2 -2 8   6 -15 8 flex -60 70 side -30 40 piece 1 -6 8
part fore.r   arm.r    forearm    r machine 6 -15 8   21 -22 7 flex -70 60 piece 11 -17 8
part hand.r   fore.r   hand       r machine 21 -22 7   28 -22 7 piece 25 -22 6
part thigh.r  pelvis   thigh      r machine -13 -4 8   0 -10 9 flex -70 60 side -30 30 piece -8 -7 9
part shin.r   thigh.r  shin       r machine 0 -10 9   -11 -18 14 flex -60 70 side -8 8 piece -5 -14 14
part foot.r   shin.r   foot       r machine -11 -18 14   4 -22 17 flex -50 60 piece -7 -19 14 piece 2 -23 14 piece 1 -22 19
part arm.l    chest    upper_arm  l machine 2 -2 -8   6 -15 -8 flex -60 70 side -30 40 piece 1 -6 -8
part fore.l   arm.l    forearm    l machine 6 -15 -8   21 -22 -7 flex -70 60 piece 11 -17 -8
part hand.l   fore.l   hand       l machine 21 -22 -7   28 -22 -7 piece 25 -22 -6
part thigh.l  pelvis   thigh      l machine -13 -4 -8   0 -10 -9 flex -70 60 side -30 30 piece -8 -7 -9
part shin.l   thigh.l  shin       l machine 0 -10 -9   -11 -18 -14 flex -60 70 side -8 8 piece -5 -14 -14
part foot.l   shin.l   foot       l machine -11 -18 -14   4 -22 -17 flex -50 60 piece -7 -19 -14 piece 2 -23 -14 piece 1 -22 -19
)";

constexpr std::string_view kFlipper = R"(ragdoll-marks 1
name q2-flipper
pose flphor01
height 28
forward 1 0 0
stands no
part chest    -        chest      - flesh   9 1 -9   0 1 -1
part head     chest    head       - flesh   9 1 -9   33 2 -10
part jaw      head     jaw        - flesh   16 -5 -10   33 -9 -11
part tail1    chest    tail       - flesh   0 1 -1   -8 1 12
part tail2    tail1    tail       - flesh   -8 1 12   -19 0 20
part tail3    tail2    tail       - flesh   -19 0 20   -30 0 15
)";

constexpr std::string_view kBoss3Rider = R"(ragdoll-marks 1
name q2-boss3-rider
pose stand01
height 94
forward 1 0 0
stands yes
part pelvis   -        pelvis     - machine -20 77 0   -20 83 0
part belly    pelvis   belly      - machine -20 83 0   -20 89 0
part chest    belly    chest      - machine -20 89 0   -20 108 0
part head     chest    head       - machine -19 110 0   -3 113 0
part arm.r    chest    upper_arm  r machine -22 98 17   -20 88 19
part fore.r   arm.r    forearm    r machine -20 88 19   0 73 26
part thigh.r  pelvis   thigh      r machine -21 78 9   -14 63 20 flex -70 60 side -30 30 marked
part shin.r   thigh.r  shin       r machine -14 63 20   -28 48 18 flex -60 70 side -8 8 marked
part foot.r   shin.r   foot       r machine -28 48 18   -16 26 18 flex -50 60 marked
part arm.l    chest    upper_arm  l machine -22 98 -17   -20 88 -19
part fore.l   arm.l    forearm    l machine -20 88 -19   0 73 -26
part thigh.l  pelvis   thigh      l machine -21 78 -9   -14 63 -20 flex -70 60 side -30 30 marked
part shin.l   thigh.l  shin       l machine -14 63 -20   -28 48 -18 flex -60 70 side -8 8 marked
part foot.l   shin.l   foot       l machine -28 48 -18   -16 26 -18 flex -50 60 marked
)";

struct Row {
  std::string_view model, marks;
};
constexpr Row kRows[] = {
    {"players/male/tris.md2", kPlayerMale},
    {"players/female/tris.md2", kPlayerFemale},
    {"players/cyborg/tris.md2", kPlayerCyborg},
    {"models/monsters/soldier/tris.md2", kSoldier},
    {"models/monsters/soldierh/tris.md2", kSoldier},
    {"models/monsters/infantry/tris.md2", kInfantry},
    {"models/monsters/gunner/tris.md2", kGunner},
    {"models/monsters/berserk/tris.md2", kBerserk},
    {"models/monsters/gladiatr/tris.md2", kGladiatr},
    {"models/monsters/gladb/tris.md2", kGladiatr},
    {"models/monsters/medic/tris.md2", kMedic},
    {"models/monsters/bitch/tris.md2", kBitch},
    {"models/monsters/bitch2/tris.md2", kBitch},
    {"models/monsters/brain/tris.md2", kBrain},
    {"models/monsters/tank/tris.md2", kTank},
    {"models/monsters/mutant/tris.md2", kMutant},
    {"models/monsters/insane/tris.md2", kInsane},
    {"models/monsters/parasite/tris.md2", kParasite},
    {"models/monsters/flipper/tris.md2", kFlipper},
    {"models/monsters/boss3/rider/tris.md2", kBoss3Rider},
};

}  // namespace

std::string_view q2_corpse_marks(std::string_view model) {
  for (const Row& r : kRows)
    if (r.model == model) return r.marks;
  if (model.starts_with("players/") && model.ends_with("/tris.md2")) return kHumanMarks;
  return {};
}

}  // namespace shooters_edge::client
