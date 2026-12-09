// Tests: what Quake III Arena's HUD is fed (games/shooters_edge/q3/client/q3_hud_feed.cpp): the
// moments kept from one player state to the next (a weapon change, a pickup and a power gained,
// a blow and its side, ammunition running low), the head's looking about, the item table's names
// and the player's half of the snapshot.
//
// ge:summary Tests: Quake III Arena's HUD feed: remembered moments, item names, the state's half
// ge:keywords q3_hud_clock test q3 hud feed q3_hud_see q3_hud_fill q3_hud_names low-ammo pickup
// ge:keywords damage-side
// ge:skill ui testing
// ge:test tests/shooters_edge_q3_hud_feed_test.cpp
#include "check.hpp"
#include "shooters_edge/q3/client/q3_hud_feed.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"

namespace {

namespace cl = ge::classic;
namespace hud = shooters_edge::hud;
namespace client = shooters_edge::client;

// Alive with a machine gun and plenty for it.
cl::Q3PlayerState armed() {
  cl::Q3PlayerState ps{};
  ps.stats[cl::kQ3StatHealth] = 100;
  ps.stats[cl::kQ3StatWeapons] = (1 << cl::kQ3Gauntlet) | (1 << cl::kQ3Machinegun);
  ps.weapon = cl::kQ3Machinegun;
  ps.ammo[cl::kQ3Machinegun] = 100;
  return ps;
}

TEST(the_first_state_is_no_moment_and_a_later_weapon_change_shows_the_bar) {
  client::Q3HudMemory m;
  auto ps = armed();
  CHECK(!client::q3_hud_see(m, ps, 1000));
  CHECK(m.select_since == 0 && m.selected == cl::kQ3Machinegun);
  ps.weapon = cl::kQ3Gauntlet;
  client::q3_hud_see(m, ps, 1500);
  CHECK(m.select_since == 1500 && m.selected == cl::kQ3Gauntlet);
  client::q3_hud_see(m, ps, 1600);
  CHECK(m.select_since == 1500);
}

TEST(an_item_event_is_a_pickup_once_and_a_power_s_pulses_its_row) {
  client::Q3HudMemory m;
  auto ps = armed();
  client::q3_hud_see(m, ps, 1000);
  const int quad = cl::q3_find_item(cl::kQ3ItemPowerup, cl::kQ3PowerQuad);
  CHECK(quad > 0);
  ps.events[0] = cl::kQ3EvItemPickup | cl::kQ3EventBit1;
  ps.event_parms[0] = quad;
  ps.event_sequence = 1;
  client::q3_hud_see(m, ps, 2000);
  CHECK(m.pickup_since == 2000 && m.pickup_item == quad);
  CHECK(m.power_gained == cl::kQ3PowerQuad && m.power_gained_since == 2000);
  client::q3_hud_see(m, ps, 2500);  // the same state again: no new event
  CHECK(m.pickup_since == 2000);
  hud::Q3HudInput in;
  client::q3_hud_fill(m, ps, 2500, in);
  CHECK(in.pickup_name == "Quad Damage" && !in.pickup_icon.empty());
  CHECK(in.pickup_swell_since == 2000);
}

TEST(a_held_item_used_is_centred_by_its_name_and_nothing_held_says_so) {
  client::Q3HudMemory m;
  auto ps = armed();
  client::q3_hud_see(m, ps, 1000);
  ps.events[0] = int(cl::kQ3EvUseItem0) + cl::kQ3HoldMedkit;
  ps.event_sequence = 1;
  client::q3_hud_see(m, ps, 3000);
  CHECK(m.centre == "Use Medkit" && m.centre_since == 3000);
  CHECK(m.centre_y == 144 && m.centre_cell == 16);
  ps.events[1] = int(cl::kQ3EvUseItem0) | cl::kQ3EventBit1;
  ps.event_sequence = 2;
  client::q3_hud_see(m, ps, 4000);
  CHECK(m.centre == "No item to use" && m.centre_since == 4000);
  ps.events[0] = (int(cl::kQ3EvUseItem0) + cl::kQ3HoldTeleporter) | cl::kQ3EventBit1;
  ps.event_sequence = 3;
  client::q3_hud_see(m, ps, 5000);
  CHECK(m.centre == "Use Personal Teleporter");
}

TEST(a_blow_jolts_the_head_from_its_side_and_shows_the_attacker) {
  client::Q3HudMemory m;
  auto ps = armed();  // looking along +x
  client::q3_hud_see(m, ps, 1000);
  ps.damage_event = 1;
  ps.damage_count = 20;
  ps.damage_pitch = 0;
  ps.damage_yaw = 32;  // the wire's direction of the blow, 45 degrees round
  client::q3_hud_see(m, ps, 3000);
  CHECK(m.hurt_since == 3000 && m.attacker_since == 3000);
  CHECK(m.hurt_side == 1);  // behind the view: the side at its limit
  CHECK(m.head_from[0] == 225 && m.head_start == 3000 && m.head_end > 3000);
  ps.damage_event = 2;
  ps.damage_yaw = ps.damage_pitch = 255;  // from nowhere: a fall
  client::q3_hud_see(m, ps, 4000);
  CHECK(m.hurt_since == 4000 && m.hurt_side == 0 && m.hurt_up == 0);
  CHECK(m.hurt_kick == 8);  // 20 at full health: 20 x 40/100
  ps.damage_event = 3;
  ps.damage_count = 2;
  ps.stats[cl::kQ3StatHealth] = 30;
  ps.damage_yaw = 128;   // from straight ahead...
  ps.damage_pitch = 16;  // ...and some 22.6 degrees below: the blow pushes up
  client::q3_hud_see(m, ps, 5000);
  CHECK_MSG(std::fabs(m.hurt_up - 0.416F) < 0.001F, std::to_string(m.hurt_up));
  CHECK(std::fabs(m.hurt_side) < 0.02F && m.hurt_kick == 5);  // the least kick
  hud::Q3HudInput in;
  client::q3_hud_fill(m, ps, 5000, in);
  CHECK(in.hurt_up == m.hurt_up && in.hurt_kick == 5);
}

TEST(ammunition_is_low_under_five_seconds_of_fire_and_out_at_none) {
  client::Q3HudMemory m;
  auto ps = armed();
  CHECK(!client::q3_hud_see(m, ps, 1000) && m.low_ammo == 0);
  ps.ammo[cl::kQ3Machinegun] = 24;  // 4.8 s
  CHECK(client::q3_hud_see(m, ps, 1100) && m.low_ammo == 1);
  CHECK(!client::q3_hud_see(m, ps, 1200));  // told once
  ps.stats[cl::kQ3StatWeapons] |= 1 << cl::kQ3Railgun;
  ps.ammo[cl::kQ3Railgun] = 1;  // a second more: enough
  client::q3_hud_see(m, ps, 1300);
  CHECK(m.low_ammo == 0);
  ps.ammo[cl::kQ3Railgun] = 0;
  ps.ammo[cl::kQ3Machinegun] = 0;
  CHECK(client::q3_hud_see(m, ps, 1400) && m.low_ammo == 2);
}

TEST(the_head_looks_about_within_its_reach_the_same_way_every_run) {
  client::Q3HudMemory a, b;
  const auto ps = armed();
  hud::Q3HudInput in;
  for (int t = 0; t < 20000; t += 50) {
    client::q3_hud_see(a, ps, t);
    client::q3_hud_see(b, ps, t);
    client::q3_hud_fill(a, ps, t, in);
    CHECK(in.head_yaw >= 160 && in.head_yaw <= 200 && in.head_pitch >= -5 && in.head_pitch <= 5);
  }
  CHECK(a.head_to[0] == b.head_to[0] && a.head_end == b.head_end && a.head_end > 19000);
}

TEST(the_names_come_from_the_item_table_and_the_state_fills_the_player_s_half) {
  hud::Q3HudInput in;
  client::q3_hud_names(in);
  CHECK(in.weapon_name[cl::kQ3RocketLauncher] == "Rocket Launcher");
  CHECK(in.weapon_icon[cl::kQ3Railgun] == "icons/iconw_railgun");
  CHECK(!in.ammo_model[cl::kQ3Shotgun].empty() && in.ammo_model[cl::kQ3Gauntlet].empty());
  CHECK(in.power_icon[cl::kQ3PowerQuad] == "icons/quad" &&
        in.power_icon[cl::kQ3PowerRedFlag].empty());
  CHECK(in.flag_model[1] == "models/flags/r_flag.md3" && in.flag_icon[2] == "icons/iconf_blu1");

  client::Q3HudMemory m;
  auto ps = armed();
  ps.client = 3;
  ps.stats[cl::kQ3StatArmor] = 25;
  ps.stats[cl::kQ3StatHoldable] = cl::q3_find_item(cl::kQ3ItemHoldable, cl::kQ3HoldMedkit);
  ps.persistant[cl::kQ3PersTeam] = cl::kQ3TeamBlue;
  ps.persistant[cl::kQ3PersScore] = 9;
  ps.persistant[cl::kQ3PersAttacker] = 5;
  ps.powerups[cl::kQ3PowerRedFlag] = 0x7fffffff;
  ps.weapon_state = cl::kQ3WeaponFiring;
  ps.weapon_time = 150;
  client::q3_hud_see(m, ps, 1000);
  client::q3_hud_centre(m, "Fight!", 1000);
  client::q3_hud_fill(m, ps, 1000, in);
  CHECK(in.client == 3 && in.health == 100 && in.armour == 25 && in.weapon == cl::kQ3Machinegun);
  CHECK(in.ammo[cl::kQ3Machinegun] == 100 && in.firing && in.team == 2 && in.score == 9);
  CHECK(in.flag == 1 && in.attacker == 5 && in.holdable_icon == "icons/medkit");
  CHECK(in.centre == "Fight!" && in.centre_since == 1000 && in.centre_y == 144);
  CHECK(!in.watching && !in.intermission && !in.following);
  ps.move_flags |= cl::kQ3MfFollow;  // a spectator's eyes on this player
  client::q3_hud_fill(m, ps, 1000, in);
  CHECK(in.following && !in.watching);
  ps.persistant[cl::kQ3PersTeam] = cl::kQ3TeamSpectator;
  ps.move_type = cl::kQ3MoveIntermission;
  client::q3_hud_fill(m, ps, 1000, in);
  CHECK(in.watching && in.intermission);
}

TEST(rewards_wait_their_turn_three_seconds_each_and_none_comes_with_a_change_of_team) {
  client::Q3HudMemory m;
  cl::Q3PlayerState ps = armed();
  ps.persistant[cl::kQ3PersImpressive] = 4;
  client::q3_hud_see(m, ps, 1000);
  CHECK(m.reward == -1);  // what the player had on the first look is no news
  ps.persistant[cl::kQ3PersImpressive] = 5;
  ps.persistant[cl::kQ3PersExcellent] = 1;
  client::q3_hud_see(m, ps, 2000);
  hud::Q3HudInput in;
  client::q3_hud_fill(m, ps, 2000, in);
  CHECK(in.reward_icon == "medal_impressive" && in.reward_count == 5 && in.reward_since == 2000);
  CHECK(m.rewards_waiting == 1);
  client::q3_hud_see(m, ps, 4999);
  CHECK(m.reward_since == 2000);
  client::q3_hud_see(m, ps, 5000);  // its three seconds are up: the next
  client::q3_hud_fill(m, ps, 5000, in);
  CHECK(in.reward_icon == "medal_excellent" && in.reward_count == 1 && in.reward_since == 5000);
  CHECK(m.rewards_waiting == 0);
  // Onto another team the counts start over: nothing is given for that.
  ps.persistant[cl::kQ3PersTeam] = cl::kQ3TeamRed;
  ps.persistant[cl::kQ3PersExcellent] = 0;
  client::q3_hud_see(m, ps, 9000);
  CHECK(m.rewards_waiting == 0 && m.reward_since == 5000);
  ps.persistant[cl::kQ3PersCaptures] = 1;
  client::q3_hud_see(m, ps, 9100);
  CHECK(client::q3_reward_icon(m.reward) == "medal_capture" && m.reward_since == 9100);
}

TEST(the_player_under_the_crosshair_is_kept_with_when_and_nobody_changes_nothing) {
  client::Q3HudMemory m;
  hud::Q3HudInput in;
  client::q3_hud_fill(m, armed(), 1000, in);
  CHECK(in.aimed_at == -1 && in.aimed_since == 0);
  client::q3_hud_aim(m, 3, 1200);
  client::q3_hud_aim(m, -1, 1500);  // the eye left: the name runs out from when it was last on
  client::q3_hud_fill(m, armed(), 1500, in);
  CHECK(in.aimed_at == 3 && in.aimed_since == 1200);
  client::q3_hud_aim(m, 5, 1600);
  client::q3_hud_fill(m, armed(), 1600, in);
  CHECK(in.aimed_at == 5 && in.aimed_since == 1600);
}

TEST(the_hud_clock_runs_between_snapshots_and_never_back) {
  client::Q3HudClock c;
  CHECK(client::q3_hud_clock(c, 1000, 10.0) == 1000);
  CHECK(client::q3_hud_clock(c, 1050, 10.05) == 1050);  // a snapshot 50 ms on
  CHECK(client::q3_hud_clock(c, 1050, 10.07) == 1070);  // 20 ms of the window later
  CHECK(client::q3_hud_clock(c, 1050, 10.30) == 1100);  // never past one gap ahead
  CHECK(client::q3_hud_clock(c, 1100, 10.31) == 1100);  // the next one late: held, not back
  CHECK(client::q3_hud_clock(c, 1100, 10.33) == 1120);
  CHECK(client::q3_hud_clock(c, 200, 10.40) == 200);  // a new level starts it over
}

TEST(team_lines_run_on_at_the_box_s_width_and_the_box_keeps_its_newest) {
  client::Q3HudMemory m;
  // Off (the default), nothing is kept.
  client::q3_hud_team_chat(m, "(Ann): hold the rail", 1000, 0, 3000);
  CHECK(m.team_chat.empty());
  client::q3_hud_team_chat(m, "(Ann)\x19: ^2hold the rail", 1000, 3, 3000);
  CHECK(m.team_chat.size() == 1 && m.team_chat[0].text == "(Ann): ^2hold the rail" &&
        m.team_chat[0].since == 1000);
  // A long line breaks after its last whole word that fits, the rest on in the colour it had.
  std::string long_line = "^3";
  for (int i = 0; i < 15; ++i) long_line += "words ";  // 90 letters
  client::q3_hud_team_chat(m, long_line, 1200, 3, 3000);
  CHECK(m.team_chat.size() == 3);
  CHECK(hud::q3_hud_text_length(m.team_chat[1].text) == 77);  // 13 words and the spaces between
  CHECK(m.team_chat[1].text.ends_with("words"));
  CHECK(m.team_chat[2].text.starts_with("^3words") && m.team_chat[2].since == 1200);
  CHECK(hud::q3_hud_text_length(m.team_chat[2].text) == 12);
  // One word longer than the box is cut where the box ends.
  client::q3_hud_team_chat(m, std::string(100, 'x'), 1300, 3, 3000);
  CHECK(m.team_chat.size() == 3 && hud::q3_hud_text_length(m.team_chat[1].text) == 80);
  CHECK(hud::q3_hud_text_length(m.team_chat[2].text) == 20);
  // Turned off, the box empties.
  client::q3_hud_team_chat(m, "gone", 1400, 3, 0);
  CHECK(m.team_chat.empty());
}

}  // namespace
