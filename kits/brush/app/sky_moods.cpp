// The skies a classic map may stand under (sky_moods.hpp).
//
// ge:summary The named skies' table, and the rule that deals one to a map with no row
// ge:keywords bsp brush sky mood sky_moods mood_over mood_for
// ge:skill brush render
// ge:test tests/brush_sky_moods_test.cpp
#include "brush/app/sky_moods.hpp"

#include <algorithm>
#include <array>
#include <numbers>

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
    // PAINTED (render/sky_paint.hpp), each the look of one of the games' own skies.
    // QUAKE'S.
    SkyMood{.name = "maroon",
            .words = "torn maroon cloud, two sheets sliding close overhead",
            .type = "violet",
            .sun = 25,
            .land = "off",
            .white = 16510,
            .paint = "maroon",
            .sun_pass = 0.1},
    SkyMood{.name = "lavender",
            .words = "a grey-lavender lid with bright puffs riding under it",
            .type = "violet",
            .sun = 30,
            .land = "off",
            .white = 18087,
            .paint = "lavender",
            .sun_pass = 0.2},
    SkyMood{.name = "moss",
            .words = "torn dark green cloud, two sheets sliding close overhead",
            .type = "toxic",
            .sun = 25,
            .land = "off",
            .white = 57444,
            .paint = "moss",
            .sun_pass = 0.1},
    // QUAKE II'S, their land painted with them.
    SkyMood{.name = "blaze",
            .words = "an orange ceiling, a white fire low on one side and soot opposite",
            .type = "hell",
            .sun = 19,
            .land = "off",
            .white = 21244,
            .paint = "blaze",
            .sun_pass = 0.5},
    SkyMood{.name = "blaze-walls",
            .words = "the blaze over walls, gates and domes",
            .type = "hell",
            .sun = 19,
            .land = "off",
            .white = 21244,
            .paint = "blaze-walls",
            .sun_pass = 0.5},
    SkyMood{.name = "blaze-cliffs",
            .words = "the blaze behind black cliffs",
            .type = "hell",
            .sun = 19,
            .land = "off",
            .white = 21244,
            .paint = "blaze-cliffs",
            .sun_pass = 0.5},
    SkyMood{.name = "blaze-stacks",
            .words = "the blaze over ridges and rows of stacks",
            .type = "hell",
            .sun = 19,
            .land = "off",
            .white = 21244,
            .paint = "blaze-stacks",
            .sun_pass = 0.5},
    SkyMood{.name = "blaze-towers",
            .words = "the blaze behind giant towers and masts",
            .type = "hell",
            .sun = 19,
            .land = "off",
            .white = 21244,
            .paint = "blaze-towers",
            .sun_pass = 0.5},
    SkyMood{.name = "blaze-city",
            .words = "the blaze over a city with its windows lit",
            .type = "hell",
            .sun = 19,
            .land = "off",
            .white = 21244,
            .paint = "blaze-city",
            .sun_pass = 0.5},
    SkyMood{.name = "embers",
            .words = "small orange billows, a pale sun in them, mountains in the mist",
            .type = "hell",
            .sun = 36,
            .land = "off",
            .white = 44305,
            .paint = "embers",
            .sun_pass = 0.4},
    SkyMood{.name = "cinders",
            .words = "orange billows over a red horizon and low red crags",
            .type = "hell",
            .sun = 36,
            .land = "off",
            .white = 44305,
            .paint = "cinders",
            .sun_pass = 0.4},
    SkyMood{.name = "maw",
            .words = "red-brown swirls round a black hole, a white blaze high on one side",
            .type = "hell",
            .sun = 33,
            .land = "off",
            .white = 40449,
            .paint = "maw",
            .sun_pass = 0.4},
    SkyMood{.name = "airless",
            .words = "stars down to black mountains and a teal glow behind them",
            .type = "void",
            .sun = 12,
            .land = "off",
            .white = 2541,
            .paint = "airless",
            .sun_pass = 0.3},
    SkyMood{.name = "asteroids",
            .words = "a cratered moon and turning rocks between a red cloud and a violet one",
            .type = "void",
            .sun = 25,
            .land = "off",
            .white = 5166,
            .paint = "asteroids",
            .sun_pass = 0.3},
    // QUAKE III ARENA'S.
    SkyMood{.name = "murk",
            .words = "rust and teal fog sliding over each other in the dark",
            .type = "earth",
            .sun = 25,
            .land = "off",
            .white = 24632,
            .paint = "murk",
            .sun_pass = 0.1},
    SkyMood{.name = "smoky-gold",
            .words = "smoky gold, lit from behind and rolling",
            .type = "dust",
            .sun = 25,
            .land = "off",
            .white = 47244,
            .paint = "gold",
            .sun_pass = 0.2},
    SkyMood{.name = "blood",
            .words = "deep red smoke with embers in it, going to black",
            .type = "hell",
            .sun = 20,
            .land = "off",
            .white = 22615,
            .paint = "blood",
            .sun_pass = 0.1},
    SkyMood{.name = "violet-storm",
            .words = "grey cloud torn over violet light",
            .type = "violet",
            .sun = 25,
            .land = "off",
            .white = 16510,
            .paint = "storm",
            .sun_pass = 0.1},
    SkyMood{.name = "brown-lid",
            .words = "a low dark lid of brown streaks",
            .type = "dust",
            .sun = 25,
            .land = "off",
            .white = 47243,
            .paint = "dusk",
            .sun_pass = 0.05},
    SkyMood{.name = "slate",
            .words = "a low dark lid of blue-grey streaks, racing",
            .type = "earth",
            .sun = 25,
            .land = "off",
            .white = 24630,
            .paint = "slate",
            .sun_pass = 0.05},
    SkyMood{.name = "pitch",
            .words = "a lid so dark that it only just shows",
            .type = "earth",
            .sun = 25,
            .land = "off",
            .white = 24629,
            .paint = "pitch",
            .sun_pass = 0.02},
    SkyMood{.name = "furnaces",
            .words = "molten planets ringed with fire in a cloud of rust",
            .type = "void",
            .sun = 20,
            .land = "off",
            .white = 2787,
            .paint = "furnaces",
            .sun_pass = 0.2},
    SkyMood{.name = "orbit",
            .words = "a living world overhead and a violet cloud of young stars",
            .type = "void",
            .sun = 24,
            .land = "off",
            .white = 4972,
            .paint = "orbit",
            .sun_pass = 0.3},
    SkyMood{.name = "wisps",
            .words = "stars, torn veils of pink gas and a small red planet",
            .type = "void",
            .sun = 24,
            .land = "off",
            .white = 3314,
            .paint = "wisps",
            .sun_pass = 0.2},
    SkyMood{.name = "void",
            .words = "nothing: black in every direction",
            .type = "void",
            .sun = 24,
            .land = "off",
            .white = 3314,
            .paint = "black",
            .sun_pass = 0.2},
    SkyMood{.name = "starfield",
            .words = "stars alone in every direction",
            .type = "void",
            .sun = 24,
            .land = "off",
            .white = 3314,
            .paint = "starfield",
            .sun_pass = 0.2},
    SkyMood{.name = "moonlight",
            .words = "stars and a great full moon overhead",
            .type = "void",
            .sun = 40,
            .land = "off",
            .white = 5238,
            .paint = "moonlight",
            .sun_pass = 0.2},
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
      {"earth", {"lavender", "murk", "violet-storm"}},
      {"dust", {"smoky-gold", "murk", "smoky-gold"}},
      {"hell", {"blaze", "blood", "maw"}},
      {"void", {"asteroids", "starfield", "starfield"}},
      {"nebula", {"maroon", "violet-storm", "maroon"}},
      {"ice", {"murk", "slate", "lavender"}},
      {"ash", {"maroon", "brown-lid", "slate"}},
      {"toxic", {"moss", "moss", "moss"}},
  };
  for (const Suits& s : kSuits)
    if (s.type == pick.type) return s.moods[dealt(map, 3)];
  return "lavender";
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
  if (render::SkyStyle painted; !m.paint.empty() && render::sky_style_named(m.paint, painted)) {
    p.style.paint = painted.paint;
    p.style.floating = painted.floating;
    p.sun_pass = m.sun_pass;
    // The light comes from where the painting's own fire, sun or moon stands.
    p.sun_azimuth = painted.paint.light_heading / (std::numbers::pi / 180);
    p.why = std::string(m.name) + ": " + std::string(m.words) + "; painted";
    return p;
  }
  p.why = std::string(m.name) + ": " + std::string(m.words) + "; the sun at " +
          core::num::to_fixed(m.sun, 0) + " degrees, " + stack_words(p);
  return p;
}

}  // namespace ge::brush::app
