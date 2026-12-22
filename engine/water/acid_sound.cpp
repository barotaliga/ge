// The acid's sound (acid_sound.hpp): what is heard, the bed's targets, the bank, bites and bursts.
//
// ge:summary The acid's sound: hear_acid, the bed's targets, the bank, bites and bursts
// ge:keywords slime acid sound hiss fizz simmer burst bite bank targets
// ge:skill water audio
// ge:test tests/water_acid_sound_test.cpp
#include "water/acid_sound.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::water {

namespace {

namespace lm = core::libm;
using audio::Color;
using audio::FilterType;
using audio::LayerSpec;
using audio::SoundDef;
using audio::SoundVoice;
using audio::Wave;

constexpr double kNearest = 1.0;     // m: no louder nearer than this
constexpr double kSimmerReach = 9;   // m: the pool's own murmur is gone here
constexpr double kBiteReach = 14;    // m: the air takes a bite to 1/e over this, past the distance
constexpr double kBurstSize = 0.15;  // m: the bank's dome

LayerSpec noise(Color color, FilterType filter, float q) {
  LayerSpec s;
  s.kind = LayerSpec::Kind::noise;
  s.color = color;
  s.filter = filter;
  s.q = q;
  return s;
}

struct Place {
  double far = 0;   // m
  double loud = 0;  // 0..1, by the distance
  double pan = 0;   // -1..1
};
Place place(const AcidEar& ear, double x, double y, double z) {
  const double dx = x - ear.x, dy = y - ear.y, dz = z - ear.z;
  Place p;
  p.far = core::hypot3(dx, dy, dz);
  const double near = std::max(p.far, kNearest);
  p.loud = kNearest / near * lm::exp(-p.far / kBiteReach);
  // The ear's right, heading 0 = +z clockwise from above: +x.
  const double side = dx * lm::cos(ear.heading) - dz * lm::sin(ear.heading);
  p.pan = 0.8 * core::clamp(side / near, -1, 1);
  return p;
}

// THE BANK: what each sound should feel like is its sentence.
constexpr SoundVoice kBurst[] = {
    // the hollow opening: a low round note that jumps up as it empties
    audio::tone_voice({.wave = Wave::sine,
                       .from_hz = 105,
                       .to_hz = 290,
                       .duration_ms = 120,
                       .volume = 0.10f,
                       .attack_ms = 3}),
    // the lip tearing, wet
    audio::noise_voice({.duration_ms = 55,
                        .volume = 0.05f,
                        .color = Color::pink,
                        .filter = {FilterType::bandpass, 900, 1900, 1.6f}}),
    // the thick stuff closing over it
    audio::tone_voice({.wave = Wave::sine,
                       .from_hz = 170,
                       .to_hz = 92,
                       .duration_ms = 170,
                       .volume = 0.05f,
                       .delay_ms = 95,
                       .attack_ms = 12}),
    // its drops falling back, spitting
    audio::noise_voice({.duration_ms = 260,
                        .volume = 0.012f,
                        .delay_ms = 150,
                        .color = Color::white,
                        .filter = {FilterType::highpass, 3400, 0, 0},
                        .attack_ms = 30}),
};
constexpr SoundVoice kBite[] = {
    // the surface giving: thick and low
    audio::noise_voice({.duration_ms = 240,
                        .volume = 0.26f,
                        .color = Color::brown,
                        .filter = {FilterType::lowpass, 900, 220, 0},
                        .attack_ms = 4,
                        .hold_ms = 30}),
    audio::tone_voice({.wave = Wave::sine,
                       .from_hz = 190,
                       .to_hz = 85,
                       .duration_ms = 200,
                       .volume = 0.16f,
                       .attack_ms = 4}),
    // the sear: gas off the first touch, falling as it is spent
    audio::noise_voice({.duration_ms = 900,
                        .volume = 0.15f,
                        .delay_ms = 40,
                        .color = Color::white,
                        .filter = {FilterType::bandpass, 6200, 2900, 0.7f},
                        .attack_ms = 25,
                        .hold_ms = 120}),
    audio::noise_voice({.duration_ms = 1500,
                        .volume = 0.05f,
                        .delay_ms = 160,
                        .color = Color::white,
                        .filter = {FilterType::highpass, 5200, 0, 0},
                        .attack_ms = 80,
                        .hold_ms = 200}),
};
// one grain of the froth over what is being eaten: a tick of gas
constexpr SoundVoice kSpit[] = {
    audio::noise_voice({.duration_ms = 28,
                        .volume = 0.07f,
                        .color = Color::white,
                        .filter = {FilterType::bandpass, 4300, 6100, 3}}),
};

constexpr SoundDef kBank[] = {
    {"acid-burst",
     "a fat bubble of gas in thick slime torn open: a wet lip, a hollow blup that jumps up, the "
     "slime closing under it and a few drops spitting",
     kBurst},
    {"acid-bite",
     "a body meeting acid: a thick low splash, and over it a sear that starts bright and burns "
     "down over a second and a half",
     kBite},
    {"acid-spit", "one tick of gas in the froth: a tiny bright crackle", kSpit},
};

void play_named(audio::Synth& synth, std::string_view id, const audio::PlayShape& shape, int bus) {
  if (const SoundDef* def = audio::find_sound(kBank, id)) audio::play_def(synth, *def, shape, bus);
}

// Under the surface a one-shot loses its highs and keeps its level (it reaches the ear through
// the slime).
void under_slime(audio::PlayShape& shape, double under) {
  shape.pitch *= static_cast<float>(1 - 0.45 * core::clamp(under, 0, 1));
}

}  // namespace

const std::span<const audio::SoundDef> kAcidBank{kBank};

AcidHearing hear_acid(std::span<const Contact> contacts, const AcidEar& ear, double acid) {
  AcidHearing h;
  h.under = static_cast<float>(core::clamp(ear.under, 0, 1));
  const double near = core::clamp(1 - std::max(ear.pool, 0.0) / kSimmerReach, 0, 1);
  h.simmer = static_cast<float>(near * near);
  double sum = 0, sear = 0, side = 0;
  for (const Contact& c : contacts) {
    if (c.id == 0) continue;  // an event is a one-shot's
    const Place p = place(ear, c.x, c.y, c.z);
    const double fresh = core::clamp((bite_after(c.soaked) - kBiteHeld) / (1 - kBiteHeld), 0, 1);
    const double bite = acid * acid_bite(c.matter).reaction * bite_after(c.soaked) * p.loud *
                        core::clamp(c.radius / 0.3, 0.2, 1.5);
    // Powers add.
    sum += bite * bite;
    sear += bite * bite * fresh;
    side += bite * bite * p.pan;
  }
  h.bite = static_cast<float>(std::min(std::sqrt(sum), 1.5));
  h.sear = static_cast<float>(std::min(std::sqrt(sear), 1.5));
  if (sum > 0) h.pan = static_cast<float>(side / sum);
  return h;
}

const std::array<LayerSpec, kAcidLayers> kAcidSpecs = {
    noise(Color::brown, FilterType::bandpass, 1.8f),  // simmer
    noise(Color::white, FilterType::bandpass, 0.7f),  // hiss
    noise(Color::white, FilterType::highpass, 0.7f),  // fizz
    noise(Color::brown, FilterType::lowpass, 1.0f),   // boil
};
const std::array<float, kAcidLayers> kAcidGlides = {0.25f, 0.05f, 0.05f, 0.1f};

std::array<audio::LayerTarget, kAcidLayers> acid_targets(const AcidHearing& heard, float level) {
  std::array<audio::LayerTarget, kAcidLayers> t{};
  const float u = heard.under;
  t[kSimmer].level = 0.030f * heard.simmer * level * (1 + 0.8f * u);
  t[kSimmer].cutoff = 210;
  t[kHiss].level = 0.055f * heard.bite * level;
  t[kHiss].cutoff = 3000 + 2200 * heard.sear;  // the first touch is the brightest
  t[kHiss].pan = heard.pan;
  t[kFizz].level = 0.022f * (0.4f * heard.bite + heard.sear) * level;
  t[kFizz].cutoff = 6500;
  t[kFizz].pan = heard.pan;
  t[kBoil].level = 0.035f * heard.bite * level * (1 + 0.6f * u);
  t[kBoil].cutoff = 260;
  t[kBoil].pan = 0.5f * heard.pan;
  for (audio::LayerTarget& x : t) {
    // Under it the hiss is a dull roar in the ears.
    if (x.cutoff > 500) {
      x.cutoff += (500 - x.cutoff) * u;
      x.level *= 1 - 0.4f * u;
    }
    x.cutoff = audio::safe_cutoff(x.cutoff);
  }
  return t;
}

AcidBed make_acid_bed(int bus, uint32_t seed) {
  AcidBed bed;
  bed.rack.specs = kAcidSpecs;
  bed.rack.glides_s = kAcidGlides;
  bed.rack.bus = bus;
  bed.rng = core::make_rng(seed);
  return bed;
}

AcidHearing acid_bed_update(AcidBed& bed, audio::Synth& synth, std::span<const Contact> contacts,
                            const AcidEar& ear, float dt, double acid, float level) {
  const AcidHearing heard = hear_acid(contacts, ear, acid);
  audio::rack_apply(bed.rack, synth, acid_targets(heard, level));
  for (const Contact& c : contacts)
    if (c.entered) play_acid_bite(synth, ear, c, acid, bed.rack.bus, level);
  const auto count = [&](double rate) {
    const double lambda = rate * dt;
    int n = static_cast<int>(lambda);
    if (core::chance(bed.rng, lambda - n)) ++n;
    return std::min(n, 6);
  };
  // The crackle of the froth over what is eaten, and small bubbles coming up in the pool.
  for (int i = count(26 * heard.bite + 30 * heard.sear); i > 0; --i) {
    audio::PlayShape s;
    s.gain =
        level * std::min(heard.bite, 1.0f) * static_cast<float>(core::range(bed.rng, 0.3, 1.0));
    s.pitch = static_cast<float>(core::range(bed.rng, 0.6, 1.5));
    s.place = true;
    s.pan = static_cast<float>(core::clamp(heard.pan + core::range(bed.rng, -0.25, 0.25), -1, 1));
    under_slime(s, ear.under);
    play_named(synth, "acid-spit", s, bed.rack.bus);
  }
  for (int i = count(3.5 * heard.simmer); i > 0; --i) {
    const double r = core::range(bed.rng, 0.02, 0.05), a = core::range(bed.rng, 0, 6.2831853);
    const double far = std::max(ear.pool, 0.0) + core::range(bed.rng, 0.5, 4);
    play_acid_burst(synth, bed.rng, ear, ear.x + far * lm::sin(a), ear.y - 1,
                    ear.z + far * lm::cos(a), r, bed.rack.bus, 0.5f * level);
  }
  return heard;
}

void play_acid_burst(audio::Synth& synth, core::Rng& rng, const AcidEar& ear, double x, double y,
                     double z, double radius, int bus, float level) {
  const Place p = place(ear, x, y, z);
  const double size = std::max(radius, 0.01) / kBurstSize;
  audio::PlayShape s;
  s.gain = static_cast<float>(level * p.loud * core::clamp(lm::pow(size, 0.8), 0.1, 2.2));
  if (s.gain < 0.004f) return;
  s.pitch =
      static_cast<float>(core::clamp(lm::pow(size, -0.7), 0.45, 4) * core::range(rng, 0.88, 1.14));
  s.stretch = static_cast<float>(core::clamp(lm::pow(size, 0.5), 0.35, 1.8));
  s.place = true;
  s.pan = static_cast<float>(p.pan);
  under_slime(s, ear.under);
  play_named(synth, "acid-burst", s, bus);
}

void play_acid_bite(audio::Synth& synth, const AcidEar& ear, const Contact& contact, double acid,
                    int bus, float level) {
  const Place p = place(ear, contact.x, contact.y, contact.z);
  const double hit = contact.push > 0 ? contact.push : 0.6;
  const double bite = 0.4 + 0.6 * acid * acid_bite(contact.matter).reaction;
  const double size = core::clamp(contact.radius / 0.3, 0.15, 2);
  audio::PlayShape s;
  s.gain = static_cast<float>(level * p.loud * core::clamp(0.4 + 0.6 * hit, 0, 1.8) * bite *
                              lm::pow(size, 0.6));
  if (s.gain < 0.004f) return;
  s.pitch = static_cast<float>(core::clamp(lm::pow(size, -0.35), 0.7, 1.9));
  s.stretch = static_cast<float>(core::clamp(lm::pow(size, 0.3), 0.5, 1.2));
  s.place = true;
  s.pan = static_cast<float>(p.pan);
  under_slime(s, ear.under);
  play_named(synth, "acid-bite", s, bus);
}

}  // namespace ge::water
