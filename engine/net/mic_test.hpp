// HEAR YOURSELF: the microphone test on a game's Audio page. The player's own voice, as the others
// would get it (the gate, the codec at the player's bitrate), played back to them at once, with a
// level for a meter beside the sensitivity. Nothing is sent, and no game has to be joined.
//
// ON LOUDSPEAKERS this is a loop, and a loop howls. Two things stop it: what the speakers played is
// taken out of the microphone first (audio/echo.hpp), and the guard (audio/howl.hpp) cuts a howl
// that builds all the same, then plays on more quietly, then not at all. `mic_test_words` says
// which, for the page. With headphones neither changes the sound.
//
// A frame's use, once a game frame while the test is on:
//   mic_test_played(t, mono, n)   what the output device was given since (platform/audio.hpp's
//                                 `read_audio_played`): every sound of the game, not the voice
//                                 alone
//   mic_test_heard(t, mic, n)     the microphone's samples since
//   mic_test_mix(t, synth, bus)   the voice onto the synth; `mic_test_stop` lets its stream go
//
// Push to talk needs no key here: the test is open, as if the key were held.
//
// ge:summary Hear yourself: the microphone test, the voice back through the codec without a howl
// ge:keywords mic-test microphone-test hear-yourself loopback sidetone monitor voice_test meter
// ge:keywords howl feedback rundgang echo headphones loudspeaker sensitivity voice-chat
// ge:skill net audio
// ge:test tests/net_mic_test_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "audio/echo.hpp"
#include "audio/howl.hpp"
#include "audio/synth.hpp"
#include "net/voice.hpp"

namespace ge::net {

// Every frequency moved up by a few Hz. What comes back from the speaker is then never quite the
// voice it is taken from, so the canceller does not mistake the voice for its own echo (a long
// vowel is the same a tenth of a second later), and a howl has no one tone to build on. Nobody
// hears it in speech.
struct VoiceShift {
  double hz = 5;
  double x[2] = {}, in[2][4][2] = {}, out[2][4][2] = {}, late = 0, phase = 0;
};

inline constexpr float kMicTestOnSpeakers = 0.5f;  // -6 dB: that much further from a howl

struct MicTest {
  VoiceSender sender;
  VoiceDecoder decoder;
  audio::EchoCanceller echo;
  audio::HowlGuard guard;
  VoiceShift shift;
  float gain = 1;  // glides to kMicTestOnSpeakers while the speakers are heard in the microphone
  audio::StreamId stream;
  bool cancel = true;   // false: the microphone as it is (voice_echo 0)
  bool guarded = true;  // false: a howl is let build (a lab's, to show it)
  void (*tap)(void* ctx, const float* clean, int n) = nullptr;  // the cleaned microphone, a lab's
  void* tap_ctx = nullptr;
  float level_db = -120;  // the microphone's, cleaned: what `voice_threshold` is held against
  bool open = false;      // the gate is letting the voice through
  // Voice ready to play, a ring.
  static constexpr int kHeld = 16 * kVoiceFrame;
  float held[kHeld] = {};
  int head = 0, count = 0;
};

// False, with `error` set, when the codec refuses the settings.
bool mic_test_start(MicTest& t, const VoiceConfig& config, std::string& error);
void mic_test_played(MicTest& t, const float* mono, int n);
void mic_test_heard(MicTest& t, const float* mic, int n);
// The oldest `n` samples of the voice, guarded: how many there were.
int mic_test_pull(MicTest& t, float* mono, int n);
void mic_test_mix(MicTest& t, audio::Synth& synth, int bus);
void mic_test_stop(MicTest& t, audio::Synth& synth);

// What the page says under the test, in a player's words; "" while there is nothing to say.
std::string_view mic_test_words(const MicTest& t);

}  // namespace ge::net
