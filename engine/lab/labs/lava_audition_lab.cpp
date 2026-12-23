// LAB `lava-audition`: everything lava sounds like (engine/water/lava_sound.hpp), rendered offline
// and metered, for a session with no speakers. Three scenes:
//
//   bank    the one-shots alone (a bubble's burst, a blast, a plate cracking, something falling
//   in),
//           held to the band a bank lives in
//   places  a 24 m pool heard from its bank, from 20 m off and from inside it: far is quieter and
//           duller, inside is all rumble
//   wade    from the bank: the pool by itself, a body falling in at 2 s and wading out of it
//
// ge:summary Lab: lava's bursts, blasts, cracks and plunge, and a pool heard from three places
// ge:keywords lab lava audition sound burst blast crack plunge pool rumble crackle meter wav
// ge:skill water audio labs
// ge:test tests/water_lava_sound_test.cpp
#include <cstdio>
#include <string>
#include <vector>

#include "audio/meter.hpp"
#include "audio/sound.hpp"
#include "audio/synth.hpp"
#include "lab/lab.hpp"
#include "lab/sound.hpp"
#include "water/lava_sound.hpp"

namespace {

namespace a = ge::audio;
namespace gl = ge::lab;
namespace gw = ge::water;

constexpr int kFps = 60;
constexpr float kBankQuietest = -40, kBankLoudest = -10;  // dBFS of the loudest 10 ms

std::string fmt(double v, int digits) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  return b;
}

std::vector<float> render(a::Synth& s, double seconds) {
  std::vector<float> out(2 * static_cast<size_t>(seconds * a::kRate));
  s.render(out.data(), static_cast<int>(out.size() / 2));
  return out;
}

void bank(gl::Lab& lab) {
  for (const a::SoundDef& def : gw::kLavaBank) {
    const std::string id(def.id);
    a::Synth s;
    a::play_def(s, def);
    const a::Meter m = gl::sound_shot(
        lab,
        {.id = "bank-" + id,
         .title = "LAVA: " + id,
         .caption = std::string(def.description),
         .look_for = "the sentence in the picture; the loudest 10 ms between " +
                     fmt(kBankQuietest, 0) + " and " + fmt(kBankLoudest, 0) + " dBFS",
         .inputs = {{"shape", "as authored"}}},
        render(s, 2));
    if (m.loudest_db < kBankQuietest || m.loudest_db > kBankLoudest) {
      lab.fail(id + " peaks at " + fmt(m.loudest_db, 1) + " dBFS, outside the bank's band",
               "Retune its voices' volumes in engine/water/lava_sound.cpp's bank. Skill: audio.");
    }
  }
}

// `seconds` of a pool 24 m a side heard by `ear`; `wade`: a body falls in at 2 s and walks on.
std::vector<float> listen(const gw::LavaEar& ear, double seconds, bool wade) {
  gw::LavaLake lake = gw::make_lava({.seed = 4});
  const gw::LavaPlace pool{.box = {-12, -12, 12, 12}, .level = 0, .floor = -3, .offset = {20, 20}};
  a::Synth s;
  gw::LavaBed bed = gw::make_lava_bed(0, 9);
  std::vector<float> out;
  for (int i = 0; i < static_cast<int>(seconds * kFps); ++i) {
    const double t = static_cast<double>(i) / kFps;
    if (wade && i == 2 * kFps) gw::touch_lava(lake, {.x = 20, .z = 24, .radius = 0.7, .hit = true});
    if (i % 2 == 0) {
      if (wade && t > 2.5)
        gw::touch_lava(lake, {.x = 20 + 1.5 * (t - 2.5), .z = 24, .vx = 1.5, .radius = 0.35});
      gw::step_lava(lake);
      lake.stamps.clear();
    }
    gw::lava_bed_update(bed, s, lake, {&pool, 1}, ear, 1.0f / kFps);
    const std::vector<float> chunk = render(s, 1.0 / kFps);
    out.insert(out.end(), chunk.begin(), chunk.end());
  }
  return out;
}

void places(gl::Lab& lab, double seconds) {
  struct Place {
    const char* id;
    const char* what;
    gw::LavaEar ear;
  };
  const Place list[] = {{"bank", "from its bank, 1.7 m up", {13, 1.7, 0, 0}},
                        {"far", "from 20 m off its bank", {32, 1.7, 0, 0}},
                        {"inside", "from inside it, a metre under", {0, -1, 0, 0}}};
  std::vector<a::Meter> m;
  for (const Place& p : list) {
    m.push_back(gl::sound_shot(
        lab,
        {.id = std::string("place-") + p.id,
         .title = std::string("BY THE LAVA: ") + p.id,
         .caption = std::string("a pool 24 m a side heard ") + p.what,
         .look_for = "a steady low bed with ticks and now and then a burst over it; no gaps",
         .inputs = {{"seconds", fmt(seconds, 1)}}},
        listen(p.ear, seconds, false)));
  }
  if (!(m[0].rms_db > m[1].rms_db + 3)) {
    lab.fail("the pool is no louder from its bank (" + fmt(m[0].rms_db, 1) +
                 " dB) than from 20 m (" + fmt(m[1].rms_db, 1) + ")",
             "Check hear_lava in engine/water/lava_sound.cpp. Skill: water.");
  }
  if (!(m[2].centroid_hz < 0.8 * m[0].centroid_hz)) {
    lab.fail("inside is not duller (" + fmt(m[2].centroid_hz, 0) + " Hz) than the bank (" +
                 fmt(m[0].centroid_hz, 0) + ")",
             "Check lava_targets' muffle in engine/water/lava_sound.cpp. Skill: water.");
  }
}

void run(gl::Lab& lab) {
  const std::string only = lab.arg("scene");
  const double seconds = lab.arg_num("seconds");
  if (only == "all" || only == "bank") bank(lab);
  if (only == "all" || only == "places") places(lab, seconds);
  if (only == "all" || only == "wade") {
    gl::sound_shot(
        lab,
        {.id = "wade",
         .title = "SOMETHING FALLS IN AND WADES ON",
         .caption = "from the bank: the pool by itself, a body falling in at 2 s, then "
                    "walking through the crust from 2.5 s",
         .look_for = "the thud and the long sear at 2 s, then the plates cracking one by "
                     "one as it walks",
         .inputs = {{"seconds", "6"}}},
        listen({13, 1.7, 0, 0}, 6, true));
  }
}

const gl::LabSpec kSpec{
    "lava-audition",
    gl::LabKind::sim,
    "engine",
    "engine/water/lava_sound (a pool's bed, its crackle, bursts, cracks, a plunge)",
    "water",
    "What does lava sound like from its bank, from afar and from inside, and what does it say when "
    "it bursts, breaks or takes something in?",
    {
        {"scene", "all", "all, bank, places or wade"},
        {"seconds", "8", "seconds each place is heard"},
    },
    "--seconds=3",
    run,
};
GE_LAB(kSpec);

}  // namespace
