// A PLAYER LEFT IDLE IS DROPPED (`sv_idlekick_time`), the same rule for every game's server
// (docs/servers.md § The settings): a seat whose player has done nothing for that many seconds is
// freed, so a full server does not keep slots for players who walked away.
//
// - ACTIVITY: a change in the buttons held or in the move asked (forward, side, up), or a chat
//   line (`say`, `say_team`). Standing still with nothing pressed, or holding the same keys, is
//   idle; a spectator idles as a player does.
// - THE WARNING: with a second number in the value the player is told once, that many seconds
//   before his time is up ("You will be dropped for idling in 30 seconds."); doing anything takes
//   it back, and the next idle spell warns again.
// - MADE A WATCHER: with the word `watch` a player whose time is up is moved to the spectators
//   ("You were moved to the spectators for idling.") where the game has those, and a spectator is
//   then never idle.
// - THE CLOCK is the caller's (the server's own time, s): nothing reads a wall clock, so a session
//   over the simulated network replays to the bit. A watch is a few words a seat, set when the
//   seat is taken (`idle_start`).
// - THE WORDS (`idle_words`): the player dropped is told "You were dropped for idling."; the
//   others "<name> was dropped for idling.".
//
// The rule is `kIdleRules` (an endpoint's, read when the server starts by `idle_settings`); 0 (the
// default) never drops, and one number alone drops with no warning. (The engine's `sv_idlekick` is
// the lobby's other rule: the unready's time.)
//
// ge:summary sv_idlekick_time: a seat that does nothing is warned, then dropped or made a watcher
// ge:keywords sv_idlekick_time idle idling idle-drop afk inactivity idle_start idle_move idle_chat
// ge:keywords idle_check idle_settings idle_words idle-warning made-spectator
// ge:skill net
// ge:test tests/server_idle_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "server/rule_text.hpp"
#include "server/server.hpp"

namespace ge::server {

inline constexpr GameRule kIdleRules[] = {
    {"sv_idlekick_time", "The seconds a player may do nothing before being dropped.", nullptr,
     "0: never (the default); N: that many seconds with no button, move or chat; \"N W\": the "
     "player "
     "is warned W seconds before; \"N W watch\": he is moved to the spectators, not dropped"},
};

struct IdleRule {
  double limit_s = 0;  // 0: never
  double warn_s = 0;   // how long before the limit he is warned (0: not)
  bool watch = false;  // moved to the spectators, not dropped
};

// The rule from `text` onto `out` (empty: what it holds, a game's default), or from `c`'s. False
// with `error`.
bool parse_idle_rule(std::string_view text, IdleRule& out, std::string& error);
inline bool idle_settings(const ServerConfig& c, IdleRule& out, std::string& error) {
  return parse_idle_rule(rule_text(c, "sv_idlekick_time"), out, error);
}

// One seat's watch: when its player last did something, and what he last held and asked.
struct IdleWatch {
  double active_at = 0;
  uint32_t held = 0;    // the buttons and the move, packed
  bool warned = false;  // told in this idle spell
};

inline void idle_start(IdleWatch& w, double now) { w = {now, 0, false}; }

// A command: active when the buttons or the move differ from the last command's.
inline void idle_move(IdleWatch& w, double now, uint32_t buttons, int forward, int side, int up) {
  const auto sign = [](int v) { return v > 0 ? 1u : v < 0 ? 2u : 0u; };
  const uint32_t held = (buttons & 0xffffu) << 6 | sign(forward) << 4 | sign(side) << 2 | sign(up);
  if (held != w.held) {
    w.active_at = now;
    w.warned = false;
  }
  w.held = held;
}

inline void idle_chat(IdleWatch& w, double now) {
  w.active_at = now;
  w.warned = false;
}

enum class IdleVerdict : unsigned char {
  none,
  warn,  // tell him now (once a spell)
  over,  // his time is up: drop him, or with `watch` move him to the spectators
};

// What to do with a seat now; `spectator` its holder only watches.
IdleVerdict idle_check(IdleWatch& w, double now, const IdleRule& rule, bool spectator);

// What the player himself is told on `verdict`, a newline at its end ("" for none).
std::string idle_words(IdleVerdict verdict, const IdleRule& rule);
// What everyone else is told of `name` when his time is up.
std::string idle_notice(std::string_view name, const IdleRule& rule);

}  // namespace ge::server
