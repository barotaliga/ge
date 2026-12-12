// The team chat's canned messages and events (team_chat.hpp): report, lost, enemy power and the
// rest made from the player's status, the team's, a demo's and a spectator's events.
//
// ge:summary The team chat's canned messages and its events
// ge:keywords team-chat team_message canned report lost enemypwr team_event demo_event
// ge:keywords spectate_event carries_flag flooding
// ge:skill shooter console
// ge:test tests/shooters_edge_team_chat_test.cpp
#include "shooters_edge/client/game_values.hpp"
#include "shooters_edge/client/team_chat.hpp"
#include "shooters_edge/client/team_macros.hpp"

#include "console/cfg.hpp"
#include "console/clock_macros.hpp"
#include "shooters_edge/classic/protocol/wire.hpp"
#include "shooters_edge/client/demo.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <tuple>
#include <utility>
#include "shooters_edge/client/team_chat_internal.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

using namespace detail::team_chat;

namespace {

bool holding(const hud::Status& s, int digit) { return weapon_digit(s.weapon) == digit; }

std::string coloured_armour(const hud::Status& s) {
  switch (s.armour_class) {
    case hud::ArmourClass::light:
      return "{&c0b0%a&cfff}";
    case hud::ArmourClass::medium:
      return "{&cff0%a&cfff}";
    case hud::ArmourClass::heavy:
      return "{&ce00%a&cfff}";
    case hud::ArmourClass::none:
      break;
  }
  return "0";
}

std::string count(int n) { return std::to_string(n); }

std::string lost(const con::Console& c, const hud::Status& s) {
  const std::string place = "{&cf00[&cfff}{%d}{&cf00]&cfff} {%E}";
  const bool held = holding(s, 7) || holding(s, 8);
  if (s.health >= 1 || (!s.powered(hud::Power::damage) && !held))
    return "{&cf00lost&cfff} " + place;
  std::string out;
  if (s.powered(hud::Power::damage)) out += word(c, "tp_name_quad") + " over ";
  if (held) out += "{&cf00DROPPED} " + weapon_word(c, weapon_digit(s.weapon)) + " ";
  return out + place;
}

// A pointed thing's glow words run together ("quadpent"; `named` false: the power words, true:
// "quaded" and "pented").
std::string glow_words(const con::Console& c, const Pointed& p, bool named) {
  std::string out;
  if (p.quaded) out += word(c, named ? "tp_name_quaded" : "tp_name_quad");
  if (p.pented) out += word(c, named ? "tp_name_pented" : "tp_name_pent");
  return out;
}

std::string enemy_power(const con::Console& c, const TeamChat& chat) {
  const hud::Status& s = chat.status;
  const Pointed& pt = pointing(c, chat);
  const bool glow = pt.quaded || pt.pented;
  if (pt.any && pt.eyes) return glow_words(c, pt, true) + word(c, "tp_name_eyes") + " at $[{%y}$]";
  if (pt.any && pt.enemy)
    return glow ? word(c, "tp_name_enemy") + " " + glow_words(c, pt, false) + " at $[{%y}$]"
                : word(c, "tp_name_enemy") + " %q ";
  if (any_power(s)) {
    if (s.health < 1) return lost(c, s);
    const Needed n = needed(c, s);
    if (n.health || n.armour || n.rl || n.ammo == "rockets" || n.ammo == "cells") return need(c, s);
    return std::string(kTeam) + held_powers(c, s) + " at $[{%y}$]";
  }
  if (pt.any && pt.teammate)
    return glow ? std::string(kTeam) + glow_words(c, pt, false) + " at $[{%y}$]"
                : word(c, "tp_name_enemy") + " %q ";
  return word(c, "tp_name_enemy") + " %q";
}

// A teammate pointed at, as a message names them (their name in the team's colour).
std::string teammate_words(const Pointed& p) { return "{&c0b0" + p.thing + "&cfff}"; }

std::string best_name(const con::Console& c, const hud::Status& s) {
  if (s.keyed.set) return keyed_word(c, s, keyed_best(s), false);
  for (const std::string& order : {word(c, "tp_weapon_order"), std::string("78654321")})
    for (const char ch : order)
      if (owns(s, ch - '0')) return weapon_word(c, ch - '0');
  return word(c, "tp_name_none");
}

// The body of `tp_msg<which>` from the player's state, "" when it sends nothing.
std::string canned(const con::Console& c, const TeamChat& chat, std::string_view which) {
  const hud::Status& s = chat.status;
  const std::string p = held_powers(c, s);
  const std::string lead = p.empty() ? std::string() : p + " ";
  const bool rl = owns(s, 7), lg = owns(s, 8);
  const std::string rox = count(s.ammo[2]), cells = count(s.ammo[3]);
  const std::string w_rl = word(c, "tp_name_rl"), w_lg = word(c, "tp_name_lg");
  if (which == "report") {
    if (s.health < 1) return lost(c, s);
    std::string weapons;
    if (rl) weapons += w_rl + ":" + rox + " ";
    if (lg) weapons += w_lg + ":" + cells + " ";
    if (!rl && !lg) {
      if (owns(s, 6))
        weapons = word(c, "tp_name_gl") + ":" + rox + " ";
      else if (owns(s, 5))
        weapons = word(c, "tp_name_sng") + ":" + count(s.ammo[1]) + " ";
      else if (owns(s, 3))
        weapons = word(c, "tp_name_ssg") + ":" + count(s.ammo[0]) + " ";
    }
    std::string out = lead + coloured_armour(s) + "/%h " + weapons + "$[{%l}$]";
    if (s.ammo[2] > 0 && !rl) out += " {&cf13r&cfff}:" + rox;
    if (s.ammo[3] > 0 && !lg) out += " {&c2aac&cfff}:" + cells;
    return out;
  }
  if (which == "lost") return lost(c, s);
  const Pointed& pt = pointing(c, chat);
  if (which == "enemypwr") return enemy_power(c, chat);
  if (which == "quaddead") {
    if (s.powered(hud::Power::damage) && s.health < 1) return lost(c, s);
    if (pt.any && pt.quaded) return enemy_power(c, chat);
    return word(c, "tp_name_quad") + " dead/over";
  }
  if (which == "getquad" || which == "getpent") {
    const bool quad = which == "getquad";
    const bool glows = pt.any && (quad ? pt.quaded : pt.pented);
    if (glows && pt.eyes) return {};
    if (glows || s.powered(quad ? hud::Power::damage : hud::Power::shield))
      return enemy_power(c, chat);
    return "get " + word(c, quad ? "tp_name_quad" : "tp_name_pent");
  }
  if (which == "took") {
    if (!took_fresh(c, chat)) return {};
    const std::string& t = chat.took;
    if (t == "tp_name_quad" || t == "tp_name_pent" || t == "tp_name_ring") {
      if (s.health < 1) return canned(c, chat, "quaddead");
      const Needed n = needed(c, s);
      const bool short_of =
          n.health || n.armour || n.rl || n.ammo == "rockets" || n.ammo == "cells";
      if (short_of && any_power(s)) return std::string(kTeam) + p + " need %u $[{%Y}$]";
      if (s.powered(hud::Power::damage) || s.powered(hud::Power::cloak))
        return std::string(kTeam) + p + " $[{%Y}$]";
      return "need %u $[{%Y}$]";
    }
    static constexpr const char* kPlain[] = {
        "tp_name_rl",    "tp_name_lg",      "tp_name_gl",    "tp_name_sng",   "tp_name_backpack",
        "tp_name_cells", "tp_name_rockets", "tp_name_mh",    "tp_name_ra",    "tp_name_ya",
        "tp_name_ga",    "tp_name_rune1",   "tp_name_rune2", "tp_name_rune3", "tp_name_rune4"};
    bool plain = false;
    for (const char* k : kPlain) plain = plain || t == k;
    const std::string item = plain ? word(c, t) : "{" + word(c, t) + "}";
    return lead + "took " + item + " $[{%Y}$]";
  }
  if (which == "point") {
    if (!pt.any) return {};
    if (pt.eyes || pt.quaded || pt.pented) return enemy_power(c, chat);
    if (pt.enemy) return "{%E} " + word(c, "tp_name_enemy") + " at $[{%y}$]";
    if (pt.teammate) {
      const std::string named = word(c, "tp_name_teammate");
      return (named.empty() ? teammate_words(pt) : named) + " at $[{%y}$] {%E}";
    }
    return pt.thing + " at $[{%y}$] {%E}";
  }
  if (which == "need") return need(c, s);
  if (which == "safe") {
    if (s.health < 1) return {};
    if (pt.any && pt.enemy) return pt.quaded || pt.pented ? enemy_power(c, chat) : std::string();
    std::string out = "{&c0b0safe&cfff} {&c0b0[&cfff}{%l}{&c0b0]&cfff} ";
    const bool armour = s.armour > 0;
    if (armour) out += coloured_armour(s);
    if (armour && (rl || lg)) out += word(c, "tp_name_separator");
    if (rl && lg)
      out += word(c, "tp_name_rlg");
    else if (rl || lg)
      out += best_name(c, s);
    return out;
  }
  if (which == "killme") {
    if (s.health < 1) return {};
    std::string out = pt.any && pt.teammate ? teammate_words(pt) + " " : std::string();
    out += "{&cb1akill me [&cfff}{%l}{&cf2a]&cfff} ";
    if (holding(s, 7)) out += w_rl + ":" + rox + " ";
    if (holding(s, 8)) out += w_lg + ":" + cells + " ";
    if (!holding(s, 7) && s.ammo[2] > 0) out += "{&cf13r&cfff}:" + rox + " ";
    if (!holding(s, 8) && s.ammo[3] > 0) out += "{&c2aac&cfff}:" + cells;
    return out;
  }
  if (which == "utake")
    return pt.any && pt.teammate ? teammate_words(pt) + " take $[{%l}$]" : "you take $[{%l}$]";
  if (which == "help") return lead + "{&cff0help&cfff} {&cff0[&cfff}{%l}{&cff0]&cfff} {%e}";
  static constexpr std::pair<const char*, const char*> kOneLine[] = {
      {"yesok", "{yes/ok}"},        {"nocancel", "{&cf00no/cancel&cfff}"},
      {"itemsoon", "item soon"},    {"waiting", "waiting"},
      {"slipped", "enemy slipped"}, {"replace", "replace"},
      {"trick", "trick"},           {"coming", "coming"}};
  for (const auto& [name, body] : kOneLine)
    if (which == name) return lead + body + " $[{%l}$]";
  return {};
}

// The player's short name before a canned message: a `nick` they made, else their name's first
// three letters; the leading 0x0D draws it over the `(name): ` a teammate's client writes.
std::string short_name(const con::Console& c) {
  if (!word(c, "cl_fakename").empty()) return {};  // say_team puts the made-up name in front
  std::string nick = word(c, "nick");
  if (nick.empty()) nick = word(c, "name").substr(0, 3);
  return std::string(1, '\r') + nick + word(c, "cl_fakename_suffix");
}

}  // namespace

std::string team_message(const con::Console& c, const TeamChat& chat, std::string_view which) {
  const std::string body = canned(c, chat, which);
  return body.empty() ? body : short_name(c) + body;
}

void team_event(con::Console& c, std::string_view alias) {
  if (on(c, "tp_triggers")) run_alias(c, alias);
}

void demo_event(con::Console& c, TeamChat& chat, bool start, bool ran_out) {
  chat.demo = start;
  team_event(c, start ? "f_demostart" : "f_demoend");
  const con::Cvar* next = ran_out ? c.cvars().find("nextdemo") : nullptr;
  if (next == nullptr || next->value.empty()) return;
  const std::string run = next->value;
  c.cvars().set("nextdemo", "", con::Source::local);
  c.append(run + "\n");
}

void spectate_event(con::Console& c, std::string_view alias) { run_alias(c, alias); }

bool carries_flag(const DemoState& s) {
  constexpr int kQ1Flags = 16 | 32;                // the red and the blue flag's glow
  constexpr int kQ2Flags = (1 << 18) | (1 << 19);  // Quake II's two (q2_look.hpp kSqFlag*)
  constexpr int32_t kKeys = 131072 | 262144;       // the two keys among the items
  const int self = s.player;
  if (s.game == "fortress" && (s.stats[kStatItems] & kKeys) != 0) return true;
  if (s.protocol == 34) {  // Quake II: the player is entity slot + 1
    const auto n = static_cast<size_t>(self) + 1;
    return self >= 0 && n < s.entities.size() && (s.entities[n].effects & kQ2Flags) != 0;
  }
  if (s.format == DemoFormat::single) {
    const auto n = static_cast<size_t>(s.view_entity);
    return n < s.entities.size() && (s.entities[n].effects & kQ1Flags) != 0;
  }
  const auto n = static_cast<size_t>(self);
  return self >= 0 && n < s.players.size() && (s.players[n].effects & kQ1Flags) != 0;
}

}  // namespace shooters_edge::client
