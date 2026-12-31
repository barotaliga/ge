// WHAT A MATCH'S PLAYERS CALL OUT: each side has a list in the packs of what may be called, by a
// word: a recording, the line shown with it, and the sign over the caller's head.
//
//   RtcwVoices voices;
//   read_rtcw_voices(open, &voices);
//   if (const RtcwCall* c = rtcw_call(voices, side, "Medic", p.rng)) play(c->file);
//
// A word with several recordings says one of them at random. The server tells who called what, to
// whom and in which colour; `rtcw_call_line` is the line of chat it makes.
//
// ge:summary What a multiplayer match's players call out: each side's list and the line shown
// ge:keywords rtcw multiplayer rtcw_voices voice-chat callout voice-list read_rtcw_voices rtcw_call
// ge:skill audio shooter
// ge:test tests/rtcw_voices_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_sound_scripts.hpp"

namespace shooters_edge::client {

struct RtcwCall {
  std::string file, line;
  std::string sign;  // the picture over the caller's head; empty: the usual one
};

struct RtcwCalls {
  std::string word;
  std::vector<RtcwCall> any;  // never empty
};

struct RtcwVoices {
  std::array<std::vector<RtcwCalls>, 2> sides;  // the Axis', the Allies'
};

// The packs' two lists. False with why when one is missing or not whole; what was read stands.
bool read_rtcw_voices(const RtcwTextOpen& open, RtcwVoices* voices, std::string* why);

// One recording of `word` for a caller of `side` (1 the Axis, any other the Allies); null: none.
const RtcwCall* rtcw_call(const RtcwVoices& voices, int32_t side, std::string_view word,
                          ge::core::Rng& rng);

// Whom a caller speaks to.
enum class RtcwHeardBy : uint8_t { all, side, one };

// The line of chat: the caller, the place he stands in, and the words in the colour `colour`, a
// letter's or digit's code.
std::string rtcw_call_line(RtcwHeardBy by, std::string_view name, std::string_view place,
                           int32_t colour, std::string_view words);

// A call that only mocks or praises, which a player may turn off.
bool rtcw_call_is_taunt(std::string_view word);

}  // namespace shooters_edge::client
