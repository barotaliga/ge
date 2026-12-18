// The baseline mod (the arena's rules in C++) as a progs, and the arena's entity text for it.
//
// ge:summary The baseline deathmatch mod built from the arena's rules in C++, and its entity text
// ge:keywords baseline-mod baseline_mod entity-text native-arena
// ge:skill progs shooter
// ge:test tests/shooters_edge_baseline_mod_test.cpp
#include "shooters_edge/server/baseline_mod.hpp"

#include "shooters_edge/profiles/built_games.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/q1/rules/arena.hpp"
#include "shooters_edge/q1/rules/campaign.hpp"
#include "shooters_edge/server/rules_package.hpp"
#endif

namespace shooters_edge::server {

// Our own rules (rules/) are Quake's deathmatch and campaign, built only in a build with Quake
// (SE_BUILT_Q1); without it each program answers that this build has none.
#if SE_BUILT_Q1

bool baseline_mod(ge::progs::Progs& out, std::string& error) {
  if (rules_progs(arena_rules(), out, error)) return true;
  error = "the baseline mod: " + error + "; the game is built wrong (games/shooters_edge/q1/rules)";
  return false;
}

bool campaign_mod(ge::progs::Progs& out, std::string& error) {
  if (rules_progs(campaign_rules(), out, error)) return true;
  error = "the campaign: " + error + "; the game is built wrong (games/shooters_edge/q1/rules)";
  return false;
}

bool own_mod(const std::string& name, ge::progs::Progs& out, std::string& error) {
  if (name == "arena") return baseline_mod(out, error);
  if (name == "campaign") return campaign_mod(out, error);
  error = "no program of ours is named \"" + name + "\"; the programs are arena and campaign";
  return false;
}
#else
bool baseline_mod(ge::progs::Progs&, std::string& error) {
  error = "the baseline mod: this build has no Quake, whose rules it is (SE_GAMES)";
  return false;
}

bool campaign_mod(ge::progs::Progs&, std::string& error) {
  error = "the campaign: this build has no Quake, whose rules it is (SE_GAMES)";
  return false;
}

bool own_mod(const std::string& name, ge::progs::Progs&, std::string& error) {
  error = "no program of ours is named \"" + name + "\": this build has no Quake (SE_GAMES)";
  return false;
}
#endif

// The arena (games/shooters_edge/sim/arena.hpp): the west room x -512..128, the east room
// 144..512, the doorway at x 128..144, y -64..64; the plat at x 192..320, y -384..-256 rising 96
// beside the ledge. Items stand clear of the spawn points' 84-unit check and of each other.
const char* const kBaselineArenaEntities = R"({
"classname" "worldspawn"
"message" "the test arena, baseline deathmatch"
}
{
"classname" "info_player_start"
"origin" "-416 0 24"
"angle" "0"
}
{
"classname" "info_player_deathmatch"
"origin" "256 -320 32"
"angle" "90"
"_comment" "on the plat: the first player in rides it up"
}
{
"classname" "info_player_deathmatch"
"origin" "-416 -256 24"
"angle" "45"
}
{
"classname" "info_player_deathmatch"
"origin" "-416 256 24"
"angle" "315"
}
{
"classname" "info_player_deathmatch"
"origin" "416 256 24"
"angle" "225"
}
{
"classname" "info_player_deathmatch"
"origin" "416 -96 24"
"angle" "180"
}
{
"classname" "info_player_deathmatch"
"origin" "0 384 24"
"angle" "270"
}
{
"classname" "info_player_deathmatch"
"origin" "0 -384 24"
"angle" "90"
}
{
"classname" "func_door"
"model" "*1"
"angle" "-1"
"speed" "100"
"wait" "3"
"lip" "8"
"sounds" "1"
}
{
"classname" "func_plat"
"model" "*2"
"origin" "0 0 96"
"height" "96"
"speed" "64"
"sounds" "1"
}
{
"classname" "weapon_rocketlauncher"
"origin" "-160 0 0"
}
{
"classname" "weapon_supershotgun"
"origin" "-256 448 0"
}
{
"classname" "weapon_nailgun"
"origin" "-256 -448 0"
}
{
"classname" "weapon_supernailgun"
"origin" "416 448 0"
}
{
"classname" "weapon_grenadelauncher"
"origin" "256 -448 104"
}
{
"classname" "weapon_lightning"
"origin" "448 -192 0"
}
{
"classname" "item_shells"
"origin" "-480 128 0"
}
{
"classname" "item_spikes"
"origin" "224 128 0"
}
{
"classname" "item_rockets"
"origin" "-480 -128 0"
"spawnflags" "1"
}
{
"classname" "item_cells"
"origin" "256 0 0"
}
{
"classname" "item_armor1"
"origin" "-160 384 0"
}
{
"classname" "item_armor2"
"origin" "288 384 0"
}
{
"classname" "item_armorInv"
"origin" "448 -448 104"
}
{
"classname" "item_health"
"origin" "-272 -8 0"
}
{
"classname" "item_health"
"origin" "-160 -256 0"
"spawnflags" "1"
}
{
"classname" "item_health"
"origin" "448 64 0"
"spawnflags" "2"
}
{
"classname" "light"
"origin" "0 0 200"
"light" "300"
}
)";

}  // namespace shooters_edge::server
