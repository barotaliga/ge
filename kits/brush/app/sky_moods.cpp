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

namespace ge::brush::app {

namespace {

// A strong red-orange band along the horizon and gold over it, under thinner cloud.
void low_band(render::SkyPaint& p) {
  render::PaintLobe &low = p.lobes[0], &gold = p.lobes[1];
  low.elevation = 0.03, low.radius = 0.1, low.wide = 7;
  low.colour = {0.95, 0.2, 0.03};
  gold.elevation = 0.12, gold.radius = 0.2, gold.wide = 5;
  gold.colour = {0.65, 0.35, 0.1};
  p.sheets[0].cover = 0.6;
  p.sheets[0].melt = p.sheets[1].melt = 0.3;
}

constexpr double kRad = std::numbers::pi / 180;

constexpr std::array kMoods = {
    // Each the look of one of the games' own skies.
    // QUAKE'S.
    SkyMood{.name = "maroon",
            .words = "torn maroon cloud, two sheets sliding close overhead",
            .type = "violet",
            .sun = 25,
            .white = 16510,
            .paint = "maroon",
            .sun_pass = 0.1},
    SkyMood{.name = "lavender",
            .words = "a grey-lavender lid with bright puffs riding under it",
            .type = "violet",
            .sun = 30,
            .white = 18087,
            .paint = "lavender",
            .sun_pass = 0.2},
    SkyMood{.name = "moss",
            .words = "torn dark green cloud, two sheets sliding close overhead",
            .type = "toxic",
            .sun = 25,
            .white = 57444,
            .paint = "moss",
            .sun_pass = 0.1},
    // QUAKE II'S, their land painted with them.
    SkyMood{.name = "blaze",
            .words = "an orange ceiling, a white fire low on one side and soot opposite",
            .type = "hell",
            .sun = 19,
            .white = 21244,
            .paint = "blaze",
            .sun_pass = 0.5},
    SkyMood{.name = "blaze-walls",
            .words = "the blaze over walls, gates and domes",
            .type = "hell",
            .sun = 19,
            .white = 21244,
            .paint = "blaze-walls",
            .sun_pass = 0.5},
    SkyMood{.name = "blaze-cliffs",
            .words = "the blaze behind black cliffs",
            .type = "hell",
            .sun = 19,
            .white = 21244,
            .paint = "blaze-cliffs",
            .sun_pass = 0.5},
    SkyMood{.name = "blaze-stacks",
            .words = "the blaze over ridges and rows of stacks",
            .type = "hell",
            .sun = 19,
            .white = 21244,
            .paint = "blaze-stacks",
            .sun_pass = 0.5},
    SkyMood{.name = "blaze-towers",
            .words = "the blaze behind giant towers and masts",
            .type = "hell",
            .sun = 19,
            .white = 21244,
            .paint = "blaze-towers",
            .sun_pass = 0.5},
    SkyMood{.name = "blaze-city",
            .words = "the blaze over a city with its windows lit",
            .type = "hell",
            .sun = 19,
            .white = 21244,
            .paint = "blaze-city",
            .sun_pass = 0.5},
    SkyMood{.name = "embers",
            .words = "small orange billows, a pale sun in them, mountains in the mist",
            .type = "hell",
            .sun = 36,
            .white = 44305,
            .paint = "embers",
            .sun_pass = 0.4},
    SkyMood{.name = "cinders",
            .words = "orange billows over a red horizon and low red crags",
            .type = "hell",
            .sun = 36,
            .white = 44305,
            .paint = "cinders",
            .sun_pass = 0.4},
    SkyMood{.name = "maw",
            .words = "red-brown swirls round a black hole, a white blaze high on one side",
            .type = "hell",
            .sun = 33,
            .white = 40449,
            .paint = "maw",
            .sun_pass = 0.4},
    SkyMood{.name = "airless",
            .words = "stars down to black mountains and a teal glow behind them",
            .type = "void",
            .sun = 12,
            .white = 2541,
            .paint = "airless",
            .sun_pass = 0.3},
    SkyMood{.name = "asteroids",
            .words = "a cratered moon and turning rocks between a red cloud and a violet one",
            .type = "void",
            .sun = 25,
            .white = 5166,
            .paint = "asteroids",
            .sun_pass = 0.3},
    // QUAKE III ARENA'S.
    SkyMood{.name = "murk",
            .words = "rust and teal fog sliding over each other in the dark",
            .type = "earth",
            .sun = 25,
            .white = 24632,
            .paint = "murk",
            .sun_pass = 0.1},
    SkyMood{.name = "smoky-gold",
            .words = "smoky gold, lit from behind and rolling",
            .type = "dust",
            .sun = 25,
            .white = 47244,
            .paint = "gold",
            .sun_pass = 0.2},
    SkyMood{.name = "blood",
            .words = "deep red smoke with embers in it, going to black",
            .type = "hell",
            .sun = 20,
            .white = 22615,
            .paint = "blood",
            .sun_pass = 0.1},
    SkyMood{.name = "violet-storm",
            .words = "grey cloud torn over violet light",
            .type = "violet",
            .sun = 25,
            .white = 16510,
            .paint = "storm",
            .sun_pass = 0.1},
    SkyMood{.name = "brown-lid",
            .words = "a low dark lid of brown streaks",
            .type = "dust",
            .sun = 25,
            .white = 47243,
            .paint = "dusk",
            .sun_pass = 0.05},
    SkyMood{.name = "slate",
            .words = "a low dark lid of blue-grey streaks, racing",
            .type = "earth",
            .sun = 25,
            .white = 24630,
            .paint = "slate",
            .sun_pass = 0.05},
    SkyMood{.name = "pitch",
            .words = "a lid so dark that it only just shows",
            .type = "earth",
            .sun = 25,
            .white = 24629,
            .paint = "pitch",
            .sun_pass = 0.02},
    SkyMood{.name = "furnaces",
            .words = "molten planets ringed with fire in a cloud of rust",
            .type = "void",
            .sun = 20,
            .white = 2787,
            .paint = "furnaces",
            .sun_pass = 0.2},
    SkyMood{.name = "orbit",
            .words = "a living world overhead and a violet cloud of young stars",
            .type = "void",
            .sun = 24,
            .white = 4972,
            .paint = "orbit",
            .sun_pass = 0.3},
    SkyMood{.name = "wisps",
            .words = "stars, torn veils of pink gas and a small red planet",
            .type = "void",
            .sun = 24,
            .white = 3314,
            .paint = "wisps",
            .sun_pass = 0.2},
    SkyMood{.name = "void",
            .words = "nothing: black in every direction",
            .type = "void",
            .sun = 24,
            .white = 3314,
            .paint = "black",
            .sun_pass = 0.2},
    SkyMood{.name = "starfield",
            .words = "stars alone in every direction",
            .type = "void",
            .sun = 24,
            .white = 3314,
            .paint = "starfield",
            .sun_pass = 0.2},
    SkyMood{.name = "moonlight",
            .words = "stars and a great full moon overhead",
            .type = "void",
            .sun = 40,
            .white = 5238,
            .paint = "moonlight",
            .sun_pass = 0.2},
    // SKIES OF A REAL LAND, from the night to the day and out again.
    SkyMood{.name = "moonlit-cloud",
            .words = "a full moon in a break of dark blue cloud, stars between",
            .type = "void",
            .sun = 34,
            .white = 6835,
            .paint = "moonlit-cloud",
            .sun_pass = 0.3,
            .from = 60},
    SkyMood{.name = "silver-night",
            .words = "a night's low cloud, silver where it is thin",
            .type = "void",
            .sun = 40,
            .white = 3928,
            .paint = "silver-night",
            .sun_pass = 0.15},
    SkyMood{.name = "overcast",
            .words = "a grey winter lid from edge to edge",
            .type = "ash",
            .sun = 35,
            .white = 19462,
            .paint = "overcast",
            .sun_pass = 0.1},
    SkyMood{.name = "summer-day",
            .words = "a blue day with white heaps and a high sun",
            .type = "earth",
            .sun = 48,
            .white = 37405,
            .paint = "summer-day"},
    SkyMood{.name = "burning-dusk",
            .words = "a red dusk under torn cloud, the light of fires at its foot",
            .type = "hell",
            .sun = 8,
            .white = 7173,
            .paint = "burning-dusk",
            .sun_pass = 0.5},
    SkyMood{.name = "last-light",
            .words = "grey evening cloud over a long red and gold band where the sun went down",
            .type = "earth",
            .sun = 6,
            .white = 11519,
            .paint = "last-light",
            .sun_pass = 0.3,
            .repaint = low_band},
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
  if (render::SkyStyle painted; render::sky_style_named(m.paint, painted)) {
    p.style.paint = painted.paint;
    p.style.floating = painted.floating;
    if (m.repaint != nullptr) m.repaint(p.style.paint);
  }
  p.layer_count = 0;
  p.sun_elevation = m.sun;
  // The light comes from where the painting's own fire, sun or moon stands.
  p.sun_azimuth = m.from >= 0 ? m.from : p.style.paint.light_heading / kRad;
  p.sun_pass = m.sun_pass;
  p.night = false;
  p.sky_light = p.sky_seen = 1;
  p.adapt_cd = 0;
  p.white_cd = m.white;
  std::ranges::fill(p.tint, 1.0);
  p.why = std::string(m.name) + ": " + std::string(m.words);
  return p;
}

void turn_mood(SkyPick& p, double map_yaw) {
  if (map_yaw < 0) return;
  render::SkyPaint& paint = p.style.paint;
  const double was = paint.light_heading;
  // The ground's light may come from beside the painting's (a mood's `from`): it stays as far off.
  p.sun_azimuth = heading_of_yaw(map_yaw - (p.sun_azimuth - was / kRad));
  paint.light_heading = heading_of_yaw(map_yaw) * kRad;
  for (render::PaintLobe& l : paint.lobes) l.heading += paint.light_heading - was;
  for (render::PaintBall& b : paint.balls) b.heading += paint.light_heading - was;
}

}  // namespace ge::brush::app
