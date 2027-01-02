// WHERE THE BONES AND THE FLESH ARE in the figures of Quake III Arena whose shape alone does not
// tell (client/figures/fallen_makeup.hpp), in the format engine/ragdoll/marks.hpp reads: the eye on
// two hands, the monk in his robe, the one on skates, and those whose stance folds an arm so close
// to the chest that its elbow was looked for in the wrong place (theirs lies where the rigid pieces
// of the two halves of the arm turn about one point in every pose). The points are in the figure's
// own units, its three parts joined as they stand at rest (x forward, y up, z to its right). Every
// other figure's bones are found by its shape.
//
// ge:summary Quake III Arena's hand-marked figures: their bones, joints and flesh
// ge:keywords corpse-marks ragdoll marks skeleton q3 orbb xaero slash doom razor
// ge:keywords visor tim anarki grunt keel elbow
// ge:skill assets shooter
// ge:test tests/shooters_edge_fallen_test.cpp
#include "shooters_edge/games/q3/client/q3_corpse_marks.hpp"

#include <string>
#include <string_view>
#include <utility>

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

constexpr std::string_view kDoom = R"(ragdoll-marks 1
name q3-doom
pose stand1
height 60.4
forward 1 0 0
stands yes
part pelvis - pelvis - flesh -0.8 4.8 0.4   -0.8 10.4 0.4
part belly pelvis belly - flesh -0.8 10.4 0.4   -0.4 16.8 0.0
part chest belly chest - flesh -0.4 16.8 0.0   -0.0 25.2 -0.4
part neck chest neck - flesh -0.0 25.2 -0.4   0.4 28.4 -0.4
part head neck head - flesh 0.4 28.4 -0.4   2.8 36.4 -0.4
part arm.r chest upper_arm r flesh -2.4 25.6 4.4   -10.6 20.2 7.6
part fore.r arm.r forearm r flesh -10.6 20.2 7.6   -5.6 16.0 10.6
part hand.r fore.r hand r flesh -5.6 16.0 10.6   0.8 13.6 10.0
part thigh.r pelvis thigh r flesh -1.6 5.2 4.4   -0.4 -7.2 7.2
part shin.r thigh.r shin r flesh -0.4 -7.2 7.2   -8.0 -17.2 4.8
part foot.r shin.r foot r flesh -8.0 -17.2 4.8   0.0 -22.8 8.4
part arm.l chest upper_arm l flesh 3.2 24.0 -6.4   6.0 14.6 -3.0
part fore.l arm.l forearm l flesh 6.0 14.6 -3.0   9.8 13.4 5.6
part hand.l fore.l hand l flesh 9.8 13.4 5.6   11.6 14.0 10.4
part thigh.l pelvis thigh l flesh -0.4 4.4 -3.2   5.6 -5.2 -4.8
part shin.l thigh.l shin l flesh 5.6 -5.2 -4.8   4.8 -18.8 -5.6
part foot.l shin.l foot l flesh 4.8 -18.8 -5.6   11.6 -22.8 -4.8
)";

constexpr std::string_view kRazor = R"(ragdoll-marks 1
name q3-razor
pose stand1
height 58.0
forward 1 0 0
stands yes
part pelvis - pelvis - flesh -0.0 7.2 -0.0   -0.8 11.6 -0.8
part belly pelvis belly - flesh -0.8 11.6 -0.8   -0.8 18.0 -0.8
part chest belly chest - flesh -0.8 18.0 -0.8   -0.4 26.0 -0.4
part neck chest neck - flesh -0.4 26.0 -0.4   -0.0 28.4 -0.4
part head neck head - flesh -0.0 28.4 -0.4   2.4 34.0 0.4
part arm.r chest upper_arm r flesh -3.6 24.0 3.6   -9.0 17.4 10.0
part fore.r arm.r forearm r flesh -9.0 17.4 10.0   -2.0 18.8 8.0
part hand.r fore.r hand r flesh -2.0 18.8 8.0   2.4 19.2 7.6
part thigh.r pelvis thigh r flesh -2.4 7.2 2.8   -2.8 -7.2 5.6
part shin.r thigh.r shin r flesh -2.8 -7.2 5.6   -10.4 -18.8 1.6
part foot.r shin.r foot r flesh -10.4 -18.8 1.6   -6.0 -22.8 8.0
part arm.l chest upper_arm l flesh 2.8 22.8 -4.4   8.7 15.0 -3.3
part fore.l arm.l forearm l flesh 8.7 15.0 -3.3   12.8 17.4 5.2
part hand.l fore.l hand l flesh 12.8 17.4 5.2   14.0 18.0 8.0
part thigh.l pelvis thigh l flesh 2.4 7.6 -2.8   10.0 -5.2 -2.4
part shin.l thigh.l shin l flesh 10.0 -5.2 -2.4   10.4 -19.6 -4.8
part foot.l shin.l foot l flesh 10.4 -19.6 -4.8   16.0 -22.8 -4.8
)";

constexpr std::string_view kVisor = R"(ragdoll-marks 1
name q3-visor
pose stand1
height 56.0
forward 1 0 0
stands yes
part pelvis - pelvis - flesh -0.8 5.2 -0.4   -2.0 10.8 -0.4
part belly pelvis belly - flesh -2.0 10.8 -0.4   -0.8 16.8 -0.4
part chest belly chest - flesh -0.8 16.8 -0.4   0.4 24.0 0.0
part neck chest neck - flesh 0.4 24.0 0.0   1.2 26.4 0.0
part head neck head - flesh 1.2 26.4 0.0   3.2 32.0 0.4
part arm.r chest upper_arm r flesh -4.4 25.6 3.2   -10.0 20.2 9.4
part fore.r arm.r forearm r flesh -10.0 20.2 9.4   -2.8 17.6 9.8
part hand.r fore.r hand r flesh -2.8 17.6 9.8   2.4 18.4 9.2
part thigh.r pelvis thigh r flesh -1.2 5.2 3.2   2.0 -9.2 8.0
part shin.r thigh.r shin r flesh 2.0 -9.2 8.0   -8.8 -18.0 4.4
part foot.r shin.r foot r flesh -8.8 -18.0 4.4   -0.0 -22.8 9.2
part arm.l chest upper_arm l flesh 4.0 22.0 -4.8   10.8 14.8 -4.0
part fore.l arm.l forearm l flesh 10.8 14.8 -4.0   12.6 16.8 8.0
part hand.l fore.l hand l flesh 12.6 16.8 8.0   14.0 17.2 11.2
part thigh.l pelvis thigh l flesh -0.4 5.2 -3.6   10.4 -4.4 -4.4
part shin.l thigh.l shin l flesh 10.4 -4.4 -4.4   7.2 -18.4 -6.8
part foot.l shin.l foot l flesh 7.2 -18.4 -6.8   16.0 -22.8 -9.6
)";

constexpr std::string_view kTim = R"(ragdoll-marks 1
name q3-tim
pose stand1
height 51.6
forward 1 0 0
stands yes
part pelvis - pelvis - flesh -2.0 0.4 1.6   -2.8 4.4 0.4
part belly pelvis belly - flesh -2.8 4.4 0.4   -2.0 10.0 0.0
part chest belly chest - flesh -2.0 10.0 0.0   -1.2 17.2 -0.0
part neck chest neck - flesh -1.2 17.2 -0.0   -0.8 20.0 -0.0
part head neck head - flesh -0.8 20.0 -0.0   1.2 27.2 0.8
part arm.r chest upper_arm r flesh -3.6 19.2 2.8   -9.8 14.8 10.6
part fore.r arm.r forearm r flesh -9.8 14.8 10.6   -4.0 12.4 10.0
part hand.r fore.r hand r flesh -4.0 12.4 10.0   -0.8 11.2 10.0
part thigh.r pelvis thigh r flesh -2.0 0.8 3.6   -1.2 -12.4 7.2
part shin.r thigh.r shin r flesh -1.2 -12.4 7.2   -9.2 -18.4 3.6
part foot.r shin.r foot r flesh -9.2 -18.4 3.6   -1.6 -23.2 8.0
part arm.l chest upper_arm l flesh 3.6 15.2 -4.8   8.0 8.0 -3.2
part fore.l arm.l forearm l flesh 8.0 8.0 -3.2   10.0 9.4 4.8
part hand.l fore.l hand l flesh 10.0 9.4 4.8   11.6 10.0 8.4
part thigh.l pelvis thigh l flesh -2.0 -0.4 -0.4   7.2 -8.0 -2.8
part shin.l thigh.l shin l flesh 7.2 -8.0 -2.8   5.2 -19.6 -4.8
part foot.l shin.l foot l flesh 5.2 -19.6 -4.8   12.4 -23.2 -7.2
)";

constexpr std::string_view kAnarki = R"(ragdoll-marks 1
name q3-anarki
pose stand1
height 62.4
forward 1 0 0
stands yes
part pelvis - pelvis - flesh -4.4 10.8 -1.2   -4.4 16.0 -1.2
part belly pelvis belly - flesh -4.4 16.0 -1.2   -4.4 22.0 -1.2
part chest belly chest - flesh -4.4 22.0 -1.2   -4.8 30.0 -0.8
part neck chest neck - flesh -4.8 30.0 -0.8   -4.4 32.8 -0.8
part head neck head - flesh -4.4 32.8 -0.8   -3.2 40.8 -0.4
part arm.r chest upper_arm r flesh -7.6 29.6 1.6   -12.0 22.6 7.4
part fore.r arm.r forearm r flesh -12.0 22.6 7.4   -6.4 22.6 5.6
part hand.r fore.r hand r flesh -6.4 22.6 5.6   -2.8 21.6 5.6
part thigh.r pelvis thigh r flesh -5.6 10.8 1.2   -1.2 -1.2 8.0
part shin.r thigh.r shin r flesh -1.2 -1.2 8.0   -9.2 -16.8 0.0
part foot.r shin.r foot r flesh -9.2 -16.8 0.0   -2.4 -20.4 -11.2
part arm.l chest upper_arm l flesh -2.0 28.8 -6.0   3.6 22.0 -4.0
part fore.l arm.l forearm l flesh 3.6 22.0 -4.0   6.4 21.9 2.4
part hand.l fore.l hand l flesh 6.4 21.9 2.4   8.4 21.2 4.8
part thigh.l pelvis thigh l flesh -2.8 10.4 -3.2   7.6 1.2 -0.4
part shin.l thigh.l shin l flesh 7.6 1.2 -0.4   3.2 -16.8 -4.8
part foot.l shin.l foot l flesh 3.2 -16.8 -4.8   -1.6 -20.4 -4.0
)";

constexpr std::string_view kGrunt = R"(ragdoll-marks 1
name q3-grunt
pose stand1
height 58.0
forward 1 0 0
stands yes
part pelvis - pelvis - flesh -1.6 4.8 0.4   -1.6 10.8 0.4
part belly pelvis belly - flesh -1.6 10.8 0.4   -0.0 17.2 0.8
part chest belly chest - flesh -0.0 17.2 0.8   1.6 25.6 1.2
part neck chest neck - flesh 1.6 25.6 1.2   2.4 28.0 1.2
part head neck head - flesh 2.4 28.0 1.2   4.0 34.0 1.6
part arm.r chest upper_arm r flesh -6.0 24.0 5.2   -12.4 17.0 11.2
part fore.r arm.r forearm r flesh -12.4 17.0 11.2   -3.9 15.9 11.0
part hand.r fore.r hand r flesh -3.9 15.9 11.0   1.2 15.6 11.2
part thigh.r pelvis thigh r flesh -1.6 5.2 4.4   1.6 -7.2 10.0
part shin.r thigh.r shin r flesh 1.6 -7.2 10.0   -9.2 -17.6 5.2
part foot.r shin.r foot r flesh -9.2 -17.6 5.2   -1.6 -22.8 8.8
part arm.l chest upper_arm l flesh 4.8 21.2 -6.0   10.2 13.2 -2.4
part fore.l arm.l forearm l flesh 10.2 13.2 -2.4   12.0 15.0 8.8
part hand.l fore.l hand l flesh 12.0 15.0 8.8   13.6 15.2 12.4
part thigh.l pelvis thigh l flesh -1.6 4.8 -3.6   9.2 -2.8 -4.8
part shin.l thigh.l shin l flesh 9.2 -2.8 -4.8   8.4 -19.2 -6.0
part foot.l shin.l foot l flesh 8.4 -19.2 -6.0   14.8 -22.8 -8.4
)";

constexpr std::string_view kSlash = R"(ragdoll-marks 1
name q3-slash
pose stand1
height 73.6
forward 1 0 0
stands yes
part pelvis - pelvis - flesh -1.2 13.6 0.0   -1.2 17.2 0.0
part belly pelvis belly - flesh -1.2 17.2 0.0   -0.5 20.7 0.0
part chest belly chest - flesh -0.5 20.7 0.0   -1.2 30.0 0.0
part neck chest neck - flesh -1.2 30.0 0.0   -2.0 32.4 -0.5
part head neck head - flesh -2.0 32.4 -0.5   0.4 40.0 -0.4
part arm.r chest upper_arm r flesh -4.4 31.6 2.0   -8.8 26.2 5.6
part fore.r arm.r forearm r flesh -8.8 26.2 5.6   -2.2 24.4 5.5
part hand.r fore.r hand r flesh -2.2 24.4 5.5   0.8 24.4 6.0
part thigh.r pelvis thigh r flesh -2.8 14.4 2.4   -1.5 0.8 7.0
part shin.r thigh.r shin r flesh -1.5 0.8 7.0   -4.1 -11.4 7.6
part foot.r shin.r foot r flesh -4.1 -11.4 7.6   -5.2 -14.8 16.0
part arm.l chest upper_arm l flesh -0.4 30.2 -4.2   4.8 25.2 -1.0
part fore.l arm.l forearm l flesh 4.8 25.2 -1.0   11.2 22.7 3.1
part hand.l fore.l hand l flesh 11.2 22.7 3.1   14.4 22.0 6.4
part thigh.l pelvis thigh l flesh 1.2 14.2 -2.1   5.4 0.4 -4.2
part shin.l thigh.l shin l flesh 5.4 0.4 -4.2   4.7 -11.6 -7.2
part foot.l shin.l foot l flesh 4.7 -11.6 -7.2   13.2 -14.8 -9.6
)";

constexpr std::string_view kKeel = R"(ragdoll-marks 1
name q3-keel
pose stand1
height 64.4
forward 1 0 0
stands yes
part pelvis - pelvis - flesh 0.4 10.4 -0.4   1.2 14.8 0.0
part belly pelvis belly - flesh 1.2 14.8 0.0   0.8 22.0 0.4
part chest belly chest - flesh 0.8 22.0 0.4   0.0 31.6 0.4
part neck chest neck - flesh 0.0 31.6 0.4   0.8 34.4 0.4
part head neck head - flesh 0.8 34.4 0.4   3.6 39.6 0.4
part arm.r chest upper_arm r flesh -4.4 28.4 8.0   -10.8 20.8 12.0
part fore.r arm.r forearm r flesh -10.8 20.8 12.0   -3.6 20.4 12.4
part hand.r fore.r hand r flesh -3.6 20.4 12.4   -0.0 20.0 12.4
part thigh.r pelvis thigh r flesh -2.4 10.0 3.6   -4.0 -6.4 10.4
part shin.r thigh.r shin r flesh -4.0 -6.4 10.4   -7.6 -18.4 5.2
part foot.r shin.r foot r flesh -7.6 -18.4 5.2   -0.4 -23.2 14.0
part arm.l chest upper_arm l flesh 4.8 28.0 -6.8   9.2 18.8 -0.4
part fore.l arm.l forearm l flesh 9.2 18.8 -0.4   13.6 19.6 8.0
part hand.l fore.l hand l flesh 13.6 19.6 8.0   16.0 20.0 12.4
part thigh.l pelvis thigh l flesh 3.2 10.8 -4.8   5.2 -6.8 -5.2
part shin.l thigh.l shin l flesh 5.2 -6.8 -5.2   8.0 -19.6 -12.0
part foot.l shin.l foot l flesh 8.0 -19.6 -12.0   16.8 -23.2 -10.0
)";

constexpr std::pair<std::string_view, std::string_view> kMarked[] = {
    {"orbb", kOrbb}, {"xaero", kXaero},   {"doom", kDoom},   {"razor", kRazor}, {"visor", kVisor},
    {"tim", kTim},   {"anarki", kAnarki}, {"grunt", kGrunt}, {"slash", kSlash}, {"keel", kKeel},
};

}  // namespace

std::string_view q3_corpse_marks(std::string_view model) {
  for (const auto& [name, marks] : kMarked)
    if (model == name) return marks;
  return kHumanMarks;
}

std::string_view q3_file_marks(std::string_view file) {
  constexpr std::string_view kPlayers = "models/players/";
  if (!file.starts_with(kPlayers)) return {};
  file.remove_prefix(kPlayers.size());
  const std::string_view name = file.substr(0, file.find('/'));
  const std::string_view marks = q3_corpse_marks(name);
  if (name == "slash") {
    // Under her skates lies a picture that only adds light: her own game counts it in her height,
    // and another game's window leaves it out.
    static const std::string shorter = [&] {
      constexpr std::string_view kHeight = "height 73.6";
      std::string text(marks);
      text.replace(text.find(kHeight), kHeight.size(), "height 59.6");
      return text;
    }();
    return shorter;
  }
  return marks == kHumanMarks ? std::string_view{} : marks;
}

}  // namespace shooters_edge::client
