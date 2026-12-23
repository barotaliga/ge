// LAB `acid-audition`: everything the acid sounds like (engine/water/acid_sound.hpp), rendered
// offline, metered and written as WAV, for a session with no speakers.
//
//   bank     every one-shot alone, held to the band a bank lives in
//   bursts   a small, a middling and a fat dome going off: the fatter, the lower and the louder
//   leap     the whole of it at an ear 1.7 m over the pool: the pool by itself for two seconds, a
//            body leaping in beside it, four seconds of it being eaten, the ear going under for
//            the last of them, the body out, and the pool again; with the domes going off
//
// ge:summary Lab: the acid's one-shots, its domes by size, and a leap into it, metered and as WAV
// ge:keywords lab slime acid audition sound hiss sear fizz simmer burst dome bite leap meter wav
// ge:skill water audio labs
// ge:test tests/water_acid_sound_test.cpp
#include <span>
#include <string>
#include <vector>

#include "audio/meter.hpp"
#include "audio/sound.hpp"
#include "audio/synth.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "lab/sound.hpp"
#include "water/acid_sound.hpp"

namespace {

namespace a = ge::audio;
namespace gl = ge::lab;
namespace gw = ge::water;

constexpr int kFps = 60;
constexpr float kBankQuietest = -44, kBankLoudest = -10;  // dBFS of the loudest 10 ms

std::string fmt(double v, int digits) { return ge::core::num::to_fixed(v, digits); }

std::vector<float> render(a::Synth& s, double seconds) {
  std::vector<float> out(2 * static_cast<size_t>(seconds * a::kRate));
  s.render(out.data(), static_cast<int>(out.size() / 2));
  return out;
}

void bank(gl::Lab& lab) {
  for (const a::SoundDef& def : gw::kAcidBank) {
    const std::string id(def.id);
    a::Synth s;
    a::play_def(s, def);
    const a::Meter m = gl::sound_shot(
        lab,
        {.id = "bank-" + id,
         .title = "ACID BANK: " + id,
         .caption = std::string(def.description),
         .look_for = "the sentence in the picture; the loudest 10 ms between " +
                     fmt(kBankQuietest, 0) + " and " + fmt(kBankLoudest, 0) + " dBFS",
         .inputs = {{"shape", "as authored"}}},
        render(s, 2));
    if (m.loudest_db < kBankQuietest || m.loudest_db > kBankLoudest)
      lab.fail(id + " peaks at " + fmt(m.loudest_db, 1) + " dBFS, outside the bank's band",
               "Retune its voices' volumes in engine/water/acid_sound.cpp's bank. Skill: audio.");
  }
}

void bursts(gl::Lab& lab) {
  std::vector<a::Meter> m;
  for (const double radius : {0.05, 0.15, 0.4}) {
    a::Synth s;
    ge::core::Rng rng = ge::core::make_rng(7);
    gw::play_acid_burst(s, rng, {}, 0, 0, 2, radius);
    m.push_back(gl::sound_shot(
        lab,
        {.id = "burst-" + fmt(radius * 100, 0),
         .title = "A DOME BURSTING: " + fmt(radius * 100, 0) + " CM",
         .caption = "A bubble of gas torn open 2 m from the ear: the wet lip, the hollow's note, "
                    "the slime closing, the drops.",
         .look_for = "the bigger the dome, the lower and the louder",
         .inputs = {{"radius", fmt(radius, 2) + " m"}}},
        render(s, 1.5)));
  }
  if (!(m[0].centroid_hz > m[2].centroid_hz && m[2].loudest_db > m[0].loudest_db))
    lab.fail("the fat dome does not burst lower and louder than the small one",
             "Check play_acid_burst's pitch and gain in engine/water/acid_sound.cpp. "
             "Skill: water.");
}

void leap(gl::Lab& lab) {
  a::Synth s;
  gw::AcidBed bed = gw::make_acid_bed(0, 5);
  ge::core::Rng rng = ge::core::make_rng(11);
  std::vector<float> out;
  constexpr double kIn = 2, kUnder = 5, kOut = 6.5, kEnd = 9;
  double next = 0.6;
  for (int i = 0; i < static_cast<int>(kEnd * kFps); ++i) {
    const double t = static_cast<double>(i) / kFps;
    gw::Contact c;
    c.id = 1;
    c.body = 0;
    c.x = 0.8, c.z = 1.2;
    c.depth = 0.7;
    c.push = t < kIn + 0.01 ? 1.4 : 0;
    c.entered = i == static_cast<int>(kIn * kFps);
    c.soaked = t - kIn;
    const bool in = t >= kIn && t < kOut, under = t >= kUnder && t < kOut;
    const gw::AcidEar ear{
        .y = under ? -0.3 : 1.7, .pool = under ? 0 : 1.7, .under = under ? 1. : 0.};
    gw::acid_bed_update(bed, s, in ? std::span(&c, 1) : std::span<const gw::Contact>{}, ear,
                        1.0f / kFps);
    if (t >= next) {
      // One draw a statement: the order a call's arguments are worked out in is the compiler's.
      const double radius = ge::core::range(rng, 0.08, 0.4);
      const double z = ge::core::range(rng, 1, 5);
      const double x = ge::core::range(rng, -3, 3);
      gw::play_acid_burst(s, rng, ear, x, 0, z, radius);
      next = t + ge::core::range(rng, 0.5, 1.6);
    }
    const std::vector<float> chunk = render(s, 1.0 / kFps);
    out.insert(out.end(), chunk.begin(), chunk.end());
  }
  const a::Meter all = gl::sound_shot(
      lab,
      {.id = "leap",
       .title = "A LEAP INTO THE ACID",
       .caption = "The ear 1.7 m over a pool of toxic slime. The pool alone; at 2 s a body leaps "
                  "in 1.4 m off; at 5 s the ear goes under; at 6.5 s it is up and the body out.",
       .look_for = "a low simmer with a dome going off now and then; the sear at 2 s, bright and "
                   "falling to a sizzle; the highs gone from 5 to 6.5 s; the simmer again",
       .inputs = {{"look", "slime (bite 1)"}}},
      out);
  const auto part = [&](double from, double to) {
    return a::measure(std::span<const float>(out).subspan(
        2 * static_cast<size_t>(from * a::kRate), 2 * static_cast<size_t>((to - from) * a::kRate)));
  };
  const a::Meter sear = part(kIn, kIn + 1), sizzle = part(4, kUnder), dull = part(5.3, kOut);
  lab.metric("leap.loudest", all.loudest_db, "dBFS");
  lab.metric("leap.sear-over-sizzle", sear.rms_db - sizzle.rms_db, "dB");
  lab.metric("leap.under-centroid", dull.centroid_hz, "Hz");
  if (sear.rms_db < sizzle.rms_db + 3 || dull.centroid_hz > 0.5f * sizzle.centroid_hz)
    lab.fail("the leap's sear is not over its sizzle by 3 dB (" +
                 fmt(sear.rms_db - sizzle.rms_db, 1) + "), or under the slime it is not dull",
             "Check acid_targets and the bite in engine/water/acid_sound.cpp. Skill: water.");
}

void run(gl::Lab& lab) {
  bank(lab);
  bursts(lab);
  leap(lab);
}

const gl::LabSpec kSpec{
    "acid-audition",
    gl::LabKind::sim,
    "engine",
    "engine/water/acid_sound (the acid's bed, bites and bursting domes)",
    "water",
    "What does the acid sound like by itself, with a dome going off, and when a body leaps in?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
