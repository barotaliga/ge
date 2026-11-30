// The team's $ macros (team_macros.hpp).
//
// ge:summary The team's $ macros defined over team chat's codes and the player's state
// ge:keywords team-macros dollar-macros ledpoint ledstatus bestweapon weapons tp_name_status
// ge:skill shooter console
// ge:test tests/shooters_edge_team_chat_test.cpp
#include "shooters_edge/client/team_macros.hpp"

#include <algorithm>
#include <functional>
#include <string>
#include <utility>

namespace shooters_edge::client {

namespace {

namespace con = ge::console;

std::string word(const con::Console& c, std::string_view name) {
  const con::Cvar* v = c.cvars().find(name);
  return v == nullptr ? std::string() : v->value;
}

struct Light {
  const char* name;
  const char* fallback;
  const char* help;
  const char* values;
};

constexpr Light kLights[] = {
    {"tp_name_status_green", "$G", "The green light in a team message ($ledpoint, $ledstatus, %s).",
     "TEXT: those letters ($G the default)"},
    {"tp_name_status_yellow", "$Y",
     "The yellow light in a team message ($ledpoint, $ledstatus, %s).",
     "TEXT: those letters ($Y the default)"},
    {"tp_name_status_red", "$R", "The red light in a team message ($ledpoint, $ledstatus, %s).",
     "TEXT: those letters ($R the default)"},
    {"tp_name_status_blue", "$B", "The blue light in a team message ($ledpoint).",
     "TEXT: those letters ($B the default)"},
    {"tp_name_status_white", "$W", "The white light in a team message.",
     "TEXT: those letters ($W the default)"},
    {"tp_name_flag", "flag", "The word for a flag in a team message.",
     "TEXT: that word (flag the default)"},
};

// The powerups held by their letters: q, r, p in the order the older client wrote them.
std::string power_letters(const hud::Status& s) {
  const bool q = s.powered(hud::Power::damage), r = s.powered(hud::Power::cloak),
             p = s.powered(hud::Power::shield);
  std::string out;
  if (q) out += 'q';
  if (r) out += 'r';
  if (p) out += 'p';
  return out;
}

// The powerups held, each by its word, joined by `sep`.
std::string power_words(const con::Console& c, const hud::Status& s, const std::string& sep) {
  std::string out;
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

}  // namespace

void add_team_macros(con::Console& con, TeamChat& chat) {
  con::Cvars& v = con.cvars();
  con.set_macro_widths("tp_length_", "tp_align_");  // `set tp_length_health 3`: a fixed column
  // Every one tells what the player holds or where they are: a team macro (console.hpp), which a
  // strict ruleset keeps scripts from acting on.
  const auto team = [&con](std::string_view name, std::function<std::string()> fn,
                           std::string_view help) {
    con.add_macro(name, std::move(fn), con::MacroKind::team, help);
  };
  for (const Light& l : kLights)
    if (v.find(l.name) == nullptr)
      v.add({.name = l.name,
             .fallback = l.fallback,
             .flags = con::kArchive,
             .help = l.help,
             .kind = con::CvarKind::text,
             .values = l.values});
  const TeamChat* ch = &chat;
  const auto code = [&con, ch](const char* text) {
    return [&con, ch, text] { return fill_team_codes(con, *ch, text); };
  };
  const auto figure = [ch](int hud::Status::*field) {
    return [ch, field] { return std::to_string(ch->status.*field); };
  };
  const auto ammo = [ch](hud::Ammo a) {
    return [ch, a] { return std::to_string(ch->status.ammo[static_cast<size_t>(a)]); };
  };
  team("health", figure(&hud::Status::health), "Your health.");
  team("armor", figure(&hud::Status::armour), "Your armour.");
  team("shells", ammo(hud::Ammo::shells), "The shells you carry.");
  team("nails", ammo(hud::Ammo::nails), "The nails you carry.");
  team("rockets", ammo(hud::Ammo::rockets), "The rockets you carry.");
  team("cells", ammo(hud::Ammo::cells), "The cells you carry.");
  team(
      "ammo",
      [ch] {
        const hud::Status& s = ch->status;
        if (s.keyed.set)
          return std::to_string(
              std::max(0, s.keyed.ammo[static_cast<size_t>(s.keyed.in_hand & 31)]));
        return std::to_string(s.ammo_for(s.weapon));
      },
      "The ammunition of the weapon in your hand.");
  team("armortype", code("%A"),
       "The armour you wear, in the team's words (tp_name_armortype_*; tp_name_none with none).");
  team(
      "colored_armor",
      [ch] {
        return ch->status.armour_class == hud::ArmourClass::none
                   ? std::string("0")
                   : std::to_string(ch->status.armour);
      },
      "Your armour, 0 with none.");
  team(
      "weapon",
      [&con, ch] {
        int n = 0;
        const std::string w = hand_weapon_word(con, ch->status, n);
        return w.empty() ? word(con, "tp_name_none") : w;
      },
      "The weapon in your hand, in the team's words (tp_name_*).");
  team(
      "weaponnum",
      [&con, ch] {
        int n = 0;
        hand_weapon_word(con, ch->status, n);
        return std::to_string(n);
      },
      "The number key of the weapon in your hand: 1 to 8 (Quake II's, 1 to 11).");
  team(
      "weapons",
      [&con, ch] {
        std::string out;
        const std::string sep = word(con, "tp_name_separator");
        for (const std::string& w : held_weapon_words(con, ch->status)) {
          if (!out.empty()) out += sep;
          out += w;
        }
        return out.empty() ? word(con, "tp_name_none") : out;
      },
      "Every weapon you carry, best first, joined by tp_name_separator.");
  // %b is "word:ammo"; the two halves apart.
  team(
      "bestweapon",
      [&con, ch] {
        const std::string b = fill_team_codes(con, *ch, "%b");
        return b.substr(0, b.rfind(':'));
      },
      "Your best weapon by tp_weapon_order.");
  team(
      "bestammo",
      [&con, ch] {
        const std::string b = fill_team_codes(con, *ch, "%b");
        const size_t at = b.rfind(':');
        return at == std::string::npos ? std::string("0") : b.substr(at + 1);
      },
      "The ammunition of your best weapon.");
  team(
      "powerups",
      [&con, ch] {
        const std::string p = power_words(con, ch->status, word(con, "tp_name_separator"));
        return p.empty() ? word(con, "tp_name_none") : p;
      },
      "The powerups you have, in the team's words (tp_name_none with none).");
  team(
      "colored_powerups", [&con, ch] { return power_words(con, ch->status, ""); },
      "The powerups you have, with no separator.");
  team(
      "colored_short_powerups", [ch] { return power_letters(ch->status); },
      "The powerups you have as letters: q, r, p.");
  team(
      "tp_powerups",
      [&con, ch] {
        const con::Cvar* style = con.cvars().find("tp_poweruptextstyle");
        return style != nullptr && style->number != 0 ? power_letters(ch->status)
                                                      : power_words(con, ch->status, "");
      },
      "The powerups you have, as words or letters by tp_poweruptextstyle.");
  team("need", code("%u"),
       "What you need, in the team's words (health, armour, the ammunition of your weapons).");
  team("location", code("%l"), "The place you stand in, by the map's place names.");
  team("deathloc", code("%d"), "The place you last died in.");
  team("lastloc", code("%L"), "The place you were in a moment ago.");
  team("took", code("%X"), "The last item you picked up.");
  team("tookloc", code("%Y"), "The place of the last item you picked up.");
  team("tookatloc", code("%i"), "The last item you picked up and its place.");
  team("point", code("%x"), "What you point at: a player, an item, or nothing.");
  team("pointloc", code("%y"), "The place of what you point at.");
  team("pointatloc", code("%j"), "What you point at and its place.");
  // The match: $matchstatus disconnected, standby (the server's status) or normal; $team1 and
  // $team2 the first two teams by name ("team1", "team2" when there are not so many).
  team(
      "matchstatus",
      [ch] {
        return !ch->joined                     ? std::string("disconnected")
               : ch->match_status == "standby" ? std::string("standby")
                                               : std::string("normal");
      },
      "disconnected, standby (the server waits for the match) or normal.");
  team(
      "team1", [ch] { return ch->joined ? ch->team1 : std::string("team1"); },
      "The first team by name (with teamplay off, the first player); team1 when there is none.");
  team(
      "team2", [ch] { return ch->joined ? ch->team2 : std::string("team2"); },
      "The second team by name; team2 when there is none.");
  team(
      "ledpoint",
      [&con, ch] {
        fill_team_codes(con, *ch, "%x");  // works out this frame's point
        const Pointed& p = ch->pointed;
        const bool power = p.any && (p.item == "tp_name_quad" || p.item == "tp_name_pent" ||
                                     p.item == "tp_name_ring" || p.item == "tp_name_suit" ||
                                     p.item == "tp_name_flag");
        return word(con, p.any && p.enemy      ? "tp_name_status_red"
                         : p.any && p.teammate ? "tp_name_status_green"
                         : power               ? "tp_name_status_yellow"
                                               : "tp_name_status_blue");
      },
      "A light by what you point at: red an enemy, green a teammate, yellow a powerup, blue else.");
  team(
      "ledstatus",
      [&con, ch] {
        const int count = needed_count(con, ch->status, false);
        return word(con, count == 0   ? "tp_name_status_green"
                         : count == 1 ? "tp_name_status_yellow"
                                      : "tp_name_status_red");
      },
      "A light by what you need: green nothing, yellow one thing, red two or more.");
}

}  // namespace shooters_edge::client
