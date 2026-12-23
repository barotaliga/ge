// LIVES THAT LEAVING DOES NOT GIVE BACK (`sv_lives`), the same count for every game with rounds
// (docs/servers.md § Keeping order): so many bodies for each player, or for each side together,
// counted for one round. The game takes one each time it gives a player a body (`lives_spend`) and
// lets him watch when none is left.
//
// - WHO HE IS (`lives_key`): his account when he is logged in, else the host he plays from. A
//   player who leaves keeps his count in the book, and when he comes back in the same round he
//   goes on with it.
// - TWO PLAYERS BEHIND ONE ADDRESS: a count whose player is still here is his alone, so his
//   brother gets one of his own. Of several counts left behind at one address the next to come
//   takes the emptiest, so leaving and returning never gains a life.
// - A SIDE'S LIVES are one number its players draw on together; who leaves changes nothing.
//
// The book is the round's: `lives_round` starts it anew. No clock and no randomness.
//
// ge:summary sv_lives: bodies a round for each player or side, kept when a player leaves
// ge:keywords sv_lives lives respawn-limit limited-lives round rejoin lives_key lives_enter
// ge:keywords lives_leave lives_spend lives_left lives_round side-lives
// ge:skill net
// ge:test tests/server_order_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "net/address.hpp"
#include "server/rule_text.hpp"
#include "server/server.hpp"

namespace ge::server {

inline constexpr GameRule kLivesRules[] = {
    {"sv_lives", "How many times a player may come back in one round.", nullptr,
     "0: as often as he likes (the default); N: N bodies for each player a round; \"N side\": N "
     "for each side together"},
};

struct LivesRule {
  int count = 0;      // 0: no limit
  bool side = false;  // for each side together, not each player
};

constexpr int kLivesEndless = -1;

struct LivesEntry {
  std::string key;
  int left = 0;
  bool here = false;  // its player is on the server
};

struct LivesBook {
  LivesRule rule;
  std::vector<LivesEntry> players;
  std::vector<int> sides;  // what each side has left
};

// The rule from `text` (empty: what `out` holds), or from `c`'s. False with `error`.
bool parse_lives_rule(std::string_view text, LivesRule& out, std::string& error);
inline bool lives_settings(const ServerConfig& c, LivesRule& out, std::string& error) {
  return parse_lives_rule(rule_text(c, "sv_lives"), out, error);
}

// Who a player is for the count: `account` when it is not empty, else `from`'s host.
std::string lives_key(std::string_view account, const net::Address& from);

// A new round for `sides` sides: every count full, whoever is not here forgotten. The handles of
// those who are here stay good.
void lives_round(LivesBook& b, const LivesRule& rule, int sides);
// A player known as `key` is on the server; the handle his seat keeps.
int lives_enter(LivesBook& b, std::string_view key);
void lives_leave(LivesBook& b, int player);
// The lives `player` on `side` may still use; kLivesEndless with no limit.
int lives_left(const LivesBook& b, int player, int side);
// One taken for a body; false when there was none to take.
bool lives_spend(LivesBook& b, int player, int side);

}  // namespace ge::server
