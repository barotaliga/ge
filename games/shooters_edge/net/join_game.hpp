// WHICH GAME A SERVER PLAYS, asked while it is joined. `connect` and `observe` speak the
// loaded game's protocol; a server of another game never answers that. So the moment one starts,
// the server is also asked every built game's status question (`ServerAsks::query`, one packet a
// question however many games share it), and the game whose reader takes the answer is the one it
// plays. The window then opens that game and says the line again (client/window/main_join.cpp).
//
// - A join of the loaded game's own server waits for nothing: the question runs beside it, and an
//   answer of the loaded game ends it.
// - An address with no port is asked at each game's own port; an answer of another game then waits
//   `kOwnWaitS` for the loaded game's, which goes first where a computer runs both.
// - Games that share an answer's form tell each other apart by `ServerAsks::plays`; our own servers
//   name their game in the `*game` key, which decides alone.
// - A server whose protocol has no status question is known by its port
// (`ServerAsks::silent_port`).
// - Asked three times and then given up: a server that does not say is joined as before.
//
// ge:summary Which game a server plays, asked beside a join, so the window can open that game
// ge:keywords join-game game-switch active-game status-query server-game connect observe
// ge:keywords silent_port plays join_game_ask join_game_step
// ge:skill net shooter
// ge:test tests/shooters_edge_join_game_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "net/address.hpp"
#include "net/transport.hpp"

namespace shooters_edge::net {

struct NetModule;

struct JoinGame {
  static constexpr int kTries = 3;
  static constexpr double kAgainS = 1.0;    // an unanswered question asked again after this
  static constexpr double kOwnWaitS = 0.4;  // the loaded game's answer waited for after another's

  struct Ask {
    ge::net::Address to;
    std::vector<uint8_t> packet;
    std::vector<const NetModule*> games;  // whose question it is
  };
  ge::net::Transport own;              // its socket while a question is out
  ge::net::Transport* link = nullptr;  // in its place (a test's simulated network)
  std::vector<Ask> asks;               // empty: nothing is asked
  bool port_named = false;
  int tries = 0;
  double next_s = 0;                 // when to ask again, or give up
  const NetModule* other = nullptr;  // answered by another game, the loaded one's waited for
};

// Starts asking the server at `to` (`port_named`: its address said the port), of the games in
// `games`, a question begun before given up. `now_s` is any steady clock, `join_game_step`'s too.
void join_game_ask(JoinGame& j, std::span<const NetModule* const> games, const ge::net::Address& to,
                   bool port_named, double now_s);

// One frame: the game the server plays when it is another than `loaded`, once; else null.
const NetModule* join_game_step(JoinGame& j, const NetModule* loaded, double now_s);

// The question given up (the player left, or joined elsewhere).
void join_game_stop(JoinGame& j);

}  // namespace shooters_edge::net
