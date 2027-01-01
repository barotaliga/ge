// Hear yourself (engine/net/mic_test.hpp) in simulated rooms (mic_trial.hpp): with a loudspeaker
// that howls as a bare loop the test does not, the guard alone cuts it, and with headphones the
// voice comes back as it was. Skipped without the codec, whose stand-in plays silence.
//
// ge:summary Test: the microphone test does not howl beside a speaker and leaves headphones alone
// ge:keywords test mic-test hear-yourself howl feedback headphones loudspeaker room
// ge:skill net audio testing
#include "net/mic_test.hpp"

#include <string>

#include "check.hpp"
#include "net/mic_trial.hpp"

using namespace ge::net;

TEST(beside_a_speaker_that_howls_the_test_does_not) {
  if (!voice_codec_available()) {
    ge::test::skip("this build has no Opus");
    return;
  }
  MicRoom room{.leak_db = 6, .seconds = 7};
  room.cancel = room.guard = false;
  CHECK_MSG(run_mic_trial(room).loud_s > 3, "the bare loop must howl, or this proves nothing");
  room.guard = true;
  const MicTrial guard = run_mic_trial(room);
  CHECK(guard.howls > 0);
  CHECK_MSG(guard.loud_s < 0.6, "loud for " + std::to_string(guard.loud_s) + " s");
  room.cancel = true;
  const MicTrial both = run_mic_trial(room);
  CHECK(both.howls == 0 && both.state == ge::audio::Howl::clear);
  CHECK_MSG(both.loud_s < 0.1, "loud for " + std::to_string(both.loud_s) + " s");
  CHECK_MSG(both.voice_db > -2 && both.voice_db < 2,
            "the voice is off by " + std::to_string(both.voice_db) + " dB");
}

TEST(with_headphones_the_voice_is_as_it_was) {
  if (!voice_codec_available()) {
    ge::test::skip("this build has no Opus");
    return;
  }
  const MicTrial t = run_mic_trial({.leak_db = -120, .seconds = 6});
  CHECK(t.howls == 0 && t.state == ge::audio::Howl::clear);
  CHECK_MSG(t.snr_db > 20, "SNR " + std::to_string(t.snr_db));
}

TEST(the_page_says_why_it_went_quiet) {
  MicTest t;
  std::string error;
  CHECK_MSG(mic_test_start(t, {}, error), error);
  CHECK(mic_test_words(t).empty());
  double level = 0.001;
  for (int round = 0, at = 0; round < 60; round++) {  // a howl at the guard itself
    float pcm[1440];
    for (float& x : pcm) x = static_cast<float>(level * ((at++ / 24) % 2 == 0 ? 1 : -1));
    t.guard.pass(pcm, 1440);
    level = std::min(1.0, 1.5 * static_cast<double>(std::abs(pcm[1439])) + 0.0005);
  }
  CHECK(mic_test_words(t).find("headphones") != std::string_view::npos);
}
