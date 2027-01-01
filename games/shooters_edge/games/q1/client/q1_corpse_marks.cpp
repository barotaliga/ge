// WHERE THE BONES AND THE FLESH ARE in Quake's figures (client/figures/fallen_makeup.hpp): for each
// one that falls when it dies, its parts by name, each with its joint, its bone and what it is made
// of, in the format engine/ragdoll/marks.hpp reads. The points are the figure's own units in the
// frame `pose` names (x forward, y up, z to its right). A gun, a sword or an axe is `gear`: never
// flesh, and let go of. The mission packs' figures built on a body here use its marks.
//
// What is not here keeps the game's own death: what bursts (the tar baby), and the last of the
// bosses.
//
// ge:summary Quake's figures' corpse marks: each one's bones, joints, flesh and gear
// ge:keywords corpse-marks ragdoll marks skeleton q1 progs soldier ogre knight
// ge:keywords demon dog enforcer fish hknight player shalrath shambler wizard zombie mummy
// ge:skill assets shooter
// ge:test tests/shooters_edge_fallen_test.cpp
#include "shooters_edge/games/q1/client/q1_corpse_marks.hpp"

#include <string_view>

namespace shooters_edge::client {

namespace {

constexpr std::string_view kPlayer = R"(ragdoll-marks 1
name q1-player
pose stand1
height 51.84
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   -6 0 0   -6 4 0
part belly    pelvis   belly      - flesh   -6 4 0   -6 9 0
part chest    belly    chest      - flesh   -6 9 0   -6 18 0
part neck     chest    neck       - flesh   -6 18 0   -4 20 1
part head     neck     head       - flesh   -4 20 1   -4 27 1
part arm.r    chest    upper_arm  r flesh   -8 17 9   -5 9 14
part fore.r   arm.r    forearm    r flesh   -5 9 14   2 7 6
part hand.r   fore.r   hand       r flesh   2 7 6   5 6 3
part arm.l    chest    upper_arm  l flesh   -1 16 -8   4 10 -10
part fore.l   arm.l    forearm    l flesh   4 10 -10   9 7 -6
part hand.l   fore.l   hand       l flesh   9 7 -6   12 6 -4
part thigh.r  pelvis   thigh      r flesh   -5 0 4   4 -9 8
part shin.r   thigh.r  shin       r flesh   4 -9 8   2 -21 9
part foot.r   shin.r   foot       r flesh   2 -21 9   10 -24 10
part thigh.l  pelvis   thigh      l flesh   -7 0 -4   -6 -14 -6
part shin.l   thigh.l  shin       l flesh   -6 -14 -6   -17 -21 -6
part foot.l   shin.l   foot       l flesh   -17 -21 -6   -8 -24 -7
part gun      hand.r   gear       - gear    -2 13 6   20 11 -12
)";

constexpr std::string_view kSoldier = R"(ragdoll-marks 1
name q1-soldier
pose stand1
height 49.45
forward 1 0 0
stands yes
part pelvis  -      pelvis    - flesh  -7 -1 1    -7 4 1
part belly   pelvis belly     - flesh  -7 3 1     -4 9 1
part chest   belly  chest     - flesh  -4 9 1     0 17 1
part neck    chest  neck      - flesh  0 17 1     3 19 1
part head    neck   head      - flesh  3 19 1     5 25 1
part arm.r   chest  upper_arm r flesh  -1 15 9    0 5.5 12
part fore.r  arm.r  forearm   r flesh  0 5.5 12   6 2.5 5
part hand.r  fore.r hand      r flesh  6 2.5 5    10 2 1
part arm.l   chest  upper_arm l flesh  -1 15 -8   4 6 -12
part fore.l  arm.l  forearm   l flesh  4 6 -12    11 2 -9
part hand.l  fore.l hand      l flesh  11 2 -9    15 2 -8
part thigh.r pelvis thigh     r flesh  -6 -1 5    3 -11 7
part shin.r  thigh.r shin     r flesh  3 -11 7    -3 -20 8
part foot.r  shin.r foot      r flesh  -3 -21 8   5 -23 8.5
part thigh.l pelvis thigh     l flesh  -6 -1 -4   -5 -11.5 -6.5
part shin.l  thigh.l shin     l flesh  -5 -11.5 -6.5  -13 -20 -8
part foot.l  shin.l foot      l flesh  -13 -21 -8  -6 -23 -8.5
part gun     hand.r gear      - gear   5 7 2      18 6 -14 thick 3
)";

constexpr std::string_view kDog = R"(ragdoll-marks 1
name q1-dog
pose stand1
height 33.45
forward 1 0 0
stands no
part pelvis   -        pelvis     - flesh   -12 3 -1   -5 3 -1
part belly    pelvis   belly      - flesh   -5 3 -1   3 1 -1
part chest    belly    chest      - flesh   3 1 -1   12 0 -1
part neck     chest    neck       - flesh   12 0 -1   19 -1 -2
part head     neck     head       - flesh   19 -1 -2   28 0 -2
part jaw      head     jaw        - flesh   19 -4 -2   27 -7 -2
part tail1    pelvis   tail       - flesh   -14 6 -1   -18 -1 -1
part arm.r    chest    upper_arm  r flesh   9 0 6.5   11 -9 7 flex -60 60 side -20 30
part fore.r   arm.r    forearm    r flesh   11 -9 7   14 -21 7 flex -20 90
part hand.r   fore.r   hand       r flesh   14 -21 7   19 -24 7
part arm.l    chest    upper_arm  l flesh   8 0 -6.5   5 -9 -7 flex -60 60 side -20 30
part fore.l   arm.l    forearm    l flesh   5 -9 -7   5 -21 -7 flex -20 90
part hand.l   fore.l   hand       l flesh   5 -21 -7   9 -24 -7
part thigh.r  pelvis   thigh      r flesh   -11 4 5   -6 -6 6 flex -70 60 side -30 30
part shin.r   thigh.r  shin       r flesh   -6 -6 6   -10 -16 5 flex -60 70 side -8 8
part foot.r   shin.r   foot       r flesh   -10 -16 5   -3 -23 5 flex -50 60
part thigh.l  pelvis   thigh      l flesh   -11 4 -6   -8 -6 -6 flex -70 60 side -30 30
part shin.l   thigh.l  shin       l flesh   -8 -6 -6   -14 -16 -5 flex -60 70 side -8 8
part foot.l   shin.l   foot       l flesh   -14 -16 -5   -9 -23 -5 flex -50 60
)";

constexpr std::string_view kDemon = R"(ragdoll-marks 1
name q1-demon
pose stand1
height 38.69
forward 1 0 0
stands no
part pelvis   -        pelvis     - flesh   -4 -2 0   2 2 0
part belly    pelvis   belly      - flesh   2 2 0   9 6 0
part chest    belly    chest      - flesh   9 6 0   17 3 0
part neck     chest    neck       - flesh   17 3 0   21 0 0
part head     neck     head       - flesh   21 0 0   30 -6 0
part tail1    pelvis   tail       - flesh   -6 -5 0   -14 -17 2
part tail2    tail1    tail       - flesh   -14 -17 2   -26 -23 4
part tail3    tail2    tail       - flesh   -26 -23 4   -42 -24 5
part arm.r    chest    upper_arm  r flesh   16 3 10   14 -9 16 flex -60 70 side -30 40
part fore.r   arm.r    forearm    r flesh   14 -9 16   18 -20 8 flex -50 80
part hand.r   fore.r   hand       r flesh   18 -20 8   22 -24 -6
part arm.l    chest    upper_arm  l flesh   16 3 -10   14 -8 -16 flex -60 70 side -30 40
part fore.l   arm.l    forearm    l flesh   14 -8 -16   12.5 -19 -11 flex -50 80
part hand.l   fore.l   hand       l flesh   12.5 -19 -11   14 -24 4
part thigh.r  pelvis   thigh      r flesh   0 -2 8   5 -12 9 flex -70 60 side -30 30
part shin.r   thigh.r  shin       r flesh   5 -12 9   -9 -14 8 flex -60 70 side -8 8
part foot.r   shin.r   foot       r flesh   -9 -14 8   7 -23 8 flex -50 60
part thigh.l  pelvis   thigh      l flesh   0 -2 -8   5 -12 -9 flex -70 60 side -30 30
part shin.l   thigh.l  shin       l flesh   5 -12 -9   -9 -14 -8 flex -60 70 side -8 8
part foot.l   shin.l   foot       l flesh   -9 -14 -8   7 -23 -8 flex -50 60
)";

constexpr std::string_view kEnforcer = R"(ragdoll-marks 1
name q1-enforcer
pose stand1
height 56.84
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   -6 1 0   -6 7 0
part belly    pelvis   belly      - flesh   -6 7 0   -5 13 0
part chest    belly    chest      - flesh   -5 13 0   -5 24 0
part neck     chest    neck       - flesh   -5 24 0   -4 26 1
part head     neck     head       - flesh   -4 26 1   -4 33 1
part arm.r    chest    upper_arm  r flesh   -4 23 12   -1 15 20
part fore.r   arm.r    forearm    r flesh   -1 15 20   5 12 11
part hand.r   fore.r   hand       r flesh   5 12 11   7 12 8
part arm.l    chest    upper_arm  l flesh   -4 23 -12   -2 16 -16
part fore.l   arm.l    forearm    l flesh   -2 16 -16   6 12 -14
part hand.l   fore.l   hand       l flesh   6 12 -14   9 12 -12
part thigh.r  pelvis   thigh      r flesh   -6 0 5   -5 -10 7
part shin.r   thigh.r  shin       r flesh   -5 -10 7   -7 -20 9
part foot.r   shin.r   foot       r flesh   -7 -20 9   1 -23 9
part thigh.l  pelvis   thigh      l flesh   -6 0 -5   -5 -10 -6
part shin.l   thigh.l  shin       l flesh   -5 -10 -6   -7 -20 -7
part foot.l   shin.l   foot       l flesh   -7 -20 -7   1 -23 -8
part gun      hand.r   gear       - gear    5 16 8   4 16 -21
part pack     chest    gear       - gear    -14 11 0   -14 30 0
)";

constexpr std::string_view kFish = R"(ragdoll-marks 1
name q1-fish
pose swim1
height 40.05
forward 1 0 0
stands no
part body     -        chest      - flesh   6 -9 0   -9 -7 0
part head     body     head       - flesh   6 -9 0   22 -11 0
part tail1    body     tail       - flesh   -9 -7 0   -19 -6 0
part tail2    tail1    tail       - flesh   -19 -6 0   -28 -4 0
)";

constexpr std::string_view kHknight = R"(ragdoll-marks 1
name q1-hknight
pose stand1
height 63.27
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   0 3 0   0 9 0
part belly    pelvis   belly      - flesh   0 9 0   0 15 0
part chest    belly    chest      - flesh   0 15 0   1 27 0
part neck     chest    neck       - flesh   1 27 0   4 29 1
part head     neck     head       - flesh   4 29 1   6 37 1
part arm.r    chest    upper_arm  r flesh   0 26 14   -1 16 15
part fore.r   arm.r    forearm    r flesh   -1 16 15   5 9 19
part hand.r   fore.r   hand       r flesh   5 9 19   8 8 20
part arm.l    chest    upper_arm  l flesh   0 26 -14   0 16 -15
part fore.l   arm.l    forearm    l flesh   0 16 -15   3 11 -16
part hand.l   fore.l   hand       l flesh   3 11 -16   7 7 -16
part thigh.r  pelvis   thigh      r flesh   0 3 5   6 -8 9
part shin.r   thigh.r  shin       r flesh   6 -8 9   0 -20 11
part foot.r   shin.r   foot       r flesh   0 -20 11   9 -23 12
part thigh.l  pelvis   thigh      l flesh   0 3 -5   6 -8 -9
part shin.l   thigh.l  shin       l flesh   6 -8 -9   0 -20 -12
part foot.l   shin.l   foot       l flesh   0 -20 -12   9 -23 -13
part sword    hand.r   gear       - gear    9 11 21   33 34 35
)";

constexpr std::string_view kKnight = R"(ragdoll-marks 1
name q1-knight
pose stand1
height 48.58
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   0 -3 0   0 2 0
part belly    pelvis   belly      - flesh   0 2 0   -1 6 0
part chest    belly    chest      - flesh   -1 6 0   -2 14 0
part neck     chest    neck       - flesh   -2 14 0   0 16 0
part head     neck     head       - flesh   0 16 0   1 23 0
part arm.r    chest    upper_arm  r flesh   1 12 9   3 4 12.5
part fore.r   arm.r    forearm    r flesh   3 4 12.5   9 1 8
part hand.r   fore.r   hand       r flesh   9 1 8   11 0 7
part arm.l    chest    upper_arm  l flesh   -7 12 -9   -9.5 5 -11
part fore.l   arm.l    forearm    l flesh   -9.5 5 -11   -5 1 -12
part hand.l   fore.l   hand       l flesh   -5 1 -12   -3 -1 -12
part thigh.r  pelvis   thigh      r flesh   1 -3 3.5   8 -11 5
part shin.r   thigh.r  shin       r flesh   8 -11 5   8 -21 5
part foot.r   shin.r   foot       r flesh   8 -21 5   15 -24 6
part thigh.l  pelvis   thigh      l flesh   -1 -3 -4   0 -14 -6
part shin.l   thigh.l  shin       l flesh   0 -14 -6   -8 -21.5 -7.5
part foot.l   shin.l   foot       l flesh   -8 -21.5 -7.5   -2 -24 -8
part sword    hand.r   gear       - gear    11 2 6   20 17 -17
)";

constexpr std::string_view kOgre = R"(ragdoll-marks 1
name q1-ogre
pose stand1
height 59.6
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   3 3 0   3 9 0
part belly    pelvis   belly      - flesh   3 9 0   3 16 0
part chest    belly    chest      - flesh   3 16 0   4 25 0
part neck     chest    neck       - flesh   4 25 0   8 27 3
part head     neck     head       - flesh   8 27 3   12 34 3
part arm.r    chest    upper_arm  r flesh   1 22 18   0 12 22
part fore.r   arm.r    forearm    r flesh   0 12 22   0 1 22
part hand.r   fore.r   hand       r flesh   0 1 22   -2 -3 22
part arm.l    chest    upper_arm  l flesh   2 24 -12   3 13 -18
part fore.l   arm.l    forearm    l flesh   3 13 -18   9 5 -18
part hand.l   fore.l   hand       l flesh   9 5 -18   11 0 -18
part thigh.r  pelvis   thigh      r flesh   2 3 6   3 -8 11
part shin.r   thigh.r  shin       r flesh   3 -8 11   0 -19 13
part foot.r   shin.r   foot       r flesh   0 -19 13   8 -23 13
part thigh.l  pelvis   thigh      l flesh   2 3 -6   4 -8 -9
part shin.l   thigh.l  shin       l flesh   4 -8 -9   1 -19 -10
part foot.l   shin.l   foot       l flesh   1 -19 -10   8 -23 -10
part saw      hand.r   gear       - gear    -4 -4 23   -34 -22 23
part gun      hand.l   gear       - gear    11 -1 -18   20 1 -18
)";

constexpr std::string_view kShalrath = R"(ragdoll-marks 1
name q1-shalrath
pose walk1
height 62.79
forward 1 0 0
stands no
part pelvis   -        pelvis     - flesh   2 0 0   2 8 0
part belly    pelvis   belly      - flesh   2 8 0   1 15 0
part chest    belly    chest      - flesh   1 15 0   0 24.5 0
part neck     chest    neck       - flesh   0 24.5 0   1 27 0
part head     neck     head       - flesh   1 27 0   -2 37 0
part arm.r    chest    upper_arm  r flesh   -2 23 9   1 17 13.5
part fore.r   arm.r    forearm    r flesh   1 17 13.5   6 15 16.5
part hand.r   fore.r   hand       r flesh   6 15 16.5   11 13 20
part arm.l    chest    upper_arm  l flesh   -2 23 -9   2 18 -12
part fore.l   arm.l    forearm    l flesh   2 18 -12   8 16 -17
part hand.l   fore.l   hand       l flesh   8 16 -17   14 14 -21
part thigh.r  pelvis   thigh      r flesh   4 4 6   17 7 20 flex -70 60 side -30 30
part shin.r   thigh.r  shin       r flesh   17 7 20   21 -10 24.5 flex -60 70 side -8 8
part foot.r   shin.r   foot       r flesh   21 -10 24.5   21 -24 24.5 flex -50 60
part thigh.l  pelvis   thigh      l flesh   3 4 -7   3.5 8 -24 flex -70 60 side -30 30
part shin.l   thigh.l  shin       l flesh   3.5 8 -24   4 -9 -31 flex -60 70 side -8 8
part foot.l   shin.l   foot       l flesh   4 -9 -31   4 -24 -29 flex -50 60
part thigh.b  pelvis   limb       - flesh   -4 3 0   -19 5 0
part shin.b   thigh.b  limb       - flesh   -19 5 0   -23 -9 0
part foot.b   shin.b   limb       - flesh   -23 -9 0   -23.5 -24 0
)";

constexpr std::string_view kShambler = R"(ragdoll-marks 1
name q1-shambler
pose stand1
height 86.63
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   3 10 0   0 20 0
part belly    pelvis   belly      - flesh   0 20 0   4 31 0
part chest    belly    chest      - flesh   4 31 0   12 52 2
part neck     chest    neck       - flesh   12 52 2   18 51 2
part head     neck     head       - flesh   18 51 2   33 45 3
part arm.r    chest    upper_arm  r flesh   10 50 22   -1 27 35
part fore.r   arm.r    forearm    r flesh   -1 27 35   19 9 44
part hand.r   fore.r   hand       r flesh   19 9 44   30 3 40
part arm.l    chest    upper_arm  l flesh   10 50 -20   6 33 -34
part fore.l   arm.l    forearm    l flesh   6 33 -34   32 17 -36
part hand.l   fore.l   hand       l flesh   32 17 -36   42 15 -32
part thigh.r  pelvis   thigh      r flesh   3 9 12   8 -3 14
part shin.r   thigh.r  shin       r flesh   8 -3 14   3 -17 15
part foot.r   shin.r   foot       r flesh   3 -17 15   15 -23 15
part thigh.l  pelvis   thigh      l flesh   3 9 -12   8 -3 -13
part shin.l   thigh.l  shin       l flesh   8 -3 -13   3 -17 -14
part foot.l   shin.l   foot       l flesh   3 -17 -14   15 -23 -14
)";

constexpr std::string_view kWizard = R"(ragdoll-marks 1
name q1-wizard
pose hover1
height 54.08
forward 1 0 0
stands no
part pelvis   -        pelvis     - flesh   1 -5 0   4 3 0
part chest    pelvis   chest      - flesh   4 3 0   1 15 0
part neck     chest    neck       - flesh   1 15 0   3 20 0
part head     neck     head       - flesh   3 20 0   8 28 0
part tail1    pelvis   tail       - flesh   1 -5 0   -5 -17 0
part tail2    tail1    tail       - flesh   -5 -17 0   -17 -21 -1
part tail3    tail2    tail       - flesh   -17 -21 -1   -30 -20 -1
part tail4    tail3    tail       - flesh   -30 -20 -1   -48 -7 6
part arm.r    chest    limb       r flesh   -3 12 12   -1 8 27
part arm.l    chest    limb       l flesh   -3 12 -12   -1 9 -25
)";

constexpr std::string_view kZombie = R"(ragdoll-marks 1
name q1-zombie
pose stand1
height 49.79
forward 1 0 0
stands yes
part pelvis   -        pelvis     - flesh   0 1 0   0 5 0
part belly    pelvis   belly      - flesh   0 5 0   0 10 0
part chest    belly    chest      - flesh   0 10 0   -1 18 0
part neck     chest    neck       - flesh   -1 18 0   -2 20.5 -0.5
part head     neck     head       - flesh   -2 20.5 -0.5   -1.5 25.5 -0.5
part arm.r    chest    upper_arm  r flesh   -3 17 6   -3 10 6
part fore.r   arm.r    forearm    r flesh   -3 10 6   -2.5 2 6
part hand.r   fore.r   hand       r flesh   -2.5 2 6   -2.5 -2 6.5
part arm.l    chest    upper_arm  l flesh   -1 17 -7   -1.5 10 -7.5
part fore.l   arm.l    forearm    l flesh   -1.5 10 -7.5   -1 3 -8
part hand.l   fore.l   hand       l flesh   -1 3 -8   -1 0 -8
part thigh.l  pelvis   thigh      l flesh   1 0 -3   4.5 -11 -6
part shin.l   thigh.l  shin       l flesh   4.5 -11 -6   4 -21.5 -7
part foot.l   shin.l   foot       l flesh   4 -21.5 -7   9.5 -23.5 -7
part thigh.r  pelvis   thigh      r flesh   0 0 3   -2 -12 5
part shin.r   thigh.r  shin       r flesh   -2 -12 5   -6.5 -21.5 6
part foot.r   shin.r   foot       r flesh   -6.5 -21.5 6   -1 -23.5 6
)";

// He stands in the lava to his waist: there are no legs to fall on.
constexpr std::string_view kChthon = R"(ragdoll-marks 1
name q1-chthon
pose walk1
height 265
forward 1 0 0
stands no
part pelvis  -      pelvis    - flesh  30 12 10    36 60 10
part belly   pelvis belly     - flesh  36 60 10    42 110 10
part chest   belly  chest     - flesh  42 110 10   30 185 8
part neck    chest  neck      - flesh  30 185 8    50 205 2
part head    neck   head      - flesh  50 205 2    72 250 0
part arm.r   chest  upper_arm r flesh  18 190 88   44 158 108
part fore.r  arm.r  forearm   r flesh  44 158 108  108 138 152
part hand.r  fore.r hand      r flesh  108 138 152 160 122 162
part arm.l   chest  upper_arm l flesh  20 186 -86  50 158 -106
part fore.l  arm.l  forearm   l flesh  50 158 -106 110 144 -136
part hand.l  fore.l hand      l flesh  110 144 -136 165 128 -138
)";

struct Row {
  std::string_view model, marks;
};
constexpr Row kRows[] = {
    {"progs/player.mdl", kPlayer},     {"progs/vwplayer.mdl", kPlayer},
    {"progs/soldier.mdl", kSoldier},   {"progs/dog.mdl", kDog},
    {"progs/demon.mdl", kDemon},       {"progs/enforcer.mdl", kEnforcer},
    {"progs/fish.mdl", kFish},         {"progs/hknight.mdl", kHknight},
    {"progs/knight.mdl", kKnight},     {"progs/ogre.mdl", kOgre},
    {"progs/shalrath.mdl", kShalrath}, {"progs/shambler.mdl", kShambler},
    {"progs/wizard.mdl", kWizard},     {"progs/zombie.mdl", kZombie},
    {"progs/mummy.mdl", kZombie},      {"progs/boss.mdl", kChthon},
};

}  // namespace

std::string_view q1_corpse_marks(std::string_view model) {
  for (const Row& r : kRows)
    if (r.model == model) return r.marks;
  return {};
}

}  // namespace shooters_edge::client
