// THE PLAYER'S MICROPHONE, for voice chat and for the Audio page: which one, whether the speakers
// are taken out of it, and the test that plays the player's own voice back (net/mic_test.hpp).
// One per game. It is open only while somebody wants it: voice chat (`talk`) or the test.
//
// A game's use:
//   mic.bind(console)                        once, before its config runs
//   mic.follow(out, synth, bus, voice, con, now_ns)   once a frame: the device opened, closed or
//                                            moved, what it picked up cleaned, the test played
//   mic.talk(true); n = mic.read(pcm, max)   voice chat: the cleaned microphone at 48 kHz, for
//                                            net/voice.hpp's `voice_sender_push`. Nothing comes
//                                            while the test is on: it is heard by nobody else
//   ui::MicRows rows(menu, mic)              the Audio page's rows
//
// A MICROPHONE PULLED OUT leaves the system's default in its place, and `voice_device` keeps the
// player's choice: plugged in again, it is used again.
//
// Settings: `voice_device`, `voice_echo`. Commands: `voice_devices`, `voice_test`.
//
// ge:summary The player's microphone: chosen, followed when unplugged, echo-free, and its test
// ge:keywords microphone voice_device voice_devices voice_test voice_echo mic-test hear-yourself
// ge:keywords input-device hot-plug unplugged echo-cancellation voice-chat capture mic-desk
// ge:skill platform audio net
// ge:test tests/platform_microphone_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "audio/echo.hpp"
#include "net/voice.hpp"
#include "platform/audio.hpp"
#include "ui/mic_rows.hpp"

namespace ge::console {
class Console;
}
namespace ge::net {
struct MicTest;
}

namespace ge::platform {

class Microphone : public ui::MicDesk {
 public:
  Microphone();
  ~Microphone() override;
  Microphone(const Microphone&) = delete;
  Microphone& operator=(const Microphone&) = delete;

  void bind(console::Console& con);
  // `out` the device the synth plays on (none: nothing to take out, nothing to hear).
  void follow(AudioOut* out, audio::Synth& synth, int bus, const net::VoiceConfig& voice,
              console::Console& con, uint64_t now_ns);

  // Voice chat wants the microphone, or has done with it.
  void talk(bool on) { talk_ = on; }
  int read(float* mono, int max);
  // Somebody wants it and none could be opened: for a game to say once (`words` speaks for the
  // test).
  bool missing() const { return none_; }

  // --- ui::MicDesk ---
  const std::vector<std::string>& devices() override;
  std::string device() const override { return device_; }
  void choose(const std::string& name) override;
  bool testing() const override { return testing_; }
  void test(bool on) override { testing_ = on; }
  ui::MicMeter meter() const override;
  std::string words() const override;

 private:
  void list(uint64_t now_ns);
  void settle(console::Console& con, uint64_t now_ns);

  console::Console* con_ = nullptr;
  std::string device_;  // voice_device
  bool echo_ = true;    // voice_echo
  bool talk_ = false, testing_ = false, test_runs_ = false;
  std::unique_ptr<AudioIn> in_;
  std::string open_on_;  // the name `in_` was opened by
  std::string asked_;    // the device last asked for, so a missing one is said once
  uint64_t retry_ns_ = 0;
  bool none_ = false;  // no microphone opened at the last try
  std::vector<std::string> devices_;
  uint64_t listed_ns_ = 0;
  uint64_t silent_ = 0;  // samples of exact silence in a row
  std::unique_ptr<net::MicTest> test_;
  std::unique_ptr<audio::EchoCanceller> cleaner_;  // voice chat's
  std::vector<float> ready_;                       // cleaned, for `read`; a ring
  size_t head_ = 0, count_ = 0;
  net::VoiceMode mode_ = net::VoiceMode::push_to_talk;
  float opens_db_ = -120;
};

}  // namespace ge::platform
