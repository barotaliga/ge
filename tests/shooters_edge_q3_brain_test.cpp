// Quake III Arena's own bot brain: the weapon rows it weighs, the rows its chat reads, a name as
// bots speak it, its field of view, how keen what it holds makes it to fight, and a seat without
// the game's bot folder handed to the shared bots.
// The brain on a real map plays in the `se-q3-brain` lab (the game's paks are not in the tree).
//
// ge:summary Tests Quake III Arena's bot brain: arm rows, field of view, keenness, no bot folder
// ge:keywords q3 bot-brain brain-arms keenness field-of-view q3_brain_seat own-brain
// ge:keywords opening-weapon held-items bot-chat easy-name
// ge:skill bots shooter
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/bots/bot_seats.hpp"
#include "shooters_edge/client/lobby_room.hpp"
#include "shooters_edge/q3/server/q3_brain.hpp"
#include "shooters_edge/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/q3/server/q3_scenarios.hpp"
#include "shooters_edge/q3/server/q3_server.hpp"

namespace {

namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace bt = shooters_edge::bots;
namespace cl = shooters_edge::client;

// Every weapon row names the weapon list's weapon and the item it is picked up as; keenness is a
// share of 100 with the rounds it needs; the power that makes any weapon keen is named.
TEST(the_brains_weapon_rows_name_what_they_weigh) {
  const sv::Q3BrainArms arms = sv::q3_brain_arms();
  CHECK(!arms.keen_power.empty());
  std::set<std::string> names;
  int keen = 0, jumps = 0, close = 0;
  for (const sv::Q3BrainArm& a : arms.arms) {
    CHECK(!a.weapon.empty() && !a.held.empty());
    CHECK(names.insert(a.weapon).second);
    CHECK(a.keenness >= 0 && a.keenness <= 100);
    if (a.keen_above >= 0) {
      keen++;
      CHECK(!a.ammo.empty());
    }
    jumps += a.jumps ? 1 : 0;
    close += a.close ? 1 : 0;
  }
  CHECK(keen == 7);
  CHECK(jumps == 1 && close == 1);
}

// Each obituary number belongs to one weapon row or one death no weapon deals; a weapon's own
// lines are named by an ending, and only a death that names its killer has a killer's line.
TEST(every_way_to_die_has_one_row_for_chat) {
  const sv::Q3BrainArms arms = sv::q3_brain_arms();
  std::set<int32_t> means;
  int boasts = 0;
  for (const sv::Q3BrainArm& a : arms.arms) {
    CHECK_MSG(!a.means.empty(), a.weapon);
    for (const int32_t n : a.means) CHECK(means.insert(n).second);
    boasts += a.boast.empty() ? 0 : 1;
  }
  for (const sv::Q3BrainFate& f : arms.fates) {
    CHECK(means.insert(f.means).second);
    CHECK(f.death.rfind("death_", 0) == 0);
    CHECK(f.kill.empty() || f.names_killer);
  }
  CHECK(boasts == 3);
  CHECK(arms.busy_powers.size() == 5);
}

// A name as bots speak it: lower case, no spaces, no clan tag, no leading "Mr", letters, digits
// and underscores only.
TEST(a_players_name_is_spoken_plainly) {
  CHECK(sv::q3_brain_easy_name("Sarge") == "sarge");
  CHECK(sv::q3_brain_easy_name("[XYZ] Big Dog") == "bigdog");
  CHECK(sv::q3_brain_easy_name("]x[Zed") == "zed");
  CHECK(sv::q3_brain_easy_name("Mr. Pants_2!") == "pants_2");
}

// Seen within half the field each way, round the circle's seam too.
TEST(a_bot_sees_within_its_field_of_view) {
  CHECK(sv::q3_brain_in_view({0, 0, 0}, 90, {0, 40, 0}));
  CHECK(!sv::q3_brain_in_view({0, 0, 0}, 90, {0, 50, 0}));
  CHECK(sv::q3_brain_in_view({0, 350, 0}, 90, {0, 20, 0}));
  CHECK(!sv::q3_brain_in_view({0, 350, 0}, 90, {0, 60, 0}));
  CHECK(!sv::q3_brain_in_view({0, 0, 0}, 90, {60, 0, 0}));
  CHECK(sv::q3_brain_in_view({0, 0, 0}, 360, {80, 180, 0}));
}

// Brains with the weapon rows tied to inventory slots of their own, as a bot folder would.
struct Armed {
  sv::Q3Brains br;
  sv::Q3Mind m;
  int held(const std::string& weapon) const {
    for (const sv::Q3ArmKnown& k : br.known)
      if (k.row != nullptr && k.row->weapon == weapon) return k.held_slot;
    return -1;
  }
  int ammo(const std::string& weapon) const {
    for (const sv::Q3ArmKnown& k : br.known)
      if (k.row != nullptr && k.row->weapon == weapon) return k.ammo_slot;
    return -1;
  }
};

std::unique_ptr<Armed> armed() {
  auto a = std::make_unique<Armed>();
  int slot = 1;
  for (const sv::Q3BrainArm& row : a->br.arms.arms) {
    sv::Q3ArmKnown k;
    k.row = &row;
    k.held_slot = slot++;
    k.ammo_slot = row.ammo.empty() ? -1 : slot++;
    a->br.known.push_back(k);
  }
  a->br.health_slot = slot++;
  a->br.armor_slot = slot++;
  a->br.keen_power_slot = slot++;
  a->br.enemy_far_slot = slot++;
  a->br.enemy_up_slot = slot++;
  a->m.inventory.assign(64, 0);
  a->m.inventory[static_cast<size_t>(a->br.health_slot)] = 100;
  return a;
}

// Keen to fight with a good weapon loaded, a power, or not at all when hurt or far below.
TEST(what_a_bot_holds_makes_it_keen_to_fight_or_run) {
  std::unique_ptr<Armed> a = armed();
  sv::Q3Brains& br = a->br;
  sv::Q3Mind& m = a->m;
  auto give = [&m](int slot, int count) { m.inventory[static_cast<size_t>(slot)] = count; };
  CHECK(sv::q3_brain_keenness(br, m) == 0);  // a machinegun alone
  CHECK(sv::q3_brain_wants_retreat(br, m) && !sv::q3_brain_wants_chase(br, m));
  give(a->held("Shotgun"), 1);
  give(a->ammo("Shotgun"), 10);
  CHECK(sv::q3_brain_keenness(br, m) == 0);  // ten shells are not more than ten
  give(a->ammo("Shotgun"), 11);
  CHECK(sv::q3_brain_keenness(br, m) == 50);
  give(a->held("Railgun"), 1);
  give(a->ammo("Railgun"), 6);
  CHECK(sv::q3_brain_keenness(br, m) == 95);
  CHECK(sv::q3_brain_wants_chase(br, m));
  give(br.enemy_up_slot, 250);  // the enemy far above
  CHECK(sv::q3_brain_keenness(br, m) == 0);
  give(br.enemy_up_slot, 0);
  give(br.health_slot, 70);  // hurt and bare
  CHECK(sv::q3_brain_keenness(br, m) == 0);
  give(br.armor_slot, 50);
  CHECK(sv::q3_brain_keenness(br, m) == 95);
  give(br.health_slot, 30);
  give(br.keen_power_slot, 1);  // the power: keen whatever else
  CHECK(sv::q3_brain_keenness(br, m) == 70);
}

// A button is shot with the first loaded weapon in the rows' opening order; none loaded: none.
TEST(a_button_is_shot_with_the_first_loaded_weapon_in_order) {
  std::unique_ptr<Armed> a = armed();
  auto give = [&a](int slot, int count) { a->m.inventory[static_cast<size_t>(slot)] = count; };
  auto number = [&a](const std::string& weapon) {
    for (size_t n = 0; n < a->br.known.size(); ++n)
      if (a->br.known[n].row->weapon == weapon) return static_cast<int32_t>(n);
    return -1;
  };
  CHECK(sv::q3_brain_opening_weapon(a->br, a->m) == 0);
  give(a->held("Railgun"), 1);
  CHECK(sv::q3_brain_opening_weapon(a->br, a->m) == 0);  // no slugs
  give(a->ammo("Railgun"), 5);
  CHECK(sv::q3_brain_opening_weapon(a->br, a->m) == number("Railgun"));
  give(a->held("Machinegun"), 1);
  give(a->ammo("Machinegun"), 50);
  CHECK(sv::q3_brain_opening_weapon(a->br, a->m) == number("Machinegun"));
  int held = 0;
  for (const sv::Q3BrainHeld& h : a->br.arms.held) held += !h.item.empty() && h.below > 0 ? 1 : 0;
  CHECK(held == 2);
}

std::shared_ptr<sv::Q3ScenarioHall> g_hall;

sv::RulesRunner hall_rules(sv::MapSpec& spec) {
  std::string error;
  g_hall = sv::q3_scenario_hall(&error);
  CHECK_MSG(g_hall != nullptr, error);
  spec.name = "hall";
  spec.entities = std::string(sv::q3_scenario_entities());
  spec.brushes = std::shared_ptr<const ge::brush::Map>(g_hall, &g_hall->map);
  sv::Q3ServerOptions opt;
  opt.read = [](std::string_view path, std::string& bytes) {
    if (path != "scripts/bots.txt") return false;
    bytes = "{\nname Rook\naifile bots/rook_c.c\n}\n";
    return true;
  };
  sv::RulesRunner r = sv::q3_runner(sv::make_q3_server(opt));
  CHECK_MSG(r.start(spec, error), error);
  return r;
}

// Without the game's bot folder no mind is made: the seat says why, a think stands still looking
// where it was turned, the bot is played by the shared bots and says so, and a mind left after its
// brains are gone is let go quietly.
TEST(without_a_bot_folder_the_shared_bots_play_the_seat) {
  sv::MapSpec spec;
  sv::RulesRunner r = hall_rules(spec);
  sv::Q3Server& s = *sv::q3_of(r);
  std::string why;
  CHECK(!sv::q3_brain_seat(s, 2, "bots/rook_c.c", 3, why));
  CHECK_MSG(why.find("bot folder") != std::string::npos, why);
  const sh::Vec3f turned{5, 90, 0};
  const sh::MoveCmd cmd = sv::q3_brain_think(s, 2, 50, &turned);
  CHECK(cmd.forward == 0 && cmd.side == 0 && cmd.buttons == 0);
  bt::BotCall call;
  std::string error;
  CHECK_MSG(bt::bot_seats_call(r, "rook 3", call, error), error);
  bool character = false;
  for (const auto& [key, value] : call.info)
    character = character || (key == "characterfile" && value == "bots/rook_c.c");
  CHECK(character);
  cl::Room room;
  room.lobby.phase = sv::LobbyPhase::match;
  const int slot = cl::room_add_bot(room, r, spec, call, error);
  CHECK_MSG(slot > 0, error);
  CHECK(!room.seats.bots[static_cast<size_t>(slot)]->brain);
  bool told = s.game.printed.find("plays without its own mind") != std::string::npos;
  for (const std::string& line : s.console)
    told = told || line.find("plays without its own mind") != std::string::npos;
  CHECK(told);
  const std::weak_ptr<sv::Q3Brains> gone = sv::q3_brains_of(s);
  s.brains.reset();
  sv::q3_brain_leave(gone, 2);
}

}  // namespace
