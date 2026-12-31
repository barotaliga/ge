// Quake III Arena's row of the game module table (server/game_module.hpp): its rules run the
// maps of its own family (46), ahead of any other game's rules that could run them, made with
// the server's numbers; a mod folder's own compiled rules, when the server hands them over, play
// in place of ours (q3_mod_host.hpp).
//
// ge:summary Quake III Arena's row of the game module table: its rules for a map of family 46
// ge:keywords game-module q3 module-row make_rules takes_map own_map family-46 q3_game_module
// ge:keywords mod-module qagame-from-mod-folder team-arena-on-our-rules
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include <memory>
#include <string>
#include <utility>

#include "bsp/map.hpp"
#include "shooters_edge/games/q3/net/q3_packs.hpp"
#include "shooters_edge/games/q3/server/q3_mod_host.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::server {

namespace {

bool own_map(const MapSpec& map) {
  return map.brushes != nullptr && map.brushes->family == ge::bsp::Family::v46;
}

RulesRunner make_rules(const ModuleRules& opt) {
  Q3ServerOptions so;
  so.seed = opt.seed;
  so.clients_take_view = opt.clients_take_view;
  so.read = opt.read;
  so.folder = opt.folder;
  std::unique_ptr<Q3Server> s = make_q3_server(so);
  if (opt.max_clients > 0) {  // the seats are the server's, from this first map on
    s->cvars.set("sv_maxclients", std::to_string(opt.max_clients), ge::console::Source::local);
    s->cvars.apply_latched();
    s->sv.set.maxclients = s->game.set.max_clients;
  }
  if (!opt.module.empty()) {  // a mod's own rules play in place of ours
    Q3ModHost host;
    host.cvars = &s->cvars;
    host.read = opt.read;
    host.folder = opt.folder;
    Q3Server* held = s.get();  // its bots sit in the server's slots
    host.seat_bot = [held] { return q3_take_bot_slot(*held); };
    host.free_bot = [held](int32_t slot) { q3_give_back_bot_slot(*held, slot); };
    std::string error;
    if (!q3_mod_take(s->game, opt.module, std::move(host), error))
      s->console.push_back("The mod's own rules could not be loaded (" + error +
                           "), so the game's own rules play.");
  }
  // Team Arena's folder: our rules play its game (its items, weapons, held items and game types)
  // unless the pack's own module plays (`sv_packrules 1`).
  s->game.set.team_arena = !s->game.module && shooters_edge::net::q3_team_arena_folder(opt.folder);
  return q3_runner(std::move(s));
}

bool runs(const RulesRunner& rules) { return q3_of(rules) != nullptr; }

bool match_phase(const RulesRunner& rules, ge::server::LobbyPhase& out) {
  const Q3Server* s = q3_of(rules);
  if (s == nullptr) return false;
  out = q3_match_phase(s->game);  // its own warm-up, countdown and scores
  return true;
}

}  // namespace

extern const GameModule q3_game_module;
const GameModule q3_game_module{.id = "q3",
                                .name = "Quake III Arena",
                                .takes_map = &own_map,
                                .make_rules = &make_rules,
                                .runs = &runs,
                                .own_map = &own_map,
                                .match_phase = &match_phase,
                                .mod_rules = "vm/qagame.qvm"};

}  // namespace shooters_edge::server
