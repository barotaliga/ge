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
// ge:skill shooterbots testing
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/buttons.hpp"
#include "bot/brain/entities.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/way_gates.hpp"
#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter/server.hpp"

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
  sb::way_wake_gates(w, s);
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
  sb::way_wake_gates(w, s);
  CHECK(w.steps[0].gate.empty());
  CHECK(w.steps[0].left_until < 0);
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
)");
  CHECK(sb::hurt_gate(blocks, blocks[1]));
  CHECK(!sb::hurt_gate(blocks, blocks[3]));  // nothing removes it: the nav's harm
  CHECK(!sb::hurt_gate(blocks, blocks[4]));  // starts off
  CHECK(!sb::hurt_gate(blocks, blocks[6]));  // does not kill
  CHECK(!sb::hurt_gate(blocks, blocks[2]));  // not a field
}
