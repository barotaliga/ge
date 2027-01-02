// Sampled sounds (kits/gen1/sound.hpp): the rate and samples read back, the padding told from the
// body, and a short lump, a speaker's sound and a wrong kind refused.
//
// ge:summary Tests the sampled sound reader: rate, samples, padding, refusals
// ge:keywords test gen1 sound sample rate padding speaker refuse
// ge:skill gen1 testing
#include <string>
#include <vector>

#include "check.hpp"
#include "gen1/sound.hpp"
#include "gen1/write.hpp"

namespace g1 = ge::gen1;

TEST(a_sound_reads_back) {
  std::vector<uint8_t> samples(40, 128);
  samples[16] = 200;
  const std::vector<uint8_t> bytes = g1::write_sound(11025, samples);
  g1::Sound s;
  std::string error;
  CHECK_MSG(g1::read_sound(bytes, "DSX", &s, &error), error);
  CHECK(s.rate == 11025 && s.samples == samples);
  CHECK(s.body().size() == 8 && s.body()[0] == 200);
  for (size_t n = 0; n < bytes.size(); n++)
    CHECK(!g1::read_sound(g1::Bytes(bytes).first(n), "DSX", &s, &error));
}

TEST(other_kinds_are_refused) {
  std::vector<uint8_t> bytes = g1::write_sound(11025, {});
  g1::Sound s;
  std::string error;
  bytes[0] = 0;
  CHECK(!g1::read_sound(bytes, "DPX", &s, &error));
  CHECK_MSG(error.find("PC speaker") != std::string::npos, error);
  bytes[0] = 4;
  CHECK(!g1::read_sound(bytes, "DSX", &s, &error));
}
