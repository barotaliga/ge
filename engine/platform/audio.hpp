// THE AUDIO DEVICE: one output stream to the default playback device, pulled from a callback on
// the platform's audio thread. The engine renders at one fixed rate and format (interleaved
// stereo float, `AudioDesc::rate`) and the platform converts to whatever the hardware runs at
// (a Bluetooth headset's 16 kHz, a desktop's 44.1 or 48 kHz), so nothing above this ever sees
// the hardware's format, and a sound's bits never depend on it.
//
// THE PULL is called on the device's thread with a frame count; it fills that many interleaved
// stereo frames (the synth's `render`). It must not block, lock or allocate: everything it needs
// arrives through the synth's ring. Losing focus does not stop the stream; the game silences its
// buses (and `pause_audio` holds the device where the platform wants the session given back).
//
// THE DEVICE CHOSEN: the system's default output unless the player names another
// (`audio_devices` lists them, `move_audio` moves the stream there, held and let go so the pull
// never runs on two threads at once).
//
// THE MICROPHONE (`AudioIn`): the default recording device as one mono float stream at the rate
// asked for (48 kHz for voice chat, net/voice.hpp), converted by the platform from whatever the
// device runs at. The game thread reads what has been captured since its last read
// (`read_audio_in`), a frame or a tick at a time; nothing is pulled on another thread. A device the
// player has not allowed (a phone's or a desktop's microphone permission) does not open, or opens
// and gives silence. The player's own choice of one, and the microphone as a game uses it, is
// platform/microphone.hpp.
//
// WHAT WAS PLAYED, kept for who listens (`listen_played`, `read_audio_played`): the mix as the
// device took it, as one channel, for the echo canceller (audio/echo.hpp) to take out of the
// microphone. Off, it costs a flag's read.
//
// HEADLESS: SDL's `dummy` driver (SDL_AUDIO_DRIVER=dummy) consumes the stream at the device's
// rate with no hardware, so a test runs the real device path in a container.
// `audio_available()` says whether any output can be opened.
//
// ge:summary The audio device: one stereo float output pulled on the device thread; the microphone
// ge:keywords platform audio device output stream playback callback pull sdl dummy-driver
// ge:keywords audio-thread open_audio pause_audio resume_audio audio_available frames-pulled
// ge:keywords audio_devices move_audio output-device sound-device playback-device
// ge:keywords listen_played read_audio_played played-sound loopback-tap audio_in_devices
// ge:keywords microphone recording capture audio-in open_audio_in read_audio_in voice-chat
// ge:skill platform audio
// ge:test tests/platform_audio_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ge::platform {

// Fill `frames` interleaved stereo frames into `out`. Called on the device's thread.
using AudioPull = void (*)(float* out, int frames, void* user);

struct AudioDesc {
  int rate = 48000;  // what the pull renders at; the platform converts
  AudioPull pull = nullptr;
  void* user = nullptr;
};

class AudioOut {
 public:
  ~AudioOut();
  AudioOut(const AudioOut&) = delete;
  AudioOut& operator=(const AudioOut&) = delete;

  // Frames the pull has been asked for since the device opened (any thread).
  uint64_t frames_pulled() const;
  // The driver in use ("pipewire", "pulseaudio", "alsa", "coreaudio", "wasapi", "dummy", ...).
  const char* driver() const;

  struct Impl;

 private:
  explicit AudioOut(std::unique_ptr<Impl> impl);
  friend std::unique_ptr<AudioOut> open_audio(const AudioDesc& desc);
  friend bool move_audio(AudioOut& out, const std::string& name);
  friend void pause_audio(AudioOut& out);
  friend void resume_audio(AudioOut& out);
  friend void listen_played(AudioOut& out, bool on);
  friend int read_audio_played(AudioOut& out, float* mono, int max);
  std::unique_ptr<Impl> impl_;
};

// Whether an output device can be opened in this process.
bool audio_available();

// Open the default output and start pulling. Returns nullptr after an agent-actionable error
// line when it cannot (no device, no driver).
std::unique_ptr<AudioOut> open_audio(const AudioDesc& desc);

// The playback devices' names, as the system lists them (none when there is no driver).
std::vector<std::string> audio_devices();
// The output moved to the playback device called `name` ("" the system's default), the pull and
// what it was pulled so far kept. False, the output left where it was, when no device has that
// name or it does not open.
bool move_audio(AudioOut& out, const std::string& name);

// Hold the device (it stops pulling) and let it go again.
void pause_audio(AudioOut& out);
void resume_audio(AudioOut& out);

// Keep what is played from now on (up to a second of it), or stop.
void listen_played(AudioOut& out, bool on);
// Up to `max` frames played since the last read, oldest first, both channels' mean: how many.
int read_audio_played(AudioOut& out, float* mono, int max);

class AudioIn {
 public:
  ~AudioIn();
  AudioIn(const AudioIn&) = delete;
  AudioIn& operator=(const AudioIn&) = delete;

  // Frames read since the device opened.
  uint64_t frames_read() const { return read_; }
  const char* driver() const;

  struct Impl;

 private:
  explicit AudioIn(std::unique_ptr<Impl> impl);
  friend std::unique_ptr<AudioIn> open_audio_in(int rate, const std::string& name);
  friend int read_audio_in(AudioIn& in, float* mono, int max);
  std::unique_ptr<Impl> impl_;
  uint64_t read_ = 0;
};

// The recording devices' names, as the system lists them (none when there is no driver).
std::vector<std::string> audio_in_devices();
// Open the microphone called `name` ("" the system's default, followed when the player changes
// it), mono at `rate`, and start capturing. Returns nullptr after an agent-actionable error line
// when it cannot (no device of that name, no driver, permission refused).
std::unique_ptr<AudioIn> open_audio_in(int rate = 48000, const std::string& name = {});
// Up to `max` mono frames captured since the last read, into `mono`: how many.
int read_audio_in(AudioIn& in, float* mono, int max);

}  // namespace ge::platform
