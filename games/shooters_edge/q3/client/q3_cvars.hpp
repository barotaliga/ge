// QUAKE III ARENA'S OWN SETTINGS: its layer of the window's cvars while it is the game loaded
// (client_module.hpp's `add_cvars`). Today the HUD's switches, under the game's own names, bound
// to its screen (q3_game_screen.hpp): what is drawn (`cg_drawstatus`,
// `cg_drawicons`, `cg_draw3dicons`, `cg_drawtimer`, `cg_drawfps`, `cg_drawattacker`,
// `cg_drawammowarning`, `cg_drawrewards`), the crosshair (`cg_drawcrosshair`, `cg_crosshairhealth`;
// its size and place are the shared crosshair_size, crosshair_x and crosshair_y) and how long a
// centred message stays
// (`cg_centertime`); and its effect switches (`com_blood`, `cg_gibs`), bound to the picture's.
// Every name is the game's own, so none meets another layer's.
//
// ge:summary Quake III Arena's own settings: the HUD's switches under the game's names
// ge:keywords vstr setting_run add_q3_config_names snaps handicap color1 com_maxfps s_volume
// ge:keywords q3 cvars add_q3_cvars cg_drawstatus cg_drawicons cg_draw3dicons
// ge:keywords cg_drawtimer cg_drawfps cg_drawattacker cg_drawammowarning cg_drawrewards
// ge:keywords cg_drawcrosshair cg_crosshairsize cg_crosshairx cg_crosshairy crosshair_size
// ge:keywords q3_key_spelling joy1 aux1 hex-key-name r_mode r_gamma r_intensity modelist
// ge:keywords cl_mouseaccel s_initsound con_notifytime timegraph debuggraph graphheight
// ge:skill console shooter
// ge:test tests/shooters_edge_q3_game_screen_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "console/console.hpp"
#include "console/view.hpp"
#include "shooters_edge/classic/app/q3_fx_switches.hpp"
#include "shooters_edge/q3/client/q3_game_screen.hpp"
#include "shooters_edge/q3/defs/q3_view.hpp"

namespace shooters_edge::client {

struct GameBindings;
struct GameCvarValues;

// The HUD's switches on `v`, bound to `screen`'s.
void add_q3_hud_cvars(ge::console::Cvars& v, Q3GameScreen& screen);

// `tell_target`, `tell_attacker` and `tcmd` on `c`: a line or an order for the player the HUD's
// `memory` saw under the crosshair, or who last hurt the player (q3_hud_feed.hpp). With a console
// `view`, the chat lines to those two too: `messagemode3` (our `chat_target`) and `messagemode4`
// (`chat_attacker`), sent as `tell <client> "<text>"`.
void add_q3_target_commands(ge::console::Console& c, const hud::Q3HudMemory& memory,
                            ge::console::ConsoleView* view = nullptr);

// The in-game pages' lines over the match joined (q3/hud/q3_roster.hpp): `kickbot <bot>` sends a
// bot away through the server this machine started (`hostline clientkick <slot>`), `teamorder <who>
// <order>` says an order in team chat as the bots understand it.
void add_q3_roster_commands(ge::console::Console& c);
// vminfo and vmprofile over the modules the window hosts (q3_vm_window.cpp); `screen` the game's
// screen whose mod client game they read (null: none).
void add_q3_vm_words(ge::console::Console& c, Q3GameScreen* screen);

// The effect switches on `v`, bound to `on` (shooters_edge/classic/app/q3_fx_switches.hpp).
void add_q3_fx_cvars(ge::console::Cvars& v, ge::classic::Q3FxSwitches& on);
// The renderer's settings over the map's picture (q3_cvars_map.cpp): r_znear, r_novis, r_nocull,
// r_lockpvs, r_drawworld, r_nocurves, r_showcluster, r_inGameVideo, the light's overbright bits
// and r_lodCurveError.
void add_q3_map_cvars(ge::console::Cvars& v, ge::classic::Q3FxSwitches& on);

// The view's motion as the player sets it (`cg_runpitch`, `cg_runroll`, `cg_bobup`, `cg_bobpitch`,
// `cg_bobroll`; q3/defs/q3_view.hpp), bound on `v` by `add_q3_view_cvars` with the reader's
// switches (`Q3PlaySwitches`).
ge::classic::Q3ViewFeel& q3_view_feel();
void add_q3_view_cvars(ge::console::Cvars& v);

// Quake III Arena's row's add_cvars.
// The names a config written for the game uses, while it is the game loaded: its spellings of
// settings ours has (`cl_freelook`, `rconpassword`, `r_fullscreen`, `r_swapinterval`,
// `r_dynamiclight`, `s_volume`, `s_musicvolume`, `com_maxfps`, `cl_mouseAccel`, `s_initsound`,
// `con_notifytime`, the debug graph's `timegraph`, `debuggraph` and `graph*`, the server list's
// `ui_browserShowFull` and `ui_browserShowEmpty`), the mouse's speed at the game's default, what a
// join tells a server of the player (`snaps`, `handicap`, `color1`, `color2`), `vstr` (a setting's
// value run as commands), `+scores` (the scoreboard's key), `+button2` (the held item's use) and
// `+button3` (the gesture).
void add_q3_config_names(ge::console::Console& c);

// The game's speed in a game this window hosts, as the game spells it: `timescale` (game time a
// second of the wall's) and `fixedtime` (game time a frame, in ms), cheats. The window's own server
// runs the match (`hostdedicated`), so each change is told to it (`hostline timescale <n>`); a
// server elsewhere is not the player's to speed up.
void add_q3_game_speed(ge::console::Console& c);
// `s_doppler`: how strongly a moving sound's pitch shifts as it nears or leaves you (1 the game's
// default, 0 off), heard through its adapter (q3_adapter.cpp). One for the program.
float& q3_doppler_strength();

// The camera seen from behind circling the player (`cg_cameraOrbit` degrees every
// `cg_cameraOrbitDelay` ms, a cheat) and `startOrbit`, which sets it going or stops it while
// `developer` is on; `q3_orbit_step` turns the camera at the frame's game time `time_ms`, `next_ms`
// the time of its next step.
void add_q3_orbit(ge::console::Console& c);
void q3_orbit_step(ge::console::Cvars& v, int time_ms, int& next_ms);

// The game's numbered buttons the window holds, bit n for `+button<n>` (3 the gesture, 4 the
// walk, 5..10 the team's orders, 11..14 free for a mod): every join's moves carry them, and one
// pressed and let go between two moves still reaches the next. One for the program, as the
// keyboard is.
struct Q3HeldButtons {
  int32_t held = 0;     // down now
  int32_t pressed = 0;  // went down since the last move was made
};
Q3HeldButtons& q3_held_buttons();

// `cg_forceModel`: every player drawn as one figure (q3_demo_play.cpp's reader writes it).
bool& q3_force_figures();

// What the match's reader leaves out or keeps longer, as the player sets it (q3_demo_play.cpp):
// `cg_railTrailTime`, `cg_footsteps`, `cg_teamChatsOnly`. One for the program.
struct Q3PlaySwitches {
  int32_t rail_ms = 400;         // how long a rail's line stays
  bool footsteps = true;         // steps, splashes and strokes heard
  bool team_chats_only = false;  // only the team's lines printed
  // A bullet's tracer: the share of bullets drawn with one, its length and half width, units.
  float tracer_chance = 0.4f, tracer_length = 100, tracer_width = 1;
  bool debug_events = false;  // each event printed as it is played
  // cg_smoothClients: players the server sends moving on are drawn along their line, and on past
  // the newest frame for a moment when the next is late; off, each where it was sent.
  bool smooth_clients = false;
};
Q3PlaySwitches& q3_play_switches();

// The game's spellings of keys ours names otherwise (console/binds.hpp's GameKeyNames): `joy1`
// to `joy12` the pad's buttons (a b x y, the bumpers, back and start, the sticks, the triggers),
// `aux1` to `aux4` its hat (up, right, down, left), and `0x` with two hex digits the key with
// that number; "" for one ours has no key for (the further joystick and auxiliary buttons).
std::string q3_key_spelling(std::string_view part);

// The game's line for a press of `key` (ours, normalized) that no bind takes, or "" where the game
// says nothing: it speaks only of its buttons numbered from 200 up, of ours the pad's hat (AUX1 to
// AUX4).
std::string q3_unbound_line(std::string_view key);

void add_q3_cvars(ge::console::Console& c, GameCvarValues& v, const GameBindings& b);

}  // namespace shooters_edge::client
