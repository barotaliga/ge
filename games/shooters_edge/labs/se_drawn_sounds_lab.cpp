// LAB `se-drawn-sounds`: what only the drawing knows, heard (client/drawn_sounds.hpp), and a loop
// whose loudness changes while it plays, both through the window's own playback
// (client/demo_sound.hpp) on the game's own torch recording under its classic name, or the
// player's own pack's with `--game=<base>/<game folder>` (it stays on this machine).
//
// Three scenes, each metered and written as WAV:
//   jet    a flamethrower's jet (client/thrown_fire.hpp) lit for two seconds and swept past the
//          listener from his left to his right, then let go: silence, a swell, one ear then the
//          other, silence
//   fires  seven burning bodies at growing distances, one more every half second: the nearest have
//          the voices, none is begun twice
//   loop   an entity's loop its server turns up from a tenth to full and back, beside what a
//          loop held at its first loudness would be heard at
//
// ge:summary Lab: a jet swept past, burning bodies and a loop turned up and down, as heard
// ge:keywords lab drawn-sounds hum flamethrower-sound burning-sound loop-loudness wav
// ge:skill audio labs
// ge:test tests/shooters_edge_drawn_sounds_test.cpp
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "audio/synth.hpp"
#include "core/libm/libm.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "lab/sound.hpp"
#include "shooters_edge/client/demo_sound.hpp"
#include "shooters_edge/client/drawn_sounds.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/own_sounds.hpp"
#include "shooters_edge/client/thrown_fire.hpp"

namespace {

using namespace ge::audio;
namespace cl = shooters_edge::client;
namespace gl = ge::lab;
namespace libm = ge::core::libm;

constexpr const char* kFire = "ambience/fire1.wav";
constexpr int kFps = 60, kPer = kRate / kFps;
constexpr double kDt = 1.0 / kFps;

// The playback, its mix, and how loud each tenth of a second of it is.
struct Heard {
  Synth synth;
  cl::DemoSounds sounds;
  cl::DemoState s;
  cl::DrawnSwitches drawn{.hums = true, .loops_follow = true};
  std::vector<float> mix;

  explicit Heard(const cl::SearchPath& files) : sounds(synth, files) {
    sounds.drawn_from(&drawn);
    s.sounds = {"", kFire};
    s.entities.resize(4);
    sounds.level(s, nullptr);
  }
  void frame() {
    sounds.frame(s, {}, {}, 1, static_cast<float>(kDt));
    const size_t at = mix.size();
    mix.resize(at + 2 * static_cast<size_t>(kPer));
    synth.render(mix.data() + at, kPer);
  }
  double rms(double from, double to) const {
    const auto a = 2 * static_cast<size_t>(from * kRate);
    const auto b = std::min(mix.size(), 2 * static_cast<size_t>(to * kRate));
    double sum = 0;
    for (size_t i = a; i < b; i++) sum += double(mix[i]) * double(mix[i]);
    return b > a ? std::sqrt(sum / static_cast<double>(b - a)) : 0;
  }
  // How much louder the left ear is than the right.
  double left_over_right(double from, double to) const {
    double ear[2] = {};
    const auto a = 2 * static_cast<size_t>(from * kRate);
    const auto b = std::min(mix.size(), 2 * static_cast<size_t>(to * kRate));
    for (size_t i = a; i < b; i++) ear[i % 2] += double(mix[i]) * double(mix[i]);
    return std::sqrt(ear[0] / std::max(1e-12, ear[1]));
  }
  gl::Trace trace(const char* name) const {
    gl::Trace t{name, {}, {}};
    const double end = static_cast<double>(mix.size()) / (2.0 * kRate);
    for (double at = 0; at + 0.1 <= end + 1e-9; at += 0.1) {
      t.x.push_back(at + 0.05);
      t.y.push_back(rms(at, at + 0.1));
    }
    return t;
  }
};

void jet(gl::Lab& lab, const cl::SearchPath& files) {
  Heard h(files);
  cl::ThrownFire fire;
  constexpr double kFrom = 0.5, kLetGo = 2.5, kEnd = 4.5;
  for (int f = 0; f < static_cast<int>(kEnd * kFps); f++) {
    const double t = f * kDt;
    if (t >= kFrom && t < kLetGo && f % 6 == 0) {
      // From 500 units ahead, turned from the listener's left across him to his right.
      const double way = (150 + 60 * (t - kFrom) / (kLetGo - kFrom)) * 0.017453292519943295;
      const auto x = static_cast<float>(450 * libm::cos(way));
      const auto y = static_cast<float>(450 * libm::sin(way));
      cl::tell_fire(fire, 2, {500, 0, 0}, {500 + x, y, 0}, t, {});
    }
    cl::step_fire(fire, nullptr, t, {});
    cl::hum_fire(fire, h.s.eye, t, cl::drawn_sounds());
    h.frame();
  }
  const Meter m = gl::sound_shot(
      lab,
      {"jet",
       "A FLAMETHROWER'S JET SWEPT PAST THE LISTENER",
       "Lit 500 units ahead of the listener at 0.5 s and turned across him until 2.5 s, then let "
       "go. It is heard from its flame nearest him, as loud as the jet is full.",
       "silence, a swell as the jet fills, louder in the left ear (blue) then in the right "
       "(orange), silence once burnt out",
       {{"recording", kFire}}},
      h.mix);
  const double passing = h.rms(1.2, 1.8), before = h.rms(0.5, 0.6), after = h.rms(4.0, 4.5);
  lab.metric("jet.passing", passing, "rms");
  const double left = h.left_over_right(0.8, 1.3), right = 1 / h.left_over_right(2.6, 2.9);
  lab.metric("jet.first-left", left, "x");
  lab.metric("jet.then-right", right, "x");
  lab.metric("jet.begun", static_cast<double>(h.sounds.stats().hums), "voices");
  if (h.sounds.stats().hums != 1 || passing < 3 * before || left < 1.5 || right < 1.5 ||
      after > 1e-4)
    lab.fail("the jet is not heard to begin, swell, cross and end as one voice",
             "next: hum_fire (client/thrown_fire.cpp), DrawnHums::step (client/drawn_sounds.cpp). "
             "Skill: audio.");
  if (m.peak_db > -0.1f)
    lab.fail("the jet clips", "next: lower kJetVolume (client/thrown_fire.cpp). Skill: audio.");
}

void fires(gl::Lab& lab, const cl::SearchPath& files) {
  Heard h(files);
  cl::ThrownFire fire;
  constexpr int kBodies = 7;
  for (int f = 0; f < 6 * kFps; f++) {
    const double t = f * kDt;
    for (int i = 0; i < kBodies; i++)  // the farthest lit first
      if (t >= i * 0.5 && t < 5 && f % 6 == 0) {
        const auto far = static_cast<float>(100 * (kBodies - i));
        cl::tell_burning(fire, {i % 2 == 0 ? far : 0, i % 2 == 0 ? 0 : far, 0}, t);
      }
    cl::hum_fire(fire, h.s.eye, t, cl::drawn_sounds());
    h.frame();
  }
  const Meter m = gl::sound_shot(
      lab,
      {"fires",
       "SEVEN BURNING BODIES, THE FARTHEST LIT FIRST",
       "One more body every half second, from 700 units away to 100, all out at 5 s. Four hums "
       "sound at once, the loudest where the listener stands.",
       "growing in steps for three seconds, steady, then silent",
       {{"voices", std::to_string(cl::kDrawnHumVoices)}}},
      h.mix);
  lab.metric("fires.begun", static_cast<double>(h.sounds.stats().hums), "voices");
  if (h.sounds.stats().hums > kBodies || h.rms(5.5, 6) > 1e-4)
    lab.fail("a burning body's hum was begun twice or never ended",
             "next: DrawnHums::begin (client/drawn_sounds.cpp). Skill: audio.");
  if (m.peak_db > -0.1f)
    lab.fail("the fires clip", "next: lower kBodyVolume (client/thrown_fire.cpp). Skill: audio.");
}

void loop(gl::Lab& lab, const cl::SearchPath& files) {
  Heard follows(files), held(files);
  for (Heard* h : {&follows, &held}) {
    cl::DemoEntity& e = h->s.entities[2];
    e.present = true;
    e.origin = {100, 0, 0};
    e.loop = 1;
    e.loop_attenuation = 64;
    for (int f = 0; f < 6 * kFps; f++) {
      const double up = 1 - std::abs(f * kDt / 3 - 1);
      e.loop_volume = h == &follows ? static_cast<int>(25 + 230 * up) : 25;
      h->frame();
    }
  }
  gl::LineChart line;
  line.frame = {"A LOOP TURNED UP AND DOWN WHILE IT PLAYS", "an entity's loop 100 units away",
                "t (s)", "level (rms)"};
  line.traces = {follows.trace("follows its entity"), held.trace("held at its first loudness")};
  line.spikes = false;
  const gl::Chart chart = gl::line_chart(line);
  lab.shot({"loop-level",
            chart.title,
            "The server turns the entity's loop from a tenth to full in three seconds and back. "
            "The second line is the same loop left as loud as it began.",
            "the first line rising and falling over the flat second",
            {{"recording", kFire}}},
           gl::to_picture(chart.plot));
  gl::sound_shot(lab,
                 {"loop",
                  "THE LOOP THAT FOLLOWS ITS ENTITY",
                  "The first line of the chart, as heard.",
                  "loudest at 3 s",
                  {{"recording", kFire}}},
                 follows.mix);
  const double rise = follows.rms(2.8, 3.2) / std::max(1e-9, held.rms(2.8, 3.2));
  lab.metric("loop.rise", rise, "x");
  if (rise < 8 || follows.sounds.stats().entity_loops != 1)
    lab.fail("the loop did not follow its loudness as one voice",
             "next: DemoSounds::entity_loops, Channels::level. Skill: audio.");
}

void run(gl::Lab& lab) {
  cl::SearchPath files;
  std::string error;
  const std::string folder = lab.arg("game");
  if (folder.empty()) {
    cl::OwnSounds own;
    if (!cl::mount_own_sounds(files, lab.arg("content"), own, error)) {
      lab.fail("the game's own sounds did not mount: " + error,
               "next: run from the tree's root or pass --content=<the content folder>. Skill: "
               "audio.");
      return;
    }
  } else {
    const size_t cut = folder.find_last_of('/');
    const std::string base = cut == std::string::npos ? "." : folder.substr(0, cut);
    const std::string game = cut == std::string::npos ? folder : folder.substr(cut + 1);
    if (!cl::open_game_dir(base, game, files, error)) {
      lab.fail("the game folder did not open: " + error,
               "next: pass --game=<base>/<game folder>. Skill: shooter.");
      return;
    }
  }
  jet(lab, files);
  fires(lab, files);
  loop(lab, files);
}

const gl::LabSpec kSpec{
    "se-drawn-sounds",
    gl::LabKind::sim,
    "game:shooters_edge",
    "Sounds only the drawing knows and loops that change loudness (client/drawn_sounds)",
    "audio",
    "Does a drawn fire begin, swell, pass and end as one voice, and does an entity's loop follow "
    "the loudness it is given?",
    {
        {"content", "games/shooters_edge/content", "the game's own content folder"},
        {"game", "", "a classic game's folder to hear its own recording from (<base>/<folder>)"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
