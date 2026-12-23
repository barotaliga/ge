// Who is let into a multiplayer match (rtcw_match_gate.hpp).
//
// ge:summary Return to Castle Wolfenstein's address list, password, spent lives and idle players
// ge:keywords rtcw match ban-list mask refusal password guid lives idle warning
// ge:skill shooter net
// ge:test tests/rtcw_match_gate_test.cpp
#include "shooters_edge/rtcw/server/rtcw_match_gate.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <optional>

#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr int kAny = -1;
using Mask = std::array<int, 4>;

// The number `text` starts with, taken off it; none when it starts with something else.
std::optional<int> take_number(std::string_view& text) {
  int n = 0;
  const auto [end, fault] = std::from_chars(text.data(), text.data() + text.size(), n);
  if (fault != std::errc{} || n < 0 || n > 255) return std::nullopt;
  text.remove_prefix(size_t(end - text.data()));
  return n;
}

// An entry of the list; none when a part of it is neither a number nor `*`, which `bad` is left at.
std::optional<Mask> mask_of(std::string_view text, std::string_view& bad) {
  Mask m = {kAny, kAny, kAny, kAny};
  for (int& part : m) {
    bad = text;
    if (text.starts_with('*')) {
      text.remove_prefix(1);
    } else if (const std::optional<int> n = take_number(text)) {
      part = *n;
    } else {
      return std::nullopt;
    }
    if (text.empty()) break;
    text.remove_prefix(1);
  }
  return m;
}

std::string words_of(const Mask& m) {
  std::string out;
  for (const int part : m) {
    if (!out.empty()) out += '.';
    out += part == kAny ? "*" : std::to_string(part);
  }
  return out;
}

std::vector<Mask> list_of(std::string_view text) {
  std::vector<Mask> all;
  std::string_view bad;
  for (const std::string_view word : g3::split_words(text))
    if (const std::optional<Mask> m = mask_of(word, bad)) all.push_back(*m);
  return all;
}

bool on_list(std::string_view list, std::string_view address) {
  std::string_view bad;
  const std::optional<Mask> from = mask_of(address.substr(0, address.find(':')), bad);
  if (!from) return false;
  return std::ranges::any_of(list_of(list), [&](const Mask& m) {
    return std::ranges::equal(m, *from,
                              [](int want, int is) { return want == kAny || want == is; });
  });
}

// The list as it now is: kept, and set by its name for whoever keeps the server's settings.
void keep_list(RtcwGameRules& r, const std::vector<Mask>& all) {
  std::string text;
  for (const Mask& m : all) text.append(text.empty() ? "" : " ").append(words_of(m));
  r.set.bans = text;
  r.console.push_back("g_banIPs \"" + text + "\"");
}

void say(RtcwGameRules& r, std::string_view line) { r.printed.append(line).append("\n"); }

void change_list(RtcwGameRules& r, const std::vector<std::string_view>& words, bool add) {
  if (words.size() < 2)
    return say(r, add ? "Usage:  addip <ip-mask>" : "Usage:  removeip <ip-mask>");
  std::string_view bad;
  const std::optional<Mask> asked = mask_of(words[1], bad);
  if (!asked) return say(r, "Bad filter address: " + std::string(bad));
  std::vector<Mask> all = list_of(r.set.bans);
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

bool guards_lives(const RtcwGameRules& r) { return r.set.lives_once && rtcw_lives_counted(r.set); }

}  // namespace

bool rtcw_match_asks_password(const RtcwRulesSettings& set) {
  return !set.password.empty() && !g3::same_word(set.password, "none");
}

std::string rtcw_match_refusal(const RtcwGameRules& r, std::string_view address,
                               std::string_view info, bool first) {
  if (!address.empty() && on_list(r.set.bans, address) == r.set.bans_shut_out)
    return "You are banned from this server.";
  if (first && guards_lives(r)) {
    const std::string id = g3::packet_info_value(info, "cl_guid");
    if (!id.empty() && std::ranges::find(r.match.played, id) != r.match.played.end())
      return "Max Lives Enforcement Temp Ban";
  }
  if (!first || address.empty() || !rtcw_match_asks_password(r.set)) return {};
  return g3::packet_info_value(info, "password") == r.set.password ? "" : "Invalid password";
}

void rtcw_match_counted_in(RtcwGameRules& r, int slot) {
  const std::string id = g3::info_get(r.seats[size_t(slot)].info, "cl_guid");
  std::vector<std::string>& played = r.match.played;
  if (!guards_lives(r) || id.empty() || std::ranges::find(played, id) != played.end()) return;
  played.push_back(id);
}

bool rtcw_match_awake(RtcwGameRules& r, int slot, const gc::RtcwCommand& cmd) {
  constexpr int32_t kWarnedMs = 10000, kUsualMs = 60000;
  RtcwMatchPlayer& f = r.match.players[size_t(slot)];
  const bool busy = cmd.forward_move != 0 || cmd.right_move != 0 || cmd.up_move != 0 ||
                    (cmd.buttons & gc::kRtcwButtonAttack) != 0 ||
                    (cmd.weapon_buttons & gc::kRtcwWeaponAttack2) != 0;
  const int32_t allowed = r.set.idle_s > 0 ? r.set.idle_s * 1000 : kUsualMs;
  if (busy || r.set.idle_s <= 0 || f.idle_until == 0) {
    f.idle_until = r.game.level_time + allowed;
    f.idle_told = false;
    return true;
  }
  if (f.at_home) return true;
  const int32_t left = f.idle_until - r.game.level_time;
  if (left < 0) {
    r.drops.push_back({slot, "Dropped due to inactivity"});
    f.idle_until = 0;
    return false;
  }
  if (left < kWarnedMs && !f.idle_told) {
    f.idle_told = true;
    r.out.push_back({slot, "cp \"Ten seconds until inactivity drop!\n\""});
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
    for (const std::string& id : r.match.played) say(r, std::to_string(n++) + ". " + id);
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
