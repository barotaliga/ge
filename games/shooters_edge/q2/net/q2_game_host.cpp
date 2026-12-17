// Quake II's server as the window's own (client/listen.hpp's ListenHost): the window's player on
// slot 0, a seat with no connection whose moves the window hands in each frame; the rules' frame
// shown to the window before the endpoint sends it; a map the rules ask for read by the window and
// handed back; the window's words for the bots, its user info and its commands. Others join on
// Quake II's own protocol as they would a dedicated server.
//
// ge:summary Quake II's server as the window's own: the player's seat, moves, map changes, words
// ge:keywords q2 listen-server listen-host host-bind local-seat window-player host-change q2_game
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include <memory>
#include <string>
#include <vector>

#include "core/num.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/lobby_room.hpp"
#include "shooters_edge/q2/net/q2_game_internal.hpp"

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

// Companions outside deathmatch: `addbot [skill] [escort|helper]` seats one beside the window's
// player, its leader; `removebot` sends the last away. A single-player game turns cooperative for
// the first and back for the last one leaving.
void mate_words(Game& g, bool add, const std::string& named) {
  const cl::ClientModule* cm = cl::client_module(g.rules.calls->form);
  if (cm == nullptr || cm->companions == nullptr) {
    tell(g, "This game has no companions.\n");
    return;
  }
  if (!g.mates) g.mates = cm->companions(static_cast<uint32_t>(g.cfg.seed));
  cl::Companions& p = *g.mates;
  if (!add) {
    const int last = p.last();
    if (last < 0) {
      tell(g, "There is no companion to send away.\n");
      return;
    }
    g.rules.drop(last);
    p.forget(last);
    if (p.turned_coop && p.size() == 0) {
      g.rules.console("coop 0");
      p.turned_coop = false;
      tell(g, "You play alone again.\n");
    }
    return;
  }
  sb::AimSkill skill = sb::AimSkill::average;
  bool helper = false;
  std::string bad;
  if (!cl::companion_words(named, skill, helper, bad)) {
    tell(g, "addbot: unknown word \"" + bad +
                "\" (use novice, average or expert, and escort or helper)\n");
    return;
  }
  const ge::console::Cvar* coop = g.rules->cvars.find("coop");
  const bool turned = coop == nullptr || !coop->on();
  if (turned) g.rules.console("coop 1");
  uint32_t held = 1u;  // the window's player
  if (g.net)
    for (int i = 0; i < sh::kMaxClients; i++)
      if (g.net->clients[i].stage != Q2Slot::free) held |= 1u << i;
  std::string error;
  const int at = p.add(g.rules, g.map->spec, skill, held, error, helper);
  if (at < 0) {
    if (turned) g.rules.console("coop 0");
    tell(g, "addbot: " + error + "\n");
    return;
  }
  if (turned) {
    p.turned_coop = true;
    tell(g, "The game is cooperative while you have company.\n");
  }
  tell(g, p.name(at) + " (" + sb::aim_skill_name(skill) + (helper ? ", helper" : "") +
              ") joins the game\n");
}

// `addbot [words]` and `removebot`: in deathmatch the server's bot seats, else companions.
bool host_words(void* g, const std::string& line) {
  Game& game = of(g);
  const size_t sp = line.find(' ');
  const std::string word = line.substr(0, sp);
  if (word != "addbot" && word != "removebot") return false;
  const std::string rest = sp == std::string::npos ? std::string() : line.substr(sp + 1);
  if (!deathmatch(game)) {
    mate_words(game, word == "addbot", rest);
    return true;
  }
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
  h.room = nullptr;  // no lobby yet: the bots are seated as the server's bot seats hold them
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

void take_host_moves(Game& g, std::vector<sh::Packet>& out) {
  out.insert(out.end(), g.host_moves.begin(), g.host_moves.end());
  g.host_moves.clear();
  if (!g.mates || g.mates->size() == 0) return;
  const int msec = static_cast<int>(ge::core::num::round(g.rules->sv.set.mintic * 1000));
  g.mates->packets(g.rules, msec, out);
}

void mates_follow(Game& g, bool same_rules) {
  if (!g.mates || g.mates->size() == 0) return;
  cl::Companions& p = *g.mates;
  std::vector<int> gone;
  std::string error;
  if (same_rules) p.enter(g.rules, g.map->spec, true, gone, error);
  for (int i = p.last(); !same_rules && i > 0; i = p.last()) {
    gone.push_back(i);
    p.forget(i);
  }
  for (const int i : gone)
    if ((*g.rules).clients[i].active) g.rules.drop(i);
  if (p.size() == 0) p.turned_coop = false;
  if (same_rules && !gone.empty()) tell(g, error + " Your companions leave.\n");
}

}  // namespace detail::q2_game

}  // namespace shooters_edge::net
