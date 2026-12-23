// The switches of Return to Castle Wolfenstein's campaign: relays, delays, counters, locks and
// kills by name, triggers a body walks into, use areas before the player, and what runs in its own
// time.
//
// ge:summary Tests: Return to Castle Wolfenstein's switches
// ge:keywords rtcw target_relay target_delay trigger_multiple func_invisible_user func_button test
// ge:skill shooter
#include <string>
#include <string_view>

#include "check.hpp"
#include "rtcw_rules_hall.hpp"

namespace {

using namespace rtcw_hall;

const Thing kWall{R"("classname" "func_static" "targetname" "wall")", true};

}  // namespace

// A trigger the player stands in sets off a relay, which sets off a delay, which hides a wall; the
// trigger does so once.
TEST(a_chain_from_a_trigger_reaches_what_it_names) {
  Hall t({{R"("classname" "trigger_once" "target" "a")", true, true},
          {R"("classname" "target_relay" "targetname" "a" "target" "b")"},
          {R"("classname" "target_delay" "targetname" "b" "target" "wall" "delay" "0.3")"},
          kWall});
  t.stand(100);
  CHECK(t.there(4) && t.r->switches.touched == 1);
  t.stand(350);
  CHECK(!t.there(4) && !t.there(1));
  t.stand(1000);
  CHECK(!t.there(4) && t.r->breaks.unanswered == 0);
}

TEST(a_trigger_rests_between_uses) {
  Hall t({{R"("classname" "trigger_multiple" "target" "wall" "wait" "0.4")", true, true}, kWall});
  t.stand(50);
  CHECK(!t.there(2));
  t.stand(350);
  CHECK(!t.there(2));
  t.stand(100);
  CHECK(t.there(2));
}

TEST(a_relay_asks_for_its_key_and_takes_it) {
  Hall t({{R"("classname" "target_relay" "targetname" "a" "target" "wall" "key" "1"
              "spawnflags" "16")"},
          kWall});
  t.use("a");
  CHECK(t.there(2) && t.told(sv::kRtcwSpEventSound) == 1);
  t.keys() = 1 << 1;
  t.use("a");
  CHECK(!t.there(2) && t.keys() == 0);
  // On nobody's behalf it asks for none.
  t.use("a", -1);
  CHECK(t.there(2));
}

TEST(a_lock_shuts_and_frees_a_relay_and_a_door) {
  Hall t({{R"("classname" "target_lock" "targetname" "shut" "target" "way" "key" "-1")"},
          {R"("classname" "target_lock" "targetname" "free" "target" "way" "key" "0")"},
          {R"("classname" "func_door" "targetname" "way" "angle" "90")", true},
          {R"("classname" "target_relay" "targetname" "way" "target" "wall")"},
          kWall});
  t.use("shut");
  t.use("way");
  t.pass(100);
  CHECK(t.there(5) && t.r->door_parts.opened == 0);
  t.use("free");
  t.use("way");
  t.pass(100);
  CHECK(!t.there(5) && t.r->door_parts.opened == 1);
}

TEST(a_counter_fires_at_its_last_and_never_again) {
  Hall t({{R"("classname" "target_counter" "targetname" "a" "target" "wall" "count" "3")"}, kWall});
  for (int i = 0; i < 2; ++i) t.use("a");
  CHECK(t.there(2));
  t.use("a");
  CHECK(!t.there(2));
  for (int i = 0; i < 4; ++i) t.use("a");
  CHECK(!t.there(2));
}

// What goes off while the level settles, nobody in it yet, is no news to the player's script.
TEST(the_player_is_told_of_nothing_before_he_plays) {
  Hall t({{R"("classname" "target_script_trigger" "targetname" "a" "ainame" "player"
              "target" "alarm")"}});
  const sv::RtcwSeatState playing = t.r->seats[0].state;
  t.r->campaign.calls.clear();
  t.r->seats[0].state = sv::RtcwSeatState::kConnected;
  t.use("a", -1);
  CHECK(t.r->campaign.calls.empty());
  t.r->seats[0].state = playing;
  t.use("a", -1);
  CHECK(t.r->campaign.calls.size() == 1);
}

TEST(a_kill_takes_what_it_names_and_itself_with_it) {
  Hall t({{R"("classname" "target_kill" "targetname" "wall" "target" "wall")"}, kWall, kWall});
  t.use("wall");
  CHECK(!t.there(2) && !t.there(3));
  t.use("wall");
  CHECK(!t.there(2) && !t.there(3) && t.r->breaks.unanswered == 0);
}

TEST(a_place_hurts_ten_times_a_second_or_once_and_can_be_turned_off) {
  Hall t(
      {{R"("classname" "trigger_hurt" "targetname" "a" "dmg" "3" "spawnflags" "4")", true, true}});
  const int32_t& health = t.r->game.clients[0].stats[gc::kRtcwStatHealth];
  const int32_t whole = health;
  t.stand(500);
  const int32_t lost = whole - health;
  CHECK_MSG(lost > 0 && lost <= 15, std::to_string(lost));
  t.use("a");
  t.stand(500);
  CHECK(whole - health == lost);
}

// The player's hand on an unseen area opens the door it names; turned off, it only says so.
TEST(a_use_area_opens_its_door_until_it_is_turned_off) {
  Hall t({{R"("classname" "func_invisible_user" "targetname" "a" "target" "door")", true},
          {R"("classname" "func_door" "targetname" "door" "angle" "90")", true, false, 80}});
  t.stand(100);
  t.press();
  CHECK(t.r->door_parts.opened == 1);
  t.stand(4000);
  t.use("a");
  t.stand(100);
  t.press();
  CHECK(t.r->door_parts.opened == 1 && t.told(sv::kRtcwSpEventSound) == 1);
  t.use("a");
  t.stand(100);
  t.press();
  CHECK(t.r->door_parts.opened == 2);
}

TEST(a_button_goes_in_sets_off_its_target_and_comes_back) {
  Hall t({{R"("classname" "func_button" "target" "wall" "angle" "0" "speed" "20")", true},
          {R"("classname" "func_static" "targetname" "wall")", true}});
  // The wall stands where the button does: out of the way of the hand.
  t.use("wall");
  t.stand(100);
  t.press();
  CHECK(!t.there(2) && t.r->door_parts.opened == 1);
  t.stand(500);
  CHECK(t.there(2));
  CHECK(t.ent(1).s.pos.base[0] == 6);  // its size less the lip
  t.stand(2000);
  CHECK(t.ent(1).s.pos.base[0] == 0);
}

// A character's trigger tells its script, for the player's body alone; one that waits does nothing
// until it is called.
TEST(a_characters_trigger_calls_its_script) {
  Hall t({{R"("classname" "ai_trigger" "ainame" "player" "target" "here")", true, true},
          {R"("classname" "ai_trigger" "ainame" "player" "target" "later" "targetname" "w"
              "spawnflags" "1")",
           true, true}});
  sv::rtcw_switches_touched(*t.r, 0);
  CHECK(t.r->campaign.calls.size() == 1 && t.r->campaign.calls[0].event == "here");
  t.pass(50);
  CHECK(t.r->campaign.calls.empty());
  t.r->campaign.alerts.push_back({sv::kRtcwSpFirstEntity + 2, true});
  t.pass(50);
  sv::rtcw_switches_touched(*t.r, 0);
  CHECK(t.r->campaign.calls.size() == 1 && t.r->campaign.calls[0].event == "later");
}

TEST(a_speaker_loops_when_told_and_sounds_when_used) {
  Hall t({{R"("classname" "target_speaker" "targetname" "a" "noise" "hum.wav" "spawnflags" "2")"},
          {R"("classname" "target_speaker" "targetname" "b" "noise" "bang.wav" "wait" "3")"}});
  const int32_t hum = t.ent(1).s.event_parm;
  CHECK(t.ent(1).s.type == sv::kRtcwTypeSpeaker && t.there(1) && t.ent(1).s.loop_sound == 0);
  CHECK(t.r->texts[size_t(sv::kRtcwSpTextSounds + hum)] == "hum.wav");
  t.use("a");
  CHECK(t.ent(1).s.loop_sound == hum);
  t.use("a");
  CHECK(t.ent(1).s.loop_sound == 0);
  t.use("b");
  CHECK(t.ent(2).s.frame == 30 && t.ent(2).s.events[0] == sv::kRtcwSpEventSound);
}

TEST(smoke_puffs_while_it_is_on_until_its_last) {
  Hall t({{R"("classname" "target_smoke" "targetname" "a" "health" "4" "delay" "200")"}});
  t.pass(500);
  CHECK(t.told(sv::kRtcwSpEventSmoke) == 0);
  t.use("a");
  t.pass(450);
  CHECK(t.told(sv::kRtcwSpEventSmoke) == 2);
  t.pass(3000);
  t.use("a");
  t.pass(500);
  CHECK(t.told(sv::kRtcwSpEventSmoke) == 0);
}

TEST(a_rumble_rises_falls_away_and_ends) {
  Hall t({{R"("classname" "target_rumble" "targetname" "a" "spawnflags" "1" "pitch" "12"
              "duration" "3")"}});
  t.use("a");
  t.pass(550);
  const float rising = t.ent(1).s.angles[2];
  CHECK_MSG(rising > 0.2f && rising < 0.3f, std::to_string(rising));
  CHECK((t.ent(1).r.sv_flags & sv::kRtcwSvBroadcast) != 0);
  t.pass(600);
  CHECK(t.ent(1).s.angles[2] > 0.5f);
  t.pass(3000);
  CHECK(t.ent(1).s.angles[2] == 0);
}

TEST(the_fog_changes_to_what_the_map_says) {
  Hall t({{R"("classname" "target_fog" "targetname" "a" "distance" "2000" "near" "64" "time" "2"
              "_color" "0.5 0.25 1")"}});
  t.use("a");
  CHECK_MSG(t.r->texts[size_t(sv::kRtcwSpTextFog)] ==
                "64.000000 2000.000000 1.000000 0.500000 0.250000 1.000000 2000",
            t.r->texts[size_t(sv::kRtcwSpTextFog)]);
}

// A sleeper is in nobody's way until it is called, waits while somebody stands in its place, and
// goes back out of the world by a kill.
TEST(a_sleeper_comes_when_called_and_goes_when_killed) {
  Hall t({{R"("classname" "ai_soldier" "ainame" "hans" "targetname" "h" "origin" "200 0 24"
              "spawnflags" "1")"},
          {R"("classname" "target_kill" "targetname" "k" "target" "h")"}});
  t.pass(2000);
  const int32_t slot = sv::rtcw_campaign_slot_named(t.r->campaign, "hans");
  CHECK(slot > 0);
  const sv::RtcwEnt& body = t.r->game.ents[size_t(slot)];
  CHECK(!body.r.linked);
  t.r->game.clients[0].origin[0] = 200;
  t.stand(50);
  t.r->campaign.waking[size_t(slot)] = true;
  t.pass(200);
  CHECK(!body.r.linked);
  t.r->game.clients[0].origin[0] = 0;
  t.stand(200);
  CHECK(body.r.linked);
  // What a client draws the character by is told with it.
  constexpr size_t kPlayers = 544;
  CHECK(t.r->texts[kPlayers + size_t(slot)].find("\\model\\infantryss/") != std::string::npos);
  t.use("k");
  t.pass(200);
  CHECK(!body.r.linked);
}
