// The game's values and functions for scripts (game_values.hpp).
//
// ge:summary Shooter's Edge's game values and functions defined over team chat's state
// ge:keywords game-values game-functions has_weapon can_fire best_weapon scripting
// ge:skill shooter console
// ge:test tests/shooters_edge_team_chat_test.cpp
#include "shooters_edge/client/module/game_values.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "shooters_edge/client/chat/team_macros.hpp"

namespace shooters_edge::client {

namespace {

namespace con = ge::console;

con::ExprValue whole(double v) { return {con::ExprValue::Kind::integer, v, {}}; }

bool one_number(const std::vector<con::ExprValue>& a, const char* name, int& n, std::string& why) {
  if (a.size() != 1) {
    why = std::string(name) + " takes 1 value, the weapon's number";
    return false;
  }
  const con::ExprValue v =
      a[0].kind == con::ExprValue::Kind::text ? con::expr_from_text(a[0].text) : a[0];
  if (v.kind == con::ExprValue::Kind::text) {
    why = std::string(name) + " needs a weapon's number, and \"" + a[0].text + "\" is not one";
    return false;
  }
  n = static_cast<int>(v.num);
  return true;
}

// The weapon on number key `n` carried and, with `shot`, with the ammunition for one shot.
bool weapon_on_key(const hud::Status& s, int n, bool shot) {
  if (s.keyed.set) {  // Quake II's keys
    if (n < 0 || n >= 32) return false;
    return ((shot ? s.keyed.ready : s.keyed.carried) >> n & 1) != 0;
  }
  if (n < 1 || n > 8) return false;
  const auto w = static_cast<hud::Weapon>(n - 1);
  if (!s.has(w)) return false;
  if (!shot || hud::ammo_of(w) == hud::Ammo::none) return true;
  return s.ammo_for(w) >= (w == hud::Weapon::double_shotgun ? 2 : 1);
}

}  // namespace

void stream_powers(TeamChat& chat, const DemoState& s) {
  hud::Status& h = chat.status;
  chat.rebreather_s = 0;
  chat.silencer_shots = 0;
  if (s.protocol == 34) {  // Quake II: the timer's picture and number
    const int icon = s.stats[9], left = s.stats[10];
    const std::string name =
        icon > 0 && static_cast<size_t>(icon) < s.images.size() ? s.images[size_t(icon)] : "";
    const auto is = [&name](std::string_view pic) {
      return name.size() >= pic.size() &&
             name.compare(name.size() - pic.size(), pic.size(), pic) == 0;
    };
    if (is("p_quad")) h.power_s[size_t(hud::Power::damage)] = left;
    if (is("p_invulnerability")) h.power_s[size_t(hud::Power::shield)] = left;
    if (is("p_envirosuit")) h.power_s[size_t(hud::Power::suit)] = left;
    if (is("p_rebreather")) chat.rebreather_s = left;
    if (is("p_silencer")) chat.silencer_shots = left;
    return;
  }
  // Quake's items word: invisibility, invulnerability, the suit, quad damage.
  constexpr int kBits[hud::kPowers] = {524288, 1048576, 2097152, 4194304};
  constexpr double kLasts = 30;
  for (size_t k = 0; k < size_t(hud::kPowers); ++k) {
    if ((s.stats[kStatItems] & kBits[k]) == 0) {
      chat.power_from[k] = -1;
      continue;
    }
    if (chat.power_from[k] < 0) chat.power_from[k] = h.t;
    h.power_s[k] = std::max(0.0, kLasts - (h.t - chat.power_from[k]));
  }
}

void add_game_values(con::Console& con, TeamChat& chat) {
  const TeamChat* ch = &chat;
  const auto team = [&con](std::string_view name, std::function<std::string()> fn,
                           std::string_view help) {
    con.add_macro(name, std::move(fn), con::MacroKind::team, help);
  };
  const auto power = [ch](hud::Power p) {
    return [ch, p] {
      return std::to_string(
          static_cast<int>(std::ceil(ch->status.power_s[static_cast<size_t>(p)])));
    };
  };
  team(
      "armor_type", [ch] { return std::to_string(static_cast<int>(ch->status.armour_class)); },
      "The armour you wear: 0 none, 1 green, 2 yellow, 3 red.");
  team(
      "weapon_num",
      [&con, ch] {
        int n = 0;
        hand_weapon_word(con, ch->status, n);
        return std::to_string(n);
      },
      "The number key of the weapon in your hand: 1 to 8 (Quake II's, 1 to 11).");
  team(
      "dead", [ch] { return std::string(ch->status.dead ? "1" : "0"); },
      "1 while you are dead, else 0.");
  team("frags", [ch] { return std::to_string(ch->status.frags); }, "Your frags.");
  team(
      "players", [ch] { return std::to_string(std::max<size_t>(1, ch->status.board.size())); },
      "The players on the frag board (1 in a game of your own).");
  team(
      "rank",
      [ch] {
        for (size_t i = 0; i < ch->status.board.size(); ++i)
          if (ch->status.board[i].me) return std::to_string(i + 1);
        return std::string("1");
      },
      "Your place on the frag board, 1 the top.");
  // The four powerups by their Quake names; Quake II's invulnerability and environment suit are
  // the same two slots.
  team("quad", power(hud::Power::damage), "Seconds of quad damage left (0 without it).");
  team("pent", power(hud::Power::shield),
       "Seconds of the pentagram of protection left (0 without it).");
  team("ring", power(hud::Power::cloak), "Seconds of the ring of shadows left (0 without it).");
  team("suit", power(hud::Power::suit), "Seconds of the biosuit left (0 without it).");
  team("invuln", power(hud::Power::shield),
       "Quake II: seconds of invulnerability left (0 without it).");
  team("enviro", power(hud::Power::suit),
       "Quake II: seconds of the environment suit left (0 without it).");
  team(
      "rebreather", [ch] { return std::to_string(ch->rebreather_s); },
      "Quake II: seconds of the rebreather left (0 without it).");  // Quake II's seconds
  team(
      "silencer", [ch] { return std::to_string(ch->silencer_shots); },
      "Quake II: the silencer's shots left (0 without it).");  // and shots left
  team("death_location", [ch] { return ch->died_at; }, "The place you last died in.");
  // The body: where the client is told it (a local game, Quake II's stream; QuakeWorld's speed).
  team(
      "speed", [ch] { return std::to_string(static_cast<int>(std::lround(ch->status.speed))); },
      "Your speed along the ground, in units a second.");
  team(
      "in_air", [ch] { return std::string(ch->status.in_air ? "1" : "0"); },
      "1 while your feet are off the ground, else 0.");
  team(
      "crouched", [ch] { return std::string(ch->status.crouched ? "1" : "0"); },
      "Quake II: 1 while you crouch, else 0.");
  team(
      "water_level", [ch] { return std::to_string(ch->status.water_level); },
      "How deep you stand in a liquid: 0 dry, 1 feet, 2 waist, 3 under.");
  const auto in = [ch](int liquid) {
    return [ch, liquid] { return std::string(ch->status.liquid == liquid ? "1" : "0"); };
  };
  team("in_water", in(1), "1 while you are in water, else 0.");
  team("in_slime", in(2), "1 while you are in slime, else 0.");
  team("in_lava", in(3), "1 while you are in lava, else 0.");
  con.add_macro(
      "map", [ch] { return ch->map; }, con::MacroKind::plain,
      "The map being played, by its file name (e1m1).");
  con.add_macro(
      "game", [ch] { return ch->game; }, con::MacroKind::plain,
      "The game: q1 (Quake), qw (QuakeWorld) or q2 (Quake II).");
  con.add_macro(
      "connected", [ch] { return std::string(ch->joined ? "1" : "0"); }, con::MacroKind::plain,
      "1 while a server is joined or a recording is watched, else 0.");
  // The match: a server's state says it; a local game reads its own server's settings.
  team("team", [ch] { return ch->team; }, "Your team (\"\" with teamplay off).");
  team(
      "team_size", [ch] { return std::to_string(ch->joined ? ch->team_size : 1); },
      "The players on your team (1 in a game of your own).");
  // The match's clock: seconds left of the time limit (0 with none; a local game reads its own
  // server's timelimit), and warmup (1 while the server stands by or counts down to the start).
  con.add_macro(
      "time_left",
      [&con, ch] {
        double limit = ch->time_limit_s;
        if (!ch->joined) {
          const con::Cvar* v = con.cvars().find("timelimit");
          limit = v == nullptr ? 0 : std::max(0.0, std::atof(v->value.c_str()) * 60);
        }
        if (limit <= 0 || !ch->known) return std::string("0");
        const double left = limit - (ch->status.t - ch->level_from);
        return std::to_string(left <= 0 ? 0 : static_cast<int>(std::ceil(left)));
      },
      con::MacroKind::plain, "Seconds left of the match's time limit (0 with none).");
  con.add_macro(
      "demo", [ch] { return std::string(ch->demo ? "1" : "0"); }, con::MacroKind::plain,
      "1 while a recording is played, else 0.");
  con.add_macro(
      "warmup",
      [ch] {
        return std::string(ch->match_status == "standby" || ch->match_status == "countdown" ? "1"
                                                                                            : "0");
      },
      con::MacroKind::plain, "1 while the server stands by or counts down to the match, else 0.");
  con.add_macro(
      "mode",
      [&con, ch] {
        if (ch->joined) return ch->mode;
        const auto on = [&con](const char* name) {
          const con::Cvar* v = con.cvars().find(name);
          return v != nullptr && std::atof(v->value.c_str()) != 0;
        };
        return std::string(on("coop")         ? "coop"
                           : on("teamplay")   ? "team"
                           : on("deathmatch") ? "dm"
                                              : "sp");
      },
      con::MacroKind::plain,
      "The kind of game: sp (single player), coop, dm (deathmatch) or team.");

  con.add_game_func(
      "has_weapon",
      [ch](const std::vector<con::ExprValue>& a, con::ExprValue& out, std::string& why) {
        int n = 0;
        if (!one_number(a, "has_weapon", n, why)) return false;
        out = whole(weapon_on_key(ch->status, n, false) ? 1 : 0);
        return true;
      },
      con::MacroKind::team, "n", "1 when you carry the weapon on number key n, else 0.");
  con.add_game_func(
      "can_fire",
      [ch](const std::vector<con::ExprValue>& a, con::ExprValue& out, std::string& why) {
        int n = 0;
        if (!one_number(a, "can_fire", n, why)) return false;
        out = whole(weapon_on_key(ch->status, n, true) ? 1 : 0);
        return true;
      },
      con::MacroKind::team, "n",
      "1 when you carry the weapon on number key n and the ammunition for one shot, else 0.");
  con.add_game_func(
      "ammo",
      [ch](const std::vector<con::ExprValue>& a, con::ExprValue& out, std::string& why) {
        if (a.size() != 1) {
          why = "ammo takes 1 value: shells, nails, rockets or cells";
          return false;
        }
        const std::string kind = con::lower(con::expr_text(a[0]));
        constexpr const char* kKinds[] = {"shells", "nails", "rockets", "cells"};
        for (size_t k = 0; k < 4; ++k)
          if (kind == kKinds[k]) {
            out = whole(ch->status.ammo[k]);
            return true;
          }
        out = whole(0);  // a kind this game has not
        return true;
      },
      con::MacroKind::team, "kind",
      "The ammunition of a kind you carry: ammo('rockets'); the kind quoted ('shells', 'nails', "
      "'rockets', 'cells').");
  con.add_game_func(
      "best_weapon",
      [&con](const std::vector<con::ExprValue>& a, con::ExprValue& out, std::string& why) {
        if (!a.empty()) {
          why = "best_weapon takes no values";
          return false;
        }
        const auto m = con.macros().find("bestweapon");
        out = {con::ExprValue::Kind::text, 0, m == con.macros().end() ? "" : m->second()};
        return true;
      },
      con::MacroKind::team, "", "Your best weapon's ammunition, as $bestweapon picks it.");
}

}  // namespace shooters_edge::client
