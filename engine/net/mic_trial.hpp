// A ROOM FOR THE MICROPHONE TEST: somebody speaks beside a loudspeaker that plays their own voice
// back (net/mic_test.hpp), sample by sample round the loop: the speaker (a laptop's band, driven
// softly into its limit), the devices' delay, the room's ring, the microphone's noise. What the
// `mic-test` lab and the tests measure: whether it howls, for how long, and how much of the voice
// is left.
//
// ge:summary A simulated room round the microphone test: speaker, delay, echo, howl, voice kept
// ge:keywords mic-trial simulated-room loudspeaker room-impulse loop-gain howl echo measure
// ge:skill net audio
// ge:test tests/net_mic_test_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "net/mic_test.hpp"

namespace ge::net {

struct MicRoom {
  double leak_db = 0;     // the speaker's level in the microphone against what was played; -120:
                          // headphones
  double delay_ms = 40;   // both devices' buffers, one way round
  double ring_s = 0.3;    // the room's decay to -60 dB
  double drift_ppm = 0;   // the microphone's clock against the speaker's (two devices)
  double noise_db = -65;  // the microphone's own, dBFS
  double seconds = 12;
  bool cancel = true;     // the echo canceller
  bool guard = true;      // the howl guard
  bool whistle = false;   // a steady tone from the player in the place of speech
  double game_db = -120;  // the game's own sound out of the speaker, dBFS
  bool talks = true;
  uint32_t seed = 1;
};

struct MicTrial {
  std::vector<float> spoken, mic, cleaned, out;  // at kVoiceRate; `out` what the speaker was given
  int howls = 0;                                 // the guard's count
  audio::Howl state = audio::Howl::clear;
  double loud_s = 0;  // the speaker louder than -12 dBFS (speech is spoken at -20)
  double first_caught_s = -1;
  double peak = 0;
  double coupling_db = -120, removed_db = 0;
  double voice_db = 0;    // the cleaned microphone against the voice alone, in the words, dB
  double snr_db = 0;      // and how near: segmental SNR of the cleaned microphone to the voice
  double echo_db = -120;  // what is left between the words, dBFS
};

MicTrial run_mic_trial(const MicRoom& room);

}  // namespace ge::net
