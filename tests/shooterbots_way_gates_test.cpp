// The way's gates and the buttons that end a map (bot/brain/way_gates.hpp,
// buttons.hpp): a trigger that waits to be made live wakes when the monster whose death fires its
// name dies (biggun's boss arms the strip by the only door north; the bot, never told, stood south
// of it until the base blew up), and a button whose relays reach a killbox or a blast no one lives
// through is one that dooms (biggun's evacuate button, pressed last and then run from). A killing
// field something removes is a gate, not the nav's harm (boss1's fields before its wall buttons).
//
// ge:summary Tests for gates woken by a monster's death and the buttons that blow a map up
// ge:keywords test way_gates way_gate_names way_wake_gates gate_dead deathtarget
// ge:keywords button_dooms killbox biggun button_spins func_rotating boss2
// ge:keywords door_is_lever lever mine4 hurt_gate killing-field boss1
// ge:keywords button_opens func_door_secret secret-door hip1m1
// ge:keywords way_laser_opens target_laser way_tough_wall find_jam jammed-train ware1
// ge:skill shooterbots testing
#include <array>
#include <initializer_list>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "bot/brain/buttons.hpp"
#include "bot/brain/entities.hpp"
#include "bot/brain/jam.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/way_gates.hpp"
#include "bot/brain/way_parts.hpp"
#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter/server.hpp"
#include "shooter_loop_bench.hpp"
#include "shooters_edge/games/q1/bots/q1_arsenal.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;

namespace {

// The least a BotView reads: the server's entities and the names.
struct Rules {
  sh::Server sv;
  sh::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

constexpr int kBoss = 5;  // the boss's edict

// One client, the boss standing at its spot.
std::unique_ptr<Rules> with_boss() {
  auto r = std::make_unique<Rules>();
  r->sv.set.maxclients = 1;
  r->sv.edicts.assign(8, sh::Edict{});
  r->sv.num_edicts = 8;
  for (sh::Edict& e : r->sv.edicts) e.free = true;
  sh::Edict& b = r->sv.edicts[kBoss];
  b.free = false;
  b.solid = sh::kSolidSlidebox;
  b.health = 3000;
  b.origin = {1352, 96, -350};  // a little off its spot: risen at the start
  return r;
}

std::vector<sb::EntityBlock> blocks_of(const char* text) {
  std::vector<sb::EntityBlock> blocks;
  std::string error;
  CHECK_MSG(sb::parse_entity_text(text, blocks, error), error);
  return blocks;
}

// biggun's way north, cut down: the strip that opens the door waits for t93, which only the
// boss's death fires (the trigger_always that would is deathmatch's alone).
constexpr const char* kNorth = R"({
"classname" "worldspawn"
}
{
"classname" "monster_boss2"
"origin" "1352 96 -360"
"deathtarget" "t93"
}
{
"classname" "trigger_multiple"
"targetname" "t93"
"target" "t92"
"spawnflags" "4"
}
{
"classname" "func_door"
"targetname" "t92"
}
)";

}  // namespace

TEST(a_trigger_armed_by_a_monsters_death_waits_while_it_lives) {
  auto r = with_boss();
  const sb::BotView s(*r);
  const std::vector<sb::EntityBlock> blocks = blocks_of(kNorth);
  sb::WayThrough w;
  sb::WayStep st;
  st.kind = sb::WayKind::trigger;
  st.target = "t92";
  sb::way_gate_names(st, "t93", blocks, s);
  CHECK(st.gate_dead.size() == 1 && st.gate_dead[0] == kBoss);
  w.steps.push_back(st);
  sb::way_wake_gates(w, s, 0);
  CHECK(!w.steps[0].gate.empty());
  CHECK(w.steps[0].left_until >= sb::kWayForever);
}

TEST(a_trigger_armed_by_a_monsters_death_wakes_once_it_dies) {
  auto r = with_boss();
  const sb::BotView s(*r);
  const std::vector<sb::EntityBlock> blocks = blocks_of(kNorth);
  sb::WayThrough w;
  sb::WayStep st;
  st.kind = sb::WayKind::trigger;
  st.target = "t92";
  sb::way_gate_names(st, "t93", blocks, s);
  w.steps.push_back(st);
  r->sv.edicts[kBoss].health = -40;  // killed
  sb::way_wake_gates(w, s, 0);
  CHECK(w.steps[0].gate.empty());
  CHECK(w.steps[0].left_until < 0);
}

// city3's laser strip: the trigger before it fires it through a relay that waits two seconds.
TEST(a_trigger_fired_through_a_relay_that_waits_wakes_only_after_the_wait) {
  auto r = with_boss();
  const sb::BotView s(*r);
  const std::vector<sb::EntityBlock> blocks = blocks_of(R"({
"classname" "trigger_key"
"targetname" "t163"
"target" "t257"
"delay" "2"
}
)");
  sb::WayThrough w;
  sb::WayStep first, strip;
  first.kind = strip.kind = sb::WayKind::trigger;
  first.target = "t163";
  strip.target = "pg2";
  sb::way_gate_names(strip, "t257", blocks, s);
  w.steps = {first, strip};
  w.steps[0].done = true;
  sb::way_wake_gates(w, s, 10);
  sb::way_wake_gates(w, s, 11.5);
  CHECK(!w.steps[1].gate.empty());
  CHECK(w.steps[1].left_until >= sb::kWayForever);
  sb::way_wake_gates(w, s, 12);
  CHECK(w.steps[1].gate.empty());
  CHECK(w.steps[1].left_until < 0);
}

// city3's barrier: the trigger that lowers it is woken by the unit's flags, set on other maps.
TEST(a_trigger_the_units_flags_wake_is_tried_at_once) {
  auto r = with_boss();
  const sb::BotView s(*r);
  const std::vector<sb::EntityBlock> blocks = blocks_of(R"({
"classname" "target_crosslevel_target"
"target" "t156"
}
)");
  sb::WayStep st;
  st.kind = sb::WayKind::trigger;
  sb::way_gate_names(st, "t156", blocks, s);
  CHECK(st.gate.empty());
  CHECK(st.left_until < sb::kWayForever);
}

// ware1's warehouse door (its trigger begins inside the door's box and lies behind it): who stands
// behind it opens it by touch, who stands before it never does.
TEST(a_door_whose_trigger_lies_behind_it_is_opened_by_touch_from_that_side_alone) {
  sb::WayThrough w;
  sb::NavGraph g;
  sb::WayStep st;
  st.kind = sb::WayKind::trigger;
  st.repeats = true;
  st.doors = {5};
  st.lo = {-1536, -544, -96};
  st.hi = {-1408, -448, -72};
  w.steps.push_back(st);
  sh::Edict door{};
  door.absmin = {-1536, -560, -128};
  door.absmax = {-1408, -528, 0};
  CHECK(!sb::way_touch_opened(w, g, door, 5, {-1472, -590, -104}));
  CHECK(sb::way_touch_opened(w, g, door, 5, {-1472, -500, -104}));
  // With a plan, by its way to the trigger: past the door from the hall before it, or round it.
  g.nodes.resize(3);
  g.nodes[1].mover = 5;
  w.steps[0].node = 2;
  w.search.reset(3);
  w.search.seed(0);
  w.search.reach(1, 1, 0);
  w.search.reach(2, 2, 1);
  CHECK(!sb::way_touch_opened(w, g, door, 5, {-1472, -500, -204}));  // in a room under the far side
  w.search.reset(3);
  w.search.seed(0);
  w.search.reach(2, 3, 0);
  CHECK(sb::way_touch_opened(w, g, door, 5, {-1472, -590, -104}));
  w.search.reset(0);
  // From two rooms off its side of the door says nothing: held open till he has seen it shut, and
  // then once the last plan came to the trigger with the door shut.
  const sh::Vec3f far{-900, -1700, 88};
  CHECK(sb::way_touch_opened(w, g, door, 5, far));
  w.held_shut_was = {5};
  CHECK(!sb::way_touch_opened(w, g, door, 5, far));
  w.steps[0].reached = true;
  CHECK(sb::way_touch_opened(w, g, door, 5, far));
  // A way round to the trigger that comes to the door's near side first is no way to open it
  // (e2m5's inner door, opened only from inside: he turned round before it twice a second). Node 1
  // stands before the door, node 2 is the trigger's.
  g.nodes[0].origin = g.nodes[1].origin = {-1472, -590, -104};
  g.nodes[2].origin = {-1472, -500, -104};
  g.nodes[1].mover = -1;
  g.links.resize(1);
  g.links[0].to = 0;
  w.crossings.push_back({0, 1, 5});
  w.search.reset(3);
  w.search.seed(0);
  w.search.reach(1, 1, 0);
  w.search.reach(2, 2, 1);
  CHECK(!sb::way_touch_opened(w, g, door, 5, far));
  w.search.reset(3);
  w.search.seed(0);
  w.search.reach(2, 2, 0);  // the trigger first, the door's near side past it
  w.search.reach(1, 3, 2);
  CHECK(sb::way_touch_opened(w, g, door, 5, far));
  w.steps[0].lo.y = -600;  // and one that reaches out before the door, from both
  CHECK(sb::way_touch_opened(w, g, door, 5, {-1472, -590, -104}));
}

TEST(through_a_door_that_stands_open_he_finishes_what_he_came_through_it_for) {
  // bunk1's halves with two lifts between them: the button on one side, rooms unseen on the other.
  // Nodes 0 and 1 west of the door, 2 and 3 east of it.
  auto r = with_boss();
  sh::Edict& door = r->sv.edicts[kBoss];
  door.origin = {0, 0, 120};  // open
  const sb::BotView s(*r);
  sb::MapNav nav;
  nav.graph.nodes.resize(4);
  for (int32_t n = 0; n < 4; n++) {
    sb::NavNode& o = nav.graph.nodes[static_cast<size_t>(n)];
    o.origin = {static_cast<float>(n) * 32, 0, 24};
    o.first_link = static_cast<int32_t>(nav.graph.links.size());
    for (const int32_t to : {n - 1, n + 1}) {
      if (to < 0 || to > 3) continue;
      sb::NavLink l;
      l.to = to;
      l.time_s = 1;
      if (n + to == 3) l.mover = kBoss;  // between 1 and 2
      nav.graph.links.push_back(l);
      o.links++;
    }
  }
  sb::Fighter f;
  sb::WayThrough w;
  w.locked = {kBoss};
  w.locked_at = {{0, 0, 0}};
  w.locked_back = {3};
  w.node_door.assign(4, -1);
  w.seen.assign(4, 1);
  w.seen[0] = 0;
  sb::WayStep button;
  button.kind = sb::WayKind::button;
  button.node = 3;
  w.steps.push_back(button);
  const auto brief = [&](int32_t from, int32_t& look) {
    sb::way_parts::reach_past(nav.graph, from, w.barred, w.node_door, f.bot.pilot.pilot.set.jumper,
                              w.search, &w);
    return sb::way_brief_step(
        w, f, nav, s, from, 1, [&](int32_t n) { return w.search.reached(n); },
        [](size_t) { return false; }, look);
  };
  int32_t look = -1;
  // fact2: an exit past it is nothing to hurry to, he left with rooms unseen each time it opened.
  w.steps[0].kind = sb::WayKind::exit;
  CHECK(brief(1, look) == -1 && look == -1);
  w.steps[0].kind = sb::WayKind::button;
  CHECK(brief(1, look) == 0 && look == -1);  // the button, only past the open door
  CHECK(brief(2, look) == 0 && look == -1);  // through: the button still, not back for node 0
  w.steps[0].done = true;
  CHECK(brief(2, look) == -1 && look == -1);  // pressed: no haste back for the other side's rooms
  CHECK(brief(1, look) == -1 && look == -1);  // and walked back through, they are not past a door
  door.origin = {0, 0, 0};                    // shut: nothing is brief
  CHECK(brief(1, look) == -1 && look == -1);
}

// jail1's crushers: a timer that starts on works them. One that waits to be called, or a button
// beside the timer, leaves the door a gate.
TEST(a_door_only_a_running_timer_works_is_on_its_clock) {
  const std::vector<sb::EntityBlock> blocks = blocks_of(R"({
"classname" "func_timer"
"target" "t96"
"spawnflags" "2085"
}
{
"classname" "func_timer"
"target" "t97"
}
{
"classname" "func_timer"
"target" "t98"
"spawnflags" "1"
}
{
"classname" "func_button"
"target" "t98"
}
)");
  CHECK(sb::way_on_clock(blocks, "t96"));
  CHECK(!sb::way_on_clock(blocks, "t97"));  // asleep until something calls it
  CHECK(!sb::way_on_clock(blocks, "t98"));
  CHECK(!sb::way_on_clock(blocks, "t99"));  // nothing fires it
  CHECK(!sb::way_on_clock(blocks, nullptr));
}

// Entities said short, a class and its `key=value` words each.
static std::vector<sb::EntityBlock> entities_said(std::initializer_list<const char*> said) {
  std::string text;
  for (const char* one : said) {
    std::istringstream words(one);
    std::string word;
    words >> word;
    text += "{\n\"classname\" \"" + word + "\"\n";
    while (words >> word)
      text +=
          '"' + word.substr(0, word.find('=')) + "\" \"" + word.substr(word.find('=') + 1) + "\"\n";
    text += "}\n";
  }
  return blocks_of(text.c_str());
}

// train's shuttle: the corners it passes open and shut the walls at both ends of its hall.
TEST(a_door_a_running_train_works_is_on_its_clock) {
  const auto works = [](const char* train, const char* door) {
    return sb::way_on_clock(entities_said({train, "path_corner targetname=c1 target=c2",
                                           "path_corner targetname=c2 target=c1 pathtarget=arrives",
                                           "path_corner targetname=elsewhere pathtarget=patrol",
                                           "trigger_relay targetname=arrives target=wall"}),
                            door);
  };
  constexpr const char* kRuns = "func_train target=c1 spawnflags=1";
  CHECK(works(kRuns, "wall") && works(kRuns, "arrives"));
  // fact1's rams: one no name calls runs from the start whatever its flags.
  CHECK(works("func_train target=c1", "wall"));
  CHECK(!works("func_train target=c1 targetname=t9", "wall"));  // the train waits to be called
  CHECK(!works(kRuns, "patrol"));                               // no train passes that corner
}

TEST(a_button_whose_relays_reach_a_killbox_dooms_and_one_that_opens_a_door_does_not) {
  const std::vector<sb::EntityBlock> blocks = blocks_of(R"({
"classname" "worldspawn"
}
{
"classname" "trigger_relay"
"targetname" "t41"
"target" "t107"
"delay" "12"
}
{
"classname" "trigger_relay"
"targetname" "t107"
"target" "t117"
"delay" "10"
}
{
"classname" "func_killbox"
"targetname" "t117"
}
{
"classname" "func_door"
"targetname" "t5"
}
{
"classname" "target_explosion"
"targetname" "t6"
"dmg" "10000"
}
{
"classname" "target_explosion"
"targetname" "t7"
"dmg" "120"
}
)");
  CHECK(sb::button_dooms(blocks, "t41"));
  CHECK(sb::button_dooms(blocks, "t6"));  // a blast no one lives through
  CHECK(!sb::button_dooms(blocks, "t5"));
  CHECK(!sb::button_dooms(blocks, "t7"));  // a blast a player lives through
  CHECK(!sb::button_dooms(blocks, nullptr));
}

// hip1m1's exit, cut down: the shot button fires t685, whose relays open the secret walls (t686)
// and toggle the doors beside them (t687). Every one of them is the button's door.
TEST(a_button_opens_the_secret_doors_its_relays_name_as_well_as_its_doors) {
  const std::vector<sb::EntityBlock> blocks = blocks_of(R"({
"classname" "worldspawn"
}
{
"classname" "trigger_relay"
"targetname" "t685"
"target" "t686"
}
{
"classname" "trigger_relay"
"targetname" "t685"
"target" "t687"
"delay" "2"
}
{
"classname" "func_door_secret"
"targetname" "t686"
"model" "*71"
}
{
"classname" "func_door"
"targetname" "t687"
"model" "*72"
}
{
"classname" "func_wall"
"targetname" "t686"
"model" "*80"
}
{
"classname" "func_door_secret"
"targetname" "t900"
"model" "*81"
}
)");
  const std::vector<std::string> fired = sb::button_fires(blocks, "t685");
  CHECK(sb::button_opens(fired, blocks[3]));   // the secret wall, through a relay
  CHECK(sb::button_opens(fired, blocks[4]));   // the door, through the other
  CHECK(!sb::button_opens(fired, blocks[5]));  // a wall by that name is no door
  CHECK(!sb::button_opens(fired, blocks[6]));  // a secret door it does not name
}

TEST(a_button_that_sets_a_blade_spinning_spins_through_its_relays_and_a_door_button_does_not) {
  // boss2's id Gallery: a button that starts a blade across a doorway and opens nothing.
  const std::vector<sb::EntityBlock> blocks = blocks_of(R"({
"classname" "worldspawn"
}
{
"classname" "trigger_relay"
"targetname" "t20"
"target" "t21"
}
{
"classname" "func_rotating"
"targetname" "t21"
}
{
"classname" "func_door"
"targetname" "t22"
}
)");
  CHECK(sb::button_spins(blocks, "t20"));  // through a relay
  CHECK(sb::button_spins(blocks, "t21"));
  CHECK(!sb::button_spins(blocks, "t22"));
  CHECK(!sb::button_spins(blocks, nullptr));
}

// e4m5's bridge: a door with a silver lock and no name whose target lets the span down is a lock to
// take the key to; a door with a lock of its own only, a door with a name and a plain one are not.
TEST(a_locked_door_whose_target_opens_another_is_a_lock) {
  const auto door = [](const char* more) {
    return blocks_of((std::string(R"({
"classname" "worldspawn"
}
{
"classname" "item_key1"
}
{
"classname" "func_door"
"targetname" "span"
}
{
"classname" "func_door"
)") + more + "}\n")
                         .c_str());
  };
  const auto lock = [&](const char* more) {
    const std::vector<sb::EntityBlock> b = door(more);
    return sb::door_is_lock(b, b.back());
  };
  const int silver = lock("\"target\" \"span\"\n\"spawnflags\" \"16\"\n");
  const int gold = lock("\"target\" \"span\"\n\"spawnflags\" \"8\"\n");
  CHECK(silver != 0 && gold != 0 && silver != gold);
  CHECK(lock("\"target\" \"span\"\n") == 0);
  CHECK(lock("\"spawnflags\" \"16\"\n") == 0);
  CHECK(lock("\"target\" \"span\"\n\"spawnflags\" \"16\"\n\"targetname\" \"t1\"\n") == 0);
}

// mine4's lever beside the carts' track: a turning door with no name whose target starts the
// carts is pressed like a button; a door that only names its area portal, one with a name (opened
// by something else) and a shot one are not levers.
TEST(a_turning_door_touched_open_that_starts_the_carts_is_a_lever) {
  const std::vector<sb::EntityBlock> blocks = blocks_of(R"({
"classname" "worldspawn"
}
{
"classname" "func_door_rotating"
"model" "*22"
"target" "t678"
}
{
"classname" "func_train"
"targetname" "t678"
}
{
"classname" "func_door_rotating"
"model" "*23"
"target" "p1"
}
{
"classname" "func_areaportal"
"targetname" "p1"
}
{
"classname" "func_door_rotating"
"model" "*24"
"targetname" "named"
"target" "t678"
}
{
"classname" "func_door_rotating"
"model" "*25"
"health" "10"
"target" "t678"
}
)");
  CHECK_MSG(sb::door_is_lever(blocks, blocks[1]),
            "mine4's lever is not taken for one: read door_is_lever in buttons.cpp");
  CHECK(!sb::door_is_lever(blocks, blocks[2]));  // the train itself
  CHECK(!sb::door_is_lever(blocks, blocks[3]));  // only its portal
  CHECK(!sb::door_is_lever(blocks, blocks[5]));  // named: something else opens it
  CHECK(!sb::door_is_lever(blocks, blocks[6]));  // shot open
}

// boss1's field before a wall button the exit counts: a named killing trigger_hurt that a relay
// (fired by the floor plate across the floor) removes is a gate; one nothing removes, one that
// starts off, and one that only stings are not.
TEST(a_killing_field_something_removes_is_a_gate_and_one_nothing_removes_is_not) {
  const std::vector<sb::EntityBlock> blocks = blocks_of(R"({
"classname" "worldspawn"
}
{
"classname" "trigger_hurt"
"targetname" "ge2"
"dmg" "1000"
"spawnflags" "2056"
}
{
"classname" "trigger_relay"
"targetname" "t121"
"killtarget" "ge2"
}
{
"classname" "trigger_hurt"
"targetname" "pit"
"dmg" "1000"
}
{
"classname" "trigger_hurt"
"targetname" "later"
"dmg" "1000"
"spawnflags" "1"
}
{
"classname" "trigger_relay"
"killtarget" "later"
}
{
"classname" "trigger_hurt"
"targetname" "sting"
"dmg" "5"
}
{
"classname" "trigger_relay"
"killtarget" "sting"
}
{
"classname" "trigger_hurt"
"targetname" "guard"
}
{
"classname" "target_laser"
"targetname" "guard"
"dmg" "1000"
}
{
"classname" "trigger_relay"
"killtarget" "guard"
}
)");
  CHECK(sb::hurt_gate(blocks, blocks[1]));
  CHECK(!sb::hurt_gate(blocks, blocks[3]));  // nothing removes it: the nav's harm
  CHECK(!sb::hurt_gate(blocks, blocks[4]));  // starts off
  CHECK(!sb::hurt_gate(blocks, blocks[6]));  // does not kill
  CHECK(!sb::hurt_gate(blocks, blocks[2]));  // not a field
  CHECK(sb::hurt_gate(blocks, blocks[8]));   // stings, with a killing beam of its name
}

// mine4's way on, cut down: a button whose relay turns on a laser that burns through the thick wall
// in its beam. The wall falls to nothing he holds, so the button is what opens it.
TEST(a_button_opens_the_thick_walls_its_laser_cuts) {
  auto r = with_boss();
  r->models = {"", "*29", "*30", "*31"};
  const auto wall = [&](int e, sh::Vec3f lo, sh::Vec3f hi) {
    sh::Edict& d = r->sv.edicts[static_cast<size_t>(e)];
    d.free = false;
    d.solid = sh::kSolidBsp;
    d.modelindex = e - 1;
    d.absmin = lo;
    d.absmax = hi;
  };
  wall(2, {456, -601, 8}, {472, -448, 160});  // in the beam
  wall(3, {456, 0, 8}, {472, 100, 160});      // beside it
  wall(4, {500, -601, 8}, {516, -448, 160});  // in it, and shot down by hand
  const std::vector<sb::EntityBlock> blocks = blocks_of(R"({
"classname" "worldspawn"
}
{
"classname" "target_laser"
"targetname" "t736"
"origin" "318 -516 44"
"angle" "0"
}
{
"classname" "func_explosive"
"model" "*29"
"health" "3800"
}
{
"classname" "func_explosive"
"model" "*30"
"health" "3800"
}
{
"classname" "func_explosive"
"model" "*31"
"health" "60"
}
)");
  const sb::BotView s(*r);
  CHECK(sb::way_tough_wall(blocks[2]) && !sb::way_tough_wall(blocks[4]));
  std::vector<int> opened;
  CHECK(sb::way_laser_opens(s, blocks, "t736", opened));
  CHECK_MSG(opened == std::vector<int>{2}, "read way_laser_opens in way_gates.cpp");
  CHECK(!sb::way_laser_opens(s, blocks, "t1", opened));
}

// ware1's crate: sent round by a button, it stands still short of its stops with a dead berserk
// against it, and nothing opens its door again until the body is shot apart.
TEST(a_train_standing_against_a_body_off_its_stops_is_jammed_by_it) {
  auto r = with_boss();
  r->sv.set.maxclients = 1;
  r->models = {"", "models/monsters/berserk/tris.md2"};
  r->world.entities.assign(8, sh::WorldEntity{});
  for (sh::WorldEntity& e : r->world.entities) e.free = true;
  sh::WorldEntity& train = r->world.entities[2];
  train.free = false;
  train.origin = {100, 0, 0};
  train.absmin = {100, 0, 0};
  train.absmax = {164, 64, 64};
  sh::WorldEntity& body = r->world.entities[3];
  body.free = false;
  body.modelindex = 1;
  body.health = -20;
  body.origin = {184, 32, 24};
  sb::WayThrough w;
  sb::WayThrough::Passing p;
  p.train = 2;
  p.rest = {0, 0, 0};
  p.end = {400, 0, 0};
  w.passing.push_back(p);
  sb::Fighter f;
  const sb::BotView s(*r);
  sb::find_jam(w, f, s, 1, 10);  // seen there for the first time: moving, for all he knows
  CHECK(f.jam_body == -1);
  sb::find_jam(w, f, s, 1, 12);
  CHECK(f.jam_body == 3);
  body.origin.x = 240;  // clear of it
  sb::find_jam(w, f, s, 1, 12.5);
  CHECK(f.jam_body == -1);
}

// ware1's cart, that no button sends: he waits to ride it to the way out, and a dead soldier on its
// track holds it for good.
TEST(a_cart_he_waits_to_ride_that_stands_still_against_a_body_is_jammed_by_it) {
  auto r = with_boss();
  r->sv.set.maxclients = 1;
  r->models = {"", "models/monsters/soldier/tris.md2"};
  r->world.entities.assign(8, sh::WorldEntity{});
  for (sh::WorldEntity& e : r->world.entities) e.free = true;
  sh::WorldEntity& cart = r->world.entities[2];
  cart.free = false;
  cart.absmax = {80, 80, 80};
  sh::WorldEntity& body = r->world.entities[3];
  body.free = false;
  body.modelindex = 1;
  body.health = -14;
  body.origin = {60, 100, 24};
  sb::WayThrough w;
  w.wait_lift = 2;
  w.wait_cart = true;
  sb::Fighter f;
  f.bot.pilot.pilot.mode = sb::PilotMode::wait;
  const sb::BotView s(*r);
  sb::find_jam(w, f, s, 1, 10);
  sb::find_jam(w, f, s, 1, 13);  // no longer than it stands at a stop
  CHECK(f.jam_body == -1);
  sb::find_jam(w, f, s, 1, 17);
  CHECK(f.jam_body == 3);
  sb::find_jam(w, f, s, 1, 30);  // not apart by now: let be
  CHECK(f.jam_body == -1);
  cart.origin.x = 40;  // it moves on
  sb::find_jam(w, f, s, 1, 31);
  sb::find_jam(w, f, s, 1, 38);
  CHECK(f.jam_body == 3);
  f.bot.pilot.pilot.mode = sb::PilotMode::walk;  // and not one he only walks by
  sb::find_jam(w, f, s, 1, 39);
  CHECK(f.jam_body == -1);
}

TEST(a_cover_too_small_to_go_through_that_snaps_back_is_no_way_on_and_a_quick_door_is) {
  // city3's gun covers, 16 by 16 and out for a quarter of a second.
  const auto blocks = blocks_of(R"({
"classname" "func_door"
"wait" ".25"
}
{
"classname" "func_door"
})");
  CHECK(sb::door_snaps(blocks[0], {6, 16, 16}));
  CHECK(!sb::door_snaps(blocks[0], {8, 64, 96}));  // a doorway, however quick
  CHECK(!sb::door_snaps(blocks[0], {64, 64, 8}));  // a hatch
  CHECK(!sb::door_snaps(blocks[1], {6, 16, 16}));  // open for the usual three seconds
}

TEST(a_door_fired_moves_by_its_size_less_its_lip_and_the_other_way_when_it_starts_open) {
  const auto blocks = blocks_of(R"({
"classname" "func_door"
"angle" "90"
"lip" "16"
}
{
"classname" "func_door"
"angle" "-2"
"spawnflags" "1"
})");
  const sh::Vec3f along = sb::door_fired_move(blocks[0], {0, 0, 0}, {64, 128, 16});
  CHECK(along.y == 112 && along.x > -0.01f && along.x < 0.01f && along.z == 0);
  const sh::Vec3f lift = sb::door_fired_move(blocks[1], {0, 0, -304}, {128, 128, 8});
  CHECK(lift.z == 304);
}

// A gun that spends nothing (Quake II's blaster) is a gun: with it alone in hand no monster is run
// past, and no shot is kept for a button. A blade that spends nothing is none.
TEST(a_gun_that_spends_nothing_is_never_dry) {
  sb::BotWeapon gun;
  gun.bit = 1;
  gun.curve = sb::WeaponCurve::pistol;
  sb::BotWeapon shotgun;
  shotgun.bit = 2;
  shotgun.ammo = 0;
  shotgun.cost = 1;
  const std::array<sb::BotWeapon, 2> rows{gun, shotgun};
  sb::BotWeapon axe = gun;
  axe.curve = sb::WeaponCurve::blade;
  const std::array<sb::BotWeapon, 2> blades{axe, shotgun};
  auto f = std::make_unique<sb::Fighter>();
  f->keep_shots = true;
  sb::BotArsenal arsenal;
  arsenal.weapons = rows;
  f->arsenal = &arsenal;
  sb::Stats now;
  now.arsenal = &arsenal;
  now.items = 3;
  CHECK(!sb::way_dry(*f, now));
  now.ammo[0] = 2;
  CHECK(!sb::last_shots(*f, now));
  arsenal.weapons = blades;
  CHECK(sb::last_shots(*f, now));
  now.ammo[0] = 0;
  CHECK(sb::way_dry(*f, now));
}

// With no gun loaded, a button only a shot opens is gone up to, for the axe; one no floor is near
// keeps its place.
TEST(a_button_to_shoot_is_gone_up_to_with_the_axe_alone) {
  sb::NavGraph g;
  g.nodes.resize(3);
  g.nodes[0].origin = {-300, 0, 24};
  g.nodes[1].origin = {-60, 0, 24};
  g.nodes[2].origin = {-30, 0, 24};
  sb::WayThrough w;
  w.search.reset(3);
  w.search.seed(0);
  w.search.reach(1, 1, 0);  // and no way to node 2
  auto f = std::make_unique<sb::Fighter>();
  const sb::BotArsenal arsenal = shooters_edge::bots::first_arsenal();
  f->arsenal = &arsenal;
  f->button_spots.resize(1);
  f->button_spots[0].at = {0, 0, 40};
  sb::WayStep st;
  st.button = 0;
  st.node = 0;
  sb::Stats now;
  now.arsenal = &arsenal;
  CHECK(sb::way_dry(*f, now));
  sb::way_axe_place(w, *f, g, now, st);
  CHECK(st.node == 1);
  CHECK(!sb::way_out_of_shot(*f, now, st));
  f->button_spots[0].at.z = 300;  // high over the floor
  st.node = 0;
  sb::way_axe_place(w, *f, g, now, st);
  CHECK(st.node == 0);
}

// e3m3's buttress over the lava: nodes stand on its steep face, and he slides off as he aims.
TEST(a_steep_face_is_no_level_footing) {
  ge::test::loop::Bench bench;
  sh::Brush steep;
  const auto plane = [&](sh::Vec3f n, float d) {
    sh::Plane p;
    p.normal = n;
    p.dist = d;
    steep.planes.push_back(p);
  };
  plane({-0.6f, 0, 0.8f}, 0);  // 37 degrees, up along +x
  plane({1, 0, 0}, 512), plane({-1, 0, 0}, 0), plane({0, 1, 0}, 128), plane({0, -1, 0}, 128);
  plane({0, 0, -1}, 64);
  bench.start({ge::test::loop::box({-512, -128, -64}, {0, 128, 0}), steep});
  Rules r;
  r.sv = bench.sv;
  const sb::BotView s(r);
  CHECK(sb::level_footing(s, {-200, 0, 24}, {}));
  CHECK(!sb::level_footing(s, {200, 0, 24 + 150 + 13}, {}));
  // Nor is a floor's lip, over which a shuffle takes him.
  CHECK(sb::level_footing(s, {-512, 0, 24}, {}));
  CHECK(!sb::level_footing(s, {-520, 0, 24}, {}));
}

TEST(a_way_that_leaps_over_lava_is_told_from_one_that_walks) {
  sb::NavGraph g;
  g.nodes.resize(3);
  g.links.resize(2);
  g.nodes[0].links = 2;
  g.links[0].to = 1;
  g.links[0].kind = sb::NavKind::jump;
  g.links[0].deadly = true;
  g.links[1].to = 2;
  sb::WayThrough w;
  w.search.reset(3);
  w.search.seed(0);
  w.search.reach(1, 1, 0);
  w.search.reach(2, 1, 0);
  CHECK(sb::way_leaps_harm(w, g, 1));
  CHECK(!sb::way_leaps_harm(w, g, 2) && !sb::way_leaps_harm(w, g, 0));
  CHECK(!sb::way_leaps_harm(w, g, -1));
}
