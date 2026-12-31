// WHAT THE PLAYER LOOKS AT in a match of Return to Castle Wolfenstein: the number a player state's
// `cursor_hint` carries there. A match counts the hints it shares with the campaign in the same
// order (`RtcwHint`), leaves out the campaign's own (what cannot be used, an exit that is shut or
// far), and has three more after the last: dynamite to disarm, a teammate to revive, dynamite to
// lay. Where the campaign says "breaks, and is big", a match says "breaks by dynamite alone".
//
// ge:summary Return to Castle Wolfenstein's cursor hints in a match: their numbers and words
// ge:keywords rtcw match cursor-hint cursorhint disarm revive dynamite build rtcw_mp_hint_number
// ge:keywords rtcw_mp_hint_of
// ge:skill classic shooter
// ge:test tests/rtcw_match_hints_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/games/rtcw/defs/rtcw_sp_hints.hpp"

namespace ge::classic {

// The number a match sends for `hint`; 0 for one it does not have.
int32_t rtcw_mp_hint_number(RtcwHint hint);
// The hint a match means by `number`; none for one that is no hint's.
RtcwHint rtcw_mp_hint_of(int32_t number);
// The hint a match's map names by `word` (any case).
RtcwHint rtcw_mp_hint_named(std::string_view word);

}  // namespace ge::classic
