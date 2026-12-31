// Quake II's row of the game module table (server/game_module.hpp): its rules run a map that
// carries brushes (the families 38 and 46; a program's rules trace clip hulls), made with the
// server's numbers and the mission pack its folder names (`gc::q2_pack_of_folder`).
//
// ge:summary Quake II's row of the game module table: its rules for a map that carries brushes
// ge:keywords game-module q2 module-row make_rules takes_map brush-map q2_pack_of_folder
// ge:skill shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "shooters_edge/games/q2/defs/q2_pack.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_native.hpp"
#include "shooters_edge/games/q2/server/q2_save.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_wire.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;

namespace {

bool takes_map(const MapSpec& map) { return map.brushes != nullptr; }

RulesRunner make_rules(const ModuleRules& opt) {
  Q2ServerOptions so;
  so.seed = opt.seed;
  so.clients_take_view = opt.clients_take_view;
  so.speedjump = opt.speedjump;
  so.pack = gc::q2_pack_of_folder(opt.folder);
  std::unique_ptr<Q2Server> s = make_q2_server(so);
  if (opt.max_clients > 0) s->sv.set.maxclients = opt.max_clients;
  return q2_runner(std::move(s));
}

// Its own save's map, or a mod's game library's save's.
std::string save_map(std::span<const uint8_t> bytes, std::string_view name, std::string& error) {
  std::string map = q2_save_map(bytes, name, error);
  if (!map.empty()) return map;
  std::string why;
  map = native_q2_save_map(bytes, name, why);
  if (!map.empty()) error.clear();
  return map;
}

std::string pack_start_map(const std::string& folder) {
  return std::string(gc::q2_pack_start_map(gc::q2_pack_of_folder(folder)));
}

RulesRunner library_rules(const LibraryRules& opt, std::string& error) {
  NativeQ2Options no;
  no.library = opt.library;
  no.max_clients = opt.max_clients;
  no.game = opt.game;
  no.settings = opt.settings;
  std::unique_ptr<NativeQ2> ns = load_native_q2(no, error);
  if (!ns) return {};
  if (!opt.map_file.empty()) ns->map_checksum = q2_map_checksum(opt.map_file);
  return native_q2_runner(std::move(ns));
}

bool runs(const RulesRunner& rules) {
  return q2_of(rules) != nullptr || native_q2_of(rules) != nullptr;
}

bool ask_load(const RulesRunner& rules, std::span<const uint8_t> bytes, const std::string& name,
              std::string& error) {
  if (NativeQ2* nq = native_q2_of(rules); nq != nullptr)  // a mod's game library's game
    return !native_q2_load_ask(*nq, bytes, name, error).empty();
  Q2Server* sq = q2_of(rules);
  return sq != nullptr && !q2_load_ask(*sq, bytes, name, error).empty();
}

// Outside deathmatch its own rules keep the campaign (q2_campaign.hpp); a game library's do not.
bool keeps_campaign(const RulesRunner& rules) {
  const Q2Server* sq = q2_of(rules);
  return sq != nullptr && !sq->cvars.find("deathmatch")->on();
}

// Not a mod's game library's player: his body is the library's own.
bool place_player(const RulesRunner& rules, int slot, const PlayerPlace& at) {
  Q2Server* s = q2_of(rules);
  return s != nullptr && map_stand_player(*s, slot, at.origin, at.view, at.velocity);
}

}  // namespace

extern const GameModule q2_game_module;
const GameModule q2_game_module{.id = "q2",
                                .name = "Quake II",
                                .takes_map = &takes_map,
                                .make_rules = &make_rules,
                                .save_map = &save_map,
                                .pack_start_map = &pack_start_map,
                                .find_library = &find_native_library,
                                .library_rules = &library_rules,
                                .runs = &runs,
                                .ask_load = &ask_load,
                                .keeps_campaign = &keeps_campaign,
                                .place_player = &place_player};

}  // namespace shooters_edge::server
