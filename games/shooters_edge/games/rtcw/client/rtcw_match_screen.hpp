// WHAT THE WINDOW ADDS to the words of a multiplayer match for its HUD (hud/rtcw_match_hud.hpp):
// who is under the crosshair, whether the scoreboard is asked for, the keys words are bound to.
//
// - The crosshair is on the first player whose box the line of sight meets, 8192 units at most,
//   when nothing of the world stands between; his health the server tells once the player's own
//   moves name him (`RtcwOwnHands::looked_at`).
// - A server sends the scores when asked: at once when the board comes up, then every two seconds.
//
// ge:summary Crosshair target, scoreboard key and keys in a Return to Castle Wolfenstein match
// ge:keywords rtcw multiplayer rtcwmatchscreen crosshair-name scores-key score-ask identify-client
// ge:keywords rtcw_target_words tell_target tell_attacker messagemode3 messagemode4
// ge:skill ui shooter
// ge:test tests/rtcw_match_hud_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>

#include "shooter/vec.hpp"
#include "shooters_edge/classic/target_words.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_hud.hpp"

namespace shooters_edge::client {

struct DemoState;
struct RtcwDemoView;

// Whether nothing solid stands on the line between two points.
using RtcwClearLine = std::function<bool(ge::shooter::Vec3f from, ge::shooter::Vec3f to)>;

// The client whose box the view from `eye` along `angles` (degrees) meets first, or -1; never
// `own`. `clear` empty: the world hides nobody.
int32_t rtcw_under_crosshair(std::span<const ge::classic::RtcwEntityState> entities, int32_t own,
                             ge::shooter::Vec3f eye, ge::shooter::Vec3f angles,
                             const RtcwClearLine& clear);

struct RtcwMatchScreen {
  bool scores_key = false;  // held
  hud::RtcwMatchNow now;    // the last frame's

  // A frame of `view` at `time` (the HUD's clock); true: ask the server for its scores.
  // `joined`: a server's, not a recording's.
  bool see(const RtcwDemoView& view, const DemoState& ds, const RtcwClearLine& clear, int32_t time,
           bool joined, const std::map<std::string, std::string>* binds);

  // The client the crosshair was on within the last second, and the one who last hurt the player;
  // -1: nobody.
  int32_t aimed_at() const;
  int32_t hurt_by() const { return hurt_by_; }
  std::string name_of(int32_t client) const;

 private:
  int32_t seen_ms_ = 0, client_ = -1, asked_ms_ = 0;
  int32_t hurt_by_ = -1, blows_ = 0;  // the player's own count of them, as last seen
  std::shared_ptr<const hud::RtcwMatchTexts> texts_;
};

// Who the words for one player go to (classic/target_words.hpp), by client number: `match` outlives
// them.
ge::classic::TargetWords rtcw_target_words(const RtcwMatchScreen& match);

}  // namespace shooters_edge::client
