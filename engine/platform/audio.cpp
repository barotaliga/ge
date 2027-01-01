// The audio device over SDL3: the audio subsystem's lifetime and the stream's callback, which
// pulls in chunks into a buffer on the stack and hands them to SDL; the microphone's stream, read
// from the game thread.
//
// ge:summary The audio device implemented on SDL3: the output callback and the microphone stream
// ge:keywords sdl sdl3 audio-stream callback device-stream put-audio-stream-data
// ge:keywords get-audio-stream-data recording microphone
// ge:skill platform audio
// ge:test tests/platform_audio_test.cpp
#include "platform/audio.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "core/output.hpp"

namespace ge::platform {

namespace out = core::output;

namespace {
// Frames a chunk: the pull renders this many at a time into the stack buffer.
constexpr int kChunk = 512;
}  // namespace

struct AudioOut::Impl {
  SDL_AudioStream* stream = nullptr;
  AudioPull pull = nullptr;
  void* user = nullptr;
  int rate = 48000;
  std::atomic<uint64_t> pulled{0};
  // What was played, one channel: the device's thread writes, the game's reads.
  std::vector<float> played;  // made at the first `listen_played`
  std::atomic<bool> listening{false};
  std::atomic<uint64_t> wrote{0}, read{0};
};

namespace {

void keep_played(AudioOut::Impl& impl, const float* stereo, int n) {
  const size_t size = impl.played.size();
  const uint64_t at = impl.wrote.load(std::memory_order_relaxed);
  const uint64_t room = size - (at - impl.read.load(std::memory_order_acquire));
  const auto keep = static_cast<int>(std::min<uint64_t>(room, static_cast<uint64_t>(n)));
  for (int i = 0; i < keep; i++)
    impl.played[(at + static_cast<uint64_t>(i)) % size] =
        0.5f * (stereo[size_t{2} * i] + stereo[size_t{2} * i + 1]);
  impl.wrote.store(at + static_cast<uint64_t>(keep), std::memory_order_release);
}

// The playback (or recording) device of that name, 0 for none.
SDL_AudioDeviceID device_named(const std::string& name, bool recording) {
  int count = 0;
  SDL_AudioDeviceID* ids =
      recording ? SDL_GetAudioRecordingDevices(&count) : SDL_GetAudioPlaybackDevices(&count);
  SDL_AudioDeviceID found = 0;
  for (int i = 0; ids != nullptr && i < count && found == 0; i++) {
    const char* n = SDL_GetAudioDeviceName(ids[i]);
    if (n != nullptr && name == n) found = ids[i];
  }
  SDL_free(ids);
  return found;
}

std::vector<std::string> names_of(bool recording) {
  std::vector<std::string> names;
  if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return names;
  int count = 0;
  SDL_AudioDeviceID* ids =
      recording ? SDL_GetAudioRecordingDevices(&count) : SDL_GetAudioPlaybackDevices(&count);
  for (int i = 0; ids != nullptr && i < count; i++) {
    const char* name = SDL_GetAudioDeviceName(ids[i]);
    if (name != nullptr) names.emplace_back(name);
  }
  SDL_free(ids);
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
  return names;
}

void SDLCALL feed(void* userdata, SDL_AudioStream* stream, int additional, int /*total*/) {
  auto* impl = static_cast<AudioOut::Impl*>(userdata);
  float buffer[2 * kChunk];
  int frames = additional / static_cast<int>(2 * sizeof(float));
  while (frames > 0) {
    const int n = frames < kChunk ? frames : kChunk;
    impl->pull(buffer, n, impl->user);
    if (impl->listening.load(std::memory_order_acquire)) keep_played(*impl, buffer, n);
    SDL_PutAudioStreamData(stream, buffer, n * static_cast<int>(2 * sizeof(float)));
    impl->pulled.fetch_add(static_cast<uint64_t>(n), std::memory_order_relaxed);
    frames -= n;
  }
}

}  // namespace

AudioOut::AudioOut(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

AudioOut::~AudioOut() {
  if (impl_->stream) SDL_DestroyAudioStream(impl_->stream);
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

uint64_t AudioOut::frames_pulled() const { return impl_->pulled.load(std::memory_order_relaxed); }

const char* AudioOut::driver() const {
  const char* d = SDL_GetCurrentAudioDriver();
  return d ? d : "";
}

bool audio_available() {
  if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return false;
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
  return true;
}

std::unique_ptr<AudioOut> open_audio(const AudioDesc& desc) {
  if (!desc.pull) {
    out::error("platform: open_audio needs a pull (AudioDesc::pull); skill: platform.");
    return nullptr;
  }
  if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
    out::error(std::string("platform: no audio driver (") + SDL_GetError() +
               "). In a container run with SDL_AUDIO_DRIVER=dummy; skill: platform.");
    return nullptr;
  }
  auto impl = std::make_unique<AudioOut::Impl>();
  impl->pull = desc.pull;
  impl->user = desc.user;
  impl->rate = desc.rate;
  const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, desc.rate};
  impl->stream =
      SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, impl.get());
  if (!impl->stream) {
    out::error(std::string("platform: no audio output to open (") + SDL_GetError() +
               "). A headless run uses SDL_AUDIO_DRIVER=dummy; skill: platform.");
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return nullptr;
  }
  SDL_ResumeAudioStreamDevice(impl->stream);
  return std::unique_ptr<AudioOut>(new AudioOut(std::move(impl)));
}

std::vector<std::string> audio_devices() { return names_of(false); }

bool move_audio(AudioOut& out, const std::string& name) {
  SDL_AudioDeviceID device = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
  if (!name.empty()) {
    device = device_named(name, false);
    if (device == 0) return false;
  }
  AudioOut::Impl& impl = *out.impl_;
  const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, impl.rate};
  SDL_AudioStream* next = SDL_OpenAudioDeviceStream(device, &spec, feed, &impl);  // held
  if (next == nullptr) return false;
  SDL_DestroyAudioStream(impl.stream);  // its thread has stopped pulling when this returns
  impl.stream = next;
  SDL_ResumeAudioStreamDevice(next);
  return true;
}

void pause_audio(AudioOut& out) { SDL_PauseAudioStreamDevice(out.impl_->stream); }
void resume_audio(AudioOut& out) { SDL_ResumeAudioStreamDevice(out.impl_->stream); }

void listen_played(AudioOut& out, bool on) {
  AudioOut::Impl& impl = *out.impl_;
  if (on == impl.listening.load(std::memory_order_relaxed)) return;
  if (on) {
    if (impl.played.empty()) impl.played.assign(static_cast<size_t>(impl.rate), 0.0f);
    impl.read.store(impl.wrote.load(std::memory_order_acquire), std::memory_order_release);
  }
  impl.listening.store(on, std::memory_order_release);
}

int read_audio_played(AudioOut& out, float* mono, int max) {
  AudioOut::Impl& impl = *out.impl_;
  if (impl.played.empty()) return 0;
  const uint64_t at = impl.read.load(std::memory_order_relaxed);
  const uint64_t there = impl.wrote.load(std::memory_order_acquire) - at;
  const auto n =
      static_cast<int>(std::min<uint64_t>(there, static_cast<uint64_t>(std::max(max, 0))));
  for (int i = 0; i < n; i++)
    mono[i] = impl.played[(at + static_cast<uint64_t>(i)) % impl.played.size()];
  impl.read.store(at + static_cast<uint64_t>(n), std::memory_order_release);
  return n;
}

std::vector<std::string> audio_in_devices() { return names_of(true); }

struct AudioIn::Impl {
  SDL_AudioStream* stream = nullptr;
};

AudioIn::AudioIn(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

AudioIn::~AudioIn() {
  if (impl_->stream) SDL_DestroyAudioStream(impl_->stream);
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

const char* AudioIn::driver() const {
  const char* d = SDL_GetCurrentAudioDriver();
  return d ? d : "";
}

std::unique_ptr<AudioIn> open_audio_in(int rate, const std::string& name) {
  if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
    out::error(std::string("platform: no audio driver for the microphone (") + SDL_GetError() +
               "). In a container run with SDL_AUDIO_DRIVER=dummy; skill: platform.");
    return nullptr;
  }
  auto impl = std::make_unique<AudioIn::Impl>();
  const SDL_AudioSpec spec{SDL_AUDIO_F32, 1, rate};
  const SDL_AudioDeviceID device =
      name.empty() ? SDL_AUDIO_DEVICE_DEFAULT_RECORDING : device_named(name, true);
  if (device == 0) SDL_SetError("none is called %s", name.c_str());
  if (device != 0) impl->stream = SDL_OpenAudioDeviceStream(device, &spec, nullptr, nullptr);
  if (!impl->stream) {
    out::error(std::string("platform: no microphone to open (") + SDL_GetError() +
               "). Check that one is connected and that the app may use it (the system's privacy "
               "settings); voice chat still plays the others; skill: platform.");
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return nullptr;
  }
  SDL_ResumeAudioStreamDevice(impl->stream);
  return std::unique_ptr<AudioIn>(new AudioIn(std::move(impl)));
}

int read_audio_in(AudioIn& in, float* mono, int max) {
  if (max <= 0) return 0;
  const int got =
      SDL_GetAudioStreamData(in.impl_->stream, mono, max * static_cast<int>(sizeof(float)));
  const int frames = got > 0 ? got / static_cast<int>(sizeof(float)) : 0;
  in.read_ += static_cast<uint64_t>(frames);
  return frames;
}

}  // namespace ge::platform
