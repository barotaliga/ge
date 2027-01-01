// THE SPEAKER TAKEN OUT OF THE MICROPHONE (acoustic echo cancelling): a player on loudspeakers has
// the game and the other players' voices in the microphone too. The canceller is told what was
// played, learns the way from the speaker to the microphone (the device's delay, the room), and
// takes that away from what the microphone picked up, so the others do not hear themselves and a
// player who listens to their own voice does not howl.
//
// HOW. Every hop (10 ms) of microphone is compared with the last `tail_s` of what was played. The
// way between them is a filter, held as one spectrum for each 10 ms of it; a Kalman filter in every
// frequency bin carries how unsure it is of each (`unsure`) and learns by that, against how much of
// the microphone it cannot explain. Somebody speaking is the unexplained part, so the learning
// slows by itself while they do and nothing has to detect speech. What the filter still expects to
// have missed is then turned down, bin by bin (`kQuietest` at most). Nothing played, or headphones:
// nothing is expected in the microphone and it passes as it was.
//
// THE TWO STREAMS run at one rate (`kRate`): `played` is told before the `heard` it may be in, and
// may come in bursts. They are lined up at the first `heard` and then counted; when they slide
// apart (a device moved, a hitch) they are lined up again, and the filter learns the way anew.
//
// DELAY: a hop is given back a hop later (`kEchoHop` samples, 10 ms), and a caller whose reads are
// not whole hops waits for the rest of one. COST: the `mic-test` lab's table.
//
// Deterministic (core/libm, no clock). One thread; allocates only when made.
//
// ge:summary Echo cancelling: what the speakers played taken out of what the microphone heard
// ge:keywords aec acoustic-echo echo-cancellation echo-canceller kalman adaptive-filter residual
// ge:keywords loudspeaker speaker microphone feedback howl rundgang voice-chat coupling headphones
// ge:skill audio net
// ge:test tests/audio_echo_test.cpp
#pragma once

#include <memory>

namespace ge::audio {

inline constexpr int kEchoHop = 480;  // 10 ms at kRate

struct EchoSettings {
  // The longest way from the speaker back: both devices' buffers and the room's ring.
  double tail_s = 0.32;
};

class EchoCanceller {
 public:
  explicit EchoCanceller(const EchoSettings& settings = {});
  ~EchoCanceller();
  EchoCanceller(const EchoCanceller&) = delete;
  EchoCanceller& operator=(const EchoCanceller&) = delete;

  // The next `n` mono samples that went to the speakers.
  void played(const float* mono, int n);
  // The microphone's next `n`. Writes the cleaned samples ready so far to `out` (room for
  // `n + kEchoHop`): how many, always whole hops.
  int heard(const float* mic, int n, float* out);

  // How loud the speakers come back in the microphone, against what was played, dB: near 0 for a
  // laptop turned up, -120 with headphones or before anything was learnt.
  float coupling_db() const;
  // How much quieter the echo is in what was given back than in the microphone, dB (the last
  // second in which something was played; 0 when nothing was).
  float removed_db() const;
  // Everything forgotten: another device, another room.
  void reset();

  struct Impl;

 private:
  std::unique_ptr<Impl> impl_;
};

inline constexpr float kHeadphonesDb = -28;

}  // namespace ge::audio
