// THE HOWL CAUGHT (acoustic feedback, what a microphone beside its own loudspeaker does): a sound
// that goes out of the speaker, into the microphone and out again a little louder each time round
// until it is one loud tone. The guard stands on the way to the speaker of anything played back
// from a live microphone.
//
//   clear      all is well: the sound passes
//   checking   it looks like a howl (below): the sound is cut at once, and the guard listens to
//              what still comes in. A howl has lost what fed it and dies away; somebody whistling,
//              or music in the room, is still there, and the sound comes back as it was
//   lowered    it was a howl: the sound comes back 12 dB down
//   stopped    and howled again: it stays off until `reset`
//
// IT LOOKS LIKE A HOWL when one narrow tone holds most of the sound for `kHold` without moving or
// falling (speech has harmonics and its pitch wanders), or when the sound is louder than speech
// gets for as long. Whatever it does, nothing leaves louder than `kCeiling`, so even the moment
// before it is caught hurts nobody's ears.
//
// Deterministic, one thread, allocates only when made; adds no delay.
//
// ge:summary The howl of a microphone beside its loudspeaker caught and cut: feedback detection
// ge:keywords howl acoustic-feedback larsen rundgang feedback-detection microphone speaker tone
// ge:keywords peak persistence mute ceiling limiter monitor hear-yourself mic-test
// ge:skill audio net
// ge:test tests/audio_howl_test.cpp
#pragma once

#include <cstdint>
#include <memory>

namespace ge::audio {

enum class Howl : uint8_t { clear, checking, lowered, stopped };

class HowlGuard {
 public:
  static constexpr double kHold = 0.2;     // s a tone stands before it is suspected
  static constexpr float kCeiling = 0.5f;  // the loudest sample let out
  static constexpr double kCheck = 0.6;    // s of listening with the sound cut
  static constexpr double kFell = 10;      // dB quieter by then: it was fed by the speaker

  HowlGuard();
  ~HowlGuard();
  HowlGuard(const HowlGuard&) = delete;
  HowlGuard& operator=(const HowlGuard&) = delete;

  // `n` mono samples at kRate on their way to the speaker, in place.
  void pass(float* mono, int n);
  Howl state() const;
  int caught() const;     // howls since `reset`
  float tone_hz() const;  // the last one's pitch, 0 when it had none
  void reset();

  struct Impl;

 private:
  std::unique_ptr<Impl> impl_;
};

}  // namespace ge::audio
