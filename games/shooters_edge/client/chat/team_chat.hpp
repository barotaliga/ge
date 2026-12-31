// TEAM CHAT AND THE GAME'S EVENTS IN A PLAYER'S CONFIG (docs/shooters-edge.md § Configs).
// - **say and say_team** (`add_team_chat`): the line's PERCENT CODES are filled in from the
//   player's own state, then its FUN CHARACTERS become the classic font's glyphs, then it is quoted
//   and sent. `cl_parseSay 0` sends the line as written. `cl_floodprot 1` keeps back a line past
//   four in any four seconds, saying "Flood Protection".
// - **The percent codes** (`fill_team_codes`): `%h` health, `%a` armour, `%A` its class word, `%c`
//   cells, `%w` the weapon in hand and its ammunition (`rl:23`), `%b` the best weapon owned (best
//   first: rockets, lightning, grenades, nails, shotguns) and its ammunition (Quake II's by its own
//   words, `rg`, `bfg`, best first),
//   `%p` `%P` the powerups, `%R` the rune, `%u` what the player needs (team_chat_codes.cpp's fixed
//   limits), `%l` the place the player is in, `%d` where they last died this map, `%L` that place
//   for five seconds after a death and the place now after, `%r` the last place named, `%S` the
//   skin. `%[a]`, `%[h]`, `%[p]` add gold brackets when low (armour under 30, health under 50, a
//   powerup held). `%%` is a `%`;
//   `%<width>X` with `l`, `r` or `c` before the `>` pads or cuts
//   (`%<5r>h`). `%i` the last pickup and where (`ra at quad`), `%X` the pickup, `%Y` its place, all
//   for 15 seconds; `%k` and `%m` the same for five. What the player points at
//   (client/chat/team_point.hpp): `%t` the thing and its place (`quaded enemy at ra`), `%x` the
//   thing,
//   `%y` its place (the player's own when nothing), `%j` the last thing pointed at within
//   15 seconds; `nothing` when there is none. `%q` names the quad. The player counts
//   (`%e %E %o %O %s`) need a server's leave and stay as written. Other letters stay as written.
//   Every word is a fixed name (`rl`, `ga`, `quad`, `at`; `team_word`).
// - **Fun characters** (`fun_characters`): `$[` `$]` the gold brackets, `$0`..`$9` the gold digits,
//   `$G $R $Y $B $W` the five lights, the slider, box, arrowhead, bar and dot glyphs, `$:` a new
//   line, `$xHH` any byte. Outside chat (`chat` false) `^c` puts the next character in the font's
//   coloured half. An unknown pair is left as written.
// - **The events** (`team_frame`, once a frame with the player's state and the map): aliases a
//   player names `f_newmap` (a new map, and every connect or demo), `f_spawn` (its first frame),
//   `f_weaponchange` (the weapon in hand changed), `f_death` and `f_respawn` (health crossing 0),
//   `f_took` (a pickup) and `f_bonusflash` run when the event happens. On a server joined or a
//   recording watched also `f_mapend` (the level's end), `f_countdownstart` (the server's `status`
//   turned to countdown), `f_countdownbreak` (back to standby from it) and `f_flagdeath` in
//   `f_death`'s place when the player died carrying a flag (`carries_flag`). The deaths,
//   `f_respawn` and `f_took` are a team's, run only with a teammate in the game. What fires outside
//   a match has no gate (`hook_event`): `f_demostart`, `f_demoend`, `f_demomatchstart`,
//   `f_focusgained`, the server list's `f_sbrefreshdone` and the spectator's camera
//   `f_trackspectate` and `f_freeflyspectate`; `cfg_load` runs `f_cfgload` after the config it
//   read; `f_start` and `f_exit` are the engine's (console/cfg.hpp).
// - **The canned messages** (`team_message`, the `tp_msg*` commands): `tp_msgreport`, `lost`,
//   `need`, `safe`, `killme`, `help`, `utake`, `enemypwr`, `quaddead`, `getquad`, `getpent` and the
//   one-line set (`yesok`, `nocancel`, `itemsoon`, `waiting`, `slipped`, `replace`, `trick`,
//   `coming`) say the player's state to the team behind their short name (`nick`, else the name's
//   first three letters, then `: `); `tp_msgtook` the last pickup. `tp_msgpoint`
//   names what the player points at; seven others read it too.
// - **`echo`** and `set_ex` fill in the codes and fun characters (`set_ex2` codes only).
// - **The `$` macros** (`$health`, `$location`...) are team_macros.hpp's, added here.
// The lines it prints are a player's: plain words, no next steps.
// ge:summary Team chat in a player's config: percent codes, fun characters, f_ event triggers
// ge:keywords say say_team percent-codes team-message fun-characters f_newmap f_spawn f_death
// ge:keywords f_respawn f_weaponchange cl_parsesay team-word
// ge:keywords gold-brackets event-triggers tp_msgreport tp_msglost
// ge:keywords tp_msgneed tp_msgsafe canned-messages f_cfgload f_demostart f_demoend echo
// ge:keywords nick f_took tp_msgtook pickup took tp_msgpoint
// ge:keywords pointing set_ex set_ex2 set_tp macrolist f_bonusflash cl_floodprot
// ge:keywords flood-protection f_mapend
// ge:keywords f_countdownbreak f_flagdeath f_focusgained f_trackspectate f_freeflyspectate
// ge:keywords f_demomatchstart f_sbrefreshdone carries-flag f_countdownstart
// ge:skill shooter console
// ge:test tests/shooters_edge_team_chat_test.cpp
#pragma once

#include <array>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "shooters_edge/client/chat/place_names.hpp"
#include "shooters_edge/client/chat/team_items.hpp"
#include "shooters_edge/client/chat/team_point.hpp"
#include "shooters_edge/hud/status.hpp"

namespace shooters_edge::client {

struct TeamChat {
  const PlaceNames* places = nullptr;  // %l and the other places (null: someplace)
  // The line `say "..."` or `say_team "..."` sent; false when no game is playing.
  std::function<bool(const std::string& line)> send;
  // Whether a teammate is in the game (null: never), for the team's own events.
  std::function<bool()> teammates;

  // What the codes read, kept by `team_frame`.
  hud::Status status;
  std::string map;          // the map the events were run for
  std::string game;         // q1, qw or q2: the game the last frame was of ("": none)
  double level_from = 0;    // the state's clock when that map's first frame came ($cl_timer)
  double time_limit_s = 0;  // the server's timelimit in seconds (0: none)
  // When each powerup came in a stream that does not count its seconds (-1: not held;
  // game_values.hpp's `stream_powers`).
  std::array<double, hud::kPowers> power_from{-1, -1, -1, -1};
  int64_t bonuses = 0;           // the items taken the server told of, as last seen
  std::string died_at;           // where the player died this map ("": not yet)
  double died_t = -1e9;          // when, the state's clock
  mutable std::string reported;  // %r: the last place a code named
  std::string took;              // the last pickup's word setting ("tp_name_ra"; "": none)
  std::string took_at;           // where it was picked up
  double took_t = -1e9;          // when, the state's clock
  // What the player points at (client/chat/team_point.hpp): this frame's scene (null: nothing in
  // sight), worked out on the frame's first pointing code; the last thing pointed at for `%j`.
  std::function<PointScene()> scene;
  mutable Pointed pointed;
  mutable double pointed_t = -1e9;  // the frame (the state's clock) `pointed` was worked out for
  mutable Pointed last_point;
  mutable double last_point_t = -1e9;
  // WHO HURT THE PLAYER LAST this map, by name as it can be said ("": nobody known), and how many
  // of his blows were looked at (aimed_player.hpp's `hurt_frame`).
  std::string attacker;
  int64_t blows_seen = 0;
  TeamItems items;  // tp_took, tp_pickup, tp_point (client/chat/team_items.hpp)
  // What the server joined or the recording watched said last (team_frame's `state`), for
  // $matchstatus, $team1, $team2 and the match's events.
  std::string match_status;  // the server's `status` ("countdown", "standby", ...)
  std::string team1, team2;  // the first two teams by name (with teamplay off, players)
  // Scripts' match values (game_values.hpp), from the server's state: the player's team ("" none)
  // and how many play on it (`team_size` below), and the mode the server states ("dm", "team",
  // "coop"; "" not told).
  std::string team, mode;
  // When the last lines were sent (cl_floodprot), a ring of ten.
  std::array<double, 10> sent_at{-1e9, -1e9, -1e9, -1e9, -1e9, -1e9, -1e9, -1e9, -1e9, -1e9};
  int sent_next = 0;
  // The numbers and flags, packed together.
  int last_health = 0;        // the health the last frame had
  int last_weapon = -1;       // the weapon in hand (-1: none yet this map)
  int team_size = 0;          // the players on the player's team (scripts' `team_size`)
  int rebreather_s = 0;       // Quake II's timer: the rebreather's seconds left
  int silencer_shots = 0;     // and the silencer's shots left
  bool known = false;         // a frame's state has come
  bool flag = false;          // the player carried a flag (or a key) in the last frame
  bool joined = false;        // a frame came with a state ($matchstatus "disconnected" else)
  bool intermission = false;  // its level has ended
  bool demo = false;          // a recording is played (scripts' `demo`: the window sets it)
};

// The settings the codes read (cl_parseSay, cl_floodprot), registered once: a window registers
// them before the player's config runs, so their saved values are kept.
void add_team_chat_cvars(ge::console::Cvars& cvars);
// The `say`/`say_team` commands and every setting the codes read, on `con` (`chat` outlives it).
void add_team_chat(ge::console::Console& con, TeamChat& chat);

// `text` with its percent codes filled in.
std::string fill_team_codes(const ge::console::Console& con, const TeamChat& chat,
                            std::string_view text);

// `text` with its fun characters made glyphs; `chat` false adds the `^c` rule.
std::string fun_characters(std::string_view text, bool chat);

// The canned message `tp_msg<which>` ("report", "safe", ...) as `say_team` sends it: the short
// name, then the body; "" when it says nothing.
std::string team_message(const ge::console::Console& con, const TeamChat& chat,
                         std::string_view which);

// How many things `s` needs by the `tp_need_*` thresholds (what %u lists), the rocket launcher
// counted only with `rl`.
int needed_count(const ge::console::Console& con, const hud::Status& s, bool rl);
// The weapons `s` holds, best first, in the team's words (Quake II's by its keys); the melee
// weapon last.
std::vector<std::string> held_weapon_words(const ge::console::Console& con, const hud::Status& s);
// The weapon in hand in the team's words, and its number (1..8; Quake II's key) in `number`.
std::string hand_weapon_word(const ge::console::Console& con, const hud::Status& s, int& number);

// A recording started (`f_demostart`) or ended (`f_demoend`): scripts' `demo` set and the event's
// alias queued. A recording that ran to its end (`ran_out`, not stopped by the player) then runs
// the loaded game's `nextdemo` where it has one (Quake III Arena's demo loop): its value, cleared
// first.
void demo_event(ge::console::Console& con, TeamChat& chat, bool start, bool ran_out = false);

// The player's `alias` queued whenever it exists, with no teammate needed: a recording's start, end
// and match start, the window's focus coming back, the spectator's camera locked on a player
// (`f_trackspectate`) or let go of one (`f_freeflyspectate`).
void hook_event(ge::console::Console& con, std::string_view alias);

// Whether the player `state` is of carries a flag: a capture-the-flag flag's glow on him (Quake
// and QuakeWorld's two flag effects, Quake II's two) or, in Team Fortress, a key among his items.
bool carries_flag(const DemoState& state);

// One frame of the player's state on `map` ("" when no level is up): kept for the codes, and
// the events it makes run. `bonuses` counts the items taken the server told of (its `bf`): one
// or more new ones run `f_bonusflash` once.
void team_frame(ge::console::Console& con, TeamChat& chat, const hud::Status& status,
                std::string_view map, int64_t bonuses = 0, const DemoState* state = nullptr);

// The team messages' word or need `name` ("tp_name_rl", "tp_need_health"): the built-in one, or
// a console setting of that name (empty when neither).
std::string team_word(const ge::console::Console& c, std::string_view name);

}  // namespace shooters_edge::client
