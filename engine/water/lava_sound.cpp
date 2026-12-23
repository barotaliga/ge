// Lava's sound (lava_sound.hpp): the pools heard, the bed's layers, the bank, the events placed.
//
// ge:summary Lava's sound: hear_lava, the bed's targets, the crackle, the bank of bursts and cracks
// ge:keywords lava sound hear bed targets crackle bank burst blast crack plunge sizzle
// ge:skill water audio
// ge:test tests/water_lava_sound_test.cpp
#include "water/lava_sound.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "water/sound.hpp"

namespace ge::water {

namespace {

namespace lm = core::libm;
using audio::Color;
using audio::FilterType;
using audio::LayerSpec;
using audio::SoundDef;
using audio::SoundVoice;
using audio::Wave;

// A pool wider than this sounds no louder from its middle, m.
constexpr double kWidest = 24;
constexpr double kFarthest = 45;  // m: an event farther is not played
constexpr double kNear = 2.5;     // m: an event is at its full level within this

constexpr std::array<LayerSpec, kLavaLayers> kSpecs = {
    LayerSpec{.color = Color::brown, .filter = FilterType::lowpass, .q = 0.9f},
    LayerSpec{.color = Color::brown, .filter = FilterType::bandpass, .q = 1.6f},
    LayerSpec{.color = Color::pink, .filter = FilterType::bandpass, .q = 0.5f}};
constexpr std::array<float, kLavaLayers> kGlides = {0.4f, 0.25f, 0.3f};

// THE BANK: what each sound should feel like is its sentence.
constexpr SoundVoice kBurst[] = {
    // the skin letting go: a fat wet plop, falling as thick stuff closes behind it
    audio::tone_voice({.wave = Wave::sine,
                       .from_hz = 210,
                       .to_hz = 82,
                       .duration_ms = 170,
                       .volume = 0.12f,
                       .attack_ms = 3}),
    audio::noise_voice({.duration_ms = 110,
                        .volume = 0.10f,
                        .color = Color::brown,
                        .filter = {FilterType::bandpass, 700, 260, 1.1f}}),
    // the gas it held
    audio::noise_voice({.duration_ms = 420,
                        .volume = 0.016f,
                        .delay_ms = 25,
                        .color = Color::pink,
                        .filter = {FilterType::bandpass, 3400, 1500, 0.7f},
                        .attack_ms = 20}),
};
constexpr SoundVoice kBlast[] = {
    // felt in the chest
    audio::tone_voice({.wave = Wave::sine,
                       .from_hz = 92,
                       .to_hz = 36,
                       .duration_ms = 620,
                       .volume = 0.20f,
                       .attack_ms = 4,
                       .hold_ms = 40,
                       .drive = 0.35f}),
    // torn open
    audio::noise_voice({.duration_ms = 300,
                        .volume = 0.17f,
                        .color = Color::brown,
                        .filter = {FilterType::lowpass, 1500, 220, 0.9f}}),
    // the gas roaring out, then the drops hissing down round it
    audio::noise_voice({.duration_ms = 900,
                        .volume = 0.034f,
                        .delay_ms = 40,
                        .color = Color::pink,
                        .filter = {FilterType::bandpass, 1900, 900, 0.6f},
                        .attack_ms = 60,
                        .hold_ms = 120}),
    audio::noise_voice({.duration_ms = 1300,
                        .volume = 0.012f,
                        .delay_ms = 620,
                        .color = Color::white,
                        .filter = {FilterType::highpass, 3800, 0, 0},
                        .attack_ms = 160}),
};
constexpr SoundVoice kCrack[] = {
    // stone giving, dry and close
    audio::noise_voice({.duration_ms = 34,
                        .volume = 0.13f,
                        .color = Color::pink,
                        .filter = {FilterType::bandpass, 1500, 520, 1.6f}}),
    audio::noise_voice({.duration_ms = 60,
                        .volume = 0.09f,
                        .delay_ms = 46,
                        .color = Color::brown,
                        .filter = {FilterType::bandpass, 620, 300, 1.4f}}),
    // the melt breathing out of it
    audio::noise_voice({.duration_ms = 520,
                        .volume = 0.014f,
                        .delay_ms = 70,
                        .color = Color::white,
                        .filter = {FilterType::bandpass, 4200, 2200, 0.8f},
                        .attack_ms = 40}),
};
constexpr SoundVoice kPlunge[] = {
    // heavy, and swallowed: no splash, a thud into something thick
    audio::tone_voice({.wave = Wave::sine,
                       .from_hz = 120,
                       .to_hz = 44,
                       .duration_ms = 420,
                       .volume = 0.17f,
                       .attack_ms = 3,
                       .drive = 0.25f}),
    audio::noise_voice({.duration_ms = 240,
                        .volume = 0.15f,
                        .color = Color::brown,
                        .filter = {FilterType::lowpass, 900, 200, 0.9f}}),
    // then it sears
    audio::noise_voice({.duration_ms = 1500,
                        .volume = 0.042f,
                        .delay_ms = 60,
                        .color = Color::white,
                        .filter = {FilterType::bandpass, 5200, 2300, 0.6f},
                        .attack_ms = 90,
                        .hold_ms = 260}),
};
constexpr SoundDef kBank[] = {
    {"burst", "a thick bubble lets go: a low wet plop and a breath of gas", kBurst},
    {"blast", "a great bubble goes: a blow in the chest, a roar, drops hissing down", kBlast},
    {"crack", "a plate of crust breaks: dry stone, then the heat breathing out of it", kCrack},
    {"plunge", "something falls in: a thud into thick stuff, and it sears", kPlunge},
};

// The nearest point of a pool to the ear on the plan.
std::array<double, 2> nearest(const LavaPlace& p, const LavaEar& ear) {
  return {core::clamp(ear.x, p.box[0], p.box[2]), core::clamp(ear.z, p.box[1], p.box[3])};
}

// Which side of the ear (dx, dz) lies, softened close by.
float side_of(double dx, double dz, double heading) {
  const double d = std::sqrt(dx * dx + dz * dz + 1);
  return static_cast<float>((dx * lm::cos(heading) - dz * lm::sin(heading)) / d);
}

// Every place in `p`'s box where the tile's point (x, z) shows, the nearest to the ear: its
// distance, or a negative number for none.
double place_of(const LavaPlace& p, const LavaEar& ear, double x, double z,
                std::array<double, 2>& at) {
  const std::array<double, 2> want = {x - p.offset[0], z - p.offset[1]};
  const std::array<double, 2> from = {ear.x, ear.z};
  for (size_t k = 0; k < 2; ++k) {
    const double lo = p.box[k], hi = p.box[k + 2];
    double v = want[k] + kRaftTile * std::round((from[k] - want[k]) / kRaftTile);
    if (v < lo) v += kRaftTile * std::ceil((lo - v) / kRaftTile);
    if (v > hi) v -= kRaftTile * std::ceil((v - hi) / kRaftTile);
    if (v < lo) return -1;
    at[k] = v;
  }
  const double dx = at[0] - ear.x, dy = p.level - ear.y, dz = at[1] - ear.z;
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

}  // namespace

const std::span<const SoundDef> kLavaBank = kBank;

LavaHearing hear_lava(const LavaLake& lake, std::span<const LavaPlace> places, const LavaEar& ear) {
  LavaHearing h;
  double sum = 0, side = 0, most = 0;
  for (const LavaPlace& p : places) {
    const double wide = std::min((p.box[2] - p.box[0]) * (p.box[3] - p.box[1]), kWidest * kWidest);
    const std::array<double, 2> at = nearest(p, ear);
    const double dx = at[0] - ear.x, dy = p.level - ear.y, dz = at[1] - ear.z;
    const double far = dx * dx + dy * dy + dz * dz;
    const double now = lava_level(lake, at[0] + p.offset[0], at[1] + p.offset[1], 5);
    const double loud = now * wide / (wide + 4 * far + 1e-9);
    sum += loud;
    side += loud * side_of(dx, dz, ear.heading);
    if (loud > most) {
      most = loud;
      h.distance = static_cast<float>(std::sqrt(far));
    }
    const bool in = dx == 0 && dz == 0 && dy > 0 && ear.y > p.floor;
    if (in) h.under = std::max(h.under, static_cast<float>(core::smoothstep(0.02, 0.3, dy)));
  }
  h.level = static_cast<float>(std::min(std::sqrt(sum), 1.5));
  h.pan = sum > 0 ? static_cast<float>(side / sum) * (1 - h.under) : 0;
  return h;
}

std::array<audio::LayerTarget, kLavaLayers> lava_targets(const LavaHearing& heard, float gain) {
  const float air = 1 / (1 + heard.distance / 40);
  const float level = heard.level * gain;
  std::array<audio::LayerTarget, kLavaLayers> t{};
  t[kLavaRumble] = {.level = 0.11f * level * (1 + 0.8f * heard.under),
                    .cutoff = 85 + 40 * heard.level,
                    .pan = 0.3f * heard.pan};
  t[kLavaGlug] = {
      .level = 0.05f * level, .cutoff = 170 + 90 * heard.level, .pan = 0.6f * heard.pan};
  // The hiss dies off with the distance twice over: the air takes the highs.
  t[kLavaHiss] = {
      .level = 0.011f * level * heard.level * air, .cutoff = 2600 * air, .pan = 0.7f * heard.pan};
  for (audio::LayerTarget& l : t) muffle(l, heard.under);
  return t;
}

LavaBed make_lava_bed(int bus, uint32_t seed) {
  LavaBed bed;
  bed.rack.specs = kSpecs;
  bed.rack.glides_s = kGlides;
  bed.rack.bus = bus;
  bed.rng = core::make_rng(seed);
  return bed;
}

void play_lava_event(audio::Synth& synth, const LavaEvent& event, double distance, float pan,
                     float under, float gain, int bus) {
  const bool blast = event.kind == LavaEvent::Kind::burst && event.size > 0.33;
  const SoundDef& def = event.kind == LavaEvent::Kind::plunge  ? kBank[3]
                        : event.kind == LavaEvent::Kind::crack ? kBank[2]
                        : blast                                ? kBank[1]
                                                               : kBank[0];
  // The size each sound was written at: a larger thing is lower, longer and louder.
  const double usual = blast                                  ? 0.45
                       : event.kind == LavaEvent::Kind::burst ? 0.18
                       : event.kind == LavaEvent::Kind::crack ? 0.8
                                                              : 0.7;
  const auto big = static_cast<float>(core::clamp(event.size / usual, 0.35, 2.0));
  core::Rng rng = core::make_rng(event.seed);
  audio::PlayShape shape;
  shape.gain = gain * std::min(big, 1.4f) * static_cast<float>(kNear / std::max(distance, kNear));
  shape.pitch = static_cast<float>(core::range(rng, 0.9, 1.12)) / std::sqrt(big);
  shape.stretch = std::sqrt(big);
  shape.place = true;
  shape.pan = 0.8f * pan;
  muffle(shape, under);
  audio::play_def(synth, def, shape, bus);
}

LavaHearing lava_bed_update(LavaBed& bed, audio::Synth& synth, const LavaLake& lake,
                            std::span<const LavaPlace> places, const LavaEar& ear, float dt,
                            float gain) {
  const LavaHearing heard = hear_lava(lake, places, ear);
  audio::rack_apply(bed.rack, synth, lava_targets(heard, gain));
  // The skin's ticks.
  const double due = std::min(26.0 * heard.level * heard.level * (1 - heard.under) * dt, 4.0);
  int ticks = static_cast<int>(due);
  if (core::chance(bed.rng, due - ticks)) ++ticks;
  for (int k = 0; k < ticks; ++k) {
    const double loud = core::next(bed.rng);
    synth.noise(
        {.duration_ms = static_cast<float>(core::range(bed.rng, 3, 14)),
         .volume = gain * heard.level * static_cast<float>(0.006 + 0.03 * loud * loud * loud),
         .delay_ms = static_cast<float>(core::next(bed.rng)) * dt * 1000,
         .color = Color::white,
         .filter = {FilterType::bandpass, static_cast<float>(core::range(bed.rng, 1400, 5200)), 0,
                    2},
         .pan =
             static_cast<float>(core::clamp(heard.pan + core::range(bed.rng, -0.5, 0.5), -1, 1))},
        bed.rack.bus);
  }
  if (!bed.started) bed.heard = lake.happened;
  bed.started = true;
  bed.heard = std::max(bed.heard, lake.happened - kLavaEventsKept);
  // A plate cracks often where someone wades: no more than a few a frame.
  for (int played = 0; bed.heard < lake.happened; ++bed.heard) {
    const LavaEvent& e = lake.events[static_cast<size_t>(bed.heard % kLavaEventsKept)];
    double near = kFarthest;
    float pan = 0;
    for (const LavaPlace& p : places) {
      std::array<double, 2> at{};
      const double d = place_of(p, ear, e.x, e.z, at);
      if (d < 0 || d >= near) continue;
      near = d;
      pan = side_of(at[0] - ear.x, at[1] - ear.z, ear.heading);
    }
    if (near >= kFarthest || played >= 4) continue;
    play_lava_event(synth, e, near, pan, heard.under, gain, bed.rack.bus);
    ++played;
  }
  return heard;
}

}  // namespace ge::water
