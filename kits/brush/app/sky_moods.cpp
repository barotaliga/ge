// The skies a classic map may stand under (sky_moods.hpp).
//
// ge:summary The named skies' table, and the rule that deals one to a map with no row
// ge:keywords bsp brush sky mood sky_moods mood_over mood_for
// ge:skill brush render
// ge:test tests/brush_sky_moods_test.cpp
#include "brush/app/sky_moods.hpp"

#include <algorithm>
#include <array>

#include "core/num_text.hpp"

namespace ge::brush::app {

namespace {

// THE VIOLET DUSK'S LIGHT: a rose sun through an air as thin for the red as for the green, or the
// long way of a low sun leaves nothing but a sour green on the cloud.
void violet_dusk_air(render::SkyStyle& s) {
  s.rayleigh[0] = 0.5;
  s.rayleigh[1] = 0.3;
  s.rayleigh[2] = 0.55;
  s.ozone = 0;
  const double rose[3] = {1.3, 0.27, 1.9};
  std::copy(rose, rose + 3, s.sun_tint);
}

// FIRE'S AIR: less smoke in it than the burning world's day has, so the cloud stands black against
// the burning horizon and gold where the low sun reaches it, and the red deepens overhead.
void fire_air(render::SkyStyle& s) {
  s.dust = 4;
  s.dust_g = 0.72;
  s.glow = 1.1;
  s.glow_tint[1] = 0.42;
  s.glow_tint[2] = 0.06;
  s.glow_height = 0.13;
  s.sun_tint[1] = 0.24;
  s.sun_tint[2] = 0.07;
}

// A BURNING WORLD'S: the fire under the horizon is most of its light, gold low and blood red high.
void burning_air(render::SkyStyle& s) {
  fire_air(s);
  s.glow = 2.6;
  s.glow_tint[1] = 0.06;
  s.glow_tint[2] = 0.02;
  s.glow_height = 0.3;
}

// THE VOID'S: the map hangs in it, so it goes on under the eye with no line round it.
void no_horizon(render::SkyStyle& s) { s.floating = 1; }

constexpr std::array kMoods = {
    // UNDER THE EARTH'S AIR, round the clock.
    SkyMood{.name = "fair",
            .words = "a fair day: white heaps under streaks of ice",
            .type = "earth",
            .sun = 38,
            .layers = {{"cumulus", 0.32, 0.4}, {"cirrus", 0.3, 0.4}},
            .white = 32600},
    SkyMood{.name = "gold",
            .words = "late light: gold on the heaps, the sun low",
            .type = "earth",
            .sun = 9,
            .layers = {{"cumulus", 0.3, 0.3}, {"altocumulus", 0.35, 0.5}, {"cirrus", 0.35, 0.3}},
            .white = 14700},
    SkyMood{
        .name = "sunset",
        .words = "a burning sunset: low cloud dark, high cloud on fire",
        .type = "earth",
        .sun = 0.8,
        .layers = {{"stratocumulus", 0.3, 0.4}, {"altocumulus", 0.45, 0.4}, {"cirrus", 0.4, 0.3}},
        .white = 4390},
    SkyMood{.name = "dusk",
            .words = "dusk: the last pink ice over a violet and orange band",
            .type = "earth",
            .sun = -2.5,
            .moon = 14,
            .moon_turn = 200,
            .layers = {{"altocumulus", 0.35, 0.5}, {"cirrus", 0.45, 0.3}},
            .seen = 1.6,
            .white = 664},
    SkyMood{.name = "blue-hour",
            .words = "the blue hour: a thin warm band and the first stars",
            .type = "earth",
            .sun = -8,
            .moon = 9,
            .moon_turn = 40,
            .moon_lit = 0.08,
            .layers = {{"wisps", 0.2, 0.4}, {"cirrus", 0.25, 0.4}},
            .seen = 0.4,
            .white = 5},
    SkyMood{.name = "moonlit",
            .words = "a full moon behind broken cloud",
            .type = "earth",
            .sun = -30,
            .moon = 34,
            .layers = {{"fractus", 0.15, 0.6}, {"stratocumulus", 0.35, 0.5}, {"cirrus", 0.3, 0.4}},
            .white = 5},
    SkyMood{.name = "milky-way",
            .words = "a moonless night: the Milky Way and thousands of stars",
            .type = "earth",
            .sun = -35,
            .sidereal = 290,
            .layers = {{"wisps", 0.12, 0.5}},
            .seen = 12,
            .white = 5},
    SkyMood{
        .name = "storm",
        .words = "a storm closing in: towers, scud and a dark lid",
        .type = "earth",
        .sun = 6,
        .layers = {{"fractus", 0.35, 0.3}, {"cumulonimbus", 0.55, 0.1}, {"altostratus", 0.7, 0.2}},
        .seen = 0.5,
        .white = 11600},
    SkyMood{
        .name = "overcast",
        .words = "a grey lid with soft folds",
        .type = "earth",
        .sun = 16,
        .layers = {{"fractus", 0.2, 0.4}, {"stratocumulus", 0.5, 0.2}, {"altostratus", 1.0, 0.0}},
        .white = 20100},
    // VIOLET, Quake's bright sky.
    SkyMood{.name = "violet-day",
            .words = "a violet day, two pale suns",
            .type = "violet",
            .sun = 32,
            .layers = {{"altocumulus", 0.45, 0.3}, {"cirrus", 0.4, 0.2}},
            .white = 22500},
    SkyMood{
        .name = "violet-dusk",
        .words = "a violet dusk, the low sun under rippled cloud",
        .type = "violet",
        .sun = 4,
        .layers = {{"stratocumulus", 0.25, 0.4}, {"altocumulus", 0.45, 0.4}, {"cirrus", 0.4, 0.2}},
        .tint = 1,
        .seen = 0.7,
        .white = 5820,
        .air = violet_dusk_air},
    SkyMood{.name = "violet-night",
            .words = "a violet night: a nebula, stars and a bright moon",
            .type = "nebula",
            .sun = -14,
            .moon = 30,
            .moon_turn = 150,
            .moon_lit = 0.8,
            .layers = {{"altocumulus", 0.35, 0.5}, {"wisps", 0.25, 0.3}},
            .seen = 0.5,
            .white = 5},
    // RED: smoke, embers and fire.
    SkyMood{
        .name = "ember",
        .words = "a red dusk through smoke, fire under the horizon",
        .type = "hell",
        .sun = 2,
        .layers = {{"fractus", 0.2, 0.3}, {"stratocumulus", 0.5, 0.2}, {"altocumulus", 0.4, 0.3}},
        .white = 3600,
        .air = fire_air},
    SkyMood{.name = "burning",
            .words = "the sun gone into a burning horizon, black smoke across the red",
            .type = "hell",
            .sun = -3,
            .layers = {{"fractus", 0.25, 0.3}, {"stratocumulus", 0.55, 0.3}, {"cirrus", 0.35, 0.3}},
            .tint = 0.45,
            .seen = 1.5,
            .white = 276,
            .air = burning_air},
    SkyMood{.name = "ember-night",
            .words = "a red-lit night, smoke across the stars",
            .type = "hell",
            .sun = -9,
            .moon = 26,
            .moon_turn = 160,
            .moon_lit = 0.9,
            .layers = {{"fractus", 0.25, 0.4}, {"stratocumulus", 0.45, 0.4}},
            .white = 5,
            .air = fire_air},
    SkyMood{.name = "furnace",
            .words = "a red day, a swollen sun behind the smoke",
            .type = "hell",
            .sun = 18,
            .layers = {{"cumulus", 0.35, 0.3}, {"altostratus", 0.45, 0.4}},
            .white = 19900},
    SkyMood{.name = "ash",
            .words = "ash: a dull sun behind a brown lid",
            .type = "ash",
            .sun = 10,
            .layers = {{"fractus", 0.25, 0.4}, {"stratocumulus", 0.6, 0.1}},
            .white = 1770},
    // DUST AND FUMES.
    SkyMood{.name = "amber",
            .words = "an amber desert evening",
            .type = "dust",
            .sun = 9,
            .layers = {{"stratocumulus", 0.35, 0.3}, {"cirrus", 0.4, 0.2}},
            .white = 15700},
    SkyMood{.name = "toxic",
            .words = "a sickly yellow-green haze",
            .type = "toxic",
            .sun = 10,
            .layers = {{"fractus", 0.2, 0.4}, {"stratocumulus", 0.5, 0.2}},
            .white = 25100},
    SkyMood{.name = "alien",
            .words = "a green evening under two suns and a ringed planet",
            .type = "alien",
            .sun = 7,
            .layers = {{"altocumulus", 0.4, 0.4}, {"cirrus", 0.35, 0.3}},
            .white = 15600},
    SkyMood{.name = "frost",
            .words = "a pale cyan evening, a giant ringed planet on the horizon",
            .type = "ice",
            .sun = 6,
            .layers = {{"altocumulus", 0.35, 0.5}, {"cirrus", 0.4, 0.2}},
            .white = 11400},
    // NO AIR.
    SkyMood{.name = "space",
            .words = "space: the stars, a nebula and a ringed planet",
            .type = "void",
            .sun = 24,
            .land = "off",
            .white = 16600,
            .air = no_horizon},
};

uint32_t dealt(std::string_view map, uint32_t n) {
  uint32_t h = 2166136261u;
  for (const char c : map) h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
  h ^= h >> 15;
  return h % n;
}

}  // namespace

std::span<const SkyMood> sky_moods() { return kMoods; }

const SkyMood* mood_named(std::string_view name) {
  const auto it = std::ranges::find(kMoods, name, &SkyMood::name);
  return it == kMoods.end() ? nullptr : &*it;
}

std::string mood_list() {
  std::string s;
  for (const SkyMood& m : kMoods) s += (s.empty() ? "" : ", ") + std::string(m.name);
  return s;
}

std::string_view mood_for(const SkyPick& pick, std::string_view map) {
  struct Suits {
    std::string_view type;
    std::array<std::string_view, 3> moods;
  };
  static constexpr Suits kSuits[] = {
      {"earth", {"gold", "dusk", "moonlit"}},
      {"dust", {"amber", "sunset", "amber"}},
      {"hell", {"ember", "ember-night", "burning"}},
      {"void", {"space", "space", "space"}},
      {"nebula", {"violet-dusk", "violet-night", "violet-day"}},
      {"ice", {"frost", "gold", "blue-hour"}},
      {"ash", {"ember-night", "ash", "moonlit"}},
      {"toxic", {"toxic", "alien", "toxic"}},
  };
  for (const Suits& s : kSuits)
    if (s.type == pick.type) return s.moods[dealt(map, 3)];
  return "gold";
}

SkyPick mood_over(const SkyPick& pick, const SkyMood& m) {
  SkyPick p = pick;
  p.mood = m.name;
  with_type(p, m.type);
  render::with_knobs(p.style, m.knobs);
  if (m.air != nullptr) m.air(p.style);
  p.layer_count = 0;
  const auto near = [&](uint32_t k) {  // 0.8 .. 1.2, the map's own
    return 0.8 + 0.4 * double((p.seed >> (k * 5)) & 31u) / 31.0;
  };
  for (uint32_t i = 0; i < uint32_t(kSkyLayers); ++i) {
    const MoodLayer& l = m.layers[i];
    if (l.kind != nullptr)
      add_layer(p, l.kind, std::min(1.0, l.cover * near(i)), l.patch, 0.9 * near(i + 3),
                near(i + 1));
  }
  p.sun_elevation = m.sun;
  p.sun_azimuth = 360.0 * double(p.seed % 1009u) / 1009.0;
  p.sidereal = m.sidereal >= 0 ? m.sidereal : 360.0 * double((p.seed >> 9) % 1013u) / 1013.0;
  p.moon_elevation = m.moon;
  p.moon_azimuth = p.sun_azimuth + m.moon_turn;
  p.moon_lit = m.moon_lit;
  p.sky_light = 1;
  p.sky_seen = 1;
  p.adapt_cd = 0;
  p.night = m.sun < 0;
  if (p.night) night_light(p);
  p.white_cd = m.white;
  p.sky_seen *= m.seen;
  for (double& c : p.tint) c = 1 + (c - 1) * m.tint;
  p.why = std::string(m.name) + ": " + std::string(m.words) + "; the sun at " +
          core::num::to_fixed(m.sun, 0) + " degrees, " + stack_words(p);
  return p;
}

}  // namespace ge::brush::app
