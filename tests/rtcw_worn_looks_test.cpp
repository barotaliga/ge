// The look and the sounds of another game's weapons in Return to Castle Wolfenstein's hands: a row
// for every arm, the frames they move through, their beam and streak, and what their missiles are
// told as in a scene.
//
// ge:summary Tests: worn weapons' looks, view frames, beams, streaks and missiles in a scene
// ge:keywords rtcw classic-remix sv_wear worn-looks worn-lines beam rail missile scene test
// ge:skill classic render
#include "shooters_edge/rtcw/client/rtcw_worn_looks.hpp"

#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/rtcw/client/rtcw_worn_lines.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

namespace {

constexpr auto kSingle = gc::RtcwRelease::kSingle;
constexpr auto kMulti = gc::RtcwRelease::kMulti;

// The beam of the last game built that has one worn over the tesla gun.
const cl::RtcwWornLook* beam() {
  for (const std::string_view id : cl::rtcw_worn_games()) {
    const cl::RtcwWornLook* look =
        cl::rtcw_worn_look(gc::rtcw_worn(id, kSingle), gc::kRtcwWeaponTesla);
    if (look != nullptr && look->line == cl::RtcwWornLine::kBeam) return look;
  }
  return nullptr;
}

const auto kWallAtHalf = [](const std::array<float, 3>&, const std::array<float, 3>&) {
  return 0.5f;
};

}  // namespace

TEST(every_arm_of_every_game_has_a_look_in_both_releases) {
  for (const std::string_view id : cl::rtcw_worn_games())
    for (const gc::RtcwRelease release : {kSingle, kMulti}) {
      const gc::RtcwWorn* worn = gc::rtcw_worn(id, release);
      CHECK_MSG(worn != nullptr, std::string(id));
      const int32_t count =
          release == kSingle ? int32_t{gc::kRtcwWeaponCount} : int32_t{gc::kRtcwMpWeaponCount};
      for (int32_t w = 1; w < count; ++w) {
        const gc::RtcwWornArm* arm = gc::rtcw_worn_arm(worn, w);
        const cl::RtcwWornLook* look = cl::rtcw_worn_look(worn, w);
        const std::string at = std::string(id) + " " + std::to_string(w);
        CHECK_MSG((arm == nullptr) == (look == nullptr), at);
        if (look == nullptr || arm == nullptr) continue;
        CHECK_MSG(!look->view.empty() && look->fire.starts_with("sound/"), at);
        CHECK_MSG(look->fire.find("sound/", 1) == std::string::npos, at);
        CHECK_MSG(look->icon.empty() == (arm->cost == 0 && id == "q1"), at);
        // What flies is seen, and only a line strikes with no missile.
        CHECK_MSG(look->line == cl::RtcwWornLine::kNone || look->missile.empty(), at);
      }
    }
  CHECK(cl::rtcw_worn_look(nullptr, gc::kRtcwWeaponMp40) == nullptr);
  CHECK(cl::rtcw_worn_looks("rtcw").empty());
}

TEST(a_weapon_at_the_eye_moves_once_a_shot_or_as_long_as_it_fires) {
  cl::RtcwWornLook once;
  once.rest = 9, once.first = 3, once.last = 5;
  CHECK(cl::rtcw_worn_view_frame(once, 5000, -1, false) == 9);
  CHECK(cl::rtcw_worn_view_frame(once, 5000, 0, true) == 3);
  CHECK(cl::rtcw_worn_view_frame(once, 5000, 250, true) == 5);
  CHECK(cl::rtcw_worn_view_frame(once, 5000, 300, true) == 9);
  once.loops = true;
  CHECK(cl::rtcw_worn_view_frame(once, 400, 100, true) == 4);
  CHECK(cl::rtcw_worn_view_frame(once, 400, 100, false) == 9);
}

TEST(a_beam_reaches_the_wall_or_the_body_before_it) {
  const cl::RtcwWornLook* look = beam();
  if (look == nullptr) return;
  cl::RtcwWornLines lines;
  ge::core::Rng dice(1);
  cl::RtcwWornLineAsk ask;
  ask.entity = 2, ask.look = look, ask.reach = 600, ask.firing = true;
  lines.asked = {ask};
  cl::step_rtcw_worn_lines(lines, {}, 1000, dice, kWallAtHalf);
  CHECK(lines.asked.empty() && lines.pieces.empty());
  CHECK(lines.ribbons.size() == 1 && lines.lights.size() == 1);
  CHECK(std::abs(lines.ribbons.at(0).joints.at(1).at[0] - 300) < 0.01f);
  cl::RtcwSceneBox body{};
  body.least[0] = 100, body.most[0] = 130;
  body.least[1] = body.least[2] = -10, body.most[1] = body.most[2] = 10;
  ask.has_piece = true;  // laid of its game's own model, a length after another
  lines.asked = {ask};
  cl::step_rtcw_worn_lines(lines, std::span(&body, 1), 1010, dice, kWallAtHalf);
  CHECK(lines.ribbons.empty());
  CHECK_MSG(lines.pieces.size() == 4, std::to_string(lines.pieces.size()));
  ask.firing = false;
  lines.asked = {ask};
  cl::step_rtcw_worn_lines(lines, {}, 1020, dice, kWallAtHalf);
  CHECK(lines.pieces.empty() && lines.ribbons.empty() && lines.lights.empty());
}

TEST(a_streak_is_left_once_a_shot_and_fades) {
  cl::RtcwWornLook rail;
  rail.line = cl::RtcwWornLine::kRail;
  cl::RtcwWornLines lines;
  ge::core::Rng dice(1);
  cl::RtcwWornLineAsk ask;
  ask.entity = 2, ask.look = &rail, ask.reach = 600, ask.shot_ms = 1000;
  for (const int32_t now : {1000, 1016, 1032}) {
    lines.asked = {ask};
    cl::step_rtcw_worn_lines(lines, {}, now, dice, kWallAtHalf);
    CHECK_MSG(lines.ribbons.size() == 1, std::to_string(now));
  }
  ask.shot_ms = 1100;
  lines.asked = {ask};
  cl::step_rtcw_worn_lines(lines, {}, 1100, dice, kWallAtHalf);
  CHECK(lines.ribbons.size() == 2);
  cl::step_rtcw_worn_lines(lines, {}, 3000, dice, kWallAtHalf);
  CHECK(lines.ribbons.empty());
}

TEST(a_marked_missile_is_told_as_the_other_games_and_no_other_is) {
  const cl::RtcwSceneBook book = cl::rtcw_scene_book(std::vector<std::string>(2048), kSingle, 1);
  constexpr int32_t kMissile = 3;
  gc::RtcwEntityState own{}, theirs{};
  own.number = 90, own.type = kMissile, own.weapon = gc::kRtcwWeaponPanzerfaust;
  own.pos.kind = 2, own.pos.time = 1000, own.pos.delta[1] = 900;
  theirs = own, theirs.number = 91, theirs.damage_flags = gc::kRtcwWornMissile;
  const std::vector<gc::RtcwEntityState> told{own, theirs};
  for (const std::string_view id : cl::rtcw_worn_games()) {
    cl::RtcwSceneIn in;
    in.entities = told;
    in.time_ms = 1000;
    in.worn = gc::rtcw_worn(id, kSingle);
    cl::RtcwScene out;
    cl::rtcw_scene(book, in, &out);
    CHECK(out.models.size() == 2 && out.worn == in.worn);
    CHECK(out.models.at(0).worn == 0);
    CHECK(out.models.at(1).worn == gc::kRtcwWeaponPanzerfaust);
    in.worn = nullptr;  // a server that has stopped
    cl::rtcw_scene(book, in, &out);
    CHECK(out.models.size() == 2 && out.models.at(1).worn == 0);
  }
}
