// THE ROSTER OVER A RECORDING: when a recording holds every player, a viewer can lay a line a
// player over the picture, shaped by a pattern the viewer writes, and pick whom to watch by a piece
// of a name (docs/replays.md § The roster over a recording).
//
// THE PATTERN is text where `%` opens a field and every other character is printed as written. A
// field is `%`, an optional `-` (pad on the right), optional digits (the least width), then one
// letter naming what goes there. The ten letters, sorted: a armour, f frags, h health, l place,
// n name, P ping, p powerups, v what the kit is worth, W the strongest gun carried and w the gun
// held (each with its rounds); `heading_word` gives each one's column word.
// A field cut short by the end of the pattern ends the line there; a letter outside the list
// drops its whole field and printing goes on. A value narrower than the width is padded with
// spaces (on the left unless `-`); a wider one is printed whole.
//
// THE GAME'S HALF is the values (`FieldValue`: the text for one seat and one letter), the setting
// names and its default pattern. THE ENGINE'S HALF is the reading of the pattern
// (`read_pattern`), the lines (`roster_lines`, with the optional heading line in the same columns),
// a name made plain for matching (`plain_name`) and the seat to watch found by a piece of a name
// (`seat_by_text`).
//
// ge:summary Roster over a recording: the line pattern, the heading, the lines,
// ge:summary plain names, watch by name
// ge:keywords replay roster pattern template field fields width align heading header line lines
// ge:keywords player-table players table plain_name seat_by_text read_pattern roster_lines
// ge:keywords follow watch name search demo spectator intermission
// ge:skill replay
// ge:test tests/replay_roster_layout_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ge::replay {

// Where the recording is: one player's own (no roster), every player's in play, or every
// player's at the intermission (no roster either).
enum class RosterMoment : uint8_t { own_view, in_play, intermission };

// A seat as the roster sees it: whether it only watches, and its shown name.
struct RosterSeat {
  bool watcher = false;
  std::string name;
};

// A line of the roster; the heading is drawn in the warning colour.
struct RosterLine {
  bool heading = false;
  std::string text;
};

// One piece of a read pattern: printed `text` when `letter` is 0, else a field with its least
// width and side.
struct PatternPiece {
  std::string text;
  char letter = 0;
  int least = 0;
  bool pad_right = false;
};

// The pattern read left to right (the rules above).
std::vector<PatternPiece> read_pattern(std::string_view pattern);

// The word the heading line shows over a field's column ("" for a letter outside the list).
std::string_view heading_word(char letter);

// The text one field holds for one seat.
using FieldValue = std::function<std::string(int seat, char letter)>;

// The lines: the heading first when asked, then a line for each seat with a name that is playing,
// in seat order. None at all unless `moment` is `in_play`.
std::vector<RosterLine> roster_lines(std::span<const PatternPiece> pattern, bool with_heading,
                                     RosterMoment moment, std::span<const RosterSeat> seats,
                                     const FieldValue& value);

// A shown name made plain for matching: high bits off, colour codes and resets left out, spaces
// and separators as underscores, small letters, underscores trimmed off both ends.
std::string plain_name(std::string_view shown);

// The playing seat whose plain name holds `wanted` earliest (the lower seat on a tie); nothing for
// empty `wanted` or no match. `wanted` is matched as written, so it is given in small letters.
std::optional<int> seat_by_text(std::string_view wanted, std::span<const RosterSeat> seats);

}  // namespace ge::replay
