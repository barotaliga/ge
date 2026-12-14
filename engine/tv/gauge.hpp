// GAUGING A RECORDING (docs/tv.md § A station on the air): the game reads its own recording
// stretch by stretch through three calls, and the engine adds up what a station needs to put it on
// a playlist: the game, the first map and the length in whole milliseconds.
//
// ge:summary A recording's game, first map and length, read through a game's three calls
// ge:keywords tv gauge recording length measure part advance
// ge:skill net
// ge:test tests/tv_station_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>

namespace ge::tv {

// A game's reading of one stretch of a recording (a level, a match in a series).
struct GaugePart {
  std::string game, map;
  double seconds = 0;
};

// The game's three calls over one recording's bytes. `open` reads them as its player would;
// `part` fills the stretch it stands on; `advance` moves on, says there is no more, or fails.
enum class Advance : uint8_t { next, last, broken };
struct Gauge {
  std::function<bool(std::span<const uint8_t> bytes, std::string& why)> open;
  std::function<bool(GaugePart& part, std::string& why)> part;
  std::function<Advance(std::string& why)> advance;
};

// The totals the station keeps for an entry: the first stretch's game and map, the whole length.
struct Gauged {
  std::string game, map;
  int64_t length_ms = 0;
};

// False with `why` when the bytes do not open or read, or add up to no time.
bool gauge_recording(const Gauge& g, std::span<const uint8_t> bytes, Gauged& out, std::string& why);

}  // namespace ge::tv
