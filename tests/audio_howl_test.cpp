// The howl guard (engine/audio/howl.hpp): a tone that lives on what the guard lets out is cut,
// comes back quieter, and is stopped the second time; a whistle that is there whatever the speaker
// does is given back.
//
// ge:summary Test: the howl guard cuts feedback within a quarter second and lets a whistle pass
// ge:keywords test howl feedback guard whistle cut ceiling
// ge:skill audio testing
#include "audio/howl.hpp"

#include <algorithm>
#include <cmath>

#include "audio/voice.hpp"
#include "check.hpp"

using namespace ge::audio;

namespace {

double tone(int t, double hz) { return std::sin(6.283185307179586 * hz * t / kRate); }

// A loop of 30 ms that gains `times` a round at one pitch: what the guard let out comes back.
struct Loop {
  HowlGuard guard;
  double level = 0.001;
  int t = 0;
  double loudest = 0, loud_s = 0;
  void run(double seconds, double times) {
    constexpr int kRound = 1440;
    for (int i = 0; i < static_cast<int>(seconds * kRate) / kRound; i++) {
      float pcm[kRound];
      for (int k = 0; k < kRound; k++) pcm[k] = static_cast<float>(level * tone(t++, 1000));
      guard.pass(pcm, kRound);
      double out = 0;
      for (const float x : pcm) out = std::max(out, std::abs(static_cast<double>(x)));
      loudest = std::max(loudest, out);
      if (out > 0.2) loud_s += 0.03;
      level = std::clamp(out * times, 1e-3, 1.0);
    }
  }
};

}  // namespace

TEST(a_howl_is_cut_then_quieter_then_stopped) {
  Loop l;
  l.run(2, 1.5);  // 1.5 a round: 12 dB down it falls
  CHECK(l.guard.caught() == 1 && l.guard.state() == Howl::lowered);
  CHECK_MSG(l.loud_s < 0.3, "loud for " + std::to_string(l.loud_s) + " s");
  CHECK(l.loudest <= HowlGuard::kCeiling);
  CHECK(std::abs(l.guard.tone_hz() - 1000) < 30);
  l.run(3, 1.5);
  CHECK(l.guard.caught() == 1);  // and stays away
  l.run(3, 8);                   // the speakers turned up
  CHECK(l.guard.caught() == 2 && l.guard.state() == Howl::stopped);
  float after[480];
  for (int i = 0; i < 480; i++) after[i] = static_cast<float>(0.3 * tone(i, 1000));
  l.guard.pass(after, 480);
  CHECK(*std::max_element(after, after + 480) == 0);
  l.guard.reset();
  CHECK(l.guard.state() == Howl::clear);
}

TEST(a_whistle_is_the_players_own) {
  HowlGuard guard;
  float pcm[480];
  for (int t = 0; t < 2 * kRate; t += 480) {
    for (int i = 0; i < 480; i++) pcm[i] = static_cast<float>(0.1 * tone(t + i, 1500));
    guard.pass(pcm, 480);
  }
  CHECK(guard.caught() == 0 && guard.state() == Howl::clear);
  CHECK(*std::max_element(pcm, pcm + 480) > 0.09f);
}
