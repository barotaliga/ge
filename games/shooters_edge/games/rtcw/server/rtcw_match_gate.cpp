// Who is let into a multiplayer match (rtcw_match_gate.hpp).
//
// ge:summary Return to Castle Wolfenstein's address list, password, spent lives and idle players
// ge:keywords rtcw match ban-list mask refusal password guid lives idle warning
// ge:skill shooter net
// ge:test tests/rtcw_match_gate_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_gate.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <optional>
#include <utility>

#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "net/address.hpp"
#include "server/bans.hpp"
#include "server/idle.hpp"
#include "server/lives.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

// The number `text` starts with, taken off it; none when it starts with something else.
std::optional<int> take_number(std::string_view& text) {
  int n = 0;
  const auto [end, fault] = std::from_chars(text.data(), text.data() + text.size(), n);
  if (fault != std::errc{} || n < 0 || n > 255) return std::nullopt;
  text.remove_prefix(size_t(end - text.data()));
  return n;
}

// An entry as the list holds it, all four parts written out; none when a part of it is neither a
// number nor `*`, which `bad` is left at.
std::optional<std::string> entry_of(std::string_view text, std::string_view& bad) {
  std::string entry;
  for (int part = 0; part < 4; ++part) {
    if (part > 0) entry += '.';
    bad = text;
    if (part > 0 && text.empty()) {
      entry += '*';
      continue;
    }
    if (text.starts_with('*')) {
      text.remove_prefix(1);
      entry += '*';
    } else if (const std::optional<int> n = take_number(text)) {
      entry += std::to_string(*n);
    } else {
      return std::nullopt;
    }
    if (text.empty()) continue;
    text.remove_prefix(1);
    // A part begun and not written is no number.
    if (text.empty() && part < 3) {
      bad = text;
      return std::nullopt;
    }
  }
  return entry;
}

std::vector<std::string> list_of(std::string_view text) {
  std::vector<std::string> all;
  std::string_view bad;
  for (const std::string_view word : g3::split_words(text))
    if (std::optional<std::string> entry = entry_of(word, bad)) all.push_back(std::move(*entry));
  return all;
}

// Whether the operator's list keeps `address` out: the server's ban list, read from the one text.
bool shut_out(const RtcwRulesSettings& set, std::string_view address) {
  ge::server::BanList list;
  for (const std::string& entry : list_of(set.bans)) {
    ge::server::BanEntry ban;
    if (ge::server::parse_ban_pattern(entry, ban)) list.entries.push_back(std::move(ban));
  }
  ge::net::Address from;
  if (!ge::net::parse_address(address, from)) return !set.bans_shut_out;
  return ge::server::ban_refuses(list, set.bans_shut_out ? 1 : 0, from, 0);
}

// The list as it now is: kept, and set by its name for whoever keeps the server's settings.
void keep_list(RtcwGameRules& r, const std::vector<std::string>& all) {
  std::string text;
  for (const std::string& entry : all) text.append(text.empty() ? "" : " ").append(entry);
  r.set.bans = text;
  r.console.push_back("g_banIPs \"" + text + "\"");
}

void say(RtcwGameRules& r, std::string_view line) { r.printed.append(line).append("\n"); }

void change_list(RtcwGameRules& r, const std::vector<std::string_view>& words, bool add) {
  if (words.size() < 2)
    return say(r, add ? "Usage:  addip <ip-mask>" : "Usage:  removeip <ip-mask>");
  std::string_view bad;
  const std::optional<std::string> asked = entry_of(words[1], bad);
  if (!asked) return say(r, "Bad filter address: " + std::string(bad));
  std::vector<std::string> all = list_of(r.set.bans);
  if (add) {
    constexpr size_t kMost = 1024;
    if (all.size() >= kMost) return say(r, "IP filter list is full");
    if (std::ranges::find(all, *asked) == all.end()) all.push_back(*asked);
    return keep_list(r, all);
  }
  const auto at = std::ranges::find(all, *asked);
  if (at == all.end()) return say(r, "Didn't find " + std::string(words[1]) + ".");
  all.erase(at);
  say(r, "Removed.");
  keep_list(r, all);
}

// Every thing in the level but the first player's: its number, its kind and its class.
void list_things(RtcwGameRules& r) {
  for (size_t n = 1; n < r.game.ents.size(); ++n) {
    const RtcwEnt& e = r.game.ents[n];
    if (!e.r.linked && !e.s.type) continue;
    std::array<char, 32> row{};
    std::snprintf(row.data(), row.size(), "%3d: kind %-3d ", int(n), int(e.s.type));
    const RtcwSpEntity& from = r.game.sp[n];
    const bool body = n < r.seats.size() && r.seats[n].state != RtcwSeatState::kEmpty;
    say(r, std::string(row.data()).append(body ? "player" : from.class_name));
  }
}

// Whether the player known as `id` has had this round's lives. They are the round's one visit in
// the book; how many bodies are left of them is in the player's own state, which its client shows.
bool has_played(const ge::server::LivesBook& book, std::string_view id) {
  for (const ge::server::LivesEntry& e : book.players)
    if (e.key == id && e.left == 0) return true;
  return false;
}

bool guards_lives(const RtcwGameRules& r) { return r.set.lives_once && rtcw_lives_counted(r.set); }

}  // namespace

bool rtcw_match_asks_password(const RtcwRulesSettings& set) {
  return !set.password.empty() && !g3::same_word(set.password, "none");
}

std::string rtcw_match_refusal(const RtcwGameRules& r, std::string_view address,
                               std::string_view info, bool first) {
  if (!address.empty() && shut_out(r.set, address)) return "You are banned from this server.";
  if (first && guards_lives(r)) {
    const std::string id = g3::packet_info_value(info, "cl_guid");
    if (!id.empty() && has_played(r.match.played, id)) return "Max Lives Enforcement Temp Ban";
  }
  if (!first || address.empty() || !rtcw_match_asks_password(r.set)) return {};
  return g3::packet_info_value(info, "password") == r.set.password ? "" : "Invalid password";
}

void rtcw_match_counted_in(RtcwGameRules& r, int slot) {
  const std::string id = g3::info_get(r.seats[size_t(slot)].info, "cl_guid");
  if (!guards_lives(r) || id.empty()) return;
  ge::server::LivesBook& played = r.match.played;
  played.rule.count = 1;
  const int visit = ge::server::lives_enter(played, id);  // one who was here goes on with its own
  ge::server::lives_spend(played, visit, 0);
  ge::server::lives_leave(played, visit);
}

bool rtcw_match_awake(RtcwGameRules& r, int slot, const gc::RtcwCommand& cmd) {
  constexpr double kHalfMs = 0.0005;  // the level's clock counts whole ones
  std::optional<ge::server::IdleWatch>& watch = r.match.players[size_t(slot)].idle;
  const double now = double(r.game.level_time) / 1000;
  const bool busy = cmd.forward_move != 0 || cmd.right_move != 0 || cmd.up_move != 0 ||
                    (cmd.buttons & gc::kRtcwButtonAttack) != 0 ||
                    (cmd.weapon_buttons & gc::kRtcwWeaponAttack2) != 0;
  // Here a key held down is something done, not only a change of keys.
  if (busy || r.set.idle_s <= 0 || !watch) {
    ge::server::idle_start(watch.emplace(), now);
    return true;
  }
  if (r.match.players[size_t(slot)].at_home) return true;
  const ge::server::IdleRule rule{.limit_s = r.set.idle_s + kHalfMs, .warn_s = 10};
  switch (ge::server::idle_check(*watch, now, rule, false)) {
    case ge::server::IdleVerdict::over:
      r.drops.push_back({slot, "Dropped due to inactivity"});
      watch.reset();
      return false;
    case ge::server::IdleVerdict::warn:
      r.out.push_back({slot, "cp \"Ten seconds until inactivity drop!\n\""});
      break;
    case ge::server::IdleVerdict::none:
      break;
  }
  return true;
}

bool rtcw_match_gate_ordered(RtcwGameRules& r, const std::vector<std::string_view>& words) {
  if (words.empty()) return false;
  const auto is = [&](std::string_view word) { return g3::same_word(words[0], word); };
  if (is("addip") || is("removeip")) {
    change_list(r, words, is("addip"));
  } else if (is("listip")) {
    say(r, "\"g_banIPs\" is:\"" + r.set.bans + "\"");
  } else if (is("listmaxlivesip")) {
    int n = 0;
    for (const ge::server::LivesEntry& e : r.match.played.players)
      say(r, std::to_string(n++) + ". " + e.key);
    say(r, "--- End of list");
  } else if (is("forceteam")) {
    const auto word = [&](size_t n) { return n < words.size() ? words[n] : std::string_view(); };
    rtcw_match_put_on_side(r, word(1), word(2));
  } else if (is("entitylist")) {
    list_things(r);
  } else {
    return false;
  }
  return true;
}

}  // namespace shooters_edge::server
