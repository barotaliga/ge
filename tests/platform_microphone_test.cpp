// The player's microphone (engine/platform/microphone.hpp) on SDL's dummy driver: open only while
// it is wanted, the default in place of one that is not there, and nothing for voice chat while the
// player hears themselves.
//
// ge:summary Test: the microphone opens when wanted, falls back to the default, tests in private
// ge:keywords test microphone voice_device voice_test dummy-driver unplugged voice-chat
// ge:skill platform audio testing
#include "platform/microphone.hpp"

#include <chrono>
#include <cstdlib>
#include <thread>

#include "audio/synth.hpp"
#include "check.hpp"
#include "console/console.hpp"

using namespace ge::platform;

TEST(the_microphone_is_the_players_and_the_test_is_private) {
#if defined(_WIN32)
  _putenv_s("SDL_AUDIO_DRIVER", "dummy");
#else
  setenv("SDL_AUDIO_DRIVER", "dummy", 1);
#endif
  if (!audio_available() || !open_audio_in()) {
    ge::test::skip("no microphone, not even SDL's dummy");
    return;
  }
  ge::audio::Synth synth;
  auto out =
      open_audio({.pull = [](float* o, int n,
                             void* user) { static_cast<ge::audio::Synth*>(user)->render(o, n); },
                  .user = &synth});
  CHECK(out != nullptr);
  if (!out) return;
  ge::console::Console con;
  Microphone mic;
  mic.bind(con);
  con.execute("voice_device \"Headset 9\"");
  ge::net::VoiceConfig voice;
  float pcm[4800];
  const auto run = [&](double seconds) {  // the samples voice chat got meanwhile
    int got = 0;
    const auto from = std::chrono::steady_clock::now();
    for (auto now = from; now < from + std::chrono::duration<double>(seconds);
         now = std::chrono::steady_clock::now()) {
      mic.follow(out.get(), synth, 0, voice, con,
                 static_cast<uint64_t>(now.time_since_epoch().count()));
      got += mic.read(pcm, 4800);
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return got;
  };
  CHECK(run(0.1) == 0);  // nobody wants it
  mic.talk(true);
  CHECK_MSG(run(1) > 4800, "the microphone gave voice chat nothing (skill: platform)");
  CHECK(con.output().back() ==
        "The microphone Headset 9 is not connected; the default one is used.");
  const size_t said = con.output().size();
  mic.test(true);
  CHECK(run(0.3) == 0);  // heard by nobody else
  CHECK(con.output().size() == said);
  CHECK(mic.testing() && mic.meter().open);
  CHECK(!mic.missing());
  mic.test(false);
  CHECK(run(0.5) > 0);
}
