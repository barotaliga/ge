// The session round the game played: session.hpp.
//
// ge:summary The session round the game played: map commands, the clock, the state, the chase view
// ge:keywords session cl_beginmapcmd session_step fps-rounding third_person_view
// ge:skill console shooter
// ge:test tests/shooters_edge_q2_session_test.cpp
#include "shooters_edge/client/session.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/net/remote.hpp"

namespace shooters_edge::client {

namespace con = ge::console;

namespace {

void run(con::Console& c, const std::string& text) {
  if (text.find_first_not_of(" \t") != std::string::npos) c.append(text, con::Source::local);
}

}  // namespace

void add_shared_session_cvars(con::Cvars& v, Session& s) {
  const struct {
    const char* name;
    const char* help;
    const char* values;
    std::string* field;
  } commands[] = {
      {"cl_beginmapcmd", "Commands run each time you enter a map, such as record.",
       "\"\": none (the default); TEXT: the commands, ; between them", &s.begin_cmd},
      {"cl_changemapcmd", "Commands run each time the game leaves a map for the next.",
       "\"\": none (the default); TEXT: the commands, ; between them", &s.change_cmd},
      {"cl_disconnectcmd", "Commands run each time you leave a game.",
       "\"\": none (the default); TEXT: the commands, ; between them", &s.disconnect_cmd},
  };
  for (const auto& r : commands)
    v.bind({.name = r.name,
            .fallback = "",
            .flags = con::kArchive,
            .help = r.help,
            .kind = con::CvarKind::text,
            .values = r.values},
           r.field);
  // Every game's cfgs set it; a game hosted from the window reads its own (the server's cvars).
  v.add({.name = "developer",
         .fallback = "0",
         .help = "Whether developer lines reach the console.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .values = "0: they are left out (the default); 1 or more: printed",
         .related = "condump"});
  v.bind({.name = "m_grab",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether the game takes the mouse while it is in a window.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "1: it does (the default), as 2; 0: only while it covers the screen",
          .related = "m_release"},
         &s.grab);
  // Yourself seen from behind, in every game (Quake's chase_active, Quake II's cam_chase):
  // a cheat, so a server that allows none keeps you in your own eyes.
  v.bind({.name = "cam_chase",
          .fallback = "0",
          .flags = con::kCheat,
          .help = "Whether you see yourself from behind, only while the server allows cheats.",
          .kind = con::CvarKind::boolean,
          .values = "0: through your own eyes (the default); 1: from behind you"},
         &s.third_person);
  v.bind({.name = "cam_chase_angle",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Where round you the camera sits with cam_chase 1, in degrees.",
          .min = -360,
          .max = 360,
          .values = "0: behind you (the default); 90: to your right; 180: in front, looking back "
                    "at you; -360..360: any angle between"},
         &s.third_angle);
  // The death camera (death_view.hpp): your eyes moved onto your head when you die, in every game
  // and mode. Not a cheat: it shows only where you lie.
  v.bind({.name = "v_deathcam",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "Where your eyes go when you die: the classic view, or onto your head.",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2,
          .values = "0: the classic death view (the default); 1: your eyes move onto your head "
                    "(your body's, or your head when you are gibbed) and stay level, looking at "
                    "your body; 2: the same, turning and tumbling with your head",
          .related = "v_ragdoll"},
         &s.death_cam);
  // The camera's distance behind the player is ours, `cam_dist`, the one a player watched in a
  // demo is seen from too (demo_playback.cpp registers it first, in this layer).
  s.dist = v.find("cam_dist");
  s.up = v.find("cam_up");
  s.watched_behind = v.find("cam_thirdperson");
  s.cvars = &v;
  v.add({.name = "net_clientport",
         .fallback = "-1",
         .help = "The network port your client sends from; a change applies at once.",
         .kind = con::CvarKind::integer,
         .min = -1,
         .max = 65535,
         .values = "-1: any free port (the default); 1..65535: that port",
         .related = "qport"});
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {
      {"cl_changemapcmd", "cl_beginmapcmd cl_disconnectcmd"},
      {"cl_disconnectcmd", "cl_beginmapcmd cl_changemapcmd"},
      {"cl_beginmapcmd", "cl_changemapcmd cl_disconnectcmd"}};
  for (const auto& [word, related] : kRelated)
    if (auto* cvar = v.find(word)) cvar->related = related;
}

int fps_rounded(int fps) {
  if (fps <= 0) return 0;
  const int held = std::clamp(fps, 10, 125);
  return 1000 / (1000 / held);
}

void fps_warning(con::Console& c, Session& s) {
  const con::Cvar* v = c.cvars().find("cl_maxfps");
  if (v == nullptr || v->revision == s.fps_seen) return;
  s.fps_seen = v->revision;
  const int asked = std::clamp(v->integer(), 0, 125);
  const int got = fps_rounded(asked);
  if (!s.warn_fps || asked < 10 || got == asked) return;
  c.print("cl_maxfps value " + std::to_string(asked) + " is inexact and will be rounded to " +
          std::to_string(got) + ".");
  if (!std::exchange(s.fps_told, true))
    c.print("(Set cl_warn_on_fps_rounding to 0 to disable this warning.)");
}

double session_game_dt(const Session& s, double host_framerate, double wall) {
  const double step = host_framerate > 0 ? host_framerate : wall;
  return step * std::max(0.0, s.timescale);
}

void session_step(con::Console& c, Session& s, bool joined, std::string_view map, bool hosting,
                  bool paused, int client_paused) {
  if (!joined) {
    if (s.joined) run(c, s.disconnect_cmd);
    s.joined = false;
    s.map.clear();
  } else {
    if (s.joined && !s.map.empty() && map != s.map) run(c, s.change_cmd);
    if (!map.empty() && map != s.map) run(c, s.begin_cmd);
    s.joined = true;
    s.map = std::string(map);
    fps_warning(c, s);  // in a game: a cl_maxfps changed since it was checked
  }
  const bool held = client_paused < 0 ? paused : client_paused != 0;
  const int state = 1 | (held ? 2 : 0) | (hosting ? 4 : 0) | (hosting && paused ? 8 : 0);
  if (state == s.state) return;
  s.state = state;
  for (int k = 0; k < 4; ++k)
    if (c.cvars().find(kSessionStateNames[k]) != nullptr)
      c.cvars().set(kSessionStateNames[k], (state & (1 << k)) != 0 ? "1" : "0", con::Source::code);
}

void session_joined(con::Console& c, Session& s, net::Remote& remote, bool menu_open) {
  if (!remote.active) return;
  remote.menu_up = menu_open;
  if (remote.own_server) {  // our server on this machine: it stands for the menu
    session_step(c, s, true, remote.demo.state.map, true, remote.standing, menu_open ? 1 : 0);
    return;
  }
  session_step(c, s, true, remote.demo.state.map, false, false);
}

void session_frame(con::Console& c, Session& s, net::Remote& remote, const Listen& listen,
                   bool paused, bool ui_up) {
  if (remote.active) return session_joined(c, s, remote, ui_up);
  remote.menu_up = false;
  const LoadedMap* hosted = listen.server != nullptr ? listen.map.get() : nullptr;
  const bool hosting = hosted != nullptr;
  const std::string& map = hosted != nullptr ? hosted->name : s.map;
  session_step(c, s, hosting, hosting ? map : "", hosting,
               hosting && (paused || listen.server->paused));
}

bool game_stands(const net::Remote& remote, const Listen& listen) {
  return (remote.active && remote.standing) || (listen.server != nullptr && listen.server->paused);
}

double third_person_view(const Session& s, ge::render::FrameView& view,
                         const ge::shooter::BrushModel* world,
                         std::span<const BehindMover> movers) {
  const double range = s.dist != nullptr ? s.dist->number : s.third_range;  // cam_dist
  const double up = s.up != nullptr ? s.up->number : 0;                     // cam_up
  const bool watched = s.watched_behind != nullptr && s.watched_behind->number != 0 &&
                       s.cvars != nullptr && s.cvars->cheats();
  return s.third_person || watched ? view_behind(view, range, s.third_angle, world, movers, up) : 0;
}

}  // namespace shooters_edge::client
