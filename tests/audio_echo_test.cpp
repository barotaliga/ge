// The echo canceller (engine/audio/echo.hpp): noise out of a speaker, delayed and coloured into a
// microphone, goes; a voice over it stays; a microphone that hears no speaker is given back sample
// for sample; played sound in bursts is lined up.
//
// ge:summary Test: the echo canceller removes the speaker, keeps the voice, leaves headphones alone
// ge:keywords test echo aec canceller coupling headphones delay burst
// ge:skill audio testing
#include "audio/echo.hpp"

#include <cmath>
#include <vector>

#include "audio/voice.hpp"
#include "check.hpp"
#include "core/prng.hpp"

using namespace ge::audio;

namespace {

double mean_square(const std::vector<float>& v, size_t from) {
  double sum = 0;
  for (size_t i = from; i < v.size(); i++) sum += static_cast<double>(v[i]) * v[i];
  return sum / static_cast<double>(v.size() - from);
}

double db(double ratio) { return 10 * std::log10(ratio + 1e-12); }

struct Ran {
  std::vector<float> mic, out;
  float coupling = 0;
};

// Four seconds of noise played in bursts of `burst`, back in the microphone `gain` as loud 30 ms
// later with one reflection, `voice` added.
Ran run(double gain, const std::vector<float>& voice, int burst) {
  constexpr int kTotal = 4 * kRate, kDelay = 30 * kRate / 1000;
  ge::core::Rng rng = ge::core::make_rng(5);
  std::vector<float> noise(kTotal);
  for (float& x : noise) x = static_cast<float>(0.2 * (ge::core::next(rng) - 0.5));
  Ran r;
  EchoCanceller echo;
  int told = 0;
  for (int at = 0; at < kTotal; at += 160) {  // a microphone read of its own size
    while (told < at + 160 && told < kTotal) {
      const int n = std::min(burst, kTotal - told);
      echo.played(noise.data() + told, n);
      told += n;
    }
    float mic[160], out[160 + kEchoHop];
    for (int i = 0; i < 160; i++) {
      const int t = at + i;
      double x = t >= kDelay ? gain * noise[static_cast<size_t>(t - kDelay)] : 0;
      if (t >= kDelay + 700) x -= 0.4 * gain * noise[static_cast<size_t>(t - kDelay - 700)];
      if (!voice.empty()) x += voice[static_cast<size_t>(t)];
      mic[i] = static_cast<float>(x);
      r.mic.push_back(mic[i]);
    }
    const int n = echo.heard(mic, 160, out);
    r.out.insert(r.out.end(), out, out + n);
  }
  r.coupling = echo.coupling_db();
  return r;
}

}  // namespace

TEST(the_speaker_is_taken_out_of_the_microphone) {
  for (const int burst : {160, 1024, 2048}) {
    const Ran r = run(1, {}, burst);
    const double removed =
        db(mean_square(r.mic, size_t{2} * kRate) / mean_square(r.out, size_t{2} * kRate));
    CHECK_MSG(removed > 30, "burst " + std::to_string(burst) + ": only " + std::to_string(removed) +
                                " dB of the speaker went");
    CHECK(r.coupling > -6 && r.coupling < 6);
  }
}

TEST(a_voice_over_the_speaker_stays) {
  std::vector<float> voice(size_t{4} * kRate);
  for (size_t i = 0; i < voice.size(); i++) {
    const double t = static_cast<double>(i) / kRate;
    voice[i] = static_cast<float>(0.1 * std::sin(6.283185307 * 200 * t) *
                                  (0.5 + 0.5 * std::sin(6.283185307 * 3 * t)));
  }
  const Ran r = run(0.7, voice, 480);
  double left = 0, whole = 0;  // against the voice, a hop late
  for (size_t i = size_t{2} * kRate; i < r.out.size(); i++) {
    const double d = r.out[i] - voice[i - kEchoHop];
    left += d * d;
    whole += static_cast<double>(voice[i - kEchoHop]) * voice[i - kEchoHop];
  }
  CHECK_MSG(db(whole / left) > 12,
            "the voice came back at " + std::to_string(db(whole / left)) + " dB SNR");
}

TEST(with_headphones_the_microphone_is_given_back_as_it_was) {
  std::vector<float> voice(size_t{4} * kRate);
  ge::core::Rng rng = ge::core::make_rng(9);
  for (float& x : voice) x = static_cast<float>(0.1 * (ge::core::next(rng) - 0.5));
  const Ran r = run(0, voice, 480);
  CHECK(r.coupling < kHeadphonesDb);  // as loud as the voice, and nothing to do with it
  float worst = 0;
  for (size_t i = kRate; i < r.out.size(); i++)
    worst = std::max(worst, std::abs(r.out[i] - voice[i - kEchoHop]));
  CHECK_MSG(worst < 1e-5f, "off by " + std::to_string(worst));
}
