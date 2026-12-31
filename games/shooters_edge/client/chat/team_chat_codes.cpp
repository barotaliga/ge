// The team chat's codes (team_chat.hpp): a line's percent codes filled from the player's status,
// place and aim, and the weapons held and needed.
//
// ge:summary The team chat's codes: percent codes filled, weapons held and needed
// ge:keywords team-chat fill_team_codes percent-codes needed_count held_weapon_words
// ge:keywords hand_weapon_word
// ge:skill shooter console
// ge:test tests/shooters_edge_team_chat_test.cpp
#include "shooters_edge/client/chat/place_names.hpp"
#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/chat/team_macros.hpp"
#include "shooters_edge/client/module/game_values.hpp"

#include "console/cfg.hpp"
#include "console/clock_macros.hpp"
#include "shooters_edge/classic/protocol/wire.hpp"
#include "shooters_edge/client/demos/demo.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <tuple>
#include <utility>
#include "shooters_edge/client/chat/team_chat_internal.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

using namespace detail::team_chat;

namespace {

// The team messages' words and needs, built in: what each code writes for a thing (`tp_name_*`),
// the thresholds below which %u says you need something (`tp_need_*`), how long what you took or
// pointed at is remembered, and the order of the weapons best first. Read by name as the codes
// fill a message; a name not here is read from the console's settings.
struct Builtin {
  std::string_view name;
  std::string_view value;
};

constexpr Builtin kBuiltins[] = {
    {"tp_name_axe", "axe"},
    {"tp_name_sg", "sg"},
    {"tp_name_ssg", "ssg"},
    {"tp_name_ng", "ng"},
    {"tp_name_sng", "sng"},
    {"tp_name_gl", "gl"},
    {"tp_name_rl", "rl"},
    {"tp_name_lg", "lg"},
    {"tp_name_blaster", "blaster"},
    {"tp_name_mg", "mg"},
    {"tp_name_cg", "cg"},
    {"tp_name_hb", "hb"},
    {"tp_name_rg", "rg"},
    {"tp_name_bfg", "bfg"},
    {"tp_name_hg", "hg"},
    {"tp_name_armortype_ga", "g"},
    {"tp_name_armortype_ya", "y"},
    {"tp_name_armortype_ra", "r"},
    {"tp_name_quad", "quad"},
    {"tp_name_pent", "pent"},
    {"tp_name_ring", "ring"},
    {"tp_name_suit", "suit"},
    {"tp_name_ga", "ga"},
    {"tp_name_ya", "ya"},
    {"tp_name_ra", "ra"},
    {"tp_name_mh", "mega"},
    {"tp_name_backpack", "pack"},
    {"tp_tooktimeout", "15"},
    {"tp_pointtimeout", "15"},
    {"tp_name_rune1", "resistance"},
    {"tp_name_rune2", "strength"},
    {"tp_name_rune3", "haste"},
    {"tp_name_rune4", "regeneration"},
    {"tp_name_shells", "shells"},
    {"tp_name_nails", "nails"},
    {"tp_name_rockets", "rox"},
    {"tp_name_cells", "cells"},
    {"tp_name_armor", "armor"},
    {"tp_name_health", "health"},
    {"tp_name_weapon", "weapon"},
    {"tp_name_nothing", "nothing"},
    {"tp_name_at", "at"},
    {"tp_name_none", ""},
    {"tp_name_separator", "/"},
    {"tp_name_rlg", "rlg"},
    {"tp_name_enemy", "enemy"},
    {"tp_name_teammate", ""},
    {"tp_name_eyes", "eyes"},
    {"tp_name_quaded", "quaded"},
    {"tp_name_pented", "pented"},
    {"tp_need_ga", "60"},
    {"tp_need_ya", "80"},
    {"tp_need_ra", "120"},
    {"tp_need_health", "50"},
    {"tp_need_weapon", "87"},
    {"tp_need_rl", "1"},
    {"tp_need_shells", "0"},
    {"tp_need_nails", "0"},
    {"tp_need_rockets", "5"},
    {"tp_need_cells", "13"},
    {"tp_name_status_green", "$G"},
    {"tp_name_status_yellow", "$Y"},
    {"tp_name_status_red", "$R"},
    {"tp_name_status_blue", "$B"},
    {"tp_name_status_white", "$W"},
    {"tp_name_flag", "flag"},
};

const std::string_view* builtin(std::string_view name) {
  for (const Builtin& b : kBuiltins)
    if (b.name == name) return &b.value;
  return nullptr;
}

}  // namespace

namespace detail::team_chat {

std::string word(const con::Console& c, std::string_view name) {
  if (const std::string_view* b = builtin(name)) return std::string(*b);
  const con::Cvar* v = c.cvars().find(name);
  return v == nullptr ? std::string() : v->value;
}

}  // namespace detail::team_chat

std::string team_word(const con::Console& c, std::string_view name) {
  return detail::team_chat::word(c, name);
}

namespace detail::team_chat {

double number(const con::Console& c, std::string_view name) {
  if (const std::string_view* b = builtin(name))
    return std::strtod(std::string(*b).c_str(), nullptr);
  const con::Cvar* v = c.cvars().find(name);
  return v == nullptr ? 0 : v->number;
}

bool on(const con::Console& c, std::string_view name) {
  const con::Cvar* v = c.cvars().find(name);
  return v == nullptr || v->on();
}

int weapon_digit(hud::Weapon w) { return static_cast<int>(w) + 1; }

const char* weapon_name(int digit) {
  static constexpr const char* kNames[] = {"tp_name_axe", "tp_name_sg",  "tp_name_ssg",
                                           "tp_name_ng",  "tp_name_sng", "tp_name_gl",
                                           "tp_name_rl",  "tp_name_lg"};
  return digit >= 1 && digit <= 8 ? kNames[digit - 1] : "tp_name_none";
}

std::string weapon_word(const con::Console& c, int digit) { return word(c, weapon_name(digit)); }

const char* keyed_name(int key) {
  static constexpr const char* kNames[] = {
      "tp_name_blaster", "tp_name_sg", "tp_name_ssg", "tp_name_mg",  "tp_name_cg", "tp_name_gl",
      "tp_name_rl",      "tp_name_hb", "tp_name_rg",  "tp_name_bfg", "tp_name_hg"};
  return key >= 1 && key <= 11 ? kNames[key - 1] : "tp_name_none";
}

std::string keyed_word(const con::Console& c, const hud::Status& s, int key, bool ammo) {
  std::string out = word(c, keyed_name(key));
  if (ammo) out += ":" + std::to_string(std::max(0, s.keyed.ammo[static_cast<size_t>(key)]));
  return out;
}

int keyed_best(const hud::Status& s) {
  for (const int k : kKeyedBest)
    if ((s.keyed.carried >> k & 1) != 0) return k;
  return 0;
}

int ammo_of_digit(const hud::Status& s, int digit) {
  return digit >= 1 && digit <= 8 ? s.ammo_for(static_cast<hud::Weapon>(digit - 1)) : 0;
}

bool owns(const hud::Status& s, int digit) {
  return digit >= 1 && digit <= 8 && s.has(static_cast<hud::Weapon>(digit - 1));
}

Needed needed(const con::Console& c, const hud::Status& s) {
  Needed n;
  const double ga = number(c, "tp_need_ga"), ya = number(c, "tp_need_ya"),
               ra = number(c, "tp_need_ra");
  n.armour = s.armour_class == hud::ArmourClass::light    ? s.armour < ga
             : s.armour_class == hud::ArmourClass::medium ? s.armour < ya
             : s.armour_class == hud::ArmourClass::heavy  ? s.armour < ra
                                                          : (ga != 0 || ya != 0 || ra != 0);
  const double health = number(c, "tp_need_health");
  n.health = health != 0 && s.health < health;
  // The weapon: tp_need_weapon read from its last digit, the first owned deciding.
  const std::string want = word(c, "tp_need_weapon");
  int have = 0;
  for (size_t i = want.size(); i-- > 0;) {
    const int d = want[i] - '0';
    if (d >= 2 && d <= 8 && owns(s, d)) {
      have = d;
      break;
    }
  }
  if (have == 0) {
    n.weapon = true;
  } else {
    n.rl = number(c, "tp_need_rl") != 0 && !owns(s, 7);
    static constexpr const char* kAmmo[] = {"shells",  "shells",  "nails", "nails",
                                            "rockets", "rockets", "cells"};
    const std::string kind = kAmmo[have - 2];
    const double need = number(c, "tp_need_" + kind);
    if (need != 0 && ammo_of_digit(s, have) < need) n.ammo = kind;
  }
  return n;
}

std::string here(const con::Console& /*c*/, const TeamChat& chat) {
  if (chat.places != nullptr) return fill_place_codes(*chat.places, "%l");
  return std::string(kSomeplace);
}

bool took_fresh(const con::Console& c, const TeamChat& chat) {
  return !chat.took.empty() && chat.status.t - chat.took_t <= number(c, "tp_tooktimeout");
}

const Pointed& pointing(const con::Console& c, const TeamChat& chat) {
  if (chat.pointed_t != chat.status.t) {
    chat.pointed_t = chat.status.t;
    const ClearLine clear = chat.places != nullptr ? chat.places->clear_line : ClearLine{};
    chat.pointed = chat.scene ? point_at(c, chat.scene(), clear, chat.items.point) : Pointed{};
    if (chat.pointed.any) {
      chat.last_point = chat.pointed;
      chat.last_point_t = chat.status.t;
    }
  }
  return chat.pointed;
}

void run_alias(con::Console& c, std::string_view name) {
  if (c.aliases().count(std::string(name)) != 0) c.append(name);
}

std::string held_powers(const con::Console& c, const hud::Status& s) {
  std::string out;
  if (s.powered(hud::Power::damage)) out += word(c, "tp_name_quad");
  if (s.powered(hud::Power::shield)) out += word(c, "tp_name_pent");
  if (s.powered(hud::Power::cloak)) out += word(c, "tp_name_ring");
  return out;
}

bool any_power(const hud::Status& s) {
  return s.powered(hud::Power::damage) || s.powered(hud::Power::shield) ||
         s.powered(hud::Power::cloak);
}

std::string need(const con::Console& c, const hud::Status& s) {
  if (s.health < 1 || !needed(c, s).any()) return {};
  const std::string p = held_powers(c, s);
  return (any_power(s) ? std::string(kTeam) + p + " " : std::string()) + "need %u $[{%l}$]";
}

}  // namespace detail::team_chat

namespace {

constexpr double kDeathPlace_s = 5;  // %L names where the player died for this long

std::string armour_word(const con::Console& c, const hud::Status& s) {
  switch (s.armour_class) {
    case hud::ArmourClass::light:
      return word(c, "tp_name_armortype_ga");
    case hud::ArmourClass::medium:
      return word(c, "tp_name_armortype_ya");
    case hud::ArmourClass::heavy:
      return word(c, "tp_name_armortype_ra");
    case hud::ArmourClass::none:
      break;
  }
  return word(c, "tp_name_none");
}

std::string powers(const con::Console& c, const hud::Status& s) {
  std::string out;
  const std::string sep = word(c, "tp_name_separator");
  const std::pair<hud::Power, const char*> kOrder[] = {{hud::Power::damage, "tp_name_quad"},
                                                       {hud::Power::shield, "tp_name_pent"},
                                                       {hud::Power::cloak, "tp_name_ring"}};
  for (const auto& [p, name] : kOrder) {
    if (!s.powered(p)) continue;
    if (!out.empty()) out += sep;
    out += word(c, name);
  }
  return out;
}

std::string best(const con::Console& c, const hud::Status& s) {
  if (s.keyed.set) return keyed_word(c, s, keyed_best(s), true);
  for (const char ch : kWeaponOrder) {
    const int d = ch - '0';
    if (owns(s, d))
      return weapon_word(c, d) + ":" + std::to_string(d == 1 ? 0 : ammo_of_digit(s, d));
  }
  return word(c, "tp_name_none") + ":0";
}

std::string needs(const con::Console& c, const hud::Status& s) {
  std::string out;
  const std::string sep = word(c, "tp_name_separator");
  auto add = [&](const std::string& w) {
    if (!out.empty()) out += sep;
    out += w;
  };
  const Needed n = needed(c, s);
  if (n.armour) add(word(c, "tp_name_armor"));
  if (n.health) add(word(c, "tp_name_health"));
  if (n.weapon) add(word(c, "tp_name_weapon"));
  if (n.rl) add(word(c, "tp_name_rl"));
  if (!n.ammo.empty()) add(word(c, "tp_name_" + n.ammo));
  return out.empty() ? word(c, "tp_name_nothing") : out;
}

std::string someplace(const con::Console&) { return std::string(kSomeplace); }

// The place `at` is in.
std::string place_of(const con::Console& c, const TeamChat& chat, ge::shooter::Vec3f at) {
  return chat.places != nullptr ? place_at(*chat.places, at) : someplace(c);
}

// The last thing pointed at, within `within` seconds.
bool pointed_within(const con::Console& c, const TeamChat& chat, double within) {
  pointing(c, chat);
  return chat.last_point.any && chat.status.t - chat.last_point_t <= within;
}

// A code's text, false when `code` is not one ("a", "[h]").
bool code_text(const con::Console& c, const TeamChat& chat, const std::string& code,
               std::string& out) {
  const hud::Status& s = chat.status;
  const auto gold = [](const std::string& t, bool low) {
    return low ? std::string(1, kGoldOpen) + t + std::string(1, kGoldClose) : t;
  };
  if (code == "h") {
    out = std::to_string(s.health);
  } else if (code == "a") {
    out = std::to_string(s.armour);
  } else if (code == "A") {
    out = armour_word(c, s);
  } else if (code == "c") {
    out = std::to_string(s.ammo[static_cast<size_t>(hud::Ammo::cells)]);
  } else if (code == "w" && s.keyed.set) {
    out = keyed_word(c, s, s.keyed.in_hand, true);
  } else if (code == "w") {
    const int d = weapon_digit(s.weapon);
    out = weapon_word(c, d) + ":" + std::to_string(ammo_of_digit(s, d));
  } else if (code == "b") {
    out = best(c, s);
  } else if (code == "p" || code == "P") {
    out = powers(c, s);
  } else if (code == "R") {
    out.clear();
    for (int k = 0; k < 4; ++k) {
      if ((s.runes >> k & 1) != 0) {
        out = word(c, "tp_name_rune" + std::to_string(k + 1));
        break;
      }
    }
  } else if (code == "u") {
    out = needs(c, s);
  } else if (code == "l") {
    out = chat.reported = here(c, chat);
  } else if (code == "d") {
    out = chat.died_at.empty() ? someplace(c) : chat.died_at;
    if (!chat.died_at.empty()) chat.reported = out;
  } else if (code == "L") {
    out =
        !chat.died_at.empty() && s.t - chat.died_t <= kDeathPlace_s ? chat.died_at : here(c, chat);
    chat.reported = out;
  } else if (code == "r") {
    out = chat.reported.empty() ? someplace(c) : chat.reported;
  } else if (code == "S") {
    out = word(c, "skin");
  } else if (code == "n" || code == "N") {
    out.clear();
  } else if (code == "i" || code == "X") {
    out = took_fresh(c, chat) ? word(c, chat.took) : word(c, "tp_name_nothing");
    if (code == "i" && took_fresh(c, chat)) out += " " + word(c, "tp_name_at") + " " + chat.took_at;
  } else if (code == "k" || code == "m") {  // took or pointed, whichever is newer, within 5 s
    const bool took = took_fresh(c, chat) && s.t - chat.took_t <= kDeathPlace_s;
    const bool point = pointed_within(c, chat, kDeathPlace_s);
    if (point && (!took || chat.last_point_t > chat.took_t))
      out = chat.last_point.thing + " " + word(c, "tp_name_at") + " " +
            place_of(c, chat, chat.last_point.at);
    else if (took)
      out = word(c, chat.took) + " " + word(c, "tp_name_at") + " " + chat.took_at;
    else
      out = word(c, "tp_name_nothing") + " " + word(c, "tp_name_at") + " " + someplace(c);
  } else if (code == "t" || code == "x") {
    const Pointed& p = pointing(c, chat);
    if (!p.any)
      out = word(c, "tp_name_nothing");
    else if (code == "x")
      out = p.thing;
    else
      out = p.thing + " " + word(c, "tp_name_at") + " " + place_of(c, chat, p.at);
  } else if (code == "j") {
    if (pointed_within(c, chat, number(c, "tp_pointtimeout"))) {
      const std::string place = place_of(c, chat, chat.last_point.at);
      out = chat.last_point.thing + " " + word(c, "tp_name_at") + " " + place;
      chat.reported = place;
    } else {
      out = word(c, "tp_name_nothing");
    }
  } else if (code == "q") {
    out = word(c, "tp_name_quad");
  } else if (code == "y") {
    const Pointed& p = pointing(c, chat);
    out = chat.reported = p.any ? place_of(c, chat, p.at) : here(c, chat);
  } else if (code == "Y") {
    out = took_fresh(c, chat) ? chat.took_at : someplace(c);
  } else if (code == "[a]") {
    const std::string type = s.armour_class == hud::ArmourClass::none ? "a" : armour_word(c, s);
    out = gold(type + ":" + std::to_string(s.armour), s.armour < 30);
  } else if (code == "[h]") {
    out = gold(std::to_string(s.health), s.health < 50);
  } else if (code == "[p]" || code == "[P]") {
    const std::string p = powers(c, s);
    out = p.empty() ? p : gold(p, true);
  } else {
    return false;
  }
  return true;
}

// `t` padded or cut to `width` characters by `align` ('l', 'r', 'c').
std::string fit(const std::string& t, size_t width, char align) {
  if (t.size() >= width) return t.substr(0, width);
  const size_t pad = width - t.size();
  if (align == 'r') return std::string(pad, ' ') + t;
  if (align == 'c') return std::string(pad / 2, ' ') + t + std::string(pad - pad / 2, ' ');
  return t + std::string(pad, ' ');
}

}  // namespace

int needed_count(const con::Console& c, const hud::Status& s, bool rl) {
  const Needed n = needed(c, s);
  return (n.armour ? 1 : 0) + (n.health ? 1 : 0) + (n.weapon ? 1 : 0) + (rl && n.rl ? 1 : 0) +
         (n.ammo.empty() ? 0 : 1);
}

std::vector<std::string> held_weapon_words(const con::Console& c, const hud::Status& s) {
  std::vector<std::string> out;
  if (s.keyed.set) {
    for (const int k : kKeyedBest)
      if ((s.keyed.carried >> k & 1) != 0) out.push_back(word(c, keyed_name(k)));
    return out;
  }
  for (int d = 8; d >= 1; --d)
    if (owns(s, d)) out.push_back(weapon_word(c, d));
  return out;
}

std::string hand_weapon_word(const con::Console& c, const hud::Status& s, int& number) {
  number = s.keyed.set ? s.keyed.in_hand : weapon_digit(s.weapon);
  return s.keyed.set ? word(c, keyed_name(number)) : weapon_word(c, number);
}

std::string fill_team_codes(const con::Console& con, const TeamChat& chat, std::string_view text) {
  std::string out;
  out.reserve(text.size());
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] != '%' || i + 1 >= text.size()) {
      out += text[i];
      continue;
    }
    if (text[i + 1] == '%') {
      out += '%';
      ++i;
      continue;
    }
    size_t at = i + 1;
    size_t width = 0;
    bool sized = false;
    char align = 'l';
    if (text[at] == '<') {  // %<width[lrc]>code
      const size_t close = text.find('>', at);
      bool ok = close != std::string_view::npos && close > at + 1;
      size_t end = close;
      if (ok) {
        const char last = static_cast<char>(text[close - 1] | 0x20);
        if (last == 'l' || last == 'r' || last == 'c') {
          align = last;
          end = close - 1;
        }
        for (size_t k = at + 1; k < end; ++k) ok = ok && text[k] >= '0' && text[k] <= '9';
        ok = ok && end > at + 1;
      }
      if (!ok) {
        out += '%';
        continue;
      }
      for (size_t k = at + 1; k < end; ++k) width = width * 10 + static_cast<size_t>(text[k] - '0');
      sized = true;
      at = close + 1;
    }
    std::string code;
    if (at < text.size() && text[at] == '[' && at + 2 < text.size() && text[at + 2] == ']') {
      code = std::string(text.substr(at, 3));
    } else if (at < text.size()) {
      code = std::string(1, text[at]);
    }
    std::string got;
    if (code.empty() || !code_text(con, chat, code, got)) {
      out += '%';
      continue;
    }
    out += sized ? fit(got, width, align) : got;
    i = at + code.size() - 1;
  }
  return out;
}

}  // namespace shooters_edge::client
