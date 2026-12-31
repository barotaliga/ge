// Quake II's server as the window's own (client/listen/listen.hpp's ListenHost): the window's
// player on slot 0, a seat with no connection whose moves the window hands in each frame; the
// rules' frame shown to the window before the endpoint sends it; a map the rules ask for read by
// the window and handed back; the window's words for the bots, its user info and its commands.
// Others join on Quake II's own protocol as they would a dedicated server.
//
// ge:summary Quake II's server as the window's own: the player's seat, moves, map changes, words
// ge:keywords q2 listen-server listen-host host-bind local-seat window-player host-change q2_game
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include <memory>
#include <string>
#include <vector>

#include "core/num.hpp"
#include "shooters_edge/client/listen/lobby_room.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q2/net/q2_game_internal.hpp"

namespace shooters_edge::net {

namespace detail::q2_game {

namespace sb = ge::shooterbots;

namespace {

Game& of(void* g) { return *static_cast<Game*>(g); }

void tell(const Game& g, const std::string& text) {
  const cl::ListenHost* h = g.host;
  if (h != nullptr && h->print != nullptr) h->print(h->ctx, 2, text);
}

bool deathmatch(const Game& g) {
  const ge::console::Cvar* dm = g.rules->cvars.find("deathmatch");
  return dm != nullptr && dm->on();
}

// `addbot [words]` and `removebot`: in deathmatch the server's bot seats. Outside it the words are
// not the game's: a companion is a sebot client (the window starts it, bot_children.hpp).
bool host_words(void* g, const std::string& line) {
  Game& game = of(g);
  const size_t sp = line.find(' ');
  const std::string word = line.substr(0, sp);
  if (word != "addbot" && word != "removebot") {  // the lobby's, as a joined client says them
    const Q2NetServer* net = game.net.get();
    return game.match.on && net != nullptr && net->line_hook != nullptr &&
           net->line_hook(net->hook_ctx, 0, line);
  }
  const std::string rest = sp == std::string::npos ? std::string() : line.substr(sp + 1);
  if (!deathmatch(game)) return false;
  if (word == "removebot") {
    const int slot = bots::bot_seats_last(game.bots);
    if (slot < 0) {
      tell(game, "There is no bot to send away.\n");
      return true;
    }
    bots::bot_seats_forget(game.bots, slot);
    game.rules.drop(slot);
    return true;
  }
  bots::BotCall call;
  std::string error;
  if (!bots::bot_seats_call(game.rules, rest, call, error) ||
      bots::bot_seats_add(game.bots, game.rules, game.map->spec, call, 1u, error) < 0)
    tell(game, "addbot: " + error + "\n");
  return true;
}

void host_move(void* g, const sh::Packet& p) {
  sh::Packet own = p;
  own.client = 0;
  Q2NetServer* net = of(g).net.get();
  if (net != nullptr && net->move_hook != nullptr)  // the lobby's holds, as on a client's moves
    for (sh::MoveCmd& c : own.cmds) net->move_hook(net->move_ctx, 0, c);
  of(g).host_moves.push_back(own);
}

// The window read `map` (a change the rules asked for, or its own `map`): the rules started on it
// as a change of level, every player carried.
bool host_change(void* g, std::shared_ptr<cl::LoadedMap> map, std::string& error) {
  Game& game = of(g);
  if (!map || map->spec.brushes == nullptr) {
    error = "that map is not of Quake II's family";
    return false;
  }
  sv::RulesCommon& s = *game.rules;
  // A map the rules did not ask for is the window's own `map`: a new game, as on a server.
  if (s.pending_map != map->name) s.pending_change = sv::MapChange::new_game;
  s.pending_map = map->name;
  const cl::LoadedMap* wanted = map.get();
  game.supplied = std::move(map);
  change_level(game);
  game.supplied.reset();
  if (game.map.get() != wanted) {
    error = "the level stays on " + game.map->name;
    return false;
  }
  return true;
}

void host_info(void* g, const std::string& key, const std::string& value) {
  of(g).rules.user_info(0, key, value);
}

void host_command(void* g, const std::string& line) { of(g).rules.client_command(0, line); }

}  // namespace

void host_bind(Game& g) {
  if (g.host == nullptr) return;
  cl::ListenHost& h = *g.host;
  h.game = &g;
  h.rules = &g.rules;
  h.room = nullptr;  // the bots are seated as the server's bot seats hold them
  h.seats = g.match.on ? &g.match.lobby : nullptr;
  h.map = g.map;
  h.changes = g.changes;
  h.words = host_words;
  h.move = host_move;
  h.change = host_change;
  h.set_info = host_info;
  h.command = host_command;
}

void sync_host(Game& g) {
  if (g.host == nullptr || g.host_seated) return;
  g.rules.connect(0, g.host->player, false, false);
  g.host_seated = true;
}

void host_tap(void* ctx, const sv::RulesCommon& rules) {
  const auto* h = static_cast<const cl::ListenHost*>(ctx);
  if (h != nullptr && h->tap != nullptr) h->tap(h->ctx, rules);
}

void host_print(void* ctx, int level, const std::string& text) {
  const auto* h = static_cast<const cl::ListenHost*>(ctx);
  if (h != nullptr && h->print != nullptr) h->print(h->ctx, level, text);
}

void take_host_moves(Game& g, std::vector<sh::Packet>& out) {
  out.insert(out.end(), g.host_moves.begin(), g.host_moves.end());
  g.host_moves.clear();
}

}  // namespace detail::q2_game

}  // namespace shooters_edge::net
