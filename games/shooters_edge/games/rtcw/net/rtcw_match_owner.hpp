// WHAT THE OWNER OF A MATCH'S SERVER KEEPS AND TYPES, over the kit's settings and console lines
// (gen3/server_settings.hpp, server_desk.hpp, masters.hpp) with Return to Castle Wolfenstein's own
// defaults and words:
//
// - A silent client is let go after 240 seconds; the masters know the game as "Wolfenstein-1", and
//   are told once more when it closes.
// - One removed reads "player kicked", from the console and by a vote alike.
// - The short answer to a browser says the program ("wolfmp"), which its own lists ask for, and
//   what they filter on: friendly fire, limited lives, sides that hold.
// - Players' packs are checked and the ones they lack sent, at 42000 bytes a second at most
//   (rtcw_packs.hpp); `sv_allowdownload` holds at once, `sv_pure` from the next map.
// - `sv_floodprotect` holds only the words that may wait (`ServerConfig::words`).
//
// ge:summary Return to Castle Wolfenstein's match server: its owner's settings, lines and masters
// ge:keywords rtcw match server-settings sv_timeout sv_lanforcerate rcon masters heartbeat flatline
// ge:keywords wolfmp info-answer sv_fps sv_floodprotect match-owner
// ge:skill net console
// ge:test tests/rtcw_match_owner_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "console/cvar.hpp"
#include "gen3/masters.hpp"
#include "gen3/server_desk.hpp"
#include "gen3/server_settings.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve.hpp"

namespace shooters_edge::net {

struct RtcwMatchOwner {
  ge::gen3::ServerSettings set;
  ge::gen3::ServerDesk desk;
  ge::gen3::ToldMasters masters;
  // Told beside `sv_master1` and the rest: the servers folder's that say `announce 1`.
  std::vector<std::string> shared_masters;
};

// `owner`'s settings on `cvars`; it stays where it is as long as they do.
void rtcw_owner_bind(RtcwMatchOwner& owner, ge::console::Cvars& cvars);
// `owner`'s lines answer for `serve`, which it never outlives.
void rtcw_owner_serves(RtcwMatchOwner& owner, RtcwMpServe& serve);
// The rules' frame in milliseconds, taken up as a map starts.
int32_t rtcw_owner_frame_ms(const RtcwMatchOwner& owner);

// Before a pass of the match: what was set holds from here. `said`: lines for the console.
void rtcw_owner_before(RtcwMatchOwner& owner, RtcwMpServe& serve, ge::console::Cvars& cvars,
                       std::vector<std::string>& said);
// After it: the remote console's lines run by `run` (false: no such line) and answered, and the
// masters told when it is time, unless `offline`.
void rtcw_owner_after(RtcwMatchOwner& owner, RtcwMpServe& serve, int64_t now_us, bool offline,
                      const std::function<bool(const std::string& line)>& run,
                      std::vector<std::string>& said);
// The masters told that the server closes.
void rtcw_owner_closes(RtcwMatchOwner& owner, RtcwMpServe& serve);

}  // namespace shooters_edge::net
