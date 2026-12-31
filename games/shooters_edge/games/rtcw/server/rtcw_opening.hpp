// A CAMPAIGN LEVEL BEGINS AND ENDS under the rules: from the player's coming in to its scripts'
// start, the saves the level makes of itself, the player held as it is left, and his death.
//
// - **Gathering**: a level just started waits for its player and for every character to join;
//   until then they join and nothing thinks, runs its script or is hurt. The player's `spawn` alone
//   runs (what the level needs met, its counters, its music); anything it sets off waits.
// - **It begins** in the first frame with all there: the player gets what he carried here
//   (rtcw_passage.hpp), his time on the level and his attempts start at none, his script is sent
//   `playerstart`, and the level is saved as `autosave/<map>` with that still to run, so that a
//   load of it plays the level's start again. The frame then goes on, and at its end the level is
//   saved as `current`, unless the player is watching a scene by then.
// - **The saves** are left in `RtcwGameRules::saves` for the host, which keeps them in the player's
//   slots and empties the list. `current` is what a failure and a death go back to.
// - **Held** (`rtcw_held_command`): for 1.1 s after a level is entered, and from when its end is
//   asked for, the player's commands turn his view and nothing else; on the way to the next level
//   or the credits, and as he watches a scene, he stands still besides. After a failed mission he
//   may still walk about. No body is hurt in any of these (`rtcw_out_of_play`).
// - **His death**: once he has lain 1.7 s the level is left for its last save.
//
// How it is left is `campaign.leave`, for one frame: to `campaign.mission.next_map` with
// `campaign.carried`, to the credits, or back to `current`.
//
// ge:summary Return to Castle Wolfenstein's campaign level begun and ended: playerstart, autosaves,
// ge:summary the player held while it is left, his death back to the last save
// ge:keywords rtcw campaign playerstart level-start autosave current gathering death reload
// ge:keywords rtcw_level_opens rtcw_held_command rtcw_out_of_play
// ge:skill save shooter
// ge:test tests/rtcw_passage_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

inline constexpr std::string_view kRtcwSaveCurrent = "current";
inline constexpr std::string_view kRtcwSaveAutoFolder = "autosave/";
// The numbered text of the screen's fade.
inline constexpr int32_t kRtcwSpTextFade = 28;

// Single player, as a frame starts: true when the level begins in it.
bool rtcw_level_opens(RtcwGameRules& r);
// Single player, as a frame ends: the player's death, the fade told, and, when it `opened`, the
// level's own save.
void rtcw_level_goes_on(RtcwGameRules& r, bool opened);
// The player of a loaded level is back: the screen and the sound come up again, and he is held a
// while.
void rtcw_level_resumed(RtcwGameRules& r);

// The level saved into `slot` of the player's saves, nobody asked whether it can be.
void rtcw_keep_save(RtcwGameRules& r, std::string slot);
// The host's `savegame <name>` in `words`: the game saved under that name, or why it cannot be on
// the console. False when they are no such words.
bool rtcw_save_ordered(RtcwGameRules& r, const std::vector<std::string_view>& words);

// Whether nobody can be hurt now: the level has not begun, or is being left.
bool rtcw_out_of_play(const RtcwGameRules& r);
// The command of the player in `slot` as the level lets it through; it may also stop him.
gc::RtcwCommand rtcw_held_command(RtcwGameRules& r, int slot, gc::RtcwCommand cmd);

}  // namespace shooters_edge::server
