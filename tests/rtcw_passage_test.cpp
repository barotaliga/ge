// A Return to Castle Wolfenstein campaign level begun, left and lost
// (games/rtcw/server/rtcw_opening.hpp, rtcw_passage.hpp): all must be there before it begins, it
// saves itself with its start still to run, the player's things go to the level they are for, and a
// death goes back to the last save.
//
// ge:summary Tests: Return to Castle Wolfenstein's levels begun, left, lost and carried on from
// ge:keywords rtcw playerstart autosave current changelevel persistent carry fade death freeze test
// ge:skill save shooter testing
#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "rtcw_rules_hall.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_opening.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_save.hpp"

namespace {

using namespace rtcw_hall;

constexpr std::string_view kScript =
    "player\n{\n  spawn\n  {\n    accum 2 inc 1\n    objectivesneeded 3\n    trigger player "
    "later\n  }\n"
    "  trigger later\n  {\n    accum 3 inc 1\n  }\n  playerstart\n  {\n    accum 1 inc 1\n  }\n"
    "  trigger out\n  {\n    changelevel cellar 3000 persistent\n  }\n}\n"
    "hans\n{\n  spawn\n  {\n    accum 1 inc 1\n  }\n}\n";

struct Level : Hall {
  Level()
      : Hall({{R"("classname" "ai_soldier" "ainame" "hans" "origin" "228 0 24")"},
              {R"("classname" "ai_trigger" "ainame" "player" "target" "out")", true}},
             kScript) {}
  int32_t counted(size_t n) const {
    return r->campaign.scripts[size_t(r->campaign.script_of[0])].script.counters[n];
  }
  int32_t starts() const { return counted(1); }
  gc::RtcwPlayerState& player() { return r->game.clients[0]; }
  bool said(std::string_view text) const {
    return std::any_of(r->out.begin(), r->out.end(),
                       [&](const sv::RtcwClientText& t) { return t.text == text; });
  }
  std::string fade() const { return r->texts[size_t(sv::kRtcwSpTextFade)]; }
};

}  // namespace

TEST(a_level_begins_once_everyone_is_there_and_saves_itself) {
  Level t;
  t.anew();
  t.pass(50);
  CHECK(t.r->campaign.gathering && t.r->saves.empty() && t.starts() == 0);
  CHECK(t.counted(2) == 1 && t.r->campaign.mission.needed == 3 && t.counted(3) == 0);
  CHECK(sv::rtcw_out_of_play(*t.r) && !sv::rtcw_save_problem(*t.r).empty());
  t.pass(1000);
  CHECK(!t.r->campaign.gathering && t.starts() == 1 && t.counted(2) == 1);
  CHECK(t.r->saves.size() == 2);
  if (t.r->saves.size() != 2) return;
  CHECK(t.r->saves[0].slot == "autosave/hall" && t.r->saves[1].slot == "current");
  t.pass(1200);
  CHECK(!sv::rtcw_out_of_play(*t.r) && sv::rtcw_save_problem(*t.r).empty());

  // The first has the level's start still to come, the second behind it.
  for (const int32_t behind : {0, 1}) {
    Level again;
    again.start(*again.r);
    std::string error;
    const sv::RtcwOwnSave& save = t.r->saves[size_t(behind)];
    CHECK_MSG(sv::rtcw_load(*again.r, save.bytes, save.slot, error), error);
    CHECK(again.starts() == behind);
    CHECK(sv::rtcw_rules_connect(*again.r, 0, "\\name\\BJ", true).empty());
    sv::rtcw_rules_resume(*again.r, 0);
    CHECK(again.fade().starts_with("0 "));
    sv::rtcw_rules_frame(*again.r, again.r->game.level_time + 50);
    CHECK(again.starts() == 1 && again.r->saves.empty());
  }
}

TEST(what_the_player_carries_goes_to_the_level_it_is_for) {
  for (const std::string_view map : {"hall", "attic"}) {
    Level t;
    sv::RtcwLuggage& carried = t.r->set.carried;
    carried = sv::rtcw_carry(t.player(), map);
    carried.stats[gc::kRtcwStatHealth] = 37;
    carried.ammo[5] = 12;
    t.anew();
    t.pass(1500);
    const bool his = map == "hall";
    CHECK((t.player().stats[gc::kRtcwStatHealth] == 37) == his);
    CHECK((t.player().ammo[5] == 12) == his);
    CHECK(t.r->set.carried.map.empty());
  }
}

TEST(a_level_is_left_with_the_players_things_and_he_stands_still) {
  Level t;
  t.r->campaign.mission.needed = 0;
  t.stand(1000);
  t.player().ammo[7] = 21;
  t.player().origin[0] = 65;
  t.stand(100);  // he touches it as he moves, and the next frame's script hears of it
  const sv::RtcwMission& mission = t.r->campaign.mission;
  CHECK(mission.leaving == sv::RtcwLeaving::kWaiting && mission.next_map == "cellar");
  CHECK(t.r->campaign.carried.map == "cellar" && t.r->campaign.carried.ammo[7] == 21);
  CHECK(t.said("mu_play sound/music/l_complete_1.wav 0\n") && t.said("snd_fade 0 4000"));
  t.stand(50);
  CHECK_MSG(t.fade().starts_with("1 ") && t.fade().ends_with(" 3750"), t.fade());
  const float x = t.player().origin[0];
  gc::RtcwCommand cmd;
  cmd.server_time = t.player().command_time + 50;
  cmd.forward_move = 127;
  sv::rtcw_rules_move(*t.r, 0, cmd);
  CHECK(t.player().origin[0] == x && t.player().move_type == gc::kRtcwMoveFreeze);
  bool left = false;
  for (int i = 0; i < 100 && !left; ++i) {
    t.stand(50);
    left = t.r->campaign.leave == sv::RtcwLeaveNow::kNextMap;
  }
  CHECK(left);
}

TEST(a_dead_player_goes_back_to_the_last_save) {
  Level t;
  t.stand(1000);
  const int32_t fell = t.r->game.level_time;
  sv::rtcw_harm(*t.r, {.target = 0, .attacker = 0, .damage = 9000});
  CHECK(t.player().stats[gc::kRtcwStatHealth] <= 0);
  bool back = false;
  for (int i = 0; i < 200 && !back; ++i) {
    t.stand(50);
    back = t.r->campaign.leave == sv::RtcwLeaveNow::kRestart;
  }
  // He lies 1.7 s, and the fade takes six more.
  const int32_t took = t.r->game.level_time - fell;
  CHECK_MSG(back && took > 7700 && took < 8000, std::to_string(took));
  CHECK(t.fade().starts_with("1 ") && t.said("snd_fade 0 6000"));
}
