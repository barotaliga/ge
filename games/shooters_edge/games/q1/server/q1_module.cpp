// Quake's row of the game module table (server/game_module.hpp): its rules are a program's, run on
// the program server, which plays every map no other row takes (`takes_map` false). Its rules are
// made from the program the server was handed (`ModuleRules::program`: the packs' `progs.dat`, a
// mod's, or our own rules as a native program), and every program's rules, the QC program's and a
// compiled module's, are its own (`runs`).
//
// ge:summary Quake's row of the game module table: a program's rules on the program server
// ge:keywords game-module q1 module-row make_rules program-rules qc-server q1_game_module
// ge:skill shooter quakec
// ge:test tests/shooters_edge_game_module_test.cpp
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "quakec/vm.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/games/q1/server/qvm_server.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::server {

namespace {

bool takes_map(const MapSpec& /*map*/) { return false; }  // the fallback: no row takes it

RulesRunner make_rules(const ModuleRules& opt) {
  if (opt.program == nullptr) return {};
  QcServerOptions so;
  so.seed = opt.seed;
  if (opt.max_clients > 0) so.loop.maxclients = opt.max_clients;
  if (opt.max_entities > 0) so.loop.max_edicts = opt.max_entities;
  so.loop.move.speedjump = opt.speedjump;
  std::string error;
  std::unique_ptr<QcServer> qc = make_qc_server(*opt.program, so, error);
  if (!qc) return {};
  return qc_runner(std::move(qc));
}

bool runs(const RulesRunner& rules) { return qc_of(rules) != nullptr || qvm_of(rules) != nullptr; }

// A QC program reads the team off its own field too (the single-player form's is the pants colour
// plus one, which the lobby's bottom colour sets).
void lobby_team(const RulesRunner& rules, int slot, int team) {
  QcServer* q = qc_of(rules);
  if (q == nullptr || q->progs == nullptr || ge::quakec::vm_layout(q->q.vm).single_player) return;
  if (const ge::quakec::Def* d = ge::quakec::find_field(*q->progs, "team"); d != nullptr)
    *ge::quakec::entity_field(q->q.vm, slot + 1, d->offset) =
        ge::quakec::as_word(static_cast<float>(team));
}

bool place_player(const RulesRunner& rules, int slot, const PlayerPlace& at) {
  if (rules.common == nullptr || !runs(rules)) return false;
  sh::Server& sv = rules.common->sv;
  const int e = slot + 1;
  if (static_cast<size_t>(e) >= sv.edicts.size()) return false;
  sh::Edict& ed = sv.edicts[static_cast<size_t>(e)];
  if (ed.free || ed.health <= 0) return false;
  // A demo rounds a place to an eighth, maybe a hair into a wall: freed from there he is nudged out
  // of it, not sent back to where he stood last.
  ed.origin = ed.oldorigin = at.origin;
  ed.velocity = at.velocity;
  ed.angles = ed.v_angle = at.view;  // the view itself is the client's to name
  sh::link_edict(sv, e, false);
  return true;
}

// The settings every Quake program reads, for the manual of Quake's and QuakeWorld's passes.
bool manual(std::string_view game, const std::string& layer,
            std::vector<ge::console::ManualEntry>& out) {
  if (game != "q1" && game != "qw") return false;
  auto rules = std::make_unique<RulesCommon>();
  add_mod_settings(*rules, ge::shooter::ServerSettings{});
  const std::vector<ge::console::ManualEntry> made =
      ge::console::describe_settings(rules->cvars, layer);
  out.insert(out.end(), made.begin(), made.end());
  return true;
}

}  // namespace

extern const GameModule q1_game_module;
const GameModule q1_game_module{.id = "q1",
                                .name = "Quake",
                                .takes_map = &takes_map,
                                .make_rules = &make_rules,
                                .runs = &runs,
                                .lobby_team = &lobby_team,
                                .manual = &manual,
                                .place_player = &place_player};

}  // namespace shooters_edge::server
