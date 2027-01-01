// The howl guard (audio/howl.hpp): a spectrum every 10 ms, the tone that stands in it, and the
// gain that answers.
//
// ge:summary The howl guard's tone watch over a sliding spectrum and its cut, check and return
// ge:keywords howl feedback tone peak-share persistence spectrum gain cut
// ge:skill audio net
// ge:test tests/audio_howl_test.cpp
#include "audio/howl.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "audio/fft.hpp"
#include "audio/voice.hpp"
#include "core/libm/libm.hpp"

namespace ge::audio {

namespace {

constexpr int kSize = 2048;  // 43 ms: 23 Hz a bin
constexpr int kHop = kRate / 100;
constexpr int kLowest = 5;         // 117 Hz
constexpr double kShare = 0.75;    // of the sound in one narrow tone
constexpr double kHeard = 1e-5;    // mean square (-50 dBFS) under which a tone is not worth it
constexpr double kShouted = 0.08;  // mean square (-11 dBFS) speech does not hold
constexpr float kLowered = 0.25f;

}  // namespace

struct HowlGuard::Impl {
  Fft fft{kSize};
  std::vector<double> window = stft_window(kSize, false);
  std::vector<float> ring = std::vector<float>(kSize, 0.0f);
  std::vector<Bin> bins = std::vector<Bin>(kSize);
  size_t at = 0;
  int since = 0;
  double standing = 0;  // s the tone has stood
  double shouting = 0;  // s it has been too loud
  double tone_bin = 0, tone_power = 0;
  Howl state = Howl::clear, resume = Howl::clear;
  double checked = 0;    // s into the check
  double suspected = 0;  // the sound's mean square when it was cut
  double deaf = 0;       // s before a tone that was the player's own is asked about again
  float gain = 1, goal = 1;
  int caught = 0;
  double hz = 0;

  void look() {
    const double dt = static_cast<double>(kHop) / kRate;
    for (size_t i = 0; i < kSize; i++)
      bins[i] = static_cast<double>(ring[(at + i) % kSize]) * window[i];
    fft.transform(bins, false);
    double total = 0, best = 0;
    size_t peak = kLowest;
    for (size_t k = kLowest; k < kSize / 2; k++) {
      const double p = std::norm(bins[k]);
      total += p;
      if (p > best) {
        best = p;
        peak = k;
      }
    }
    double narrow = 0;
    for (size_t k = peak - 2; k <= std::min<size_t>(peak + 2, kSize / 2); k++)
      narrow += std::norm(bins[k]);
    // The mean square: Parseval over the half spectrum, the window's square averaging 3/8.
    const double level = 2 * total / (static_cast<double>(kSize) * kSize * 0.375);
    if (state == Howl::checking) {
      checked += dt;
      if (checked < kCheck) return;
      // A tone is asked about by its own bins: the player may well be talking over it.
      double now = level;
      if (hz > 0) {
        now = 0;
        const auto k0 = static_cast<size_t>(tone_bin);
        for (size_t k = k0 - 2; k <= std::min<size_t>(k0 + 2, kSize / 2); k++)
          now += std::norm(bins[k]);
      }
      const bool fed = now < suspected * core::libm::pow(10, -kFell / 10);
      if (fed) {
        caught++;
        state = resume == Howl::clear ? Howl::lowered : Howl::stopped;
      } else {
        state = resume;
        deaf = 2;
      }
      goal = state == Howl::clear ? 1.0f : state == Howl::lowered ? kLowered : 0.0f;
      standing = shouting = 0;
      return;
    }
    if (state == Howl::stopped) return;
    deaf = std::max(0.0, deaf - dt);
    const bool tone = level > kHeard && narrow > kShare * total;
    const bool same = std::abs(static_cast<double>(peak) - tone_bin) <= 1;
    if (tone && same && narrow > 0.7 * tone_power)
      standing += dt;
    else
      standing = 0;
    if (!same) tone_bin = static_cast<double>(peak);
    tone_power = narrow;
    shouting = level > kShouted ? shouting + dt : 0;
    if (deaf > 0 || (standing < kHold && shouting < kHold)) return;
    hz = standing >= kHold ? static_cast<double>(peak) * kRate / kSize : 0;
    suspected = standing >= kHold ? narrow : level;
    resume = state;
    state = Howl::checking;
    checked = 0;
    goal = 0;
  }
};

HowlGuard::HowlGuard() : impl_(std::make_unique<Impl>()) {}
HowlGuard::~HowlGuard() = default;

void HowlGuard::pass(float* mono, int n) {
  Impl& s = *impl_;
  for (int i = 0; i < n; i++) {
    s.ring[s.at] = mono[i];
    s.at = (s.at + 1) % kSize;
    if (++s.since == kHop) {
      s.since = 0;
      s.look();
    }
    // Cut in 5 ms, back over a fifth of a second.
    const float pace = s.goal < s.gain ? 1.0f / 240 : 1.0f / 9600;
    s.gain += std::clamp(s.goal - s.gain, -pace, pace);
    mono[i] = std::clamp(mono[i] * s.gain, -kCeiling, kCeiling);
  }
}

Howl HowlGuard::state() const { return impl_->state; }
int HowlGuard::caught() const { return impl_->caught; }
float HowlGuard::tone_hz() const { return static_cast<float>(impl_->hz); }

void HowlGuard::reset() {
  Impl& s = *impl_;
  std::fill(s.ring.begin(), s.ring.end(), 0.0f);
  s.at = 0;
  s.since = s.caught = 0;
  s.standing = s.shouting = s.tone_bin = s.tone_power = s.checked = s.suspected = s.deaf = s.hz = 0;
  s.state = s.resume = Howl::clear;
  s.gain = s.goal = 1;
}

}  // namespace ge::audio
