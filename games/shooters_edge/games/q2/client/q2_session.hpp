// QUAKE II'S SESSION SETTINGS over the shared session (client/window/session.hpp), while it is the
// game loaded (client/window/cvar_layers.cpp registers them in its layer; another game keeps the
// session's defaults): `timescale` and `fixedtime` (every game's `host_framerate` under Quake II's
// name and unit, a scaled synonym: `fixedtime 50` is `host_framerate 0.05`; both cheats, and what
// `fixedtime` set goes back to 0 when cheats go off), `cl_autopause`,
// the read-only state cvars, the downloads and the net channel's switches, `cl_thirdperson_range`
// (cam_dist's spelling, Quake II's 60 behind him), `in_enable` (0: the mouse never taken);
// a mission pack's music found by the digital release's track numbers.
//
// THE MAP'S VERSION: a level that states its map's checksum (configstring 31) is checked against
// the map on disk as it loads (`q2_map_version`): a server's different map drops the game, a
// recording's only warns and plays on.
//
// ge:summary Quake II's session settings over the shared session, and its map's version check
// ge:keywords q2 timescale fixedtime cl_thirdperson_range in_enable
// ge:keywords map-version map-checksum q2_map_version add_q2_session_cvars
// ge:skill console shooter
// ge:test tests/shooters_edge_q2_session_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "console/console.hpp"
#include "shooters_edge/client/window/session.hpp"

namespace shooters_edge::client {

// Quake II's session cvars on `v`, bound to `s` (the read-only ones added, set by the frames).
void add_q2_session_cvars(ge::console::Cvars& v, Session& s);

// "Local map version differs from server: <ours> != <stated>" (`server`; "from demo" else) when
// the map file `file`'s checksum is not the level's `stated` one; "" when they match or it
// states none.
std::string q2_map_version(std::string_view stated, std::span<const uint8_t> file, bool server);

}  // namespace shooters_edge::client
