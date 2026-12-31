// QUAKE II'S GRAPPLE AND TECHS IN THIS GAME'S RULES (classic remix's `cr_grapple q2` and
// `cr_techs q2`, told as the server's `sv_grapple` and `sv_techs`), by the numbers every host
// shares (games/q2/defs/q2_hook.hpp, games/q2/defs/q2_tech_rules.hpp): only what they do to this
// game's world is here.
//
// The hook is thrown and let go by words of its own (`hook`, `unhook`), so it takes nothing off the
// player's weapons, in the campaign as in a match. It is an entity a client draws by its model
// (`s.model`) and hangs the cable of (`s.other_entity`: whose it is). Where it holds is told in the
// player's stats (defs/rtcw_move.hpp), and his move draws him there.
//
// The techs lie in a match alone. The one a player carries is a stat of his too.
//
// ge:summary Quake II's grapple and techs hosted by Return to Castle Wolfenstein's rules
// ge:keywords rtcw grapple hook unhook techs cr_grapple cr_techs sv_grapple sv_techs classic-remix
// ge:keywords drop-tech off-hand-hook remix-host
// ge:skill shooter classic
// ge:test tests/rtcw_flag_things_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

struct RtcwFlagPlayer {
  int32_t hook = -1;       // his hook's entity; -1: none
  int32_t bitten = -1;     // what it holds on to; -1: it still flies
  sh::Vec3f bitten_off;    // where on that, from its origin
  int32_t soft_until = 0;  // level ms no fall hurts him until
  int32_t told_at = 0;     // when he is next told he has a tech already
  int32_t heard_at = 0;    // when his tech may next be heard
  double heals_s = 0;      // when the AutoDoc's next dose is due
};

struct RtcwTechLying {
  int32_t entity = 0, tech = 0;
  int32_t thrown_by = -1, since = 0;
};

struct RtcwFlagThings {
  bool hooks = false, techs = false;
  std::array<RtcwFlagPlayer, kRtcwGameClients> players{};
  std::vector<RtcwTechLying> lying;
};

void rtcw_flag_start(RtcwGameRules& r);  // the level starts: which are about, and their files
void rtcw_flag_frame(RtcwGameRules& r);
void rtcw_flag_resumed(RtcwGameRules& r);  // a saved level goes on: its hooks are let go
void rtcw_flag_moved(RtcwGameRules& r, int32_t slot);   // after his move: what he meets and heals
void rtcw_flag_fired(RtcwGameRules& r, int32_t slot);   // his tech is heard
void rtcw_flag_leaves(RtcwGameRules& r, int32_t slot);  // he fell or left: hook and tech go
// `hook`, `unhook` and `drop tech`; false: other words.
bool rtcw_flag_typed(RtcwGameRules& r, int32_t slot, const std::vector<std::string_view>& words);
// Whether the hook spares him the fall he ends now.
bool rtcw_hook_softens(const RtcwGameRules& r, int32_t slot);
// What his tech makes of the harm he does, and of what his armour let through to him.
int32_t rtcw_tech_does(const RtcwGameRules& r, int32_t by, int32_t damage);
int32_t rtcw_tech_lets_through(RtcwGameRules& r, int32_t slot, int32_t take);

}  // namespace shooters_edge::server
