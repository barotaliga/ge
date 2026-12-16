// THE SESSION ROUND THE GAME PLAYED, EVERY GAME'S: what the window does as a game is joined, its
// maps change and it is left, the game's clock, the camera behind the player and the mouse. The
// names are registered in the classic layer (`add_shared_session_cvars`) and kept when another game
// is loaded; a game module adds its own spellings and settings over the same struct in its layer
// (Quake II's: q2/client/q2_session.hpp), and the defaults below are every other game's.
//
// THE MAP COMMANDS: `cl_beginmapcmd` runs on entering each map, `cl_changemapcmd` as a map is left
// for the next, `cl_disconnectcmd` on leaving the game (each empty by default: nothing run). They
// are how a player records every map (`cl_beginmapcmd "record demo"`). A game is joined while a
// server is joined or this window hosts one; its map is the one the server names.
//
// THE CLOCK: `timescale` (where a game registers it) speeds or slows a game this window runs, over
// the window's `host_framerate` (`session_game_dt`). `autopause` (on, as every game has it; Quake
// II's `cl_autopause` 0 turns it off) holds a game played alone while the console or a menu is up.
//
// THE MOVE RATE ROUNDED: moves go whole milliseconds apart, so a `cl_maxfps` that is not 1000 over
// a whole number of them (120: 8 ms, so 125) is rounded up; set in a game, the player is told
// ("cl_maxfps value 120 is inexact and will be rounded to 125.") unless `cl_warn_on_fps_rounding`
// is 0, and the first time how to turn that off. 0 (the most) never warns.
//
// THE STATE, read-only where a game registers it: `cl_running`, `cl_paused`, `sv_running`,
// `sv_paused` (`kSessionStateNames`).
//
// THE THIRD PERSON, a cheat: `cam_chase` puts the player's own view `cam_dist` units behind his
// eye, turned `cam_chase_angle` degrees round him (view_behind.hpp). Joined or hosted, never while
// he watches another.
//
// THE MOUSE: `m_grab` 0 never takes the mouse while the game is in a window (only covering the
// screen); 1 and 2 take it. A game's own switch (`mouse`: Quake II's `in_enable`) at 0 never takes
// it. THE CLIENT'S PORT: `net_clientport`, the port the client sends from (-1 any free one).
//
// ge:summary The session round the game played: map commands, the clock, the state, the chase view
// ge:keywords session cl_beginmapcmd cl_changemapcmd cl_disconnectcmd auto-record map-change
// ge:keywords timescale cl_autopause cl_maxfps cl_warn_on_fps_rounding fps-rounding cl_running
// ge:keywords cl_paused sv_running sv_paused cam_chase cam_chase_angle cam_dist third-person m_grab
// ge:keywords v_deathcam death-camera
// ge:keywords net_clientport session_step takes_mouse
// ge:skill console shooter
// ge:test tests/shooters_edge_q2_session_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "console/console.hpp"
#include "render/view.hpp"
#include "shooter/brush_hull.hpp"
#include "shooters_edge/client/view_behind.hpp"

namespace shooters_edge::net {
struct Remote;
}  // namespace shooters_edge::net

namespace shooters_edge::client {

struct Listen;

// The read-only state cvars, by bit: running, paused, a server running, that server paused.
inline constexpr const char* kSessionStateNames[4] = {"cl_running", "cl_paused", "sv_running",
                                                      "sv_paused"};

struct Session {
  std::string begin_cmd;       // cl_beginmapcmd
  std::string change_cmd;      // cl_changemapcmd
  std::string disconnect_cmd;  // cl_disconnectcmd
  double timescale = 1;        // timescale: the game's speed
  bool autopause = true;       // cl_autopause: a game played alone waits under the menu
  bool third_person = false;   // cam_chase (a cheat)
  double third_angle = 0;      // cam_chase_angle, degrees round the player
  int death_cam = 0;           // v_deathcam: 0 the classic death view, 1 on the head, 2 turning
  double third_range = 100;    // cam_dist, units behind him (Quake II 60), when `dist` is none
  const ge::console::Cvar* dist = nullptr;  // cam_dist, where the window registered it
  const ge::console::Cvar* up = nullptr;    // cam_up, the same
  // cam_thirdperson, the view from behind the player watched: your own view too while the server
  // allows cheats, as cam_chase (one setting wherever the view rides a player).
  const ge::console::Cvar* watched_behind = nullptr;
  const ge::console::Cvars* cvars = nullptr;  // whether cheats are allowed
  bool warn_fps = true;                       // cl_warn_on_fps_rounding
  uint32_t fps_seen = 0;                      // cl_maxfps's revision when it was last checked
  bool fps_told = false;                      // how to turn the warning off said once
  int grab = 1;                               // m_grab: 0 never in a window, 1 and 2 as ours
  bool mouse = true;          // in_enable: 0 the mouse never taken, so it never looks
  bool remap_tracks = false;  // ogg_remap_tracks (1 once Quake II registers it): take_in.hpp
  // What the last frame saw: in a game, its map ("" while it loads), the state cvars' values.
  bool joined = false;
  std::string map;
  int state = -1;  // the read-only cvars' bits as last set (-1: never)
};

// The map commands, `m_grab` and `net_clientport` on `v`, bound to `s`'s, for every game (the
// caller holds the classic layer).
void add_shared_session_cvars(ge::console::Cvars& v, Session& s);
// The moves a second `cl_maxfps` `fps` gives (held to 10..125, whole milliseconds apart); 0: 0.
int fps_rounded(int fps);
// The warning above, once per change of `cl_maxfps` while in a game (session_step calls it).
void fps_warning(ge::console::Console& con, Session& s);

// The game's step for one frame of `wall` seconds: host_framerate's seconds when set (fixedtime's
// too), else `wall`; times timescale.
double session_game_dt(const Session& s, double host_framerate, double wall);

// One frame: the map commands run on what changed since the last (left the game: the disconnect
// command; another map: the change command; a map entered: the begin command), and the state cvars
// set where they are registered. `map` is "" while one loads. `client_paused` (cl_paused) is
// `paused` unless told: a joined game's menu up, whether or not its server stands for it.
void session_step(ge::console::Console& con, Session& s, bool joined, std::string_view map,
                  bool hosting, bool paused, int client_paused = -1);
// The same off the window's server joined and the game it hosts (`paused`: held this frame, as
// by cl_autopause, or its server paused). `ui_up`: the menu or console is over the game, told
// to a joined server of ours on this machine (`Remote::menu_up`), which stands when nobody else
// is in: then sv_running and sv_paused say so, as for a game hosted here.
void session_frame(ge::console::Console& con, Session& s, net::Remote& remote, const Listen& listen,
                   bool paused, bool ui_up);
// The joined half of it alone, each frame a server is joined (nothing when none is).
void session_joined(ge::console::Console& con, Session& s, net::Remote& remote, bool menu_open);
// Whether the game drawn stands this frame: the hosted game's `pause`, or a joined server of ours
// standing under the menu (its effects and view held with it).
bool game_stands(const net::Remote& remote, const Listen& listen);

// cam_chase on `view`: view_behind by the range and the angle while it is on; the distance
// the camera went back (0: off).
double third_person_view(const Session& s, ge::render::FrameView& view,
                         const ge::shooter::BrushModel* world,
                         std::span<const BehindMover> movers = {});

// Whether the look may take the mouse under `m_grab` (never in a window at 0) and `in_enable`
// (never at 0).
inline bool takes_mouse(const Session& s, bool fullscreen) {
  return s.mouse && (s.grab != 0 || fullscreen);
}

}  // namespace shooters_edge::client
