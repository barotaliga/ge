// Quake III Arena's own bot brain: the weapon rows it weighs, the rows its chat reads, a name as
// bots speak it, its field of view, how keen what it holds makes it to fight, and a seat without
// the game's bot folder handed to the shared bots; a flag game's leader's orders, an order
// taken up again and the line for what a bot is doing; a map's own rules for its crusher; a trap
// floor's shape; the `bot_report` line, the put-off figures loaded when a bot joins a game under
// way, and the bots' settings.
// The brain on a real map plays in the `se-q3-brain` lab (the game's paks are not in the tree).
//
// ge:summary Tests Quake III Arena's bot brain: arm rows, field of view, keenness, no bot folder
// ge:keywords q3 bot-brain brain-arms keenness field-of-view q3_brain_seat own-brain
// ge:keywords opening-weapon held-items bot-chat easy-name flag-plan team-tasks last-order
// ge:keywords map-script crusher-button trap-floor bot_report loaddefered bot_pause
// ge:skill bots shooter
#include <array>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/bots/bot_seats.hpp"
#include "shooters_edge/client/lobby_room.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/server/q3_bot_hands.hpp"
#include "shooters_edge/q3/server/q3_bot_move.hpp"
#include "shooters_edge/q3/server/q3_brain.hpp"
#include "shooters_edge/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/q3/server/q3_game.hpp"
#include "shooters_edge/q3/server/q3_scenarios.hpp"
#include "shooters_edge/q3/server/q3_server.hpp"
#include "shooters_edge/q3/server/q3_worn_arms.hpp"

namespace {

namespace sh = ge::shooter;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;
namespace bt = shooters_edge::bots;
namespace cl = shooters_edge::client;

// Every weapon row names the weapon list's weapon and the item it is picked up as; keenness is a
// share of 100 with the rounds it needs; the power that makes any weapon keen is named.
TEST(the_brains_weapon_rows_name_what_they_weigh) {
  const sv::Q3BrainArms arms = sv::q3_brain_arms();
  CHECK(!arms.keen_power.empty());
  std::set<std::string> names;
  int keen = 0, jumps = 0, close = 0, chat_only = 0, lies = 0;
  std::set<int32_t> clears;
  for (const sv::Q3BrainArm& a : arms.arms) {
    CHECK(!a.weapon.empty());
    CHECK(names.insert(a.weapon).second);
    if (a.held.empty()) {  // named in chat only: never held, so never weighed
      chat_only++;
      CHECK(a.ammo.empty() && a.keen_above < 0 && a.opens == 0 && a.clears == 0 && !a.lies);
    }
    lies += a.lies ? 1 : 0;
    if (a.clears > 0) CHECK(clears.insert(a.clears).second && !a.ammo.empty());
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
  CHECK(chat_only == 1 && lies == 1 && (clears == std::set<int32_t>{1, 2, 3}));
  int camps = 0;
  for (const sv::Q3BrainArm& a : arms.arms) camps += a.camps ? 1 : 0;
  CHECK(camps == 3);
  CHECK(!arms.flags[0].empty() && !arms.flags[1].empty() && arms.flags[0] != arms.flags[1]);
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

// A flag game's leader: both flags home, the half nearest the base defends and the farthest take
// the flag; the team holding the enemy's flag guards home and keeps near its carrier; one mate
// alone gets no order.
TEST(a_flag_games_leader_splits_its_team_by_the_flags) {
  using R = sv::Q3FlagRole;
  using Plan = std::vector<std::pair<int32_t, R>>;
  CHECK(sv::q3_brain_flag_plan({4}, -1, false, false, false).empty());
  CHECK((sv::q3_brain_flag_plan({1, 2}, -1, false, false, false) ==
         Plan{{1, R::defend}, {2, R::take}}));
  CHECK((sv::q3_brain_flag_plan({1, 2, 3, 4}, -1, false, false, false) ==
         Plan{{1, R::defend}, {2, R::defend}, {4, R::take}, {3, R::take}}));
  CHECK((sv::q3_brain_flag_plan({1, 2, 3}, -1, false, false, true) ==
         Plan{{1, R::defend}, {2, R::take}, {3, R::take}}));
  // The team holds the enemy's flag (its carrier 3 among them): home guarded, the carrier kept
  // near.
  const Plan held = sv::q3_brain_flag_plan({1, 2, 3, 4, 5}, 3, false, true, false);
  int escorts = 0;
  for (const auto& [mate, role] : held) {
    CHECK(mate != 3);
    escorts += role == R::escort ? 1 : 0;
  }
  CHECK(escorts > 0);
  // Both flags away with no carrier known: someone goes for each.
  CHECK((sv::q3_brain_flag_plan({1, 2}, -1, true, true, false) == Plan{{1, R::take}}));
}

// Team Arena's leader: with the one flag at the centre the nearest defend and the farthest go for
// it; with the team holding it the rest keep near the carrier; with the enemy holding it nearly
// all defend. In the obelisk games the farthest attack the enemy's obelisk or gather cubes, more
// of them when the leader is bold.
TEST(team_arenas_leader_splits_its_team_by_the_one_flag_and_the_obelisks) {
  using R = sv::Q3FlagRole;
  using Plan = std::vector<std::pair<int32_t, R>>;
  const int32_t one_flag = gc::kQ3GameOneFlag, obelisk = gc::kQ3GameObelisk,
                cubes = gc::kQ3GameHarvester;
  CHECK(sv::q3_brain_arena_plan({4}, -1, obelisk, 0, false).empty());
  CHECK((sv::q3_brain_arena_plan({1, 2}, -1, one_flag, 0, false) ==
         Plan{{1, R::defend}, {2, R::take}}));
  CHECK((sv::q3_brain_arena_plan({1, 2, 3}, -1, obelisk, 0, true) ==
         Plan{{1, R::defend}, {2, R::attack}, {3, R::attack}}));
  CHECK((sv::q3_brain_arena_plan({1, 2, 3, 4}, -1, cubes, 0, false) ==
         Plan{{1, R::defend}, {2, R::defend}, {4, R::harvest}, {3, R::harvest}}));
  // The team holds the flag, its carrier 3 among them: never told anything, the rest near it.
  const Plan held = sv::q3_brain_arena_plan({1, 2, 3, 4, 5}, 3, one_flag, 1, false);
  int escorts = 0;
  for (const auto& [mate, role] : held) {
    CHECK(mate != 3);
    escorts += role == R::escort ? 1 : 0;
  }
  CHECK(escorts == 3);
  // The enemy holds it: a bold leader sends the farthest to get it back.
  CHECK((sv::q3_brain_arena_plan({1, 2, 3}, -1, one_flag, 2, true) ==
         Plan{{1, R::defend}, {2, R::defend}, {3, R::give_back}}));
  // Overload's plan never reads the one flag.
  CHECK(sv::q3_brain_arena_plan({1, 2}, -1, obelisk, 2, false) ==
        sv::q3_brain_arena_plan({1, 2}, -1, obelisk, 0, false));
}

// An ordered task is remembered and taken up again with five minutes on it; the line for what a
// bot does names the task.
TEST(a_bot_takes_its_last_order_up_again_and_says_what_it_does) {
  std::unique_ptr<Armed> a = armed();
  sv::Q3Brains& br = a->br;
  sv::Q3Mind& m = a->m;
  std::string kind, word;
  sv::q3_brain_task_line(br, m, kind, word);
  CHECK(kind == "roaming" && word.empty());
  CHECK(!sv::q3_brain_last_order(br, m));
  sv::q3_brain_set_task(br, m, sv::Q3Task::camp_order, 3, true, 600);
  CHECK(m.task.ordered && m.task.asker == 3 && m.task.until == 600);
  m.last_order = m.task;
  sv::q3_brain_set_task(br, m, sv::Q3Task::get_flag, -1, false, 60);
  CHECK(!m.task.ordered && m.task.asker == m.client);
  sv::q3_brain_task_line(br, m, kind, word);
  CHECK(kind == "capturingflag");
  m.task = {};
  CHECK(sv::q3_brain_last_order(br, m));
  CHECK(m.task.task == sv::Q3Task::camp_order && m.task.ordered && m.task.until == 300);
  sv::q3_brain_task_line(br, m, kind, word);
  CHECK(kind == "camping");
}

// `bot_report`'s line: no leader mark, nothing carried, the task in words.
TEST(a_bots_report_line_says_what_it_is_doing) {
  std::unique_ptr<Armed> a = armed();
  sv::Q3Brains& br = a->br;
  sv::Q3Mind& m = a->m;
  CHECK(sv::q3_brain_report_line(br, m) == "l\\ \\c\\  \\a\\roaming ");
  sv::q3_brain_set_task(br, m, sv::Q3Task::camp_order, 3, true, 600);
  CHECK(sv::q3_brain_report_line(br, m) == "l\\ \\c\\  \\a\\camping");
  sv::q3_brain_set_task(br, m, sv::Q3Task::attack_base, -1, false, 60);
  CHECK(sv::q3_brain_report_line(br, m).ends_with("\\a\\attacking the enemy base"));
}

// The view's turn: over-reacting, it swings past where it means to look; with `bot_challenge` it
// glides there, slowing, never past.
TEST(a_challenging_bot_turns_smoothly_and_never_past_its_aim) {
  for (const bool challenge : {false, true}) {
    std::unique_ptr<Armed> a = armed();
    sv::Q3Brains& br = a->br;
    sv::Q3Mind& m = a->m;
    br.challenge = challenge;
    m.enemy = -1;
    m.view = {0, 0, 0};
    m.ideal = {0, 90, 0};
    m.turn_speed = {0, 0, 0};
    float most = 0, last = 0;
    bool steady = true;
    for (int step = 0; step < 100; step++) {
      sv::q3_brain_turn_view(br, m, 0.1f);
      const float yaw = m.view.y > 180 ? m.view.y - 360 : m.view.y;
      steady = steady && yaw >= last - 0.001f;
      last = yaw;
      most = std::max(most, yaw);
    }
    CHECK_MSG(std::abs(last - 90) < 1, std::to_string(last));
    if (challenge) CHECK_MSG(steady && most <= 90.001f, std::to_string(most));
    if (!challenge) CHECK_MSG(most > 90.5f, std::to_string(most));
  }
}

// The powerup respawn sound heard everywhere makes it want its long goal afresh; the scream of its
// own fall into a pit, with a personal teleporter held, uses the teleporter; another's does not.
TEST(a_powerup_coming_back_is_wanted_again_and_a_fall_into_a_pit_is_teleported_out_of) {
  std::unique_ptr<Armed> a = armed();
  sv::Q3Brains& br = a->br;
  sv::Q3Mind& m = a->m;
  auto game = std::make_unique<sv::Q3Game>();
  br.game = game.get();
  game->config[sv::kQ3CsSounds + 1] = "sound/items/poweruprespawn.wav";
  game->config[sv::kQ3CsSounds + 2] = "*falling1.wav";
  br.lib.lib = std::make_unique<sv::Q3BotLib>(ge::gen3::bot_lib(*br.lib.aas, br.lib.settings));
  if (br.lib.lib->hands.empty()) br.lib.lib->hands.resize(1);
  br.fall_saver_slot = 60;
  m.client = 0;
  gc::Q3EntityState s{};
  m.long_until = 100;
  s.event_parm = 2;  // another sound heard everywhere: nothing
  sv::q3_brain_read_event(br, m, gc::kQ3EvGlobalSound, s);
  CHECK(m.long_until == 100);
  s.event_parm = 1;
  sv::q3_brain_read_event(br, m, gc::kQ3EvGlobalSound, s);
  CHECK(m.long_until == 0);
  const auto used = [&]() { return (br.lib.lib->hands[0].actions & sv::q3act::kUse) != 0; };
  s.event_parm = 2;
  s.number = 0;
  sv::q3_brain_read_event(br, m, gc::kQ3EvGeneralSound, s);
  CHECK(!used());  // no teleporter held
  m.inventory[60] = 1;
  s.number = 5;
  sv::q3_brain_read_event(br, m, gc::kQ3EvGeneralSound, s);
  CHECK(!used());  // another player's scream
  s.number = 0;
  sv::q3_brain_read_event(br, m, gc::kQ3EvGeneralSound, s);
  CHECK(used());
}

// A button is shot with the first loaded weapon in the rows' opening order, a mine with the first
// loaded in their clearing order; none loaded: none.
TEST(a_button_or_a_mine_is_shot_with_the_first_loaded_weapon_in_order) {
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
  // A mine is set off with plasma first, then rockets, then the BFG, never a bullet.
  CHECK(sv::q3_brain_clearing_weapon(a->br, a->m) == 0);
  give(a->held("Rocket Launcher"), 1);
  give(a->ammo("Rocket Launcher"), 5);
  CHECK(sv::q3_brain_clearing_weapon(a->br, a->m) == number("Rocket Launcher"));
  give(a->held("Plasma Gun"), 1);
  CHECK(sv::q3_brain_clearing_weapon(a->br, a->m) == number("Rocket Launcher"));  // no cells
  give(a->ammo("Plasma Gun"), 30);
  CHECK(sv::q3_brain_clearing_weapon(a->br, a->m) == number("Plasma Gun"));
  int held = 0;
  for (const sv::Q3BrainHeld& h : a->br.arms.held) held += !h.item.empty() && h.below > 0 ? 1 : 0;
  CHECK(held == 2);
}

// A thin broad door that a button opens is a trap floor; one that opens on its own, a thick one
// and a narrow one are not.
TEST(a_trap_floor_is_a_thin_broad_door_something_else_opens) {
  CHECK(sv::q3_trap_shape({0, 0, -16}, {256, 128, -6}, true));
  CHECK(!sv::q3_trap_shape({0, 0, -16}, {256, 128, -6}, false));
  CHECK(!sv::q3_trap_shape({0, 0, -16}, {256, 128, 96}, true));
  CHECK(!sv::q3_trap_shape({0, 0, -16}, {16, 128, -6}, true));
}

// A map's own rules are found by its name in any case; a crusher's button is shot from outside its
// box while an enemy stands under it, never with a team mate there too.
TEST(a_crusher_is_set_off_on_an_enemy_under_it_and_never_on_a_mate) {
  CHECK(sv::q3_map_script("nomap") == nullptr);
  const sv::Q3MapScript* plain = sv::q3_map_script("MPQ3TOURNEY6");
  const sv::Q3MapScript* own = sv::q3_map_script("q3tourney6");
  CHECK(plain != nullptr && own != nullptr);
  if (plain == nullptr || own == nullptr) return;
  CHECK(plain->no_bobbing && !plain->crusher);
  CHECK(own->no_bobbing && own->crusher);
  sv::Q3Crusher c;
  c.lo = {700, 200, 670};
  c.hi = {960, 470, 760};
  c.found = true;
  const sh::Vec3f outside{300, 350, 900}, below{800, 300, 600}, beside{1000, 300, 600};
  const sv::Q3Body enemy{below, false}, mate{below, true}, away{beside, false};
  const std::vector<sv::Q3Body> one{enemy}, both{enemy, mate}, far{away};
  CHECK(sv::q3_map_crusher_wanted(c, outside, one));
  CHECK(!sv::q3_map_crusher_wanted(c, outside, both));
  CHECK(!sv::q3_map_crusher_wanted(c, outside, far));
  CHECK(!sv::q3_map_crusher_wanted(c, below, one));  // never from under it
  c.found = false;
  CHECK(!sv::q3_map_crusher_wanted(c, outside, one));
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

#if SE_BUILT_Q1 && SE_BUILT_Q2  // Quake's and Quake II's weapons
// Without the game's bot folder no mind is made: the seat says why, a think stands still looking
// where it was turned, the bot is played by the shared bots and says so, and a mind left after its
// brains are gone is let go quietly.
// Another game's weapon in a slot is fought as the folder weapon whose shot it is nearest: a
// nail as the plasma gun, pellets as the shotgun, a cut as the gauntlet, a lobbed grenade as the
// grenade launcher, a big slow ball as the rocket launcher.
TEST(a_worn_weapon_is_fought_like_the_weapon_whose_shot_is_nearest) {
  constexpr int32_t kCut = 0, kBullet = 1, kPellets = 2, kGrenade = 3, kRocket = 4, kBeam = 5,
                    kRail = 6, kPlasma = 7;
  const sv::Q3ShotLook folder[] = {
      {.damage = 50, .close = true},
      {.damage = 8},
      {.damage = 110, .scatters = true},
      {.speed = 700, .radius = 160, .damage = 120, .lobbed = true},
      {.speed = 900, .radius = 120, .damage = 100},
      {.damage = 24},
      {.damage = 100},
      {.speed = 2000, .radius = 20, .damage = 20},
      {.radius = 100, .damage = 40},
  };
  const auto like = [&folder](const sv::Q3Wear* wear, int weapon) {
    const sv::Q3WornShot shot = sv::q3_worn_shot(*wear->arm[weapon]);
    return sv::q3_brain_fights_like({.speed = shot.speed,
                                     .radius = shot.radius,
                                     .damage = shot.damage,
                                     .scatters = shot.pellets > 1,
                                     .lobbed = shot.falls,
                                     .close = shot.melee},
                                    folder);
  };
  const sv::Q3Wear* q1 = sv::q3_wear("q1");
  const sv::Q3Wear* q2 = sv::q3_wear("q2");
  CHECK(q1 != nullptr && q2 != nullptr);
  if (q1 == nullptr || q2 == nullptr) return;
  CHECK(like(q1, gc::kQ3Gauntlet) == kCut);        // the axe
  CHECK(like(q1, gc::kQ3Machinegun) == kPellets);  // the shotgun
  CHECK(like(q1, gc::kQ3Shotgun) == kPellets);     // the super shotgun
  CHECK(like(q1, gc::kQ3GrenadeLauncher) == kGrenade);
  CHECK(like(q1, gc::kQ3RocketLauncher) == kRocket);
  CHECK(like(q1, gc::kQ3LightningGun) == kBeam);
  CHECK(like(q1, gc::kQ3Railgun) == kPlasma);    // the super nailgun
  CHECK(like(q1, gc::kQ3PlasmaGun) == kPlasma);  // the nailgun
  CHECK(like(q2, gc::kQ3Gauntlet) == kPlasma);   // the blaster
  CHECK(like(q2, gc::kQ3Machinegun) == kBullet);
  CHECK(like(q2, gc::kQ3Shotgun) == kPellets);
  CHECK(like(q2, gc::kQ3LightningGun) == kBullet);  // the chaingun
  CHECK(like(q2, gc::kQ3Railgun) == kRail);
  CHECK(like(q2, gc::kQ3PlasmaGun) == kPlasma);  // the hyperblaster
  CHECK(like(q2, gc::kQ3Bfg) == kRocket);
  CHECK(sv::q3_brain_fights_like({.damage = 20, .close = true}, std::span(folder).subspan(1)) ==
        -1);
}
#endif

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
  bool refused = s.game.printed.find("Fatal") != std::string::npos;
  for (const std::string& line : s.console)
    refused = refused || line.find("Fatal") != std::string::npos;
  CHECK(!refused);
  const std::weak_ptr<sv::Q3Brains> gone = sv::q3_brains_of(s);
  s.brains.reset();
  sv::q3_brain_leave(gone, 2);
}

// A bot that joins a game under way on a machine that plays it too tells every player's game to
// load the figures it put off; one seated as the level starts does not.
TEST(a_bot_joining_a_game_under_way_has_the_put_off_figures_loaded) {
  sv::MapSpec spec;
  sv::RulesRunner r = hall_rules(spec);
  sv::Q3Server& s = *sv::q3_of(r);
  const auto told = [&s] {
    for (const auto& out : s.game.out)
      if (out.text == "loaddefered") return true;
    return false;
  };
  s.game.out.clear();
  s.game.level.time = s.game.level.start_time + 500;
  sv::q3_seat_bot(s, 3, "Rook", {{"name", "Rook"}});
  CHECK(!told());
  s.game.level.time = s.game.level.start_time + 5000;
  sv::q3_seat_bot(s, 4, "Rook", {{"name", "Rook"}});
  CHECK(told());
  s.game.out.clear();
  sv::q3_seat_bot(s, 4, "Rook", {{"name", "Rook"}});  // the same bot seated again: nothing
  CHECK(!told());
}

// The bots' own settings a player may type: the debugging ones only with cheats on.
TEST(the_bots_settings_are_there_to_type) {
  sv::MapSpec spec;
  sv::RulesRunner r = hall_rules(spec);
  sv::Q3Server& s = *sv::q3_of(r);
  for (const char* name : {"bot_thinktime", "bot_pause", "bot_report"}) {
    const ge::console::Cvar* c = s.cvars.find(name);
    CHECK_MSG(c != nullptr && (c->flags & ge::console::kCheat) != 0, name);
  }
  for (const char* name :
       {"bot_rocketjump", "bot_challenge", "bot_predictobstacles", "bot_reloadcharacters"}) {
    const ge::console::Cvar* c = s.cvars.find(name);
    CHECK_MSG(c != nullptr && (c->flags & ge::console::kCheat) == 0, name);
  }
  CHECK(s.cvars.find("bot_thinktime")->number == 100);
  CHECK(s.cvars.find("bot_predictobstacles")->number == 1);
  r.console("bot_challenge 1");
  CHECK_MSG(sv::q3_settings_of(s).find("bot_challenge")->number == 1,
            sv::q3_settings_of(s).find("bot_challenge")->value);
}

}  // namespace

// A patrol walks its stops back and forth, or round to the first one when it loops; time up, it
// stops patrolling.
TEST(a_patrol_walks_its_stops_back_and_forth_or_round_in_a_loop) {
  std::unique_ptr<Armed> a = armed();
  sv::Q3Brains& br = a->br;
  sv::Q3Mind& m = a->m;
  br.lib.lib = std::make_unique<sv::Q3BotLib>(ge::gen3::bot_lib(*br.lib.aas, br.lib.settings));
  if (br.lib.lib->hands.empty()) br.lib.lib->hands.resize(1);
  m.client = 0;
  m.task.task = sv::Q3Task::patrol;
  m.task.until = 1000;
  m.task.asker = -1;
  for (const char* name : {"a", "b", "c"}) {
    sv::Q3Waypoint stop;
    stop.name = name;
    stop.goal.origin = {static_cast<float>(100 * m.task.patrol.size()), 0, 0};
    stop.goal.mins = {-8, -8, -8};
    stop.goal.maxs = {8, 8, 8};
    m.task.patrol.push_back(stop);
  }
  // Standing on each stop it walks to in turn: the stops it heads for next.
  const auto walk = [&](int steps) {
    std::string went;
    for (int i = 0; i < steps; ++i) {
      m.origin = m.task.patrol[m.task.patrol_at].goal.origin;
      sv::Q3BotGoal goal;
      CHECK(sv::q3_brain_patrol_goal(br, m, goal) == sv::Q3TaskGoal::go);
      went += m.task.patrol[m.task.patrol_at].name;
    }
    return went;
  };
  CHECK(walk(6) == "bcbabc");
  m.task.patrol_at = 0;
  m.task.patrol_back = false;
  m.task.patrol_loop = true;
  CHECK(walk(5) == "bcabc");
  m.task.until = -1;
  sv::Q3BotGoal goal;
  CHECK(sv::q3_brain_patrol_goal(br, m, goal) == sv::Q3TaskGoal::items);
  CHECK(m.task.task == sv::Q3Task::none);
}

// Team Arena's voice: a mate's voice order heard (never an enemy's, never in the base game), the
// sound that goes with a line it says, and the wish to attack or defend on taking up a held item
// or a persistent power.
TEST(team_arenas_bots_hear_and_speak_voice_lines_and_wish_to_attack_or_defend) {
  std::unique_ptr<Armed> a = armed();
  sv::Q3Brains& br = a->br;
  sv::Q3Mind& m = a->m;
  auto game = std::make_unique<sv::Q3Game>();
  br.game = game.get();
  game->set.game_type = gc::kQ3GameObelisk;
  const std::array<std::pair<const char*, int32_t>, 3> players{
      {{"Sarge", gc::kQ3TeamRed}, {"Doom", gc::kQ3TeamRed}, {"Xaero", gc::kQ3TeamBlue}}};
  for (size_t n = 0; n < players.size(); ++n) {
    game->clients[n].pers.name = players[n].first;
    game->clients[n].pers.connected = sv::Q3Connected::yes;
    game->clients[n].sess.team = players[n].second;
  }
  br.lib.lib = std::make_unique<sv::Q3BotLib>(ge::gen3::bot_lib(*br.lib.aas, br.lib.settings));
  if (br.lib.lib->hands.empty()) br.lib.lib->hands.resize(1);
  std::vector<std::string> said;
  br.lib.command = [&said](int32_t, const std::string& line) { said.push_back(line); };
  m.client = 0;
  // The base game: deaf and dumb to voice.
  sv::q3_brain_hear_voice(br, m, "0 1 5 wantonoffense");
  sv::q3_brain_voice_line(br, m, "defend_start", 1, -1);
  CHECK(said.empty() && br.likes[1].second == 0);
  game->set.team_arena = true;
  sv::q3_brain_hear_voice(br, m, "0 2 5 wantonoffense");  // the enemy's
  CHECK(said.empty() && br.likes[2].second == 0);
  sv::q3_brain_hear_voice(br, m, "0 1 5 wantonoffense");
  CHECK(br.likes[1].first == "Doom" && br.likes[1].second == 2);
  CHECK((said == std::vector<std::string>{"votell 1 yes"}));
  CHECK((br.lib.lib->hands[0].actions & sv::q3act::kAffirmative) != 0);
  sv::q3_brain_hear_voice(br, m, "1 1 6 wantondefense");
  CHECK(br.likes[1].second == 1);
  sv::q3_brain_hear_voice(br, m, "1 1 5 startleader");
  CHECK(m.leader == "Doom");
  sv::q3_brain_hear_voice(br, m, "1 1 5 stopleader");
  CHECK(m.leader.empty() && (br.not_leading & 2u) != 0);
  said.clear();
  sv::q3_brain_set_task(br, m, sv::Q3Task::defend, 1, true, 600);
  m.last_order = m.task;
  sv::q3_brain_hear_voice(br, m, "0 1 5 patrol");
  CHECK(m.task.task == sv::Q3Task::none && m.last_order.task == sv::Q3Task::none);
  CHECK((said == std::vector<std::string>{"vosay_team onpatrol"}));
  // A line it says brings its sound: to the team, or to the one it tells.
  said.clear();
  sv::q3_brain_voice_line(br, m, "defend_start", 1, -1);
  sv::q3_brain_voice_line(br, m, "camp_arrive", 2, 1);
  sv::q3_brain_voice_line(br, m, "camp_arrive", 2, 0);  // its own order: only heard
  sv::q3_brain_voice_line(br, m, "kill_start", 2, 1);
  CHECK((said == std::vector<std::string>{"vosay_team ondefense", "votell 1 inposition"}));
  // The wish: the blast taken up, attack (no bot leads: it keeps the wish and tells the team); the
  // doubler, defend.
  said.clear();
  m.ps.stats[gc::kQ3StatHoldable] = gc::q3_find_item("holdable_kamikaze", true);
  sv::q3_brain_power_wish(br, m);
  CHECK(br.likes[0].second == 2);
  CHECK((said == std::vector<std::string>{"vsay_team wantonoffense"}));
  sv::q3_brain_power_wish(br, m);  // still held: nothing more
  CHECK(said.size() == 1);
  m.ps.stats[gc::kQ3StatHoldable] = 0;
  m.ps.stats[gc::kQ3StatPersistent] = gc::q3_find_item("item_doubler", true);
  sv::q3_brain_power_wish(br, m);
  CHECK(br.likes[0].second == 1);
  CHECK(said.size() == 2 && said[1] == "vsay_team wantondefense");
}

// Team Arena's detours: a task toward the enemy's base picks one of the spots before it; the goal
// is the spot until it is reached; a task elsewhere has none.
TEST(a_team_arena_bot_takes_a_detour_on_its_way_to_the_enemys_base) {
  std::unique_ptr<Armed> a = armed();
  sv::Q3Brains& br = a->br;
  sv::Q3Mind& m = a->m;
  auto game = std::make_unique<sv::Q3Game>();
  br.game = game.get();
  game->set.game_type = gc::kQ3GameOneFlag;
  game->set.team_arena = true;
  game->clients[0].sess.team = gc::kQ3TeamRed;
  m.client = 0;
  br.detours[1] = {{7, {100, 0, 0}, 50, 60, 10}, {8, {200, 0, 0}, 50, 60, 10}};
  sv::q3_brain_set_task(br, m, sv::Q3Task::get_flag, -1, false, 60);
  const int32_t spot = m.task.detour.area;
  CHECK(spot == 7 || spot == 8);
  sv::Q3BotGoal goal;
  goal.area = 3;
  CHECK(sv::q3_brain_detour(br, m, sv::Q3TaskGoal::go, goal) == sv::Q3TaskGoal::go);
  CHECK(goal.area == spot);
  goal.area = 3;
  CHECK(sv::q3_brain_detour(br, m, sv::Q3TaskGoal::stay, goal) == sv::Q3TaskGoal::stay);
  CHECK(goal.area == 3);
  m.task.detour_reached_at = 1;
  CHECK(sv::q3_brain_detour(br, m, sv::Q3TaskGoal::go, goal) == sv::Q3TaskGoal::go);
  CHECK(goal.area == 3);
  sv::q3_brain_set_task(br, m, sv::Q3Task::defend, -1, false, 60);
  CHECK(m.task.detour.area == 0);
  sv::q3_brain_set_task(br, m, sv::Q3Task::rush_base, -1, false, 60);
  CHECK(m.task.detour.area != 0);
  sv::q3_brain_skip_detour_unless_at_base(br, m);  // no flag known at the enemy's base
  CHECK(m.task.detour.area == 0);
}
