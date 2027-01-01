// The microphone test's simulated room (net/mic_trial.hpp): the loop run 10 ms at a time, and what
// it measures.
//
// ge:summary The microphone trial's loop through a loudspeaker and a room, and its measures
// ge:keywords mic-trial room-impulse velvet-noise soft-clip loop segmental-snr howl
// ge:skill net audio
// ge:test tests/net_mic_test_test.cpp
#include "net/mic_trial.hpp"

#include <algorithm>
#include <cmath>
#include <memory>

#include "core/libm/libm.hpp"
#include "core/prng.hpp"
#include "net/voice_trial.hpp"

namespace ge::net {

namespace {

namespace libm = core::libm;

constexpr int kTick = kVoiceRate / 100;
constexpr double kPi = 3.14159265358979323846;

double amp(double db) { return libm::pow(10, db / 20); }
double db10(double ratio) { return 4.3429448190325182 * libm::log(ratio); }

struct Path {
  size_t at;
  double gain;
};

// A way of unit energy: the sound straight across, then the room's ring as sparse random echoes.
std::vector<Path> ring_of(const MicRoom& r, core::Rng& rng) {
  std::vector<Path> taps{{0, 1}};
  const double step = 0.0008 * kVoiceRate;
  double energy = 1;
  const int many = static_cast<int>((r.ring_s - 0.002) * kVoiceRate / step);
  for (int i = 0; i <= many; i++) {
    const double at = 0.002 * kVoiceRate + i * step + core::next(rng) * step;
    const double fall = libm::exp(-6.9 * at / (r.ring_s * kVoiceRate));
    const double g = (core::next(rng) < 0.5 ? -1 : 1) * 0.25 * fall;
    taps.push_back({static_cast<size_t>(at), g});
    energy += g * g;
  }
  for (Path& t : taps) t.gain /= std::sqrt(energy);
  return taps;
}

}  // namespace

MicTrial run_mic_trial(const MicRoom& room) {
  MicTrial o;
  core::Rng rng = core::make_rng(room.seed * 31 + 7);
  const auto total = static_cast<size_t>(room.seconds * 100) * kTick;
  if (room.whistle) {
    o.spoken.resize(total);
    for (size_t i = 0; i < total; i++)
      o.spoken[i] =
          static_cast<float>(0.1 * libm::sin(2 * kPi * 1400 * static_cast<double>(i) / kVoiceRate));
  } else if (room.talks) {
    o.spoken = voice_trial_speech(room.seed, room.seconds, 130);
  }
  o.spoken.resize(total, 0.0f);

  auto test = std::make_unique<MicTest>();
  VoiceConfig config;
  config.mode = VoiceMode::open;
  std::string error;
  if (!mic_test_start(*test, config, error)) return o;
  test->cancel = room.cancel;
  test->guarded = room.guard;
  test->tap = [](void* ctx, const float* clean, int n) {
    auto* to = static_cast<std::vector<float>*>(ctx);
    to->insert(to->end(), clean, clean + n);
  };
  test->tap_ctx = &o.cleaned;

  const std::vector<Path> taps = ring_of(room, rng);
  const double leak = amp(room.leak_db), noise = amp(room.noise_db), game = amp(room.game_db);
  const double delay = room.delay_ms * kVoiceRate / 1000;
  std::vector<double> bent(total, 0);  // what the cone does with what it is given
  double high = 0, low = 0, hush = 0;
  double in[kTick];
  int lead = 0;  // ticks of voice let gather before it plays, as the synth's stream keeps
  o.out.assign(total, 0);
  o.mic.assign(total, 0);
  for (size_t t = 0; t < total; t += kTick) {
    float block[kTick] = {};
    if (lead > 0 || test->count >= 2 * kVoiceFrame) {
      lead = 1;
      mic_test_pull(*test, block, kTick);
    }
    for (size_t i = 0; i < kTick; i++) {
      hush += 0.2 * ((core::next(rng) * 2 - 1) - hush);  // the game: a rumble and a hiss
      const double beat = 0.5 + 0.5 * libm::sin(2 * kPi * static_cast<double>(t + i) / 60000);
      const double x = block[i] + game * 5 * hush * beat;
      o.out[t + i] = static_cast<float>(x);
      // A small speaker: nothing under 200 Hz or over 9 kHz, and a soft limit.
      high += 0.0258 * (x - high);
      low += 0.69 * ((x - high) - low);
      bent[t + i] = low / (1 + 0.25 * std::abs(low));
    }
    mic_test_played(*test, o.out.data() + t, kTick);
    float mic[kTick];
    for (size_t i = 0; i < kTick; i++) {
      const double back = static_cast<double>(t + i) * (1 - room.drift_ppm * 1e-6) - delay;
      double echo = 0;
      if (back >= 1) {
        const auto b = static_cast<size_t>(back);
        const double f = back - static_cast<double>(b);
        for (const Path& tap : taps) {
          if (tap.at + 1 > b) break;
          echo += tap.gain * ((1 - f) * bent[b - tap.at] + f * bent[b - tap.at - 1]);
        }
      }
      in[i] = o.spoken[t + i] + leak * echo + noise * 1.7 * (core::next(rng) * 2 - 1);
      mic[i] = static_cast<float>(std::clamp(in[i], -1.0, 1.0));
      o.mic[t + i] = mic[i];
    }
    mic_test_heard(*test, mic, kTick);
    double sum = 0;
    for (size_t i = 0; i < kTick; i++) {
      sum += static_cast<double>(o.out[t + i]) * o.out[t + i];
      o.peak = std::max(o.peak, std::abs(static_cast<double>(o.out[t + i])));
    }
    if (sum / kTick > amp(-12) * amp(-12)) o.loud_s += 0.01;
    if (o.first_caught_s < 0 && test->guard.caught() > 0)
      o.first_caught_s = static_cast<double>(t) / kVoiceRate;
  }
  o.howls = test->guard.caught();
  o.state = test->guard.state();
  o.coupling_db = test->echo.coupling_db();
  o.removed_db = test->echo.removed_db();

  // Against the voice alone, hop by hop from the third second: the words where it is loud, and
  // what is left between them.
  const size_t late = room.cancel ? audio::kEchoHop : 0;
  double voice = 0, have = 0, left = 0, snr = 0;
  size_t loud = 0, quiet = 0;
  for (size_t t = size_t{3} * kVoiceRate; t + late + kVoiceFrame <= o.cleaned.size();
       t += kVoiceFrame) {
    double s = 0, c = 0, d = 0;
    for (size_t i = 0; i < kVoiceFrame; i++) {
      const double a = o.spoken[t + i], b = o.cleaned[t + late + i];
      s += a * a;
      c += b * b;
      d += (a - b) * (a - b);
    }
    if (s / kVoiceFrame > 1e-4) {
      voice += s;
      have += c;
      snr += std::clamp(db10(s / (d + 1e-9)), -10.0, 35.0);
      loud++;
    } else if (s == 0) {
      left += c;
      quiet++;
    }
  }
  if (loud > 0) {
    o.voice_db = db10((have + 1e-9) / voice);
    o.snr_db = snr / static_cast<double>(loud);
  }
  if (quiet > 0) o.echo_db = db10(left / (static_cast<double>(quiet) * kVoiceFrame) + 1e-12);
  return o;
}

}  // namespace ge::net
