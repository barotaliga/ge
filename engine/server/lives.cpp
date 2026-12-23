// The lives' book (lives.hpp states the rule).
//
// ge:summary sv_lives defined: the value read, a player found again, a life taken
// ge:keywords sv_lives parse_lives_rule lives_key lives_enter lives_spend lives_round
// ge:skill net
// ge:test tests/server_order_test.cpp
#include "server/lives.hpp"

#include "server/rule_text.hpp"

namespace ge::server {

namespace {

// The count `player` on `side` draws on; null for a handle or a side that is none.
const int* purse(const LivesBook& b, int player, int side) {
  if (b.rule.side) {
    if (side < 0 || side >= static_cast<int>(b.sides.size())) return nullptr;
    return &b.sides[static_cast<size_t>(side)];
  }
  if (player < 0 || player >= static_cast<int>(b.players.size())) return nullptr;
  return &b.players[static_cast<size_t>(player)].left;
}

}  // namespace

bool parse_lives_rule(std::string_view text, LivesRule& out, std::string& error) {
  if (text.empty()) return true;
  const auto words = rule_words(text);
  LivesRule r;
  if (words.empty() || words.size() > 2 || !rule_number(words[0], 9999, r.count) ||
      (words.size() == 2 && words[1] != "side")) {
    error = "sv_lives \"" + std::string(text) +
            "\" is not \"N\" or \"N side\" (0: no limit), for example \"3\" or \"30 side\" "
            "(--explain=sv_lives shows where it was set)";
    return false;
  }
  r.side = words.size() == 2;
  out = r;
  return true;
}

std::string lives_key(std::string_view account, const net::Address& from) {
  if (!account.empty()) return "account " + std::string(account);
  return "host " + net::host_key(from);  // he comes back from another port
}

void lives_round(LivesBook& b, const LivesRule& rule, int sides) {
  b.rule = rule;
  b.sides.assign(sides > 0 ? static_cast<size_t>(sides) : 0, rule.count);
  for (LivesEntry& e : b.players) {
    e.left = rule.count;
    if (!e.here) e.key.clear();  // its place is free for the next to come
  }
}

int lives_enter(LivesBook& b, std::string_view key) {
  int back = -1, free = -1;
  for (int i = 0; i < static_cast<int>(b.players.size()); i++) {
    const LivesEntry& e = b.players[static_cast<size_t>(i)];
    if (e.here) continue;
    if (e.key.empty()) {
      if (free < 0) free = i;
    } else if (e.key == key && (back < 0 || e.left < b.players[static_cast<size_t>(back)].left)) {
      back = i;
    }
  }
  if (back >= 0) {
    b.players[static_cast<size_t>(back)].here = true;
    return back;
  }
  if (free < 0) {
    free = static_cast<int>(b.players.size());
    b.players.emplace_back();
  }
  b.players[static_cast<size_t>(free)] = {std::string(key), b.rule.count, true};
  return free;
}

void lives_leave(LivesBook& b, int player) {
  if (player >= 0 && player < static_cast<int>(b.players.size()))
    b.players[static_cast<size_t>(player)].here = false;
}

int lives_left(const LivesBook& b, int player, int side) {
  if (b.rule.count <= 0) return kLivesEndless;
  const int* p = purse(b, player, side);
  return p != nullptr ? *p : 0;
}

bool lives_spend(LivesBook& b, int player, int side) {
  if (b.rule.count <= 0) return true;
  const int* p = purse(b, player, side);
  if (p == nullptr || *p <= 0) return false;
  if (b.rule.side)
    b.sides[static_cast<size_t>(side)]--;
  else
    b.players[static_cast<size_t>(player)].left--;
  return true;
}

}  // namespace ge::server
