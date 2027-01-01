// The microphone test (net/mic_test.hpp): the cleaned microphone through a sender and a decoder of
// its own, guarded on the way to the speaker.
//
// ge:summary The microphone test's path: echo cancelled, gated, coded, decoded, guarded, played
// ge:keywords mic-test hear-yourself loopback voice codec howl echo words
// ge:skill net audio
// ge:test tests/net_mic_test_test.cpp
#include "net/mic_test.hpp"

#include <algorithm>

#include "core/libm/libm.hpp"

namespace ge::net {

namespace {

// A single sideband shift: two chains of all-pass sections a quarter turn apart from 20 Hz up,
// turned against each other at `hz`.
void shift_up(VoiceShift& s, float* mono, int n) {
  static constexpr double kChain[2][4] = {
      {0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737},
      {0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278}};
  for (int i = 0; i < n; i++) {
    double v[2] = {mono[i], mono[i]};
    for (int c = 0; c < 2; c++)
      for (int k = 0; k < 4; k++) {
        const double a = kChain[c][k] * kChain[c][k];
        double* x = s.in[c][k];
        double* y = s.out[c][k];
        const double z = a * (v[c] + y[1]) - x[1];
        x[1] = x[0];
        x[0] = v[c];
        y[1] = y[0];
        y[0] = z;
        v[c] = z;
      }
    const double turn = 6.28318530717958648 * s.phase;
    mono[i] = static_cast<float>(s.late * core::libm::cos(turn) + v[1] * core::libm::sin(turn));
    s.late = v[0];
    s.phase += s.hz / kVoiceRate;
    if (s.phase >= 1) s.phase -= 1;
  }
}

}  // namespace

bool mic_test_start(MicTest& t, const VoiceConfig& config, std::string& error) {
  VoiceConfig c = config;
  if (c.mode == VoiceMode::push_to_talk) c.mode = VoiceMode::open;
  if (!voice_sender_init(t.sender, c, error) || !t.decoder.open(error)) return false;
  t.echo.reset();
  t.guard.reset();
  t.shift = {};
  t.gain = 1;
  t.level_db = -120;
  t.open = false;
  t.head = t.count = 0;
  return true;
}

void mic_test_played(MicTest& t, const float* mono, int n) {
  if (t.cancel) t.echo.played(mono, n);
}

void mic_test_heard(MicTest& t, const float* mic, int n) {
  float clean[2 * audio::kEchoHop];
  while (n > 0) {
    const int part = std::min(n, audio::kEchoHop);
    int got = part;
    if (t.cancel)
      got = t.echo.heard(mic, part, clean);
    else
      std::copy(mic, mic + part, clean);
    mic += part;
    n -= part;
    if (t.tap != nullptr) t.tap(t.tap_ctx, clean, got);
    voice_sender_push(t.sender, clean, got);
    VoiceMessage m;
    while (voice_sender_pop(t.sender, m)) {
      float pcm[kVoiceFrame];
      if (!t.decoder.decode(m.bytes + kVoiceHeader, m.size - kVoiceHeader, pcm)) continue;
      for (const float x : pcm) {
        if (t.count == MicTest::kHeld) {  // not being played: the oldest goes
          t.head = (t.head + 1) % MicTest::kHeld;
          t.count--;
        }
        t.held[(t.head + t.count++) % MicTest::kHeld] = x;
      }
    }
  }
  t.level_db = t.sender.level_db;
  t.open = t.sender.gate;
}

int mic_test_pull(MicTest& t, float* mono, int n) {
  n = std::min(n, t.count);
  for (int i = 0; i < n; i++) {
    mono[i] = t.held[t.head];
    t.head = (t.head + 1) % MicTest::kHeld;
  }
  t.count -= n;
  if (t.cancel) {
    shift_up(t.shift, mono, n);
    const float goal = t.echo.coupling_db() > audio::kHeadphonesDb ? kMicTestOnSpeakers : 1;
    for (int i = 0; i < n; i++) {
      t.gain += (goal - t.gain) * 0.0002f;
      mono[i] *= t.gain;
    }
  }
  if (t.guarded) t.guard.pass(mono, n);
  return n;
}

void mic_test_mix(MicTest& t, audio::Synth& synth, int bus) {
  if (!t.stream.valid()) t.stream = synth.stream(bus);
  if (!t.stream.valid()) return;
  // Two frames ahead of the device; what has piled up past that (a hitch) is let go, so the voice
  // never falls behind the mouth.
  while (synth.queued(t.stream) < 2 * kVoiceFrame && t.count > 0) {
    float pcm[audio::kEchoHop];
    const int got = mic_test_pull(t, pcm, audio::kEchoHop);
    synth.feed(t.stream, pcm, got);
  }
  while (t.count > 2 * kVoiceFrame) {
    t.head = (t.head + 1) % MicTest::kHeld;
    t.count--;
  }
}

void mic_test_stop(MicTest& t, audio::Synth& synth) {
  if (t.stream.valid()) synth.stop(t.stream);
  t.stream = {};
  t.head = t.count = 0;
}

std::string_view mic_test_words(const MicTest& t) {
  switch (t.guard.state()) {
    case audio::Howl::clear:
      break;
    case audio::Howl::checking:
    case audio::Howl::lowered:
      return "Your speakers fed back into the microphone, so your voice is played more quietly. "
             "Use headphones, or turn the speakers down.";
    case audio::Howl::stopped:
      return "Your speakers keep feeding back into the microphone, so the test stopped. Use "
             "headphones to hear yourself.";
  }
  return "";
}

}  // namespace ge::net
