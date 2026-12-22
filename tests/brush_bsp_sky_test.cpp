// kits/brush/app/bsp_sky.hpp: a classic map's sky texture picks our sky by its colours. A dark
// red-brown smoke is an ash sky dimmed against the rooms, a lavender dusk a nebula's, a green haze
// a toxic one, a map with no sky texture the Earth's fair day; the dimmer the texture, the dimmer
// the sky; the tint leans toward the texture's hue; a type named over the pick keeps its hour. The
// classic night: every map an evening or a night of its own with a moon up, windy, scud racing
// low under a broken deck, the eye adapted to the rooms.
//
// ge:summary Tests for the sky picked by a classic map's sky texture
// ge:keywords test brush bsp sky pick_sky sky-texture hue tint sky-light with_type night_over
// ge:keywords classic-night scud clouds_of dress_sky nebula-glow
// ge:skill brush testing
#include <cmath>
#include <string>

#include "brush/app/bsp_sky.hpp"
#include "check.hpp"

namespace {

namespace ba = ge::brush::app;

ba::SkyColours colours(double r, double g, double b, double cover) {
  ba::SkyColours c;
  c.back[0] = c.cloud[0] = r;
  c.back[1] = c.cloud[1] = g;
  c.back[2] = c.cloud[2] = b;
  c.cover = cover;
  c.found = true;
  return c;
}

}  // namespace

TEST(no_sky_texture_is_the_earths_fair_day) {
  const ba::SkyPick p = ba::pick_sky(ba::SkyColours{});
  CHECK(p.type == "earth");
  CHECK(p.sky_light == 1.0);
}

TEST(a_dark_red_brown_smoke_is_an_ash_sky_dimmed) {
  const ba::SkyPick p = ba::pick_sky(colours(0.012, 0.006, 0.005, 0.6));
  CHECK(p.type == "ash");
  CHECK(p.sky_light < 0.4);
  CHECK(p.tint[0] == 1.0);
  CHECK(p.tint[2] < p.tint[0]);
  CHECK(p.cover > 0.5);
}

TEST(a_lavender_dusk_is_a_nebulas_sky) {
  const ba::SkyPick p = ba::pick_sky(colours(0.1, 0.1, 0.22, 0.25));
  CHECK(p.type == "nebula");
  CHECK(p.sky_light > ba::pick_sky(colours(0.012, 0.006, 0.005, 0.6)).sky_light);
}

TEST(a_green_haze_is_a_toxic_sky) {
  CHECK(ba::pick_sky(colours(0.1, 0.3, 0.05, 0.3)).type == "toxic");
}

TEST(a_type_named_over_the_pick_keeps_its_hour) {
  ba::SkyPick p = ba::pick_sky(colours(0.012, 0.006, 0.005, 0.6));
  const double hour = p.sun_elevation;
  CHECK(ba::with_type(p, "hell"));
  CHECK(p.type == "hell");
  CHECK(p.sun_elevation == hour);
  CHECK(!ba::with_type(p, "no-such-sky"));
  CHECK(p.type == "hell");
}

TEST(a_classic_map_is_never_seen_by_day) {
  for (const char* map :
       {"start", "e1m1", "e1m2", "e1m3", "e1m4", "e1m5", "e1m6", "e1m7", "e1m8"}) {
    ba::SkyPick p = ba::pick_sky(colours(0.1, 0.1, 0.22, 0.25));
    const std::string type = p.type;
    ba::night_over(p, map);
    CHECK(p.night);
    CHECK(p.type == type);
    CHECK(p.sun_elevation <= -3);  // an evening's or a night's, never a day's
    CHECK(p.moon_elevation >= 8);  // a moon up for the cloud to cross
    CHECK(p.wind >= 8);            // always windy
    // Partly cloudy: the scud and a layer over it, none covering half the sky.
    CHECK(p.layer_count >= 2 && std::string(p.layers[0].kind->name) == "fractus");
    for (int i = 0; i < p.layer_count; ++i)
      CHECK(p.layers[i].cover > 0.05 && p.layers[i].cover < 0.5);
    CHECK(p.adapt_cd > 0);
  }
}

TEST(a_maps_night_is_its_own_and_always_the_same) {
  ba::SkyPick a = ba::pick_sky(ba::SkyColours{}), b = a, c = a;
  ba::night_over(a, "e1m1");
  ba::night_over(b, "e1m1");
  ba::night_over(c, "e1m2");
  CHECK(a.sun_elevation == b.sun_elevation && a.wind == b.wind && a.seed == b.seed);
  CHECK(a.seed != c.seed);
}

TEST(the_night_scud_races_low_under_the_deck) {
  ba::SkyPick p = ba::pick_sky(ba::SkyColours{});
  ba::night_over(p, "e1m1");
  const double top = 50;
  const ge::render::Clouds c0 = ba::clouds_of(p, top, 0);
  const ge::render::Clouds c1 = ba::clouds_of(p, top, 60);
  CHECK(c0.count >= 2);
  const auto& scud = c0.layers[0];
  const auto& deck = c0.layers[1];
  CHECK(scud.base_m >= top + 200 && scud.top_m < deck.base_m);
  CHECK(deck.base_m >= top + 900);
  // Across the sky: the angle a minute's drift sweeps overhead, the scud's many times the deck's.
  const double scud_sweep = (c1.layers[0].drift_m - scud.drift_m) / (scud.base_m - top);
  const double deck_sweep = (c1.layers[1].drift_m - deck.drift_m) / (deck.base_m - top);
  CHECK(scud_sweep > 2 * deck_sweep);
  CHECK(c1.layers[0].drift_m - scud.drift_m > 60 * p.wind);
}

TEST(a_night_dressed_keys_the_moon_and_keeps_the_rooms_light) {
  ba::SkyPick p = ba::pick_sky(ba::SkyColours{});
  ba::night_over(p, "e1m3");
  ge::render::FrameView v;
  ba::dress_sky(v, p, 0, 10);
  CHECK(v.clouds.count == p.layer_count && v.clouds.count >= 2);
  CHECK(v.adapt_cd == p.adapt_cd);
  CHECK(v.time_s == 10);
  CHECK(v.night.moon_elevation > 0);
  // By day nothing of the night is set.
  ba::SkyPick day = ba::pick_sky(ba::SkyColours{});
  ge::render::FrameView dv;
  ba::dress_sky(dv, day, 0, 10);
  CHECK(dv.adapt_cd == 0 && dv.clouds.count == day.layer_count && !dv.night.moon_key);
}

TEST(a_nebulas_own_glow_is_not_lifted_with_the_night_sky) {
  ba::SkyPick p = ba::pick_sky(ba::SkyColours{});
  CHECK(ba::with_type(p, "nebula"));
  ba::night_over(p, "e1m1");
  CHECK(p.sky_seen > 1);
  ge::render::FrameView v;
  ba::dress_sky(v, p, 0, 10);
  // The sky through the sky faces is lifted sky_seen times for the moonlit cloud; the nebula's
  // glow is held back by as much, so the moon leads it.
  CHECK(std::abs(v.style.nebula * p.sky_seen - p.style.nebula) < 1e-12);
  CHECK(v.style.nebula < p.style.nebula);
}

TEST(an_evenings_twilight_is_held_down_and_a_night_lifted) {
  // An evening's twilight alone passes the light a night's window should show (dm6's sky glared
  // pink over its rooms); a night, dark without help, is lifted.
  int evenings = 0, nights = 0;
  for (int i = 0; i < 40; ++i) {
    ba::SkyPick p = ba::pick_sky(ba::SkyColours{});
    ba::night_over(p, "map" + std::to_string(i));
    if (p.sun_elevation > -10) {
      ++evenings;
      CHECK(p.sky_seen < 0.5 && p.sky_seen > 0.2);
    } else {
      ++nights;
      CHECK(p.sky_seen > 1);
    }
  }
  CHECK(evenings > 5 && nights > 5);
}

TEST(each_maps_day_has_its_own_open_sky) {
  // The day's stack is dealt off the map's name: a low layer under two fifths of the sky at the
  // most whatever the texture's own cloud, every layer in islands with its outlines twisted,
  // carried on a wind, and the maps' stacks unlike one another.
  std::string seen;
  int kinds = 0;
  for (const char* map : {"start", "e1m1", "e1m2", "e1m3", "e1m4", "e1m5", "e1m6", "e1m7"}) {
    const ba::SkyPick p = ba::pick_sky(colours(0.012, 0.006, 0.005, 0.9), map);
    CHECK(p.layer_count >= 1 && p.wind >= 8);
    CHECK(p.layers[0].cover <= 0.42);
    for (int i = 0; i < p.layer_count; ++i)
      CHECK(p.layers[i].patch > 0.3 && p.layers[i].warp > 0.5);
    const ge::render::Clouds a = ba::clouds_of(p, 20, 0), b = ba::clouds_of(p, 20, 60);
    CHECK(b.layers[0].drift_m > a.layers[0].drift_m);
    const std::string stack = std::string(p.layers[0].kind->name) + std::to_string(p.layer_count);
    if (seen.find(stack) == std::string::npos) ++kinds;
    seen += stack + " ";
  }
  CHECK(kinds >= 3);
  // set_cover scales the stack by its lowest layer.
  ba::SkyPick p = ba::pick_sky(colours(0.012, 0.006, 0.005, 0.6), "e1m1");
  ba::set_cover(p, 0);
  CHECK(ba::clouds_of(p, 0, 0).count == 0);
}

TEST(an_hour_set_puts_the_sun_where_the_hour_has_it) {
  const ba::SkyPick day = ba::pick_sky(ba::SkyColours{});
  ba::SkyPick night = day;
  ba::night_over(night, "e1m3");
  // Noon: high in the south (heading pi, 180 degrees), the pick's own type and cover kept.
  ba::SkyPick noon = day;
  ba::at_hour(noon, night, 12);
  CHECK(!noon.night && noon.sun_elevation > 55 && noon.sun_elevation < 62);
  CHECK(std::fabs(noon.sun_azimuth - 180) < 1);
  CHECK(noon.type == day.type && noon.cover == day.cover);
  // Morning in the east, low; evening in the west.
  ba::SkyPick morning = day, evening = day;
  ba::at_hour(morning, night, 7);
  ba::at_hour(evening, night, 17);
  CHECK(!morning.night && morning.sun_elevation > 5 && morning.sun_elevation < 30);
  CHECK(morning.sun_azimuth < 180 && evening.sun_azimuth > 180);
  // Midnight: the map's own night, the sun far down.
  ba::SkyPick midnight = day;
  ba::at_hour(midnight, night, 0);
  CHECK(midnight.night && midnight.sun_elevation < -20);
  CHECK(midnight.adapt_cd == night.adapt_cd && midnight.layer_count == night.layer_count &&
        midnight.layers[0].cover == night.layers[0].cover);
}

TEST(a_dark_sky_texture_is_the_maps_night_and_a_bright_one_its_day) {
  // The red-brown smoke (1% bright) is a night; the violet-blue sky (13%) and the Earth's fair
  // day are days.
  CHECK(ba::dark_sky(ba::pick_sky(colours(0.012, 0.006, 0.005, 0.6), "e1m5")));
  CHECK(!ba::dark_sky(ba::pick_sky(colours(0.1, 0.1, 0.22, 0.25), "e1m1")));
  CHECK(!ba::dark_sky(ba::pick_sky(ba::SkyColours{})));
}

TEST(an_airless_sky_keeps_its_day_and_every_other_dark_sky_its_night) {
  // A black sky is the void, which stays at the void's day; a dark smoke is a night.
  const ba::SkyPick space = ba::pick_sky(colours(0.004, 0.004, 0.004, 0.2), "q3dm17");
  CHECK(space.type == "void" && ba::no_air(space) && !ba::dark_sky(space));
  // No air, no cloud: the stack is empty and the frame's cloud with it.
  CHECK(space.layer_count == 0 && ba::clouds_of(space, 100, 0).count == 0);
  const ba::SkyPick smoke = ba::pick_sky(colours(0.012, 0.006, 0.005, 0.6), "q3dm1");
  CHECK(!ba::no_air(smoke) && ba::dark_sky(smoke) && smoke.layer_count > 0);
}

TEST(a_sky_that_is_mostly_black_is_space_whatever_its_planets_colour_its_mean) {
  // A space box: a red nebula and a brown planet in a field of black, its mean a dark red that
  // would read as smoke. Two parts in three of it are black: there is no air.
  ba::SkyColours stars = colours(0.007, 0.003, 0.005, 0.5);
  CHECK(ba::pick_sky(stars, "space").type == "ash");
  stars.black = 0.69;
  const ba::SkyPick space = ba::pick_sky(stars, "space");
  CHECK(space.type == "void" && ba::no_air(space) && !ba::dark_sky(space));
  // A dusk with dark hills under it is a fifth black and keeps its air; so does a night's dark
  // smoke, one texel in twenty of it black, and its night with it.
  ba::SkyColours dusk = colours(0.36, 0.035, 0.005, 0.5);
  dusk.black = 0.2;
  CHECK(ba::pick_sky(dusk, "boss1").type == "hell");
  ba::SkyColours smoke = colours(0.012, 0.006, 0.005, 0.6);
  smoke.black = 0.054;
  CHECK(ba::dark_sky(ba::pick_sky(smoke, "e1m5")));
}

TEST(a_sky_boxs_dusk_is_seen_as_deep_as_its_pictures) {
  // A deep red box: seen a quarter as bright as a day's sky, its red kept whole, the light it
  // gives the rooms and the night drawn over it as any other sky's.
  ba::SkyColours dusk = colours(0.2, 0.012, 0.003, 0.5);
  const ba::SkyPick wall = ba::pick_sky(dusk, "base1");
  dusk.box = true;
  const ba::SkyPick box = ba::pick_sky(dusk, "base1");
  CHECK(wall.sky_seen == 1 && box.sky_seen == ba::kBoxSkySeen);
  CHECK(box.sky_light == wall.sky_light);
  CHECK(box.tint[0] == 1 && box.tint[1] < 0.07 && box.tint[1] < wall.tint[1]);
  ba::SkyPick night = box;
  ba::night_over(night, "base1");
  ba::SkyPick bare = ba::pick_sky(ba::SkyColours{});
  ba::night_over(bare, "base1");
  CHECK(night.sky_seen == bare.sky_seen);
}

TEST(the_maps_own_sun_stands_where_its_sky_names_it_by_day) {
  // The map's bearing runs from its +x toward its +y; the world's heading from +z (the map's
  // +y) toward +x: a sun toward the map's +x is in the east, one toward its +y in the north.
  ba::SkyPick p = ba::pick_sky(ba::SkyColours{});
  CHECK(!p.night && ba::sun_at_maps(p, 0, 60));
  CHECK(std::fabs(p.sun_azimuth - 90) < 1e-9 && std::fabs(p.sun_elevation - 60) < 1e-9);
  CHECK(ba::sun_at_maps(p, 90, 35) && std::fabs(p.sun_azimuth) < 1e-9);
  CHECK(ba::sun_at_maps(p, 225, 35) && std::fabs(p.sun_azimuth - 225) < 1e-9);
  CHECK(ba::sun_at_maps(p, -45, 100) && std::fabs(p.sun_azimuth - 135) < 1e-9);
  CHECK(p.sun_elevation == 90);
  // A sun under the horizon and a night keep the pick's own.
  const ba::SkyPick before = p;
  CHECK(!ba::sun_at_maps(p, 10, 0) && p.sun_azimuth == before.sun_azimuth);
  ba::SkyPick night = ba::pick_sky(ba::SkyColours{});
  ba::night_over(night, "q3dm1");
  const double was = night.sun_elevation;
  CHECK(night.night && !ba::sun_at_maps(night, 0, 60) && night.sun_elevation == was);
}

TEST(the_liquids_own_light_keeps_up_with_the_day) {
  // At night the glows stand as set; by day they rise with the sun's light on a white face, or the
  // lava goes grey against it (a map with no sky or a bright one, and the hour set to noon).
  const auto gain = [](const ba::SkyPick& p) {
    ge::render::FrameView v;
    ba::dress_sky(v, p, 100, 0);
    return ba::own_light_gain(v);
  };
  ba::SkyPick night = ba::pick_sky(ba::SkyColours{}, "end");
  const ba::SkyPick day = night;
  ba::night_over(night, "end");
  CHECK(gain(night) == 1);
  CHECK(gain(day) > 1500 && gain(day) < 6000);
  ba::SkyPick noon = night, dusk = night;
  ba::at_hour(noon, night, 12);
  CHECK(gain(noon) > gain(day));
  dusk.night = false;
  dusk.sun_elevation = -5;
  CHECK(gain(dusk) >= 1 && gain(dusk) < 0.05 * gain(day));
}
