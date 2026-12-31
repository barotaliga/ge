// QUAKE'S OWN PROGRAMS: the deathmatch (the arena) and the campaign, Quake's rules in C++
// (q1/server), laid out as native programs (games/q1/server/rules_package.hpp) so they run on the
// mod server exactly where a compiled progs would. The shared server declares them
// (server/baseline_mod.hpp) and a build without Quake answers that it has none.
//
// ge:summary Quake's deathmatch and campaign rules built as native programs for the mod server
// ge:keywords baseline-mod baseline_mod campaign_mod own_mod native-arena native-campaign
// ge:skill quakec shooter
// ge:test tests/shooters_edge_baseline_mod_test.cpp
#include <string>

#include "shooters_edge/games/q1/server/rules_arena.hpp"
#include "shooters_edge/games/q1/server/rules_campaign.hpp"
#include "shooters_edge/games/q1/server/rules_package.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::server {

bool baseline_mod(ge::quakec::Progs& out, std::string& error) {
  if (rules_progs(arena_rules(), out, error)) return true;
  error = "the baseline mod: " + error +
          "; the game is built wrong (games/shooters_edge/games/q1/server)";
  return false;
}

bool campaign_mod(ge::quakec::Progs& out, std::string& error) {
  // Return to Castle Wolfenstein's enemies beside its own (classic remix's `cr_monsters rtcw`).
  if (rules_progs(campaign_rules(lent_monsters("rtcw")), out, error)) return true;
  error =
      "the campaign: " + error + "; the game is built wrong (games/shooters_edge/games/q1/server)";
  return false;
}

bool own_mod(const std::string& name, ge::quakec::Progs& out, std::string& error) {
  if (name == "arena") return baseline_mod(out, error);
  if (name == "campaign") return campaign_mod(out, error);
  error = "no program of ours is named \"" + name + "\"; the programs are arena and campaign";
  return false;
}

}  // namespace shooters_edge::server
