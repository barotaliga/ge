// What only the drawing knows, heard (client/drawn_sounds.hpp): a sound told once plays once; a hum
// begins, follows its loudness and its place and ends when it is no longer told; the loudest hums
// have the voices; an entity's loop follows the loudness its server gives it
// (client/demo_sound.hpp); Quake's thrown fire says how it sounds (client/thrown_fire.hpp).
//
// ge:summary Tests: drawn effects' sounds and hums, loops that follow their loudness, fire's roar
// ge:keywords test drawn-sounds hum effect-sound loop-loudness hum_fire burning-sound
// ge:skill audio testing
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "audio/synth.hpp"
#include "audio/wav.hpp"
#include "check.hpp"
#include "shooters_edge/client/demo_sound.hpp"
#include "shooters_edge/client/drawn_sounds.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/thrown_fire.hpp"
#include "vfs/pak.hpp"

namespace {

namespace au = ge::audio;
namespace cl = shooters_edge::client;

constexpr const char* kFire = "misc/fire.wav";
constexpr const char* kHiss = "misc/hiss.wav";
constexpr float kFrame = 0.01f;

std::vector<float> tone() {
  std::vector<float> t(4410);
  for (size_t i = 0; i < t.size(); i++) t[i] = (i / 20) % 2 == 0 ? 0.3f : -0.3f;
  return t;
}

// A playback over a pack of three recordings, the listener entity 1 at the origin.
struct Room {
  cl::SearchPath files;
  au::Synth synth;
  cl::DemoSounds sounds{synth, files};
  cl::DemoState s;
  cl::DrawnSwitches drawn{.hums = true, .loops_follow = true};

  Room() {
    sounds.drawn_from(&drawn);
    (void)cl::drawn_sounds().take_once();
    (void)cl::drawn_sounds().take_hums();
    std::vector<uint8_t> pak;
    std::string error;
    const std::vector<uint8_t> wav = au::wav_bytes(tone(), 1, 22050);
    CHECK(ge::vfs::write_pak(
        {{"sound/misc/fire.wav", wav}, {"sound/misc/hiss.wav", wav}, {"sound/loop.wav", wav}}, &pak,
        &error));
    CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
    s.sounds = {"", "loop.wav"};
    s.entities.resize(8);
    sounds.level(s, nullptr);
  }
  // `n` frames heard; the loudest sample of the last one.
  float hear(int n = 1) {
    float peak = 0;
    for (int i = 0; i < n; i++) {
      sounds.frame(s, {}, {}, 1, kFrame);
      std::vector<float> out(size_t{2} * 480);
      synth.render(out.data(), 480);
      peak = 0;
      for (const float v : out) peak = std::max(peak, std::abs(v));
    }
    return peak;
  }
  // The same with `h` told before each.
  float hum(const cl::DrawnHum& h, int n) {
    float peak = 0;
    for (int i = 0; i < n; i++) {
      cl::drawn_sounds().hum(h);
      peak = hear();
    }
    return peak;
  }
};

bool near(float a, float b, float slack) { return std::abs(a - b) < slack * b; }

}  // namespace

TEST(a_drawn_effects_sound_plays_once) {
  Room r;
  cl::DemoSound brick;
  brick.name = kFire;
  brick.attenuation = 0;
  cl::drawn_sounds().once(brick);
  CHECK(r.hear() > 0.01f);
  CHECK(r.sounds.stats().started == 1);
  CHECK(r.hear(40) < 1e-6f);  // over, and not again
  CHECK(r.sounds.stats().started == 1);
  // A format whose reader takes them itself is left them.
  r.s.takes_drawn_once = true;
  cl::drawn_sounds().once(brick);
  r.hear();
  CHECK(r.sounds.stats().started == 1);
  CHECK(cl::drawn_sounds().take_once().size() == 1);
}

TEST(a_box_nobody_empties_keeps_the_last_few) {
  cl::DrawnSounds box;
  for (int i = 0; i < 100; i++) {
    cl::DemoSound d;
    d.entity = i;
    box.once(d);
    box.hum({.id = cl::hum_id(1, i), .name = kFire});
  }
  const std::vector<cl::DemoSound> once = box.take_once();
  CHECK(once.size() == cl::kDrawnOnceKept && once.back().entity == 99);
  const std::vector<cl::DrawnHum> hums = box.take_hums();
  CHECK(hums.size() == cl::kDrawnHumsKept && hums.back().id == cl::hum_id(1, 99));
  CHECK(box.take_once().empty() && box.take_hums().empty());
  // One told twice is one, as last told.
  box.hum({.id = 5, .name = kFire, .volume = 0.2f});
  box.hum({.id = 5, .name = kFire, .volume = 0.9f});
  const std::vector<cl::DrawnHum> twice = box.take_hums();
  CHECK(twice.size() == 1 && twice[0].volume == 0.9f);
}

TEST(a_hum_begins_follows_its_loudness_and_ends) {
  Room r;
  cl::DrawnHum h{.id = cl::hum_id(1, 3), .name = kFire, .volume = 0.2f, .attenuation = 0};
  const float quiet = r.hum(h, 20);
  CHECK(quiet > 0.001f);
  CHECK(r.sounds.stats().hums == 1);
  h.volume = 0.8f;
  const float loud = r.hum(h, 20);
  CHECK_MSG(near(loud, 4 * quiet, 0.05f), std::to_string(quiet) + " then " + std::to_string(loud));
  h.volume = 0.2f;
  CHECK(near(r.hum(h, 20), quiet, 0.05f));
  h.attenuation = 1;
  h.at = {500, 0, 0};  // half way to silence
  h.volume = 0.8f;
  const float away = r.hum(h, 20);
  CHECK_MSG(away < loud * 0.95f && away > 0, std::to_string(away));
  // The same voice through it all, past the recording's own end (0.2 s).
  CHECK(r.sounds.stats().hums == 1);
  // A frame or two with nothing drawn does not break it; then it is over.
  r.hear(5);
  r.hum(h, 1);
  CHECK(r.sounds.stats().hums == 1);
  CHECK(r.hear(60) < 1e-6f);
  r.hum(h, 1);
  CHECK(r.sounds.stats().hums == 2);
}

TEST(each_hum_is_its_own_and_may_change_its_tune) {
  Room r;
  const cl::DrawnHum a{.id = 1, .name = kFire, .attenuation = 0};
  cl::DrawnHum b{.id = 2, .name = kFire, .attenuation = 0};
  cl::drawn_sounds().hum(a);
  r.hum(b, 1);
  CHECK(r.sounds.stats().hums == 2);
  b.name = kHiss;
  cl::drawn_sounds().hum(a);
  r.hum(b, 1);
  CHECK(r.sounds.stats().hums == 3);  // b's again, a's as it was
  // A recording no pack holds is silent; a new level ends them all.
  r.hum({.id = 4, .name = "misc/none.wav", .attenuation = 0}, 3);
  CHECK(r.sounds.stats().hums == 3);
  r.sounds.silence();
  CHECK(r.hear(40) < 1e-6f);
}

TEST(the_loudest_hums_have_the_voices_and_two_alike_do_not_trade_one) {
  au::Synth synth;
  cl::DrawnHums hums(synth);
  au::Pcm pcm;
  pcm.rate = 22050;
  pcm.samples = tone();
  const auto open = [&](const char*) { return &pcm; };
  const au::Listener ear;
  std::vector<cl::DrawnHum> told;
  told.reserve(cl::kDrawnHumVoices + 3);
  for (int i = 0; i < cl::kDrawnHumVoices + 3; i++)
    told.push_back({.id = cl::hum_id(1, i), .name = kFire, .volume = 0.5f, .attenuation = 0});
  for (int i = 0; i < 20; i++) hums.step(told, ear, 1, kFrame, open);
  CHECK_MSG(hums.started() == cl::kDrawnHumVoices, std::to_string(hums.started()));
  told.back().volume = 0.9f;  // the last one swells: it takes one voice, once
  for (int i = 0; i < 20; i++) hums.step(told, ear, 1, kFrame, open);
  CHECK_MSG(hums.started() == cl::kDrawnHumVoices + 1, std::to_string(hums.started()));
  float loudest = 0;
  for (const au::Channels::Slot& s : hums.voices().slots())
    loudest = std::max(loudest, s.heard.gain);
  CHECK(loudest == 0.9f);
  hums.step({}, ear, 1, 1, open);
  CHECK(hums.held() == 0);
  // One out of earshot waits, and begins as it comes near.
  cl::DrawnHum far{.id = 9, .name = kFire, .at = {2000, 0, 0}};
  hums.step({&far, 1}, ear, 1, kFrame, open);
  CHECK(hums.started() == cl::kDrawnHumVoices + 1);
  far.at = {200, 0, 0};
  hums.step({&far, 1}, ear, 1, kFrame, open);
  CHECK(hums.started() == cl::kDrawnHumVoices + 2);
}

TEST(the_listeners_own_hum_is_centred) {
  au::Synth synth;
  cl::DrawnHums hums(synth);
  au::Pcm pcm;
  pcm.rate = 22050;
  pcm.samples = tone();
  au::Listener ear;
  ear.entity = 1;
  const cl::DrawnHum mine{.id = 1, .name = kFire, .at = {300, 0, 0}, .entity = 1};
  for (int i = 0; i < 2; i++)
    hums.step({&mine, 1}, ear, 1, kFrame, [&](const char*) { return &pcm; });
  bool found = false;
  for (const au::Channels::Slot& s : hums.voices().slots())
    if (s.voice.valid()) found = s.heard.gain == 1 && s.heard.pan == 0;
  CHECK(found);
}

TEST(an_entitys_loop_follows_the_loudness_it_is_given) {
  Room r;
  cl::DemoEntity& e = r.s.entities[5];
  e.present = true;
  e.loop = 1;
  e.loop_attenuation = 0;
  e.loop_volume = 51;  // a fifth
  const float quiet = r.hear(20);
  CHECK(quiet > 0.001f);
  e.loop_volume = 204;
  const float loud = r.hear(20);
  CHECK_MSG(near(loud, 4 * quiet, 0.05f), std::to_string(quiet) + " then " + std::to_string(loud));
  CHECK(r.sounds.stats().entity_loops == 1);  // the same voice, not begun again
  // One its server gives no loudness is as it always was.
  e.loop_volume = e.loop_attenuation = -1;
  CHECK(near(r.hear(20), 1.25f * loud, 0.05f));
  CHECK(r.sounds.stats().entity_loops == 1);
}

TEST(a_game_that_asks_for_neither_sounds_as_it_always_did) {
  Room r;
  r.sounds.drawn_from(nullptr);
  CHECK(r.hum({.id = cl::hum_id(1, 1), .name = kFire, .volume = 1, .attenuation = 0}, 20) == 0);
  CHECK(r.sounds.stats().hums == 0);
  cl::DemoEntity& e = r.s.entities[5];
  e.present = true;
  e.loop = 1;
  e.loop_attenuation = 0;
  e.loop_volume = 51;
  const float begun = r.hear(20);
  CHECK(begun > 0.001f);
  e.loop_volume = 204;
  CHECK(near(r.hear(20), begun, 0.05f));
}

TEST(thrown_fire_roars_from_its_nearest_flame_and_a_burning_body_crackles) {
  cl::ThrownFire fire;
  cl::DrawnSounds box;
  const ge::shooter::Vec3f ear{300, 40, 0};
  double t = 1;
  float first = 0;
  std::vector<cl::DrawnHum> told;
  for (int i = 0; i < 60; i++, t += 1.0 / 60) {
    if (i % 6 == 0) cl::tell_fire(fire, 7, {0, 0, 0}, {450, 0, 0}, t, {});
    cl::step_fire(fire, nullptr, t, {});
    cl::hum_fire(fire, ear, t, box);
    told = box.take_hums();
    if (first == 0 && !told.empty()) first = told[0].volume;
  }
  CHECK(told.size() == 1 && first > 0);
  CHECK_MSG(told[0].volume > 3 * first, "the jet does not swell as it fills");
  CHECK_MSG(std::abs(told[0].at.x - ear.x) < 60, std::to_string(told[0].at.x));
  // Let go, it burns out and falls silent.
  for (int i = 0; i < 120; i++, t += 1.0 / 60) cl::step_fire(fire, nullptr, t, {});
  cl::hum_fire(fire, ear, t, box);
  CHECK(box.take_hums().empty());
  // A body told as it runs is one fire, another beside the wall another; both end with the telling.
  for (int i = 0; i < 6; i++, t += 0.1) {
    cl::tell_burning(fire, {static_cast<float>(i) * 30, 0, 0}, t);
    cl::tell_burning(fire, {0, 600, 0}, t);
    cl::hum_fire(fire, ear, t, box);
    told = box.take_hums();
    CHECK(told.size() == 2 && told[0].id != told[1].id);
  }
  CHECK(told[0].at.x == 150 && told[0].volume > 0.5f);
  cl::hum_fire(fire, ear, t + 1, box);
  CHECK(box.take_hums().empty() && fire.burning.empty());
}
