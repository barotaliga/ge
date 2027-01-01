// LAB `mic-test`: somebody hears themselves through the microphone test beside a loudspeaker
// (net/mic_trial.hpp), in rooms from headphones to a speaker 12 dB louder in the microphone than
// what it was given. Each room three times: as a bare loop (which howls), with only the howl guard,
// and as the game does it, the speaker taken out first. It answers whether it howls, for how long,
// and what is left of the voice; then the same canceller as voice chat uses it, with the game's
// sound out of the speaker, and what it costs. The speaker's level is charted for one room and each
// way of it is a WAV to listen to.
//
// All of it is measured (the codec's samples): a build without Opus plays silence back and has the
// same digest.
//
// ge:summary Lab: hear yourself beside a loudspeaker: the howl, the guard, the echo taken out
// ge:keywords lab mic-test hear-yourself howl feedback echo-cancellation aec loudspeaker
// ge:keywords headphones simulated-room voice-chat cost wav
// ge:skill net audio labs
// ge:test tests/net_mic_test_test.cpp
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "audio/wav.hpp"
#include "core/libm/libm.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/mic_trial.hpp"

namespace {

namespace gl = ge::lab;
namespace gn = ge::net;

std::string fmt(double v, int digits) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}

const char* state_word(ge::audio::Howl h) {
  switch (h) {
    case ge::audio::Howl::clear:
      return "clear";
    case ge::audio::Howl::checking:
      return "checking";
    case ge::audio::Howl::lowered:
      return "quieter";
    case ge::audio::Howl::stopped:
      return "stopped";
  }
  return "";
}

// dB RMS every 50 ms.
gl::Trace level(const std::string& name, const std::vector<float>& pcm) {
  gl::Trace t{name, {}, {}};
  constexpr size_t kStep = 2400;
  for (size_t at = 0; at + kStep <= pcm.size(); at += kStep) {
    double sum = 1e-9 * kStep;
    for (size_t i = 0; i < kStep; i++) sum += static_cast<double>(pcm[at + i]) * pcm[at + i];
    t.x.push_back(static_cast<double>(at) / gn::kVoiceRate);
    t.y.push_back(std::max(-80.0, 4.3429448190325182 * ge::core::libm::log(sum / kStep)));
  }
  return t;
}

std::vector<float> stereo(const std::vector<float>& mono) {
  std::vector<float> out;
  out.reserve(2 * mono.size());
  for (const float x : mono) {
    out.push_back(x);
    out.push_back(x);
  }
  return out;
}

void run(gl::Lab& lab) {
  const double seconds = lab.arg_num("seconds");
  const auto seed = static_cast<uint32_t>(lab.arg_num("seed"));
  const double shown = lab.arg_num("leak");
  if (seconds < 5 || seconds > 120) {
    lab.fail("--seconds is out of range", "Pass --seconds=5 to 120; skill: net.");
    return;
  }
  const bool codec = gn::voice_codec_available();
  if (!codec)
    lab.note(
        "this build has no Opus (GE_ENCODERS is OFF): nothing is played back, so nothing can "
        "howl and the tables say nothing");
  struct Case {
    const char* name;
    gn::MicRoom room;
  };
  std::vector<Case> cases{{"headphones", {.leak_db = -120}},
                          {"quiet speaker", {.leak_db = -12}},
                          {"laptop", {.leak_db = 0}},
                          {"laptop, loud", {.leak_db = 6}},
                          {"far too loud", {.leak_db = 12}},
                          {"slow devices", {.leak_db = 6, .delay_ms = 160}},
                          {"two clocks", {.leak_db = 0, .drift_ppm = 60}}};
  if (lab.arg("rooms") == "few")
    cases.resize(1);
  else if (lab.arg("rooms") != "all") {
    lab.fail("--rooms=" + lab.arg("rooms") + " is not known",
             "Pass --rooms=all or --rooms=few; skill: net.");
    return;
  }
  cases.push_back({"the chart's", {.leak_db = shown}});
  gl::LabTable t{
      "Hearing yourself beside a speaker, " + fmt(seconds, 0) + " s each",
      {"room", "speaker in mic dB", "bare: loud s", "guard alone: howls", "loud s", "ends",
       "both: howls", "loud s", "ends", "voice dB", "voice SNR dB", "between words dBFS"},
      {}};
  gl::LineChart chart{
      {"THE SPEAKER'S LEVEL", "the same words, three ways", "t (s)", "level (dBFS)"},
      {},
      {},
      {},
      {},
      false,
      false,
      false};
  for (const Case& c : cases) {
    gn::MicRoom r = c.room;
    r.seconds = seconds;
    r.seed = seed;
    r.cancel = r.guard = false;
    const gn::MicTrial bare = gn::run_mic_trial(r);
    r.guard = true;
    const gn::MicTrial guard = gn::run_mic_trial(r);
    r.cancel = true;
    const gn::MicTrial both = gn::run_mic_trial(r);
    t.rows.push_back({c.name, r.leak_db <= -100 ? "none" : fmt(r.leak_db, 0), fmt(bare.loud_s, 2),
                      std::to_string(guard.howls), fmt(guard.loud_s, 2), state_word(guard.state),
                      std::to_string(both.howls), fmt(both.loud_s, 2), state_word(both.state),
                      fmt(both.voice_db, 1), fmt(both.snr_db, 1), fmt(both.echo_db, 0)});
    if (both.loud_s > 0.5 || both.peak > 0.51)
      lab.fail(std::string(c.name) + ": the speaker howled for " + fmt(both.loud_s, 2) + " s",
               "Read EchoCanceller::Impl::learn (engine/audio/echo.cpp) and HowlGuard "
               "(engine/audio/howl.cpp), then run tests/net_mic_test_test.cpp; skill: net.");
    if (r.leak_db <= -100 && codec && (both.howls > 0 || both.snr_db < 20))
      lab.fail("headphones: the voice came back changed (SNR " + fmt(both.snr_db, 1) + " dB)",
               "With nothing to cancel the microphone must pass as it is: read `trust` in "
               "engine/audio/echo.cpp; skill: audio.");
    if (std::string(c.name) != "the chart's") continue;
    chart.traces = {level("bare loop", bare.out), level("guard alone", guard.out),
                    level("as the game does it", both.out)};
    lab.attach("bare.wav", ge::audio::wav_bytes(stereo(bare.out)), gl::Det::measured);
    lab.attach("guard.wav", ge::audio::wav_bytes(stereo(guard.out)), gl::Det::measured);
    lab.attach("both.wav", ge::audio::wav_bytes(stereo(both.out)), gl::Det::measured);
  }
  lab.table(std::move(t), gl::Det::measured);

  // Voice chat: the game's sound out of the speaker, nobody hearing themselves.
  gl::LabTable chat{
      "Voice chat beside the game's own sound (-20 dBFS)",
      {"speaker in mic dB", "silent: game taken out dB", "talking: voice dB", "voice SNR dB"},
      {}};
  for (const double leak : {0.0, -12.0, 6.0}) {
    if (lab.arg("rooms") == "few" && leak != 0) continue;
    gn::MicRoom r{.leak_db = leak, .seconds = seconds, .game_db = -20, .seed = seed};
    const gn::MicTrial talking = gn::run_mic_trial(r);
    r.talks = false;
    const gn::MicTrial silent = gn::run_mic_trial(r);
    chat.rows.push_back({fmt(leak, 0), fmt(silent.removed_db, 0), fmt(talking.voice_db, 1),
                         fmt(talking.snr_db, 1)});
  }
  lab.table(std::move(chat), gl::Det::measured);

  // The cost: ten seconds of noise through the canceller and the guard.
  {
    std::vector<float> noise(ge::audio::kEchoHop);
    uint32_t x = 1;
    for (float& s : noise) s = static_cast<float>((x = x * 1664525 + 1013904223) >> 16) / 655360.0f;
    std::vector<float> out(size_t{2} * ge::audio::kEchoHop);
    ge::audio::EchoCanceller echo;
    ge::audio::HowlGuard guard;
    const auto time = [&](auto&& f) {
      const auto from = std::chrono::steady_clock::now();
      for (int i = 0; i < 1000; i++) f();
      return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from)
                 .count() /
             1000;
    };
    const double echo_ms = time([&] {
      echo.played(noise.data(), ge::audio::kEchoHop);
      echo.heard(noise.data(), ge::audio::kEchoHop, out.data());
    });
    const double guard_ms = time([&] {
      std::copy(noise.begin(), noise.end(), out.begin());
      guard.pass(out.data(), ge::audio::kEchoHop);
    });
    lab.metric("echo-ms", echo_ms, "ms", gl::Det::measured);
    lab.metric("guard-ms", guard_ms, "ms", gl::Det::measured);
    lab.table(
        {"What 10 ms of microphone costs",
         {"part", "ms", "of one core", "delay it adds ms"},
         {{"echo canceller", fmt(echo_ms, 3), fmt(10 * echo_ms, 1) + "%", "10"},
          {"howl guard (the test only)", fmt(guard_ms, 3), fmt(10 * guard_ms, 1) + "%", "0"}}},
        gl::Det::measured);
  }
  lab.note(
      "loud: the speaker above -12 dBFS, which speech at -20 is not. ends: what the guard was "
      "doing "
      "when the time was up (clear, quieter, stopped). voice: the cleaned microphone against the "
      "voice alone, in the words, its level and its segmental SNR (what the microphone's own noise "
      "allows is about 35). between words: what is left when nobody speaks.");
  lab.shot(
      {"level",
       "The speaker, three ways",
       "How loud the speaker is while somebody hears themselves, with the speaker " +
           fmt(shown, 0) + " dB in the microphone.",
       "the bare loop climbs to the top and stays; the guard alone cuts it within a quarter of "
       "a second; the third line only follows the words.",
       {{"leak", lab.arg("leak")}, {"seed", lab.arg("seed")}}},
      gl::to_picture(gl::line_chart(chart).plot), gl::Det::measured);
}

const gl::LabSpec kSpec{
    "mic-test",
    gl::LabKind::sim,
    "engine",
    "engine/net (mic_test), engine/audio (echo, howl)",
    "net",
    "When somebody hears themselves beside a loudspeaker, does it howl, how soon is a howl cut, "
    "and "
    "what is left of the voice?",
    {
        {"seconds", "12", "how long each room is spoken in (5 to 120)"},
        {"rooms", "all", "all: every room; few: headphones and the charted one"},
        {"leak", "6", "the charted room's speaker in the microphone, dB"},
        {"seed", "1", "the words' and the room's stream"},
    },
    "--seconds=5 --rooms=few",
    run,
};
GE_LAB(kSpec);

}  // namespace
