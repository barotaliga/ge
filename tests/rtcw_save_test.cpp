// Return to Castle Wolfenstein's saves (games/rtcw/server/rtcw_save.hpp): a level saved, loaded and
// run on is, frame by frame, the level that never stopped; its player gets his body back; what
// cannot be saved or loaded says why.
//
// ge:summary Tests: Return to Castle Wolfenstein's saves: played on alike, the player's return
// ge:keywords rtcw save load digest resume held refused damaged test
// ge:skill save shooter testing
#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "rtcw_rules_hall.hpp"
#include "save/file.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_opening.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_save.hpp"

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

TEST(a_guests_duck_goes_on_in_a_loaded_level) {
  Busy h;
  h.r->campaign.guests[1].duck = {3, true, true, true, 12.5};
  stop_and_go_on(h);
  const sv::RtcwGuestDuck& d = h.r->campaign.guests[1].duck;
  CHECK(d.duck_frame == 3 && d.duck_fresh && d.duck_shoot && d.ducked && d.duck_hold == 12.5);
}

TEST(a_guest_is_as_hard_in_a_loaded_level) {
  Busy h;
  h.r->campaign.guests[1].harm = 0.4F;
  h.r->campaign.guests[1].harm_left = 0.8F;
  h.r->campaign.casts[0].harm = 0.4F;
  stop_and_go_on(h);
  CHECK(h.r->campaign.guests[1].harm == 0.4F && h.r->campaign.guests[1].harm_left == 0.8F);
  CHECK(h.r->campaign.casts[0].harm == 0.4F);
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
  t.r->campaign.scene.settings = {{"g_episode", "2"}, {"g_episode", "3"}};
  std::vector<uint8_t> bytes = saved(t);
  sv::RtcwSaveHead head;
  std::string error;
  CHECK(sv::rtcw_save_head(bytes, "a save", head, error));
  ge::save::Header header;
  ge::save::Meta meta;
  CHECK(ge::save::peek(bytes, header, meta, error));
  CHECK_MSG(meta.title.starts_with("Mission 4: hall, "), meta.title);  // counted from nought
  CHECK(head.map == "hall" && head.skill == 1 && head.level_ms == t.r->game.level_time);
  CHECK(head.health == t.r->game.clients[0].stats[gc::kRtcwStatHealth] && head.episode == "3");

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

TEST(what_a_script_got_wrong_is_said_once_on_the_console) {
  Busy h;
  h.stand(100);
  h.r->console.clear();
  h.r->campaign.faults = {"maps/x.ai line 3: no such order"};
  h.stand(200);
  CHECK(h.r->console == std::vector<std::string>{"Level script: maps/x.ai line 3: no such order"});
  h.r->campaign.faults.clear();
  h.r->campaign.faults_told = 0;
}

TEST(the_player_saves_by_name) {
  Busy t;
  const auto ordered = [&](const std::vector<std::string_view>& words) {
    t.r->console.clear();
    t.r->saves.clear();
    t.r->out.clear();
    return sv::rtcw_save_ordered(*t.r, words);
  };
  CHECK(!ordered({"status"}));
  CHECK(ordered({"savegame", "cellar_1.svg"}));
  CHECK(t.r->saves.size() == 1 && t.r->saves[0].slot == "cellar_1" && t.r->console.empty());
  CHECK(t.r->out.size() == 1 && t.r->out[0].text == "cp gamesaved");
  for (const std::string_view name : {"", "Current", "../up", "two words"}) {
    CHECK(ordered({"savegame", name}));
    CHECK_MSG(t.r->saves.empty() && t.r->out.size() == 1, std::string(name));
    CHECK_MSG(t.r->out[0].text.starts_with("print \""), t.r->out[0].text);
  }
  // While a level begins nobody is asked.
  t.r->campaign.gathering = true;
  CHECK(ordered({"savegame", "early"}));
  CHECK(t.r->saves.empty() && t.r->out.empty());
}

TEST(the_music_playing_goes_on_in_a_loaded_level) {
  Busy t;
  t.r->campaign.scene.words = {"mu_start l_march 500", "mu_fade 0.5 100", "cp secretarea"};
  t.stand(50);
  CHECK(t.r->campaign.track == "l_march");
  stop_and_go_on(t);
  t.r->held = true;
  sv::rtcw_rules_resume(*t.r, 0);
  const auto& out = t.r->out;
  CHECK(std::ranges::any_of(out, [](const auto& o) { return o.text == "mu_start l_march 1000"; }));
}
