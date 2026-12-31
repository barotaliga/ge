// WHEN A RECORDING BEGAN, KEPT INSIDE THE GAME'S OWN FORMAT. The classic formats have no place for
// a date, so our recordings carry a line of their own that every other client passes over:
//
//   //start 2026-12-30T22:37:33Z
//
// the moment of the recording's first byte, UTC. Quake, QuakeWorld and Quake II hold it as a
// stuffed line after the first message (a comment to a console, as the place names of locs.hpp
// are); Quake III as plain bytes after the end of the game state's message, which no client reads.
//
// ge:summary The date a recording began, carried inside the classic games' own demo formats
// ge:keywords recorded_start_line read_recorded_start recording-date demo-date stuffed-comment
// ge:keywords find_recorded_start mark_game_state_start game-state trailing-bytes
// ge:skill classic replay
// ge:test tests/classic_recorded_start_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ge::classic {

inline constexpr std::string_view kRecordedStart = "//start ";

// The line for a recording begun now, or at `unix_s`; it ends in a newline.
std::string recorded_start_line(int64_t unix_s);
std::string recorded_start_now();
// The date of such a line into `date` as it is written (true); false when `line` is not one.
bool read_recorded_start(std::string_view line, std::string& date);

// `file` holds a block at `at` (its sequence, its length, its message: 32-bit little-endian words):
// `line` is added after the message, within the block. Nothing when the block is not whole or a
// client's message buffer would not hold it.
void mark_game_state_start(std::vector<uint8_t>& file, size_t at, std::string_view line);
// Such a line at the end of a game state's `message`.
bool read_game_state_start(std::string_view message, std::string& date);

// Where the first such line of a whole recording `file` has its date (kRecordedDate bytes, which
// another date of UTC may be written over); `file`'s size when it has none.
inline constexpr size_t kRecordedDate = 20;
size_t find_recorded_start(std::string_view file);

}  // namespace ge::classic
