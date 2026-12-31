// What the player of Return to Castle Wolfenstein's campaign is told he looks at: a thing by its
// kind and how far it is, what a use area works, what a map says instead, the way out, a man's
// back with the knife in hand.
//
// ge:summary Tests: Return to Castle Wolfenstein's cursor hints, the exit's and the knife's
// ge:keywords rtcw cursor-hint cursorhint exit door use-area knife zoom test
// ge:skill shooter testing
#include <string>

#include "check.hpp"
#include "rtcw_rules_hall.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_hints.hpp"

namespace {

using namespace rtcw_hall;
using gc::RtcwHint;

RtcwHint seen(Hall& h) {
  h.stand(150);
  return RtcwHint(h.r->game.clients[0].cursor_hint);
}
int32_t value(const Hall& h) { return h.r->game.clients[0].cursor_hint_value; }

}  // namespace

TEST(a_maps_words_name_the_hints) {
  CHECK(gc::rtcw_sp_hint_named("hint_none") == RtcwHint::kForcedNone);
  CHECK(gc::rtcw_sp_hint_named("HINT_Door_Rotating") == RtcwHint::kSwingingDoor);
  CHECK(int(gc::rtcw_sp_hint_named("hint_exit")) == 33);
  CHECK(int(gc::rtcw_sp_hint_named("hint_build")) == 41);
  for (const char* word : {"", "door", "hint_", "hint_gate"})
    CHECK_MSG(gc::rtcw_sp_hint_named(word) == RtcwHint::kNone, word);
}

TEST(each_thing_is_told_by_its_kind_from_where_it_can_be_used) {
  struct Case {
    const char* keys;
    float ahead;
    RtcwHint hint;
    int32_t value;
  };
  for (const Case& c : {
           Case{R"("classname" "func_door" "angle" "90")", 60, RtcwHint::kDoor, 0},
           Case{R"("classname" "func_door" "angle" "90")", 120, RtcwHint::kNone, 0},
           Case{R"("classname" "func_button" "angle" "0")", 60, RtcwHint::kButton, 0},
           Case{R"("classname" "func_explosive" "health" "20")", 50, RtcwHint::kBreakable, 20},
           Case{R"("classname" "func_explosive" "health" "20")", 80, RtcwHint::kNone, 0},
           Case{R"("classname" "func_explosive" "health" "20" "cursorhint" "hint_none")", 50,
                RtcwHint::kForcedNone, 20},
           Case{R"("classname" "func_static")", 60, RtcwHint::kNone, 0},
           Case{R"("classname" "trigger_aidoor")", 60, RtcwHint::kNone, 0},
       }) {
    Hall h({{c.keys, true, false, c.ahead}});
    const std::string where = std::string(c.keys) + " at " + std::to_string(c.ahead);
    const RtcwHint got = seen(h);
    CHECK_MSG(got == c.hint && value(h) == c.value, where + ": " + std::to_string(int(got)));
  }
}

TEST(a_use_area_shows_what_it_works_or_what_the_map_says) {
  const std::string area = R"("classname" "func_invisible_user" "target" "it")";
  const Thing door{R"("classname" "func_door" "targetname" "it" "angle" "90")", true, false, 300};
  Hall works({{area, true}, door});
  CHECK(seen(works) == RtcwHint::kDoor);
  Hall says({{area + R"( "cursorhint" "hint_activate")", true}, door});
  CHECK(seen(says) == RtcwHint::kActivate);
  Hall silent({{area + R"( "cursorhint" "hint_none")", true}, door});
  CHECK(seen(silent) == RtcwHint::kForcedNone);
  Hall nothing({{area, true}});
  CHECK(seen(nothing) == RtcwHint::kBadUser);
}

TEST(the_way_out_says_whether_the_level_can_be_left) {
  Hall h({{R"("classname" "ai_trigger" "ainame" "player" "target" "endmap")", true, false, 150}});
  h.r->campaign.mission.needed = 1;
  CHECK(seen(h) == RtcwHint::kNoExit);
  CHECK_MSG(value(h) == 149, std::to_string(value(h)));
  h.r->campaign.mission.met = 1;
  CHECK(seen(h) == RtcwHint::kExit);
  h.r->campaign.mission.leaving = sv::RtcwLeaving::kWaiting;
  h.yaw = 180;
  CHECK(seen(h) == RtcwHint::kExit && value(h) == 0);
}

TEST(a_stab_at_a_mans_back_kills_him_and_one_at_his_face_does_not) {
  for (const bool behind : {true, false}) {
    Hall h({{R"("classname" "ai_soldier" "ainame" "hans" "origin" "44 0 24")"}});
    const int32_t hans = h.joined("hans");
    gc::RtcwPlayerState& ps = h.r->game.clients[0];
    gc::RtcwPlayerState& his = h.r->game.clients[size_t(hans)];
    ps.weapon = gc::kRtcwWeaponKnife;
    his.stats[gc::kRtcwStatHealth] = 90;
    const auto turned = [&] { his.view_angles[1] = behind ? 0.0f : 180.0f; };
    turned();
    h.r->campaign.marks[0].not_target = true;
    gc::RtcwCommand cmd;
    // The hint is read off where he looks as the player moves.
    h.r->seats[0].hint_due = 0;
    cmd.server_time = h.r->game.level_time;
    cmd.weapon = gc::kRtcwWeaponKnife;
    sv::rtcw_rules_move(*h.r, 0, cmd);
    CHECK_MSG((RtcwHint(ps.cursor_hint) == RtcwHint::kKnife) == behind,
              std::to_string(ps.cursor_hint));
    ps.weapon_time = 0;
    ps.weapon_state = 0;
    for (int n = 0; n < 12; ++n) {
      turned();
      sv::rtcw_rules_frame(*h.r, h.r->game.level_time + 50);
      cmd.server_time = h.r->game.level_time;
      cmd.buttons = gc::kRtcwButtonAttack;
      turned();
      sv::rtcw_rules_move(*h.r, 0, cmd);
      if (his.stats[gc::kRtcwStatHealth] < 90) break;
    }
    const int32_t left = his.stats[gc::kRtcwStatHealth];
    CHECK_MSG(behind ? left <= 0 : (left > 60 && left < 90), std::to_string(left));
  }
}
