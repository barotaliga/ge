// A SAMPLED SOUND: a lump of a small header (the kind, 3; the rate; how many samples) and that
// many unsigned 8-bit samples, silence at 128. The first and the last 16 samples are padding
// some players skip; they are kept here, and `body` leaves them out.
//
// ge:summary Reads a sampled sound lump: its rate and its 8-bit samples, refusing damage
// ge:keywords sound sample lump rate 11025 unsigned-8-bit padding dmx effect read_sound
// ge:skill gen1
// ge:test tests/gen1_sound_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen1/lump.hpp"

namespace ge::gen1 {

struct Sound {
  int rate = 0;                  // samples a second
  std::vector<uint8_t> samples;  // the padding at both ends with them

  std::span<const uint8_t> body() const;
};

bool read_sound(Bytes bytes, std::string_view where, Sound* out, std::string* error);

}  // namespace ge::gen1
