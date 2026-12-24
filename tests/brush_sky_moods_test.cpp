// kits/brush/app/sky_moods.hpp: every mood names an air and a painted sky that exist, puts its
// picture up and nothing of the engine's own in front of it; a mood laid over a map's pick keeps
// the map's seed; a mood dealt to a map with no row suits its sky's colours and is the same every
// time; a game's row is found by the map's name, else by the sky the map asks for. And what a map
// takes its light from under any sky: a cloud before the sun dims it, a night's is dim.
//
// ge:summary Tests for the named skies a classic map may stand under
// ge:keywords test brush sky mood mood_named mood_over mood_for sky-row row_for painted-sky
// ge:keywords sky_on_map cloud-before-the-sun
// ge:skill brush testing
#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "brush/app/bsp_sky.hpp"
#include "brush/app/sky_moods.hpp"
#include "brush/sky_row.hpp"
#include "check.hpp"
#include "render/sky_lamp.hpp"

namespace {

namespace ba = ge::brush::app;

ba::SkyPick picked(double r, double g, double b, const char* map) {
  ba::SkyColours c;
  c.back[0] = c.cloud[0] = r;
  c.back[1] = c.cloud[1] = g;
  c.back[2] = c.cloud[2] = b;
  c.cover = 0.5;
  c.found = true;
  return ba::pick_sky(c, map);
}

// A fair day of the engine's own over dm3: heaps under streaks of ice, as a server's hour shows.
ba::SkyPick fair_day() {
  ba::SkyPick p = picked(0.3, 0.3, 0.5, "dm3");
  CHECK(ba::with_type(p, "earth"));
  p.sun_elevation = 38;
  p.layer_count = 0;
  ba::add_layer(p, "cumulus", 0.32, 0.4);
  ba::add_layer(p, "cirrus", 0.3, 0.4);
  return p;
}

}  // namespace

TEST(every_mood_is_its_picture_and_nothing_in_front_of_it) {
  std::set<std::string> names;
  for (const ba::SkyMood& m : ba::sky_moods()) {
    CHECK(names.insert(std::string(m.name)).second);
    CHECK(ba::mood_named(m.name) == &m);
    CHECK(!m.words.empty());
    const ba::SkyPick under = picked(0.1, 0.1, 0.22, "dm2");
    const ba::SkyPick p = ba::mood_over(under, m);
    CHECK(p.type == m.type);
    CHECK(p.mood == m.name);
    CHECK(p.seed == under.seed);
    CHECK(p.style.paint.on > 0);
    CHECK(m.sun >= 0 && p.sun_elevation == m.sun && !p.night);
    CHECK(p.layer_count == 0);
    // Seen through the map's sky faces as bright and as coloured as it was painted.
    CHECK(p.sky_light == 1 && p.sky_seen == 1);
    CHECK(p.tint[0] == 1 && p.tint[1] == 1 && p.tint[2] == 1);
    ge::render::FrameView v;
    ba::dress_sky(v, p, 20, 5);
    CHECK(v.clouds.count == 0);
    CHECK(v.traffic.flights == 0);  // no classic world has airliners of itself
    CHECK(v.ridges == 0);
    // The map's own glows are set against the white measured for it, never below the rooms'.
    CHECK(m.white >= 5);
    CHECK(ba::own_light_gain(p, v) == m.white / 5);
    ba::SkyPick turned = p;
    ba::night_over(turned, "dm2");
    CHECK(turned.white_cd == 0 && ba::own_light_gain(turned, v) == ba::own_light_gain(v));
  }
  CHECK(names.size() >= 20);
  CHECK(ba::mood_named("no-such-sky") == nullptr);
}

TEST(a_map_with_no_row_is_dealt_a_mood_of_its_own_colours) {
  std::set<std::string> violet, red;
  for (int i = 0; i < 40; ++i) {
    const std::string map = "map" + std::to_string(i);
    const ba::SkyPick v = picked(0.1, 0.1, 0.22, map.c_str());
    const ba::SkyPick r = picked(0.36, 0.035, 0.005, map.c_str());
    violet.insert(std::string(ba::mood_for(v, map)));
    red.insert(std::string(ba::mood_for(r, map)));
    CHECK(ba::mood_for(v, map) == ba::mood_for(v, map));
    CHECK(ba::mood_named(ba::mood_for(v, map)) != nullptr);
  }
  CHECK(violet == std::set<std::string>({"maroon", "violet-storm"}));
  CHECK(red == std::set<std::string>({"blaze", "blood", "maw"}));
  // A black sky is space.
  CHECK(ba::mood_for(picked(0.004, 0.004, 0.004, "void1"), "void1") == "starfield" ||
        ba::mood_for(picked(0.004, 0.004, 0.004, "void1"), "void1") == "asteroids");
}

TEST(the_moons_light_comes_from_the_moon) {
  // Its cloud is lit from behind the eye, 180 degrees from the moon in the picture.
  const ba::SkyPick moonlit =
      ba::mood_over(picked(0.1, 0.1, 0.22, "dm2"), *ba::mood_named("moonlit-cloud"));
  CHECK(moonlit.sun_azimuth == 60);
  const ba::SkyPick summer =
      ba::mood_over(picked(0.1, 0.1, 0.22, "dm2"), *ba::mood_named("summer-day"));
  CHECK(std::abs(summer.sun_azimuth - 130) < 1e-6);
}

TEST(a_row_turns_a_paintings_lights_together) {
  const auto dusk = [] {
    return ba::mood_over(picked(0.1, 0.1, 0.22, "dm2"), *ba::mood_named("last-light"));
  };
  constexpr double kRad = 3.14159265358979323846 / 180;
  ba::SkyPick p = dusk();
  ba::turn_mood(p, -1);
  CHECK(p.sun_azimuth == dusk().sun_azimuth);  // as painted
  ba::turn_mood(p, 278);                       // a map's yaw 278 looks along the heading 172
  CHECK(std::abs(p.sun_azimuth - 172) < 1e-6);
  CHECK(std::abs(std::cos(p.style.paint.light_heading - 172 * kRad) - 1) < 1e-9);
  for (int i = 0; i < 2; ++i)
    CHECK(std::abs(std::cos(p.style.paint.lobes[i].heading - 172 * kRad) - 1) < 1e-9);
  // A moon before a cloud lit from behind keeps its place against that cloud's light.
  ba::SkyPick moon = ba::mood_over(picked(0.1, 0.1, 0.22, "dm2"), *ba::mood_named("moonlit-cloud"));
  const double apart = moon.sun_azimuth * kRad - moon.style.paint.light_heading;
  ba::turn_mood(moon, 10);
  CHECK(std::abs(std::cos(moon.sun_azimuth * kRad - moon.style.paint.light_heading - apart) - 1) <
        1e-9);
}

TEST(the_maps_own_sun_turns_a_moods_and_leaves_its_height) {
  ba::SkyPick p = ba::mood_over(picked(0.1, 0.1, 0.22, "dm2"), *ba::mood_named("blood"));
  const double height = p.sun_elevation;
  CHECK(ba::sun_at_maps(p, 0, 60));
  CHECK(p.sun_elevation == height);
  CHECK(std::abs(p.sun_azimuth - 90) < 1e-9);
}

TEST(a_cloud_before_the_sun_dims_the_skys_light_and_it_comes_back) {
  // Twenty minutes under each sky, a look every 5 s.
  const auto spread = [](const ba::SkyPick& p) {
    double least = 1, most = 0;
    int turns = 0;
    bool dim = false;
    ge::render::SkyLamp lamp;
    std::vector<double> level;
    for (int t = 0; t < 1200; t += 5) {
      ge::render::FrameView v;
      ba::dress_sky(v, p, 0, t);
      level.push_back(ge::render::update_sky_lamp(lamp, v).level);
    }
    const double whole = *std::max_element(level.begin(), level.end());
    for (const double l : level) {
      const double open = l / whole;
      least = std::min(least, open), most = std::max(most, open);
      if (dim ? open > 0.9 : open < 0.7) dim = !dim, ++turns;
    }
    return std::array<double, 3>{least, most, double(turns)};
  };
  const auto fair = spread(fair_day());
  CHECK(fair[0] < 0.7 && fair[0] >= 0.5 && fair[1] > 0.95);
  CHECK(fair[2] >= 2);
  // A painted sky has no cloud of its own that drifts: its light holds still.
  const ba::SkyPick lavender =
      ba::mood_over(picked(0.3, 0.3, 0.5, "dm3"), *ba::mood_named("lavender"));
  const auto painted = spread(lavender);
  CHECK(painted[0] > 0.97);
}

TEST(a_nights_sky_is_as_dim_beside_the_lamps_as_it_looks) {
  const auto on_map = [](const ba::SkyPick& p) {
    ge::render::FrameView v;
    ba::dress_sky(v, p, 0, 0);
    v.sky_lift = p.sky_light * p.sky_seen;
    const ge::render::SkyLight light = ge::render::sky_light(v, {.strength = 10});
    const ge::bake::SkyDome dome = ba::sky_on_map(light, v, p.tint);
    double level = 0;
    for (int i = 0; i < ge::bake::kDomePieces; ++i)
      level += ge::bake::dome_level_share(i) * double{dome.light[size_t(i)][1]};
    return level;
  };
  ba::SkyPick night = fair_day();
  ba::night_over(night, "dm3");
  const ba::SkyPick lavender =
      ba::mood_over(picked(0.3, 0.3, 0.5, "dm3"), *ba::mood_named("lavender"));
  const double noon = on_map(fair_day()), moon = on_map(night), lid = on_map(lavender);
  CHECK(noon > 1 && noon < 5);
  CHECK(lid > 0.5 && lid < 5);
  CHECK(moon > 0.05 && moon < noon);
}

// A red sky lights stone warm, not red all through, and no brighter than it looks.
TEST(a_sky_of_one_strong_colour_lights_a_map_partly_white) {
  const ba::SkyPick p = ba::mood_over(picked(0.5, 0.1, 0.1, "q3dm1"), *ba::mood_named("blood"));
  ge::render::FrameView v;
  ba::dress_sky(v, p, 0, 0);
  v.sky_lift = p.sky_light * p.sky_seen;
  const ge::render::SkyLight light = ge::render::sky_light(v, {.strength = 10});
  const ge::bake::SkyDome dome = ba::sky_on_map(light, v, p.tint);
  std::array<double, 3> sky{}, given{};
  for (size_t i = 0; i < size_t(ge::bake::kDomePieces); ++i)
    for (size_t k = 0; k < 3; ++k) {
      sky[k] += double{light.dome.light[i][k]} * p.tint[k];
      given[k] += double{dome.light[i][k]};
    }
  CHECK(sky[0] > 4 * sky[2]);
  CHECK(given[0] > given[2]);
  CHECK(given[0] / given[2] < 0.7 * sky[0] / sky[2]);
  const double luminance = 0.2126 * sky[0] + 0.7152 * sky[1] + 0.0722 * sky[2];
  CHECK(std::abs(given[0] / luminance - 1) < 0.01);
}

TEST(a_row_is_found_by_the_maps_name) {
  static constexpr ge::brush::SkyRow kRows[] = {{"one", "maroon"}, {"two", "murk"}};
  CHECK(ge::brush::row_for(kRows, "one").mood == "maroon");
  CHECK(ge::brush::row_for(kRows, "two").mood == "murk");
  CHECK(ge::brush::row_for(kRows, "three").mood.empty());
  // A map in no row stands under the row of the sky it asks for; its own row goes before that.
  static constexpr ge::brush::SkyRow kSkies[] = {{.map = {}, .mood = "maroon", .sky = "sky4"},
                                                 {.map = "one", .mood = "lavender"}};
  CHECK(ge::brush::row_for(kSkies, "one", "sky4").mood == "lavender");
  CHECK(ge::brush::row_for(kSkies, "two", "sky4").mood == "maroon");
  CHECK(ge::brush::row_for(kSkies, "two", "sky5").mood.empty());
  CHECK(ge::brush::row_for(kSkies, "two").mood.empty());
}
