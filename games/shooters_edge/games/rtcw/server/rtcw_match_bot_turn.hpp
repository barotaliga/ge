// ONE FRAME OF ONE MULTIPLAYER BOT of Return to Castle Wolfenstein, as the parts of its thinking
// hand it on (rtcw_match_bots.cpp, rtcw_match_bot_arms.cpp): what it is, and what this frame is to
// do, which becomes one command.
//
// ge:summary Return to Castle Wolfenstein's bot's one frame: what it knows, what its hands do
// ge:keywords rtcw match bots bot-turn frame hands
// ge:skill bots shooter
// ge:test tests/rtcw_match_bots_test.cpp
#pragma once

#include <cstdint>
#include <optional>

#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_bots.hpp"

namespace shooters_edge::server {

inline sh::Vec3f rtcw_vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }

struct RtcwBotTurn {
  RtcwGameRules& r;
  RtcwMatchBots& bots;
  int32_t slot;
  RtcwBot& bot = bots.all[size_t(slot)];
  const ge::classic::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  int32_t now = r.game.level_time;
  int32_t team = r.seats[size_t(slot)].team;
  sh::Vec3f origin = rtcw_vec(ps.origin);
  sh::Vec3f eye = origin + sh::Vec3f{0, 0, float(ps.view_height)};
  // What this frame is to do.
  int32_t weapon = 0;
  bool fires = false, uses = false, jumps = false, ducks = false;
  bool reloads = false, zooms = false;
  std::optional<sh::Vec3f> looks_at = std::nullopt;
  bool exactly = false;                                 // at a thing that does not dodge
  std::optional<sh::Vec3f> looks_along = std::nullopt;  // these angles, before `looks_at`
};

// Whether the player holds `weapon`, and has a round left for it.
bool rtcw_bot_carries(const ge::classic::RtcwPlayerState& ps, int32_t weapon);
bool rtcw_bot_loaded(const ge::classic::RtcwPlayerState& ps, int32_t weapon);
// Whether the player in `slot` is alive and in the fight.
bool rtcw_bot_stands(const RtcwGameRules& r, int32_t slot);
// Its charge bar has filled for `takes_ms`.
bool rtcw_bot_charged(const RtcwBotTurn& t, int32_t takes_ms);
// It goes for nothing any more.
void rtcw_bot_lets_go(RtcwBot& b);
// It gives up on what it goes for, for a while.
void rtcw_bot_gives_up(RtcwBotTurn& t, int32_t for_ms = 25000);
// How long it takes to see an enemy for one (ms).
int32_t rtcw_bot_reacts_ms(const RtcwBot& b);

}  // namespace shooters_edge::server
