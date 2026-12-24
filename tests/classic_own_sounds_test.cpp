// Our own weapons' and items' sounds (games/shooters_edge/classic/own_sounds.hpp): every file row
// names a sound of the bank, and each renders at its level, under full scale, ending in silence or
// going round without a seam.
//
// ge:summary Tests our own weapons' sounds: rows, level, no clipping, silent ends, seamless loops
// ge:keywords test own-sounds weapon-sound own_sound own_sound_of loop-seam level
// ge:skill audio classic testing
#include <algorithm>
#include <cmath>
#include <set>
#include <string>

#include "check.hpp"
#include "shooters_edge/classic/own_sounds.hpp"

namespace cl = ge::classic;

namespace {

float loudest_10ms(const std::vector<float>& s) {
  const size_t window = size_t(ge::audio::kRate / 100);
  double loudest = 0;
  for (size_t at = 0; at < s.size(); at += window) {
    double sum = 0;
    const size_t end = std::min(s.size(), at + window);
    for (size_t i = at; i < end; i++) sum += double(s[i]) * double(s[i]);
    loudest = std::max(loudest, sum / double(end - at));
  }
  return static_cast<float>(10 * std::log10(std::max(loudest, 1e-12)));
}

}  // namespace

TEST(every_file_row_names_a_sound_and_every_sound_is_used) {
  std::set<std::string> files;
  std::set<std::string_view> used;
  for (const cl::OwnSoundRow& row : cl::own_sound_rows()) {
    CHECK_MSG(files.insert(std::string(row.file) + "@" + std::string(row.game)).second,
              "twice: " + std::string(row.file));
    CHECK_MSG(cl::find_own_sound(row.sound) != nullptr, std::string(row.sound));
    used.insert(row.sound);
  }
  for (const cl::OwnSound& s : cl::own_sounds())
    CHECK_MSG(used.count(s.name) == 1, "no file asks for " + std::string(s.name));
  CHECK(cl::own_sound_of("sound/Weapons/R_exp3.wav") == cl::find_own_sound("blast"));
  CHECK(cl::own_sound_of("player/land1.wav") == nullptr);
}

// One name for two things: Quake II's shard is Quake III Arena's whole armour, and the other way
// round. A game that says nothing gets Quake II's.
TEST(an_armour_is_heard_by_the_game_that_names_it) {
  const cl::OwnSound* shard = cl::find_own_sound("armour_shard_taken");
  const cl::OwnSound* whole = cl::find_own_sound("armour_taken");
  CHECK(shard != nullptr && whole != nullptr);
  CHECK(cl::own_sound_of("misc/ar2_pkup.wav", "q2") == shard);
  CHECK(cl::own_sound_of("misc/ar1_pkup.wav", "q2") == whole);
  CHECK(cl::own_sound_of("sound/misc/ar1_pkup.wav", "q3") == shard);
  CHECK(cl::own_sound_of("sound/misc/ar2_pkup.wav", "q3") == whole);
  CHECK(cl::own_sound_of("items/armor1.wav", "q1") == whole);
  // And one for the ward, which Quake III Arena gives its suit.
  CHECK(cl::own_sound_of("items/protect.wav", "q1") == cl::find_own_sound("ward_taken"));
  CHECK(cl::own_sound_of("sound/items/protect.wav", "q3") == cl::find_own_sound("suit_taken"));
}

TEST(each_sound_plays_at_its_level_and_ends_clean) {
  for (const cl::OwnSound& s : cl::own_sounds()) {
    const std::string name(s.name);
    const ge::audio::Pcm pcm = cl::own_sound(s);
    CHECK_MSG(std::abs(double(pcm.samples.size()) - double(s.seconds) * ge::audio::kRate) < 2,
              name);
    float peak = 0;
    for (const float v : pcm.samples) peak = std::max(peak, std::abs(v));
    CHECK_MSG(peak < 1, name + " clips");
    // The knee takes a little off a sharp crack; no sound may fall far short of its level.
    const float level = loudest_10ms(pcm.samples);
    CHECK_MSG(level < s.level_db + 0.5f && level > s.level_db - 2.5f,
              name + ": " + std::to_string(level) + " dB, asked " + std::to_string(s.level_db));
    if (s.loops) {
      CHECK_MSG(pcm.loop_end == int64_t(pcm.samples.size()), name);
      // The step over the seam is no bigger than the steps inside the loop.
      float step = 0;
      for (size_t i = 1; i < pcm.samples.size(); i++)
        step = std::max(step, std::abs(pcm.samples[i] - pcm.samples[i - 1]));
      CHECK_MSG(std::abs(pcm.samples.front() - pcm.samples.back()) <= step, name + " clicks");
    } else {
      CHECK_MSG(std::abs(pcm.samples.back()) < 1e-3f, name + " is cut off");
    }
  }
}
