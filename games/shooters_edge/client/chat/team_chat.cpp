// The team chat (team_chat.hpp): the fun characters, the commands and settings it adds and each
// frame's watch for what to say.
//
// ge:summary The team chat: its commands and settings, and each frame's watch
// ge:keywords team-chat add_team_chat team_frame fun_characters fun-characters cl_timer f_newmap
// ge:keywords f_spawn f_death f_respawn
// ge:skill shooter console
// ge:test tests/shooters_edge_team_chat_test.cpp
#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/chat/team_macros.hpp"
#include "shooters_edge/client/module/game_values.hpp"

#include "console/cfg.hpp"
#include "console/clock_macros.hpp"
#include "shooters_edge/classic/protocol/wire.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/module/client_module.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <tuple>
#include <utility>
#include "shooters_edge/client/chat/team_chat_internal.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

using namespace detail::team_chat;

namespace {

// What a frame's state says was picked up since the last one: the word setting's name
// ("tp_name_ra"), "" for nothing the team is told of. Read from the stats alone: a powerup's
// time starting, armour at a box's value, a new weapon (the beam gun first), the big health, a
// rune, then rockets, cells or several kinds of ammunition at once (a pack).
std::string picked_up(const hud::Status& was, const hud::Status& now) {
  const std::pair<hud::Power, const char*> kPowers[] = {{hud::Power::damage, "tp_name_quad"},
                                                        {hud::Power::shield, "tp_name_pent"},
                                                        {hud::Power::cloak, "tp_name_ring"},
                                                        {hud::Power::suit, "tp_name_suit"}};
  for (const auto& [p, name] : kPowers)
    if (!was.powered(p) && now.powered(p)) return name;
  if (now.armour > was.armour) {
    if (now.armour == 100) return "tp_name_ga";
    if (now.armour == 150) return "tp_name_ya";
    if (now.armour == 200) return "tp_name_ra";
  }
  for (int d = 8; d >= 3; --d)
    if (!owns(was, d) && owns(now, d)) return weapon_name(d);
  if (now.health > 100 && now.health - was.health > 25) return "tp_name_mh";
  for (int k = 0; k < 4; ++k)
    if ((now.runes & (1u << k)) != 0 && (was.runes & (1u << k)) == 0)
      return k == 0   ? "tp_name_rune1"
             : k == 1 ? "tp_name_rune2"
             : k == 2 ? "tp_name_rune3"
                      : "tp_name_rune4";
  int kinds = 0;
  for (size_t k = 0; k < now.ammo.size(); ++k) kinds += now.ammo[k] > was.ammo[k] ? 1 : 0;
  if (kinds >= 2) return "tp_name_backpack";
  if (now.ammo[2] > was.ammo[2]) return "tp_name_rockets";
  if (now.ammo[3] > was.ammo[3]) return "tp_name_cells";
  return {};
}

// The fun pairs: the letter after a `$` and the glyph of the game's font it stands for (the
// coloured dots, the bar's pieces, the brackets, the arrows); `$$` and `$^` are the signs
// themselves. A digit is the font's second set of digits (`kFunDigits` on).
struct FunPair {
  char letter;
  int glyph;
};

constexpr FunPair kFunPairs[] = {
    {'\\', 0x0D}, {':', 0x0A}, {'[', kGoldOpen}, {']', kGoldClose}, {'G', 0x86}, {'R', 0x87},
    {'Y', 0x88},  {'B', 0x89}, {'W', 0x84},      {'(', 0x80},       {'=', 0x81}, {')', 0x82},
    {'a', 0x83},  {'b', 0x8B}, {'c', 0x8D},      {'d', 0x8D},       {'<', 0x1D}, {'-', 0x1E},
    {'>', 0x1F},  {',', 0x1C}, {'.', 0x9C},      {'$', '$'},        {'^', '^'},
};

constexpr int kFunDigits = 0x12;

// The glyph a fun pair selects, -1 when `ch` after a `$` names none.
int fun_glyph(char ch) {
  if (ch >= '0' && ch <= '9') return kFunDigits + (ch - '0');
  for (const FunPair& pair : kFunPairs)
    if (pair.letter == ch) return pair.glyph;
  return -1;
}

double number_text_of(const std::string& t) {
  double x = 0;
  return con::parse_number(t, x) ? x : 0;
}

std::string server_info(const DemoState& s, std::string_view key) {
  for (const auto& [k, v] : s.serverinfo)
    if (k == key) return v;
  return {};
}

constexpr const char* kCanned[] = {"report",  "lost",  "enemypwr", "quaddead", "getquad", "getpent",
                                   "took",    "point", "need",     "safe",     "killme",  "utake",
                                   "help",    "yesok", "nocancel", "itemsoon", "waiting", "slipped",
                                   "replace", "trick", "coming"};

// cl_floodprot: false when the line may go, else true (and nothing is kept). At most kFloodLines
// lines in any kFloodSeconds seconds, a little slack on the window (what servers allow).
constexpr int kFloodLines = 4;
constexpr double kFloodSeconds = 4;
bool flooding(const con::Console& c, TeamChat& chat) {
  const double now =
      std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  const int most = kFloodLines;
  const double window = kFloodSeconds;
  if (number(c, "cl_floodprot") > 0) {
    const double nth = chat.sent_at[static_cast<size_t>((chat.sent_next + 10 - most) % 10)];
    if (now - nth < 1.02 * window) return true;
  }
  chat.sent_at[static_cast<size_t>(chat.sent_next)] = now;
  chat.sent_next = (chat.sent_next + 1) % 10;
  return false;
}

}  // namespace

std::string fun_characters(std::string_view text, bool chat) {
  std::string out;
  out.reserve(text.size());
  for (size_t i = 0; i < text.size(); ++i) {
    const char ch = text[i];
    if (ch == '$' && i + 1 < text.size()) {
      const char next = text[i + 1];
      if (next == 'x') {
        const int hi = i + 2 < text.size() ? ge::classic::protocol::hex_value(text[i + 2]) : -1;
        const int lo = i + 3 < text.size() ? ge::classic::protocol::hex_value(text[i + 3]) : -1;
        if (hi >= 0 && lo >= 0) {
          const int b = hi * 16 + lo;
          out += b == 0 ? ' ' : static_cast<char>(b);
          i += 3;
          continue;
        }
      } else if (const int g = fun_glyph(next); g >= 0) {
        out += static_cast<char>(g);
        ++i;
        continue;
      }
    } else if (!chat && ch == '^' && i + 1 < text.size() && text[i + 1] != ' ') {
      out += static_cast<char>(static_cast<unsigned char>(text[i + 1]) | 0x80u);
      ++i;
      continue;
    }
    out += ch;
  }
  return out;
}

// Before the player's config runs (the window calls it ahead of add_team_chat): a saved value of
// a setting no one has registered yet is left out of the config as gone.
void add_team_chat_cvars(con::Cvars& v) {
  v.add({.name = "cl_parseSay",
         .fallback = "1",
         .flags = con::kArchive,
         .help = "Whether the % codes in what you say, such as %h for your health, are filled in.",
         .kind = con::CvarKind::boolean,
         .values = "0: left as typed; 1: filled in (the default)"});
  v.add({.name = "cl_floodprot",
         .fallback = "0",
         .flags = con::kArchive,
         .help = "Whether you are kept from sending more chat than a server allows.",
         .kind = con::CvarKind::number,
         .min = 0,
         .values = "0: no check (the default); 1..N: held to 4 lines in 4 seconds"});
}

void add_team_chat(con::Console& c, TeamChat& chat) {
  add_team_macros(c, chat);  // $health, $bestweapon, $location and the rest (team_macros.hpp)
  add_game_values(c,
                  chat);  // health in an expression, has_weapon(7) and the rest (game_values.hpp)
  add_item_commands(c, chat.items);
  // The player's figures as macros for binds, draw and say: $cl_health, $cl_armor, $cl_ammo (the
  // weapon in hand's), and $cl_mapname, as the last frame's state had them; the figures are team
  // macros (console.hpp).
  c.add_macro(
      "cl_health", [&chat] { return std::to_string(chat.status.health); }, con::MacroKind::team,
      "Your health, as the last frame had it.");
  c.add_macro(
      "cl_armor", [&chat] { return std::to_string(chat.status.armour); }, con::MacroKind::team,
      "Your armour, as the last frame had it.");
  c.add_macro(
      "cl_ammo", [&chat] { return std::to_string(chat.status.ammo_for(chat.status.weapon)); },
      con::MacroKind::team, "The ammunition of the weapon in your hand, as the last frame had it.");
  c.add_macro(
      "cl_mapname", [&chat] { return chat.map; }, con::MacroKind::plain,
      "The map being played, by its file name.");
  // $cl_timer: the level's time, "4:05" ("0:00" before a level).
  c.add_macro(
      "cl_timer",
      [&chat] {
        return con::level_clock(chat.map.empty() || !chat.known ? 0
                                                                : chat.status.t - chat.level_from);
      },
      con::MacroKind::plain, "The level's time, as 4:05 (0:00 before a level).");
  add_team_chat_cvars(c.cvars());
  for (const char* cmd : {"say", "say_team"})
    c.add_command(cmd,
                  std::string(cmd) + " <words>: " +
                      (std::string_view(cmd) == "say"
                           ? "Says the words to everyone, filling in the % codes."
                           : "Says the words to your team, filling in the % codes."),
                  [&chat](con::Console& con, const con::Args& a) {
                    std::string text = a.rest(0);
                    if (text.size() >= 2 && text.front() == '"' && text.back() == '"')
                      text = text.substr(1, text.size() - 2);
                    if (text.empty()) return;
                    if (on(con, "cl_parseSay")) text = fill_team_codes(con, chat, text);
                    text = fun_characters(text, true);
                    if (flooding(con, chat)) {
                      con.print("Flood Protection");
                      return;
                    }
                    const std::string line = a[0] + " \"" + text + "\"";
                    if (!chat.send || !chat.send(line))
                      con.print("You need to be in a game to talk.");
                  });
  // What each canned message says, for its help.
  static constexpr std::pair<const char*, const char*> kCannedHelp[] = {
      {"report", "Reports to your team what you have and where you are."},
      {"lost", "Tells your team you lost, with what you had and where."},
      {"enemypwr", "Tells your team an enemy has a power-up, with what you have and where."},
      {"quaddead", "Tells your team the quad carrier is dead, with what you have and where."},
      {"getquad", "Tells your team to get the quad, with what you have and where."},
      {"getpent", "Tells your team to get the pentagram, with what you have and where."},
      {"took", "Tells your team what you just took, with what you have and where."},
      {"point", "Tells your team what you point at, with what you have and where."},
      {"need", "Tells your team what you need, from what you have and where."},
      {"safe", "Tells your team your place is safe, with what you have and where."},
      {"killme", "Asks your team to kill you for your items, with what you have and where."},
      {"utake", "Tells your team to take the item, with what you have and where."},
      {"help", "Asks your team for help, with what you have and where."},
      {"yesok", "Answers your team yes, with what you have and where."},
      {"nocancel", "Takes back what you last told your team."},
      {"itemsoon", "Tells your team an item is about to come back, with what you have and where."},
      {"waiting", "Tells your team you are waiting, with what you have and where."},
      {"slipped", "Tells your team an enemy slipped past, with what you have and where."},
      {"replace", "Tells your team to take your place, with what you have and where."},
      {"trick", "Tells your team you are going for a trick jump, with what you have and where."},
      {"coming", "Tells your team you are coming, with what you have and where."},
  };
  static_assert(std::size(kCannedHelp) == std::size(kCanned));
  for (const auto& [which, what] : kCannedHelp)
    c.add_command(std::string("tp_msg") + which, std::string("tp_msg") + which + ": " + what,
                  [&chat, w = std::string(which)](con::Console& con, const con::Args&) {
                    const std::string line = team_message(con, chat, w);
                    if (!line.empty()) con.append("say_team \"" + line + "\"");
                  });
  // `echo` fills in the codes and the glyphs too, `^c` included.
  c.add_command("echo",
                "echo <words>: Prints the words with one space between each, filling in the % "
                "codes and $[ glyphs.",
                [&chat](con::Console& con, const con::Args& a) {
                  std::string text;
                  for (size_t i = 1; i < a.size(); ++i) text += (i > 1 ? " " : "") + a[i];
                  if (on(con, "cl_parseSay")) text = fill_team_codes(con, chat, text);
                  con.print(fun_characters(text, false));
                });
  c.set_command_related("echo", "_echo cl_parsesay");
  // `set_ex` sets a cvar to its value with the codes and fun characters filled in, as `echo`
  // prints it; `set_ex2` leaves the fun characters as written. `set_tp` sets only a teamplay
  // setting (`tp_`), the one `set` a strict ruleset lets a team's script run.
  for (const bool fun : {true, false}) {
    c.add_command(
        fun ? "set_ex" : "set_ex2",
        fun ? "set_ex <name> <value>: Sets the setting with the % codes and $[ glyphs filled in."
            : "set_ex2 <name> <value>: Sets the setting with the % codes filled in and $[ glyphs "
              "as written.",
        [&chat, fun](con::Console& con, const con::Args& a) {
          if (a.size() < 3) {
            con.error(a[0] + " needs a name and a value", "");
            return;
          }
          std::string text = a[2];
          for (size_t i = 3; i < a.size(); ++i) text += " " + a[i];
          if (on(con, "cl_parseSay")) text = fill_team_codes(con, chat, text);
          if (fun) text = fun_characters(text, false);
          const auto r = con.cvars().set(a[1], text, a.source, true);
          const std::string why = con::set_result_text(r, con::lower(a[1]));
          if (!why.empty()) con.error(why, "");
        });
  }
  c.add_command("macrolist", "macrolist: Lists every $ word and what it is filled in with now.",
                [](con::Console& con, const con::Args&) {
                  const std::vector<std::string> names = con.macro_names();
                  for (const std::string& n : names) con.print("$" + n);
                  con.print(std::to_string(names.size()) + " in all");
                });
  c.set_command_related("macrolist", "draw");
  c.add_command("set_tp", "set_tp <name> <value>: Sets a teamplay setting.",
                [](con::Console& con, const con::Args& a) {
                  if (a.size() < 3) {
                    con.error("set_tp needs a name and a value", "");
                    return;
                  }
                  const std::string name = con::lower(a[1]);
                  if (!name.starts_with("tp_") || con.cvars().find(name) == nullptr) {
                    con.error(name + " is not a teamplay setting", "");
                    return;
                  }
                  std::string value = a[2];
                  for (size_t i = 3; i < a.size(); ++i) value += " " + a[i];
                  const auto r = con.cvars().set(name, value, a.source);
                  const std::string why = con::set_result_text(r, name);
                  if (!why.empty()) con.error(why, "");
                });
  // `cfg_load` runs the player's `f_cfgload` after the config, an alias it defines included.
  if (const auto it = c.commands().find("cfg_load"); it != c.commands().end()) {
    con::CommandFn load = it->second.fn;
    c.add_command("cfg_load", it->second.help, [load](con::Console& con, const con::Args& a) {
      std::string file = a.size() > 1 ? a[1] : std::string(con::kConfigFile);
      if (std::filesystem::path(file).extension().empty()) file += ".cfg";
      std::string text;
      if (con.read_file(file, text)) con.insert("if_exists alias f_cfgload f_cfgload");
      load(con, a);
    });
    c.set_command_related("cfg_load", "cfg_save exec");
  }
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {
      {"tp_msgcoming", "tp_msgreport tp_msgwaiting say_team"},
      {"tp_msgenemypwr", "tp_msgreport tp_msgquaddead"},
      {"tp_msggetpent", "tp_msggetquad"},
      {"tp_msggetquad", "tp_msggetpent tp_msgquaddead"},
      {"tp_msghelp", "tp_msgreport tp_msgcoming"},
      {"tp_msgitemsoon", "tp_msgtook"},
      {"tp_msgkillme", "tp_msgreplace"},
      {"tp_msglost", "tp_msgreport"},
      {"tp_msgneed", "tp_msgreport"},
      {"tp_msgnocancel", "tp_msgyesok"},
      {"tp_msgpoint", "tp_point"},
      {"tp_msgquaddead", "tp_msggetquad"},
      {"tp_msgreplace", "tp_msgkillme"},
      {"tp_msgreport", "tp_msglost tp_msgsafe say_team"},
      {"tp_msgsafe", "tp_msgreport"},
      {"tp_msgslipped", "tp_msgreport"},
      {"tp_msgtook", "tp_took"},
      {"tp_msgtrick", "tp_msgcoming"},
      {"tp_msgutake", "tp_msgtook"},
      {"tp_msgwaiting", "tp_msgcoming"},
      {"tp_msgyesok", "tp_msgnocancel"},
      {"cl_parsesay", "say say_team"}};
  for (const auto& [word, related] : kRelated) c.set_related(word, related);
}

void team_frame(con::Console& c, TeamChat& chat, const hud::Status& status, std::string_view map,
                int64_t bonuses, const DemoState* state) {
  chat.joined = state != nullptr;
  // The game, for scripts' `game`: the stream's own (QuakeWorld's protocol 28 says `qw`, though
  // Quake's module reads it; Quake II's 34 `q2`), else the module reading it, else the game loaded.
  std::string stream;
  if (state != nullptr)
    stream = state->protocol == 34      ? "q2"
             : state->protocol == 28    ? "qw"
             : state->module != nullptr ? state->module->id
                                        : "";
  if (!stream.empty())
    chat.game = std::move(stream);
  else if (const con::Cvar* base = c.cvars().find("fs_basegame"); base != nullptr)
    chat.game = base->value;
  // A strict ruleset's match keeps the events that would script a reaction quiet (triggers_quiet).
  const bool quiet = c.triggers_quiet();
  if (bonuses > chat.bonuses && !quiet) run_alias(c, "f_bonusflash");  // whether it flashes or not
  chat.bonuses = bonuses;
  // A team's event: asked only when one happens, since finding a teammate reads the board.
  const auto team = [&] { return !quiet && (chat.teammates && chat.teammates()); };
  if (map.empty()) return;
  if (map != chat.map) {  // a new map: what was remembered goes, f_newmap then its first frame
    chat.map = std::string(map);
    chat.level_from = status.t;
    chat.known = false;
    chat.last_weapon = -1;
    chat.died_at.clear();
    chat.attacker.clear();
    chat.died_t = -1e9;
    chat.flag = false;
    chat.reported.clear();
    chat.took.clear();
    chat.intermission = false;
    run_alias(c, "f_newmap");
  }
  if (state != nullptr) {  // the match's events: the level's end, the countdown begun or broken
    if (state->intermission && !chat.intermission) run_alias(c, "f_mapend");
    chat.intermission = state->intermission;
    std::string now = server_info(*state, "status");
    for (char& ch : now) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (now != chat.match_status) {
      if (now == "countdown") run_alias(c, "f_countdownstart");
      if (now == "standby" && chat.match_status == "countdown") run_alias(c, "f_countdownbreak");
      chat.match_status = now;
    }
    // $team1 and $team2: the players' distinct teams (their names with teamplay off), in order
    // whatever their case and colour.
    const bool teams = number_text_of(server_info(*state, "teamplay")) != 0;
    std::vector<std::string> sides;
    for (size_t k = 0; k < state->names.size(); ++k) {
      if (state->names[k].empty() || state->spectator[k]) continue;
      const std::string& side = teams ? state->teams[k] : state->names[k];
      if (!side.empty() && std::find(sides.begin(), sides.end(), side) == sides.end())
        sides.push_back(side);
    }
    const auto key = [](const std::string& t) {
      std::string k;
      for (const char ch : t)
        k += static_cast<char>(std::tolower(static_cast<unsigned char>(ch) & 0x7f));
      return k;
    };
    std::sort(sides.begin(), sides.end(),
              [&key](const std::string& a, const std::string& b) { return key(a) < key(b); });
    chat.team1 = sides.size() > 0 ? sides[0] : "team1";
    chat.team2 = sides.size() > 1 ? sides[1] : "team2";
    // The player's own team and its size, and the mode (scripts' `team`, `team_size`, `mode`).
    const size_t me = static_cast<size_t>(std::clamp(state->player, 0, 31));
    chat.team = teams ? state->teams[me] : std::string();
    chat.team_size = 0;
    for (size_t k = 0; k < state->names.size(); ++k) {
      if (state->names[k].empty() || state->spectator[k]) continue;
      if (teams ? key(state->teams[k]) == key(chat.team) : k == me) ++chat.team_size;
    }
    const bool coop = number_text_of(server_info(*state, "coop")) != 0;
    chat.mode = coop ? "coop" : teams ? "team" : "dm";
    chat.time_limit_s = std::max(0.0, number_text_of(server_info(*state, "timelimit")) * 60);
  }
  const bool first = !chat.known;
  const int was_health = chat.last_health;
  // A flag carried now or in the last frame: the server may drop it in the frame of the death.
  const bool flag_now = state != nullptr && carries_flag(*state);
  const bool had_flag = chat.flag || flag_now;
  const bool watching = state != nullptr && state->player >= 0 && state->player < 32 &&
                        state->spectator[static_cast<size_t>(state->player)];
  chat.flag = flag_now;
  const std::string took = first || was_health <= 0 || status.health <= 0
                               ? std::string()
                               : picked_up(chat.status, status);
  chat.status = status;
  if (state != nullptr) stream_powers(chat, *state);  // the powerups' seconds, scripts' values
  // tp_took or tp_pickup: remembered for the codes; tp_took alone runs f_took (team_items.hpp).
  const int dm = took.empty() || !chat.scene ? 1 : chat.scene().deathmatch;
  if (!took.empty() &&
      (item_counts(chat.items.took, took, dm) || item_counts(chat.items.pickup, took, dm))) {
    chat.took = took;
    chat.took_at = here(c, chat);
    chat.took_t = status.t;
    if (item_counts(chat.items.took, took, dm) && team()) run_alias(c, "f_took");
  }
  chat.known = true;
  chat.last_health = status.health;
  if (first) {
    run_alias(c, "f_spawn");
  } else if (was_health > 0 && status.health <= 0) {
    chat.died_at = here(c, chat);
    chat.died_t = status.t;
    chat.reported = chat.died_at;
    // f_flagdeath in f_death's place when a flag went down with the player (never a spectator's).
    if (team()) run_alias(c, had_flag && !watching ? "f_flagdeath" : "f_death");
  } else if (was_health <= 0 && status.health > 0) {
    if (team()) run_alias(c, "f_respawn");
  }
  const int weapon = static_cast<int>(status.weapon);
  if (weapon != chat.last_weapon) {
    chat.last_weapon = weapon;
    run_alias(c, "f_weaponchange");
  }
}

}  // namespace shooters_edge::client
