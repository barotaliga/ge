// A SINGLE PLAYER GAME SAVED AND LOADED (docs/saves.md is the file): the level as it stands, every
// entity, character, script, door, item and missile with all each has in mind, so that it plays on
// as if never stopped.
//
// - **Saved** (`rtcw_save`): between two frames of the rules, in single player only, with the
//   player in the level and alive (`rtcw_save_problem` says which it lacks).
// - **Loaded** (`rtcw_load`): the save's map is started again as any level is (`rtcw_save_head`
// says
//   which map, at which skill), and the saved state is read over it: the dead stay dead, scripts
//   go on where they stood, and the level's clock is the saved one. What the start makes from the
//   map and its files (the bot maps, the figures, the spots) is not in the save.
// - **The player's return**: a loaded level stands still (`RtcwGameRules::held`) until its player
// is
//   back; `rtcw_rules_resume` gives him his body, looking where he looked, and it goes on.
// - **A load counts** as another attempt at the map (the mission's figures show them), and the time
//   on the map goes on from the saved one.
//
// THE CHUNKS, each version 1: `RWHD` what must be started before the rest is read, `RWLV` the
// level.
//
// THE CONTRACT the test and the `rtcw-save` lab hold: a level saved at a frame, loaded and run on
// has at every later frame the `rtcw_save_digest` of the level that never stopped, the count of
// attempts aside.
//
// ge:summary Return to Castle Wolfenstein's single player games saved and loaded on engine/save
// ge:keywords rtcw save load savegame loadgame resume held
// ge:keywords attempts play-time rtcw_save rtcw_load rtcw_save_digest
// ge:skill save shooter
// ge:test tests/rtcw_save_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

inline constexpr std::string_view kRtcwSaveGame = "rtcw";  // whose saves they are
inline constexpr uint32_t kRtcwSaveVersion = 1;

// The part of the story the level belongs to, as its script numbers it; empty: it says none.
std::string rtcw_episode(const RtcwGameRules& r);

// What a save says before its level is read.
struct RtcwSaveHead {
  std::string map;
  int32_t skill = 0;
  int32_t level_ms = 0;  // the level's clock
  int32_t health = 0;    // the player's, for a list of saves
  std::string episode;   // the campaign's part the level belongs to, as its script numbers it
};

// Why the game cannot be saved now, in a player's words; "" when it can.
std::string rtcw_save_problem(const RtcwGameRules& r);
// The save into `out` (`saved_unix` the caller's clock, for a menu's list). False with `error`
// when it cannot be saved now.
bool rtcw_save(const RtcwGameRules& r, int64_t saved_unix, std::vector<uint8_t>& out,
               std::string& error);

// The same with nobody asked whether it can be: the level's own saves (rtcw_opening.hpp).
bool rtcw_save_now(const RtcwGameRules& r, int64_t saved_unix, std::vector<uint8_t>& out,
                   std::string& error);

// What the save in `bytes`, called `name` in every refusal, is of. False with `error` when it is
// damaged, another game's or a newer one's.
bool rtcw_save_head(std::span<const uint8_t> bytes, std::string_view name, RtcwSaveHead& head,
                    std::string& error);
// The save read over `r`, a level just started on the save's map at its skill, which then stands
// until its player is back. False with `error`; the level is then no longer to be played.
bool rtcw_load(RtcwGameRules& r, std::span<const uint8_t> bytes, std::string_view name,
               std::string& error);

// The state a save holds as one number: equal for two levels that would play on alike.
uint64_t rtcw_save_digest(const RtcwGameRules& r);

}  // namespace shooters_edge::server
