// Return to Castle Wolfenstein's saves (rtcw/server/rtcw_save.hpp): a level saved, loaded and run
// on is, frame by frame, the level that never stopped; its player gets his body back; what cannot
// be saved or loaded says why.
//
// ge:summary Tests: Return to Castle Wolfenstein's saves: played on alike, the player's return
// ge:keywords rtcw save load digest resume held refused damaged test
// ge:skill save shooter testing
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "rtcw_rules_hall.hpp"
#include "shooters_edge/rtcw/server/rtcw_save.hpp"

namespace {

using namespace rtcw_hall;

constexpr std::string_view kScript =
    "hans\n{\n  spawn\n  {\n    mount gun\n    wait 2500\n    unmount\n    wait 500\n"
    "    accum 1 bitset 2\n  }\n}\n";

// A level with a little of everything going on: a gunner firing, a door, a light, a crate to break.
struct Busy : Hall {
  Busy()
      : Hall({{R"("classname" "misc_mg42" "targetname" "gun" "origin" "200 0 20" "angle" "180")"},
              {R"("classname" "ai_soldier" "ainame" "hans" "angle" "180" "origin" "228 0 24")"},
              {R"("classname" "func_door" "targetname" "door" "angle" "90" "wait" "1")", true},
              {R"("classname" "func_explosive" "targetname" "crate" "health" "20")", true, false,
               300},
              {R"("classname" "item_health" "origin" "0 80 24")"},
              {R"("classname" "trigger_relay" "targetname" "relay" "target" "door" "delay" "1")"}},
             kScript) {
    joined("hans");
    r->game.clients[0].stats[gc::kRtcwStatHealth] = 9999;
    use("relay");
  }
};

std::vector<uint8_t> saved(const Hall& h) {
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(sv::rtcw_save(*h.r, 1, bytes, error), error);
  return bytes;
}

// The save read over the level started anew, its load not counted and its player never away.
void stop_and_go_on(Hall& h) {
  const std::vector<uint8_t> bytes = saved(h);
  auto again = std::make_unique<sv::RtcwGameRules>();
  again->set = h.r->set;
  h.start(*again);
  std::string error;
  CHECK_MSG(sv::rtcw_load(*again, bytes, "a save", error), error);
  CHECK(again->held && again->campaign.mission.attempts == 1);
  again->held = false;
  again->campaign.mission.attempts = 0;
  h.r = std::move(again);
}

}  // namespace

TEST(a_level_loaded_plays_on_as_the_one_that_never_stopped) {
  Busy stayed;
  Busy stopped;
  for (int leg = 0; leg < 8; ++leg) {
    CHECK_MSG(sv::rtcw_save_digest(*stayed.r) == sv::rtcw_save_digest(*stopped.r),
              "apart in leg " + std::to_string(leg));
    stop_and_go_on(stopped);
    CHECK_MSG(sv::rtcw_save_digest(*stayed.r) == sv::rtcw_save_digest(*stopped.r),
              "a load changed it in leg " + std::to_string(leg));
    stayed.stand(700);
    stopped.stand(700);
  }
  CHECK(stayed.r->campaign.faults.empty());
}

TEST(the_player_comes_back_to_his_body_and_the_level_waits_for_him) {
  Busy t;
  t.yaw = 90;
  t.stand(300);
  const std::vector<uint8_t> bytes = saved(t);
  const gc::RtcwPlayerState before = t.r->game.clients[0];
  t.start(*t.r);
  std::string error;
  CHECK_MSG(sv::rtcw_load(*t.r, bytes, "a save", error), error);
  const uint64_t held = sv::rtcw_save_digest(*t.r);
  sv::rtcw_rules_frame(*t.r, 90'000);
  CHECK(sv::rtcw_save_digest(*t.r) == held);
  CHECK(!sv::rtcw_save_problem(*t.r).empty());
  CHECK(sv::rtcw_rules_connect(*t.r, 0, "\\name\\BJ", true).empty());
  sv::rtcw_rules_resume(*t.r, 0);
  const gc::RtcwPlayerState& now = t.r->game.clients[0];
  CHECK(!t.r->held && now.stats[gc::kRtcwStatHealth] == before.stats[gc::kRtcwStatHealth]);
  gc::RtcwCommand cmd;
  cmd.server_time = now.command_time + 50;
  sv::rtcw_rules_move(*t.r, 0, cmd);
  CHECK(now.origin[0] == before.origin[0] && now.origin[1] == before.origin[1]);
  CHECK_MSG(now.view_angles[1] > 89.9f && now.view_angles[1] < 90.1f,
            "looking along " + std::to_string(now.view_angles[1]));
}

TEST(what_cannot_be_saved_or_loaded_says_why) {
  Busy t;
  std::vector<uint8_t> bytes = saved(t);
  sv::RtcwSaveHead head;
  std::string error;
  CHECK(sv::rtcw_save_head(bytes, "a save", head, error));
  CHECK(head.map == "hall" && head.skill == 1 && head.level_ms == t.r->game.level_time);

  auto other = std::make_unique<sv::RtcwGameRules>();
  other->set = t.r->set;
  other->set.map_name = "cellar";
  t.start(*other);
  CHECK(!sv::rtcw_load(*other, bytes, "a save", error));
  CHECK_MSG(error.find("hall") != std::string::npos, error);
  bytes[bytes.size() / 2] ^= 1;
  CHECK(!sv::rtcw_save_head(bytes, "a save", head, error) && !error.empty());

  t.r->game.clients[0].stats[gc::kRtcwStatHealth] = 0;
  CHECK(!sv::rtcw_save(*t.r, 1, bytes, error) && !error.empty());
}
