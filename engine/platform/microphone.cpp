// The player's microphone (platform/microphone.hpp).
//
// ge:summary The microphone opened, moved and read each frame for voice chat or the test
// ge:keywords microphone voice_device voice_echo voice_test hot-plug settle pump
// ge:skill platform audio net
// ge:test tests/platform_microphone_test.cpp
#include "platform/microphone.hpp"

#include <algorithm>

#include "console/console.hpp"
#include "net/mic_test.hpp"

namespace ge::platform {

namespace {

constexpr uint64_t kSecond = 1'000'000'000;
constexpr int kRate = net::kVoiceRate;
constexpr size_t kReady = kRate / 2;        // voice chat reads every frame; half a second
constexpr uint64_t kSilent = 2ull * kRate;  // that much of exact zeros: muted or refused

}  // namespace

Microphone::Microphone() = default;
Microphone::~Microphone() = default;

void Microphone::bind(console::Console& con) {
  con_ = &con;
  con.cvars().bind({.name = "voice_device",
                    .fallback = "",
                    .flags = console::kArchive,
                    .help = "The microphone your voice is taken from.",
                    .kind = console::CvarKind::text,
                    .values = "\"\": the system's default (the default); NAME: that microphone, as "
                              "voice_devices lists them"},
                   &device_);
  con.cvars().bind({.name = "voice_echo",
                    .fallback = "1",
                    .flags = console::kArchive,
                    .help = "Takes the game's own sound out of your microphone, so the others do "
                            "not hear themselves through your speakers.",
                    .kind = console::CvarKind::boolean},
                   &echo_);
  con.add_command("voice_devices",
                  "voice_devices: Lists the microphones, by the names voice_device takes.",
                  [](console::Console& c, const console::Args&) {
                    const std::vector<std::string> all = audio_in_devices();
                    c.print(all.empty() ? "No microphones." : "Microphones:");
                    for (const std::string& d : all) c.print(d);
                  });
  con.add_command("voice_test",
                  "voice_test [0|1]: Plays your own voice back to you, as the others hear it. "
                  "Nobody else hears the test.",
                  [this](console::Console& c, const console::Args& args) {
                    testing_ = args.size() > 1 ? args[1] != "0" : !testing_;
                    c.print(testing_ ? "You hear yourself now. Use headphones if you can; "
                                       "voice_test 0 ends it."
                                     : "The microphone test is off.");
                  });
}

const std::vector<std::string>& Microphone::devices() {
  if (listed_ns_ == 0) devices_ = audio_in_devices(), listed_ns_ = 1;
  return devices_;
}

void Microphone::choose(const std::string& name) {
  if (con_ != nullptr)
    con_->cvars().set("voice_device", name, console::Source::local);
  else
    device_ = name;
}

// The devices read again every two seconds while the microphone or its rows are in use.
void Microphone::list(uint64_t now_ns) {
  if (listed_ns_ == 0 || now_ns < listed_ns_ + 2 * kSecond) return;
  devices_ = audio_in_devices();
  listed_ns_ = now_ns;
}

void Microphone::settle(console::Console& con, uint64_t now_ns) {
  if (!talk_ && !testing_) {
    in_.reset();
    none_ = false;
    retry_ns_ = 0;
    return;
  }
  devices();
  const bool there = std::find(devices_.begin(), devices_.end(), device_) != devices_.end();
  const std::string want = there ? device_ : std::string();
  if (asked_ != device_ + (there ? "+" : "-")) {
    asked_ = device_ + (there ? "+" : "-");
    if (!there && !device_.empty())
      con.print("The microphone " + device_ + " is not connected; the default one is used.");
  }
  if (in_ != nullptr && open_on_ == want) return;
  if (in_ == nullptr && now_ns < retry_ns_) return;
  in_.reset();
  if (!devices_.empty()) in_ = open_audio_in(kRate, want);
  open_on_ = want;
  none_ = in_ == nullptr;
  retry_ns_ = now_ns + 3 * kSecond;
  silent_ = 0;
  if (cleaner_) cleaner_->reset();
  if (test_) test_->echo.reset(), test_->guard.reset();
}

void Microphone::follow(AudioOut* out, audio::Synth& synth, int bus, const net::VoiceConfig& voice,
                        console::Console& con, uint64_t now_ns) {
  list(now_ns);
  settle(con, now_ns);
  mode_ = voice.mode;
  opens_db_ = voice.open_db;
  // The voice settings changed while the test is on are heard at once.
  const bool run = testing_ && in_ != nullptr;
  if (run && test_ != nullptr && test_runs_) {
    const net::VoiceConfig& c = test_->sender.config;
    const net::VoiceMode mode =
        voice.mode == net::VoiceMode::push_to_talk ? net::VoiceMode::open : voice.mode;
    if (c.codec.bitrate != voice.codec.bitrate || c.open_db != voice.open_db || c.mode != mode ||
        c.hangover_s != voice.hangover_s) {
      std::string error;
      net::VoiceConfig next = voice;
      next.mode = mode;
      if (!net::voice_sender_init(test_->sender, next, error)) con.print(error);
    }
  }
  if (run && !test_runs_) {
    if (test_ == nullptr) test_ = std::make_unique<net::MicTest>();
    std::string error;
    test_runs_ = net::mic_test_start(*test_, voice, error);
    if (!test_runs_) {
      con.print(error);
      testing_ = false;
    }
  } else if (!run && test_runs_) {
    net::mic_test_stop(*test_, synth);
    test_runs_ = false;
  }
  if (out != nullptr) listen_played(*out, in_ != nullptr && echo_);
  if (in_ == nullptr) {
    count_ = 0;
    return;
  }
  if (!test_runs_ && echo_ && cleaner_ == nullptr)
    cleaner_ = std::make_unique<audio::EchoCanceller>();
  if (test_ != nullptr) test_->cancel = echo_;

  float pcm[audio::kEchoHop], clean[2 * audio::kEchoHop];
  for (int n; out != nullptr && (n = read_audio_played(*out, pcm, audio::kEchoHop)) > 0;) {
    if (!echo_) continue;
    if (test_runs_)
      net::mic_test_played(*test_, pcm, n);
    else
      cleaner_->played(pcm, n);
  }
  for (int n; (n = read_audio_in(*in_, pcm, audio::kEchoHop)) > 0;) {
    const bool zero = std::all_of(pcm, pcm + n, [](float x) { return x == 0; });
    silent_ = zero ? silent_ + static_cast<uint64_t>(n) : 0;
    if (test_runs_) {
      net::mic_test_heard(*test_, pcm, n);
      continue;
    }
    const float* from = pcm;
    if (echo_) {
      n = cleaner_->heard(pcm, n, clean);
      from = clean;
    }
    if (ready_.empty()) ready_.assign(kReady, 0.0f);
    for (int i = 0; i < n; i++) {
      if (count_ == kReady) {  // nobody reads: the oldest goes
        head_ = (head_ + 1) % kReady;
        count_--;
      }
      ready_[(head_ + count_++) % kReady] = from[i];
    }
  }
  if (test_runs_) {
    count_ = 0;
    net::mic_test_mix(*test_, synth, bus);
  }
}

int Microphone::read(float* mono, int max) {
  const auto n = static_cast<int>(std::min(count_, static_cast<size_t>(std::max(max, 0))));
  for (int i = 0; i < n; i++) {
    mono[i] = ready_[head_];
    head_ = (head_ + 1) % kReady;
  }
  count_ -= static_cast<size_t>(n);
  return n;
}

ui::MicMeter Microphone::meter() const {
  if (!test_runs_) return {};
  return {.level_db = test_->level_db,
          .opens_db = mode_ == net::VoiceMode::activity ? opens_db_ : -120,
          .open = test_->open};
}

std::string Microphone::words() const {
  if (!testing_) return "";
  if (none_) return "No microphone was found, or the system does not let the game use it.";
  if (silent_ > kSilent)
    return "Nothing comes from this microphone. Is it muted, or not allowed for the game?";
  return test_runs_ ? std::string(net::mic_test_words(*test_)) : "";
}

}  // namespace ge::platform
