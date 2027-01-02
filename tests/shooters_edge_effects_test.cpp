// Shooter's Edge's effects and looks (games/shooters_edge/app): each burst is the same particles
// for the same seed, glows where it should and fades as it should; the screen's blend is nothing
// in clear air and stacks the liquid, the powers and a hurt; the classic grade keeps the palette's
// own colours.
//
// ge:summary Tests Shooter's Edge's effects (trails, bursts, lights, the blend) and its looks
// ge:keywords test effects particles explosion trail blend palette grade look shooter dust ash
// ge:skill shooter
#include <cmath>
#include <cstring>
#include <span>
#include <vector>

#include "check.hpp"
#include "core/prng.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/app/look.hpp"

namespace {

namespace fx = shooters_edge::effects;
namespace lk = shooters_edge::look;

bool same(const fx::Particles& a, const fx::Particles& b) {
  return a.size() == b.size() &&
         (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof a[0]) == 0);
}

}  // namespace

// A palette whose entry i is (i, 255 - i, i / 2): every index's colour tells it apart.
std::vector<uint8_t> test_palette() {
  std::vector<uint8_t> p(768);
  for (size_t i = 0; i < 256; ++i) {
    p[i * 3] = uint8_t(i);
    p[i * 3 + 1] = uint8_t(255 - i);
    p[i * 3 + 2] = uint8_t(i / 2);
  }
  return p;
}

TEST(a_burst_is_the_same_specks_for_the_same_seed) {
  const std::vector<uint8_t> pal = test_palette();
  const double at[3] = {1, 2, 3};
  using Burst = void (*)(const double*, uint32_t, fx::Palette, fx::Particles*);
  const Burst bursts[] = {fx::explosion, fx::teleport_splash, fx::lava_splash};
  for (Burst b : bursts) {
    fx::Particles x, y, z;
    b(at, 7, pal, &x);
    b(at, 7, pal, &y);
    b(at, 8, pal, &z);
    CHECK(!x.empty());
    CHECK(same(x, y));
    CHECK(!same(x, z));
    for (const auto& p : x) CHECK(p.kelvin < 0);  // unlit specks of the palette's colours
  }
  fx::Particles a, b;
  fx::impact(at, 20, 3, pal, &a);
  fx::impact(at, 20, 3, pal, &b);
  CHECK(a.size() == 20 && same(a, b));
}

TEST(the_classic_explosion_is_1024_specks_on_its_two_ramps) {
  const std::vector<uint8_t> pal = test_palette();
  const double at[3] = {0, 0, 0};
  fx::Particles burst;
  fx::explosion(at, 1, pal, &burst);
  CHECK(burst.size() == 1024);
  int speeding = 0, slowing = 0;
  for (const auto& p : burst) {
    if (p.drag < 0) ++speeding;  // the bright ramp's, flung out faster and faster
    if (p.drag > 0) ++slowing;
    CHECK(p.life > 0.3f && p.life <= 0.8f);
    CHECK(p.fall > 0 && p.fall < 0.2f);  // the classic's 40 units a second squared
    for (int k = 0; k < 3; ++k) CHECK(p.v[k] >= -6.41f && p.v[k] <= 6.41f);  // 256 units a second
  }
  CHECK(speeding == 512 && slowing == 512);
  // Both ramps start at the palette's entry 111 at their brightest, its colour the pack's.
  float c[3];
  fx::palette_rgb(pal, 111, c);
  bool first = false;
  for (const auto& p : burst) first = first || (p.tint[0] == c[0] && p.tint[1] == c[1]);
  CHECK(first);
}

TEST(a_trail_lays_a_speck_every_three_units_rising) {
  const std::vector<uint8_t> pal = test_palette();
  const double from[3] = {0, 1, 0}, to[3] = {3, 1, 0};
  fx::Particles rocket, grenade;
  fx::rocket_trail(from, to, 1, pal, &rocket);
  fx::grenade_trail(from, to, 1, pal, &grenade);
  const size_t steps = size_t(3 / fx::kTrailStep);
  CHECK(rocket.size() == steps && grenade.size() == steps);
  for (const auto& p : rocket) {
    CHECK(p.p[0] >= -0.1 && p.p[0] <= 3.1);
    CHECK(p.fall < 0);  // warm: it rises
  }
  // The grenade's are the ramp's greys alone: the test palette's low entries, mostly green.
  for (const auto& p : grenade) CHECK(p.tint[1] > p.tint[0]);
}

TEST(an_explosions_light_is_the_classics_and_shrinks_to_nothing) {
  const double at[3] = {0, 0, 0};
  fx::Light a, b, c;
  CHECK(fx::explosion_light(at, 0, &a));
  CHECK(fx::explosion_light(at, 0.4, &b));
  CHECK(a.radius > 8.7 && a.radius < 8.8);  // 350 units
  CHECK(b.colour[0] < a.colour[0] && b.radius < a.radius);
  CHECK(!fx::explosion_light(at, fx::kExplosionLight, &c));
}

TEST(the_screen_blend_is_nothing_in_clear_air_and_stacks_what_is_held) {
  double rgba[4];
  fx::screen_blend({}, rgba);
  CHECK(rgba[3] == 0);
  fx::Screen water;
  water.medium = fx::Medium::water;
  fx::screen_blend(water, rgba);
  const double water_share = rgba[3];
  CHECK(water_share > 0 && rgba[2] > rgba[0]);  // blue-green
  fx::Screen lava;
  lava.medium = fx::Medium::lava;
  fx::screen_blend(lava, rgba);
  CHECK(rgba[3] > water_share && rgba[0] > rgba[2]);
  // A hit reddens it, and the flash fades to nothing.
  fx::Screen hurt;
  hurt.hurt = fx::take_hurt(0, 20);
  fx::screen_blend(hurt, rgba);
  CHECK(rgba[3] > 0 && rgba[0] > rgba[1] && rgba[0] > rgba[2]);
  CHECK(fx::fade_hurt(hurt.hurt, 10) == 0);
  // What the armour took of a blow flashes a duller amber under the red: more green in it.
  const double red_green = rgba[1];
  hurt.armour = fx::take_hurt(0, 20);
  fx::screen_blend(hurt, rgba);
  CHECK(rgba[0] > rgba[1] && rgba[1] > red_green);
  fx::Screen armour_only;
  armour_only.armour = fx::take_hurt(0, 20);
  fx::screen_blend(armour_only, rgba);
  CHECK(rgba[3] > 0 && rgba[1] > 0.3 && rgba[2] < rgba[1]);
  // The powers over the water: more of the picture blended than the water alone.
  water.power = true;
  water.shield = true;
  fx::screen_blend(water, rgba);
  CHECK(rgba[3] > water_share && rgba[3] <= 1);
}

TEST(the_classic_tints_are_the_originals_one_power_at_a_time) {
  double rgba[4];
  fx::Screen s;
  s.classic = true;
  fx::screen_blend(s, rgba);
  CHECK(rgba[3] == 0);
  // The quad's pure blue at 30 of 255; held with the pentagram, the quad's alone shows.
  s.powerup = fx::Powerup::quad;
  fx::screen_blend(s, rgba);
  CHECK(std::abs(rgba[3] - 30.0 / 255) < 1e-12 && rgba[2] == 1 && rgba[0] == 0);
  // Under water the brown (130, 80, 50) at 128 of 255 first, the quad's blue over it.
  s.powerup = fx::Powerup::none;
  s.medium = fx::Medium::water;
  fx::screen_blend(s, rgba);
  CHECK(std::abs(rgba[3] - 128.0 / 255) < 1e-12 && std::abs(rgba[0] - 130.0 / 255) < 1e-12);
  // A blow's tint: 3 x its count (at least 10) added, kept at 150; its colour by the armour.
  double strength = 0, rgb[3];
  fx::take_classic_hurt(strength, rgb, 0, 4);
  CHECK(strength == 30 && rgb[0] == 255 && rgb[1] == 0);
  fx::take_classic_hurt(strength, rgb, 2, 20);
  CHECK(strength == 63 && rgb[0] == 220 && rgb[1] == 50);
  fx::take_classic_hurt(strength, rgb, 60, 20);
  CHECK(strength == 150 && rgb[0] == 200 && rgb[1] == 100);
  // The pickup flash: gold (215, 186, 69) at 50 of 255.
  fx::Screen bonus;
  bonus.classic = true;
  bonus.bonus = fx::kBonusFlash;
  fx::screen_blend(bonus, rgba);
  CHECK(std::abs(rgba[3] - 50.0 / 255) < 1e-12 && std::abs(rgba[1] - 186.0 / 255) < 1e-12);
}

TEST(the_classic_grade_keeps_the_palettes_colours) {
  std::vector<uint8_t> palette(768);
  for (size_t i = 0; i < 256; ++i) {
    palette[i * 3] = uint8_t(i);
    palette[i * 3 + 1] = uint8_t(255 - i);
    palette[i * 3 + 2] = uint8_t((i * 7) & 255);
  }
  const std::vector<float> table = lk::palette_grade(palette);
  CHECK(table.size() == ge::render::identity_grade().size());
  // Every entry is one of the palette's colours.
  for (size_t e = 0; e < table.size(); e += 3) {
    bool found = false;
    for (size_t c = 0; c < 256 && !found; ++c) {
      found = table[e] == float(palette[c * 3]) / 255.0f &&
              table[e + 1] == float(palette[c * 3 + 1]) / 255.0f &&
              table[e + 2] == float(palette[c * 3 + 2]) / 255.0f;
    }
    CHECK(found);
  }
  CHECK(lk::palette_grade({}) == ge::render::identity_grade());
}

// The grade's search walks the colours by red and stops early: it picks what a search of every
// colour picks, the first of equally near ones, on a palette of dark clusters and repeats too.
TEST(the_classic_grade_picks_the_nearest_colour_and_the_first_of_equals) {
  std::vector<uint8_t> palette(768);
  for (size_t i = 0; i < 256; ++i) {
    palette[i * 3] = uint8_t((i * 37) % 64);
    palette[i * 3 + 1] = uint8_t((i * 11) % 256);
    palette[i * 3 + 2] = uint8_t(i % 4 == 0 ? 128 : (i * 5) % 200);
  }
  for (size_t i = 200; i < 256; ++i)  // repeats of earlier colours
    for (size_t k = 0; k < 3; ++k) palette[i * 3 + k] = palette[(i - 150) * 3 + k];
  const std::vector<float> table = lk::palette_grade(palette);
  const std::vector<float> at = ge::render::identity_grade();
  size_t wrong = 0;
  for (size_t e = 0; e < at.size(); e += 3) {
    double best = 1e30;
    size_t pick = 0;
    for (size_t c = 0; c < 256; ++c) {
      double d = 0;
      for (size_t k = 0; k < 3; ++k) {
        const double x = double(at[e + k]) - double(palette[c * 3 + k]) / 255.0;
        d += x * x;
      }
      if (d < best) best = d, pick = c;
    }
    for (size_t k = 0; k < 3; ++k)
      if (table[e + k] != float(palette[pick * 3 + k]) / 255.0f) ++wrong;
  }
  CHECK(wrong == 0);
  CHECK(lk::palette_grade(palette) == table);  // the kept table, the same
}

TEST(the_looks_switch_the_world_renderer_and_the_post) {
  lk::Look l{};
  CHECK(lk::parse_look("classic", &l) && l == lk::Look::classic);
  CHECK(lk::parse_look("modern", &l) && l == lk::Look::modern);
  CHECK(!lk::parse_look("retro", &l));
  const auto c = lk::world_options(lk::Look::classic);
  CHECK(c.mode == ge::bsp::app::Mode::classic && c.crisp);
  CHECK(lk::post_settings(lk::Look::classic).bloom == 0);
  const auto m = lk::world_options(lk::Look::modern);
  CHECK(m.mode == ge::bsp::app::Mode::v2 && !m.crisp &&
        m.lighting == ge::bsp::app::Lighting::lightmaps && m.painted_light);
  CHECK(lk::post_settings(lk::Look::modern).bloom > 0);
  CHECK(c.dynamic_strength == 1 && m.dynamic_strength < 1);
  CHECK(lk::effects_glow(lk::Look::classic) == 1 && lk::effects_glow(lk::Look::modern) < 1);
}

#if SE_CLASSIC_ENHANCE  // classic enhance's settings and pages exist only when it is built in
TEST(the_picture_cvars_tune_the_modern_look_and_leave_the_classic) {
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  CHECK(lk::look_of(pic) == lk::Look::modern);  // the window opens on the modern look
  CHECK(pic.ce.water && pic.ce.flames);         // and every enhancement on
  con.execute("r_water 0; vid_classic 1");
  CHECK(!pic.ce.water && pic.ce.flames && lk::look_of(pic) == lk::Look::classic);
  con.execute(
      "vid_classic 0; r_fx_lights 0.8; r_fx_glow 9; r_bloom_strength 0.1; r_lava_glow 0; "
      "r_slime_glow 2");
  CHECK(lk::look_of(pic) == lk::Look::modern);
  const auto o = lk::world_options(lk::look_of(pic), {}, pic);
  CHECK(o.dynamic_strength == 0.8 && o.lava_glow == 0 && o.slime_glow == 2);
  CHECK(lk::effects_glow(lk::Look::modern, pic) == 4);  // clamped to the cvar's range
  CHECK(lk::post_settings(lk::Look::modern, pic).bloom == 0.1);
  CHECK(lk::world_options(lk::Look::classic, {}, pic).dynamic_strength == 1);
  CHECK(lk::post_settings(lk::Look::classic, pic).bloom == 0);
  con.execute("r_bloom 0");  // the switch takes the post's share away, whatever the strength
  CHECK(lk::post_settings(lk::Look::modern, pic).bloom == 0);
  CHECK(con.cvars().find("r_look") == nullptr);  // vid_classic is the one switch
}
#endif

TEST(r_bubbles_share_draws_a_third_of_the_bubbles_by_default_and_none_at_0) {
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  CHECK(pic.bubbles_share == 0.3);
  con.execute("r_bubbles_share 0");
  CHECK(pic.bubbles_share == 0);
  con.execute("r_bubbles_share 5");
  CHECK(pic.bubbles_share == 1);  // clamped to the cvar's range
}

TEST(r_water_specks_is_off_by_default_and_reaches_the_modern_worlds_options) {
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  CHECK(lk::world_options(lk::Look::modern, {}, pic).water_specks == 0);
  con.execute("r_water_specks 0.5");
  CHECK(lk::world_options(lk::Look::modern, {}, pic).water_specks == 0.5);
}

#if SE_CLASSIC_ENHANCE  // classic enhance's settings and pages exist only when it is built in
TEST(r_skies_picks_our_sky_or_the_packs_in_the_modern_look) {
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  CHECK(!lk::world_options(lk::Look::modern, {}, pic).pack_sky);  // on: our sky
  con.execute("r_skies 0");
  CHECK(lk::world_options(lk::Look::modern, {}, pic).pack_sky);
  CHECK(!lk::world_options(lk::Look::classic, {}, pic).pack_sky);  // the classic's own already
}
#endif

#if SE_CLASSIC_ENHANCE  // classic enhance's settings and pages exist only when it is built in
TEST(r_enhance_0_turns_every_switch_off_and_1_gives_each_its_own_back) {
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  con.execute("r_decals 0");
  con.run();
  con.execute("r_enhance 0");
  con.run();
  lk::apply_enhance(pic, con.cvars());
  CHECK(!pic.ce.skies && !pic.ce.textures && !pic.ce.flames && !pic.ce.decals);
  CHECK(lk::world_options(lk::Look::modern, {}, pic).pack_sky);  // the pack's sky
  CHECK(con.cvars().find("r_skies")->on());                      // the player's switch kept as set
  con.execute("r_flames 0");  // set while it is off: kept for when it is on again
  con.run();
  lk::apply_enhance(pic, con.cvars());
  CHECK(!pic.ce.skies);
  con.execute("r_enhance 1");
  con.run();
  lk::apply_enhance(pic, con.cvars());
  CHECK(pic.ce.skies && pic.ce.textures && !pic.ce.decals && !pic.ce.flames);
}
#endif

#if SE_CLASSIC_ENHANCE  // classic enhance's settings and pages exist only when it is built in
TEST(r_relief_and_r_parallax_light_the_enhanced_textures_in_the_modern_look) {
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  const auto on = lk::world_options(lk::Look::modern, {}, pic);
  CHECK(on.relief && on.parallax > 0);
  con.execute("r_parallax 0");
  const auto flat = lk::world_options(lk::Look::modern, {}, pic);
  CHECK(flat.relief && flat.parallax == 0);
  con.execute("r_relief 0");
  CHECK(!lk::world_options(lk::Look::modern, {}, pic).relief);
}
#endif

#if SE_CLASSIC_ENHANCE  // classic enhance's settings and pages exist only when it is built in
TEST(r_rebake_adds_the_cached_bounce_in_the_modern_look_only) {
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  CHECK(lk::world_options(lk::Look::modern, {}, pic).rebake_bounce);
  CHECK(!lk::world_options(lk::Look::classic, {}, pic).rebake_bounce);
  con.execute("r_rebake 0");
  CHECK(!lk::world_options(lk::Look::modern, {}, pic).rebake_bounce);
}
#endif

const fx::Landing kLinearLanding([](double share) { return 0.7 * share; });

TEST(dust_blown_in_lands_on_the_body_as_it_appears_and_is_the_same_for_a_seed) {
  fx::Dust d;
  d.at[0] = 1, d.at[1] = 2, d.at[2] = 3;
  d.warp.low = float(d.low), d.warp.high = float(d.high);
  fx::Particles a, b;
  fx::dust_in(d, -1, 0.05, kLinearLanding, 5, &a);
  fx::dust_in(d, -1, 0.05, kLinearLanding, 5, &b);
  CHECK(!a.empty() && same(a, b));
  // A first frame that starts as the warp does throws the flakes that set off at once.
  fx::Particles from_start;
  fx::dust_in(d, 0, 0.05, kLinearLanding, 5, &from_start);
  CHECK(same(a, from_start));
  // An arrival a frame at a time: every flake born ends on the body, as its point appears.
  fx::Particles all;
  double was = -1;
  for (int f = 0; f <= 42; ++f) {
    const double age = f / 60.0;
    fx::Particles births;
    fx::dust_in(d, was, age, kLinearLanding, 100 + uint32_t(f), &births);
    for (const auto& p : births) {
      CHECK(p.drag == 0 && p.fall == 0);
      CHECK(p.life >= 0.02f && age + p.life <= 0.7 + 1e-6);
      const double x = p.p[0] + p.v[0] * p.life - d.at[0], y = p.p[1] + p.v[1] * p.life - d.at[1],
                   z = p.p[2] + p.v[2] * p.life - d.at[2];
      CHECK(std::sqrt(x * x + z * z) <= d.half_width + 1e-3);
      CHECK(y >= d.low - 1e-3 && y <= d.high + 1e-3);
    }
    all.insert(all.end(), births.begin(), births.end());
    was = age;
  }
  CHECK(all.size() > 300);
}

TEST(dust_blown_off_is_thrown_once_wherever_the_cut_passes) {
  fx::Dust d;
  d.warp.low = float(d.low), d.warp.high = float(d.high);
  fx::Particles whole, first, second, none;
  fx::dust_off(d, 1, 0, 9, &whole);
  fx::dust_off(d, 1, 0.5, 9, &first);
  fx::dust_off(d, 0.5, 0, 9, &second);
  fx::dust_off(d, 0.5, 0.5, 9, &none);
  CHECK(whole.size() > 600 && none.empty());
  CHECK(first.size() + second.size() == whole.size());
  for (const auto& p : whole) CHECK(p.v[2] < 0);  // downwind, -z here
}

TEST(a_dynamic_light_adds_to_a_model_in_a_straight_line_to_nothing_at_its_radius) {
  const double p[3] = {0, 0, 0};
  const fx::Light rocket = fx::rocket_light(p);  // 200 units, level 200/128
  const fx::Light lights[1] = {rocket};
  double rgb[3], toward[3];
  // At its middle: a luxel of 200 over 255 in the probe's units, whatever the strength's 1.
  const double at_mid[3] = {0, 0, 0};
  fx::dynamic_light_at(lights, at_mid, 1, rgb, toward);
  CHECK(std::fabs(rgb[0] - 200.0 / 255.0) < 1e-9);
  CHECK(rgb[1] < rgb[0] && rgb[2] < rgb[1]);  // a white a shade warm
  // Half its radius off along +x: half the light, coming from -x.
  const double half[3] = {rocket.radius / 2, 0, 0};
  fx::dynamic_light_at(lights, half, 1, rgb, toward);
  CHECK(std::fabs(rgb[0] - 100.0 / 255.0) < 1e-9);
  CHECK(std::fabs(toward[0] + 1) < 1e-9 && toward[1] == 0 && toward[2] == 0);
  // The strength scales it; at the radius and past it, nothing.
  fx::dynamic_light_at(lights, half, 0.5, rgb, toward);
  CHECK(std::fabs(rgb[0] - 50.0 / 255.0) < 1e-9);
  const double edge[3] = {0, rocket.radius, 0};
  fx::dynamic_light_at(lights, edge, 1, rgb, toward);
  CHECK(rgb[0] == 0 && rgb[1] == 0 && rgb[2] == 0 && toward[0] == 0 && toward[1] == 0);
  // Two lights either side add up, and the way leans to the nearer.
  const double q[3] = {rocket.radius / 2, 0, 0};
  const fx::Light two[2] = {rocket, fx::muzzle_light(q)};
  const double near_second[3] = {rocket.radius / 3, 0, 0};
  fx::dynamic_light_at(two, near_second, 1, rgb, toward);
  CHECK(rgb[0] > 200.0 / 255.0);
  CHECK(toward[0] > 0);
}

TEST(see_through_liquids_take_the_maps_alpha_else_the_players_water_alpha) {
  namespace lk = shooters_edge::look;
  lk::Picture p;
  const double none[4] = {-1, -1, -1, -1};
  double a[4];
  lk::liquid_alphas(p, none, true, a);
  CHECK(a[0] == 1 && a[1] == 1 && a[2] == 1 && a[3] == 1);  // solid by default
  p.water_alpha = 0.4;
  lk::liquid_alphas(p, none, true, a);
  CHECK(a[0] == 0.4 && a[1] == 0.4 && a[2] == 0.4 && a[3] == 0.4);
  const double map[4] = {0.6, -1, 2, -1};  // the map's own wins, clamped to 1
  lk::liquid_alphas(p, map, true, a);
  CHECK(a[0] == 0.6 && a[1] == 0.6 && a[2] == 1 && a[3] == 0.6);
  lk::liquid_alphas(p, map, false, a);  // the server keeps them solid
  CHECK(a[0] == 1 && a[1] == 1 && a[2] == 1 && a[3] == 1);
  p.water_clear = 0;  // r_water_clear 0: solid whatever the map asks, the clear ones not drawn
  lk::liquid_alphas(p, map, true, a);
  CHECK(a[0] == 1 && a[1] == 1 && a[2] == 1 && a[3] == 1);
  p.ce.water = p.ce.slime = p.ce.lava = p.ce.fumes = p.ce.heathaze = true;
  // Every liquid keeps the modern look, never the map's old texture; the air over them goes.
  CHECK(lk::liquids_drawn(p).water && lk::liquids_drawn(p).slime && lk::liquids_drawn(p).lava);
  CHECK(!lk::liquids_drawn(p).fumes && !lk::liquids_drawn(p).heathaze);
}

TEST(r_mirrors_0_leaves_nothing_that_mirrors) {
  namespace lk = shooters_edge::look;
  lk::Picture p;
  p.ce.reflections = p.ce.water = p.ce.lava = true;
  p.raytrace = 2;
  CHECK(lk::world_options(lk::Look::modern, {}, p).reflections > 0);
  CHECK(lk::liquids_drawn(p).water);
  p.mirrors = 0;
  CHECK(lk::world_options(lk::Look::modern, {}, p).reflections == 0);
  CHECK(!lk::liquids_drawn(p).water && lk::liquids_drawn(p).lava);
}

TEST(r_mirrors_2_mirrors_the_level_alone) {
  namespace lk = shooters_edge::look;
  lk::Picture p;
  p.ce.reflections = p.ce.water = true;
  CHECK(!lk::world_options(lk::Look::modern, {}, p).mirror_level);
  p.mirrors = 2;
  const auto o = lk::world_options(lk::Look::modern, {}, p);
  CHECK(o.reflections > 0 && o.mirror_level);
  CHECK(lk::liquids_drawn(p).water);
}

TEST(a_maps_liquid_keys_and_a_servers_watervis) {
  namespace lk = shooters_edge::look;
  ge::bsp::Map m;
  ge::bsp::Entity world;
  world.pairs = {{"wateralpha", "0.5"}, {"_lavaalpha", "0.8"}, {"telealpha", "x"}};
  m.entities.push_back(world);
  double a[4];
  lk::map_liquid_alphas(m, a);
  CHECK(a[0] == 0.5 && a[1] < 0 && a[2] == 0.8 && a[3] < 0);
  lk::map_liquid_alphas(ge::bsp::Map{}, a);
  CHECK(a[0] < 0 && a[3] < 0);
  CHECK(lk::watervis_allowed({}));  // absent: allowed
  CHECK(lk::watervis_allowed({{"hostname", "x"}, {"watervis", "1"}}));
  CHECK(!lk::watervis_allowed({{"watervis", "0"}}));  // the server keeps them solid
  // How bright the others may be lit: the server's word, else fully, but not in Team Fortress.
  CHECK(lk::fullbright_allowed({}) == 1);
  CHECK(lk::fullbright_allowed({{"fbskins", "0.5"}, {"*gamedir", "fortress"}}) == 0.5);
  CHECK(lk::fullbright_allowed({{"fbskins", "7"}}) == 1);
  CHECK(lk::fullbright_allowed({{"*gamedir", "fortress"}}) == 0);
}

TEST(r_fastsky_paints_the_sky_one_colour) {
  namespace lk = shooters_edge::look;
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  auto o = lk::world_options(lk::Look::classic, {}, pic);
  CHECK(!o.flat_walls && !o.flat_floors && !o.fast_sky);  // textured, the map's sky, by default
  con.execute("r_fastsky 1");
  for (const auto look : {lk::Look::classic, lk::Look::modern}) {
    o = lk::world_options(look, {}, pic);
    CHECK(!o.flat_walls && !o.flat_floors && o.fast_sky);
    CHECK(o.sky_colour[2] > o.sky_colour[0]);  // a plain blue-grey
  }
}

TEST(r_dynamic_0_puts_out_the_moments_lights_in_either_look) {
  namespace lk = shooters_edge::look;
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  CHECK(lk::world_options(lk::Look::classic, {}, pic).dynamic_strength == 1);
  CHECK(lk::world_options(lk::Look::modern, {}, pic).dynamic_strength == pic.fx_lights);
  con.execute("r_dynamic 0; r_fullbrightskins 0.5");
  CHECK(lk::world_options(lk::Look::classic, {}, pic).dynamic_strength == 0);
  CHECK(lk::world_options(lk::Look::modern, {}, pic).dynamic_strength == 0);
  CHECK(pic.fullbright_skins == 0.5);
  con.execute("r_fullbrightskins 3");
  CHECK(pic.fullbright_skins == 1);  // clamped to the cvar's range
}

TEST(the_v_cvars_tone_each_layer_of_the_screens_tint) {
  namespace lk = shooters_edge::look;
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  CHECK(pic.content_blend == 1 && pic.damage_blend == 1 && pic.cshift_percent == 100);
  CHECK(pic.poly_blend);
  con.execute("v_contentblend 0; v_damagecshift 0.5; v_quadcshift 2; v_cshiftpercent 40");
  con.execute("v_blend 0");
  CHECK(pic.content_blend == 0 && pic.damage_blend == 0.5 && pic.quad_blend == 1);  // clamped
  CHECK(pic.cshift_percent == 40 && !pic.poly_blend);
  fx::Screen under;
  under.medium = fx::Medium::water;
  double a[4], b[4];
  fx::screen_blend(under, a);
  CHECK(a[3] > 0.3);  // the water's tint, whole
  fx::screen_blend(under, b, {.content = 0});
  CHECK(b[3] == 0);  // none of it
  fx::Screen hit;
  hit.hurt = 300;
  fx::screen_blend(hit, a);
  fx::screen_blend(hit, b, {.damage = 0.5});
  CHECK(std::fabs(b[3] - a[3] / 2) < 1e-12);  // half the flash
}

TEST(an_item_taken_flashes_the_view_gold_for_half_a_second_unless_cl_bonusflash_is_0) {
  double b = fx::fade_bonus(0, 0.01, 1);
  CHECK(b == fx::kBonusFlash);
  b = fx::fade_bonus(b, 0.25, 0);
  CHECK(std::fabs(b - 25) < 1e-9);
  b = fx::fade_bonus(b, 0.3, 0);
  CHECK(b == 0);                                          // gone in half a second
  CHECK(fx::fade_bonus(10, 0.01, 2) == fx::kBonusFlash);  // another one lights it again
  fx::Screen took;
  took.bonus = fx::kBonusFlash;
  double a[4];
  fx::screen_blend(took, a);
  CHECK(std::fabs(a[3] - 50 / 255.0) < 1e-12 && a[0] > a[1] && a[1] > a[2]);  // gold
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  CHECK(pic.bonus_flash);
  con.execute("v_bonusflash 0");
  CHECK(!pic.bonus_flash);
  lk::toned_blend(pic, took, a);
  CHECK(a[3] == 0);
}

TEST(the_powers_tint_by_the_items_held_never_by_the_own_glow) {
  // A match's prewar: the server lights the player's own figure blue (effects 64) with no quad
  // held; the items stat holds none, so no tint.
  fx::Screen prewar;
  fx::take_powers(prewar, 0);
  CHECK(!prewar.power && !prewar.shield && !prewar.suit && !prewar.stealth);
  CHECK(prewar.powerup == fx::Powerup::none);
  double a[4];
  fx::screen_blend(prewar, a);
  CHECK(a[3] == 0);
  fx::Screen quad;
  fx::take_powers(quad, fx::kItemQuad | fx::kItemPent);
  CHECK(quad.power && quad.shield && !quad.suit && quad.powerup == fx::Powerup::quad);
  fx::screen_blend(quad, a);
  CHECK(a[3] > 0 && a[2] > a[0]);
  fx::Screen pent;
  fx::take_powers(pent, fx::kItemPent);
  CHECK(pent.powerup == fx::Powerup::pent && !pent.power);
  fx::Screen suit;
  fx::take_powers(suit, fx::kItemSuit | fx::kItemRing);  // the suit before the ring
  CHECK(suit.powerup == fx::Powerup::suit && suit.stealth);
}

TEST(gl_damageblend_frac_moves_a_hit_s_flash_to_a_frame_round_the_view) {
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  CHECK(pic.damage_frac == 0);  // the classic look's own: Quake's flash over the whole view
  fx::Screen hit;
  hit.hurt = 100;
  hit.medium = fx::Medium::water;
  const double none[4] = {0, 0, 0, 0};
  double whole[4];
  lk::toned_blend(pic, hit, whole);
  lk::Tints t = lk::toned_tints(pic, hit, false, none, none, none);
  for (int k = 0; k < 4; k++) CHECK(t.flat[k] == whole[k] && t.edge[k] == 0);  // as it was
  con.execute("v_damagecshift_frac 0.2");
  CHECK(pic.damage_frac == 0.2);
  t = lk::toned_tints(pic, hit, false, none, none, none);
  fx::Screen water;
  water.medium = fx::Medium::water;
  double wet[4];
  lk::toned_blend(pic, water, wet);
  for (int k = 0; k < 4; k++) CHECK(std::fabs(t.flat[k] - wet[k]) < 1e-12);  // the water alone
  CHECK(t.edge[3] > 0 && t.edge[0] > t.edge[1]);                             // the red flash
  con.execute("v_blend 0");
  t = lk::toned_tints(pic, hit, false, none, none, none);
  CHECK(t.flat[3] == 0 && t.edge[3] == 0);
  con.execute("v_blend 1");
  // Quake II's: the rules' own tint as it came, split where the flash came apart.
  const double q2_whole[4] = {0.5, 0.1, 0.1, 0.4}, q2_rest[4] = {0, 0, 1, 0.08},
               q2_hit[4] = {1, 0, 0, 0.3};
  t = lk::toned_tints(pic, hit, true, q2_whole, q2_rest, q2_hit);
  for (int k = 0; k < 4; k++) CHECK(t.flat[k] == q2_rest[k] && t.edge[k] == q2_hit[k]);
  t = lk::toned_tints(pic, hit, true, q2_whole, q2_whole, none);  // a stock server's: flat
  for (int k = 0; k < 4; k++) CHECK(t.flat[k] == q2_whole[k] && t.edge[k] == 0);
  con.execute("v_damagecshift_frac 0; v_cshiftpercent 50");
  t = lk::toned_tints(pic, hit, true, q2_whole, q2_rest, q2_hit);
  for (int k = 0; k < 3; k++) CHECK(t.flat[k] == q2_whole[k]);
  CHECK(t.flat[3] == 0.2 && t.edge[3] == 0);
}

TEST(r_lightmap_draws_every_solid_face_grey_under_its_light) {
  namespace lk = shooters_edge::look;
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  con.execute("r_lightmap 1");
  for (const auto look : {lk::Look::classic, lk::Look::modern}) {
    const auto o = lk::world_options(look, {}, pic);
    CHECK(o.flat_walls && o.flat_floors);
    CHECK(o.wall_colour[0] == lk::kLightmapGrey && o.floor_colour[2] == lk::kLightmapGrey);
  }
}

TEST(r_waterwarp_reaches_the_world_options_and_never_the_field_of_view) {
  namespace lk = shooters_edge::look;
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  CHECK(lk::world_options(lk::Look::modern, {}, pic).water_warp);
  con.execute("r_waterwarp 0");
  CHECK(!pic.water_warp);
  CHECK(!lk::world_options(lk::Look::modern, {}, pic).water_warp);
}

TEST(r_drawentities_0_draws_no_model_but_the_map) {
  namespace lk = shooters_edge::look;
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  const std::vector<int> placed = {1, 2, 3};
  CHECK(lk::drawn_models(pic, std::span<const int>(placed)).size() == 3);
  con.execute("r_drawentities 0");
  CHECK(lk::drawn_models(pic, std::span<const int>(placed)).empty());
}

TEST(gl_texturemode_draws_the_textures_crisp_or_smooth_in_either_look) {
  namespace lk = shooters_edge::look;
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  // Empty: each look's own.
  CHECK(lk::world_options(lk::Look::classic, {}, pic).crisp);
  CHECK(!lk::world_options(lk::Look::modern, {}, pic).crisp);
  con.execute("r_texturemode GL_NEAREST");
  CHECK(lk::world_options(lk::Look::modern, {}, pic).crisp);
  con.execute("r_texturemode gl_nearest_mipmap_linear");
  CHECK(lk::crisp_textures(pic, lk::Look::modern));
  con.execute("r_texturemode GL_LINEAR_MIPMAP_LINEAR");
  CHECK(!lk::world_options(lk::Look::classic, {}, pic).crisp &&
        lk::world_options(lk::Look::classic, {}, pic).classic_filtered);
  con.execute("r_texturemode bogus");
  CHECK(lk::crisp_textures(pic, lk::Look::classic) && !lk::crisp_textures(pic, lk::Look::modern));
}

TEST(gl_picmip_draws_the_textures_from_a_coarser_mip_in_either_look) {
  namespace lk = shooters_edge::look;
  ge::console::Console con;
  lk::Picture pic;
  lk::add_picture_cvars(con, pic);
  CHECK(lk::world_options(lk::Look::classic, {}, pic).picmip == 0);
  con.execute("r_picmip 2");
  for (const auto look : {lk::Look::classic, lk::Look::modern})
    CHECK(lk::world_options(look, {}, pic).picmip == 2);
}

// Quake II's arrivals in its own numbers: a teleport's lattice of 1053 greys flying out, an
// item's 64 greens, an entry's 500 (green, red leaving, yellow respawned), a pad's 8 a frame.
TEST(q2_arrivals_throw_their_own_counts_and_colours) {
  const double at[3] = {1, 2, 3};
  fx::Particles burst, item, login, logout, fountain;
  fx::q2_teleport_burst(at, 5, {}, &burst);
  fx::q2_item_back(at, 5, {}, &item);
  fx::q2_player_flash(at, fx::kSqLogin, 5, {}, &login);
  fx::q2_player_flash(at, fx::kSqLogout, 5, {}, &logout);
  fx::q2_fountain(at, 5, {}, &fountain);
  CHECK(burst.size() == 1053 && item.size() == 64 && login.size() == 500 && fountain.size() == 8);
  // Without a palette each index is its grey: the burst's 7..14, the item's 212..215.
  float lo[3], hi[3];
  fx::palette_rgb({}, 7, lo);
  fx::palette_rgb({}, 14, hi);
  for (const auto& p : burst) CHECK(p.tint[0] >= lo[0] && p.tint[0] <= hi[0]);
  for (const auto& p : burst) CHECK(p.life >= 0.29f && p.life <= 0.45f);
  for (const auto& p : item) CHECK(p.life >= 1.0f && p.life <= 1.3f);
  CHECK(login[0].tint[0] != logout[0].tint[0]);
  // Flying out: up above its middle and down below it, the fountain rising from under the pad.
  int wrong = 0;
  for (const auto& p : burst) wrong += (p.p[1] - at[1]) * p.v[1] < 0 ? 1 : 0;
  CHECK_MSG(wrong == 0, std::to_string(wrong));
  for (const auto& p : fountain) CHECK(p.v[1] > 1.9f && p.p[1] < at[1]);  // up, from under it
}

// A boss teleporting out: 4096 specks in its four colours that fly out and down, then are pulled
// back in and pushed up (their own acceleration), living 1.67 to 2.67 s.
TEST(q2_boss_teleport_swirls_in_and_rises) {
  const double at[3] = {1, 2, 3};
  fx::Particles swirl;
  fx::q2_boss_teleport(at, 5, {}, &swirl);
  CHECK(swirl.size() == 4096);
  int wrong = 0;
  for (ge::render::Particle p : swirl) {
    const double out[2] = {p.p[0] - at[0], p.p[2] - at[2]};
    const double going = out[0] * p.v[0] + out[1] * p.v[2];           // outward at first
    const double pulled = p.v[0] * p.accel[0] + p.v[2] * p.accel[2];  // against it
    wrong += (going < 0 || pulled > 0 || p.v[1] >= 0 || p.accel[1] <= 0 || p.life < 1.66f ||
              p.life > 2.67f || p.p[1] <= at[1])
                 ? 1
                 : 0;
    p.drag = 0;
    for (int k = 0; k < 120; ++k) ge::render::step_particle(p, 1.0f / 60);  // 2 s on: rising
    wrong += p.v[1] > 0 ? 0 : 1;
  }
  CHECK_MSG(wrong == 0, std::to_string(wrong));
}

// A player's entry, exit and respawn flashes light the room for their frame: green, red and
// yellow, reaching 200 to 231 units.
TEST(q2_flashes_light_green_red_and_yellow) {
  const double at[3] = {1, 2, 3};
  const fx::Light in = fx::q2_arrival_light(at, fx::kSqLogin, 5);
  const fx::Light out = fx::q2_arrival_light(at, fx::kSqLogout, 5);
  const fx::Light back = fx::q2_arrival_light(at, fx::kSqRespawn, 5);
  CHECK(in.colour[0] == 0 && in.colour[1] > 0 && in.colour[2] == 0);
  CHECK(out.colour[0] > 0 && out.colour[1] == 0 && out.colour[2] == 0);
  CHECK(back.colour[0] > 0 && back.colour[0] == back.colour[1] && back.colour[2] == 0);
  const fx::Light plain = fx::muzzle_light(at);
  for (const fx::Light& l : {in, out, back}) {
    CHECK(l.radius >= plain.radius && l.radius < plain.radius * 232 / 200);
    CHECK(l.pos[0] == 1 && l.pos[1] == 2 && l.pos[2] == 3);
  }
}

TEST(a_quake2_trail_thins_as_its_piece_flies) {
  // 100 units in one go: two specks a unit at first, the count at its floor by the end.
  const double a[3] = {0, 0, 0}, b[3] = {100 * 0.025, 0, 0}, c[3] = {200 * 0.025, 0, 0};
  int count = fx::kSqTrailStart;
  fx::Particles first, later;
  fx::q2_trail(a, b, fx::Q2Trail::blood, count, 3, {}, &first);
  CHECK(count == fx::kSqTrailFloor);
  fx::q2_trail(b, c, fx::Q2Trail::blood, count, 4, {}, &later);
  CHECK_MSG(first.size() > 80 && first.size() < 140, std::to_string(first.size()));
  CHECK_MSG(later.size() > 5 && later.size() < 40, std::to_string(later.size()));
  // Blood is thrown down with no gravity, living 1 to 1.4 s; smoke rises.
  for (const auto& p : later) CHECK(p.fall == 0 && p.life >= 1.0f && p.life <= 1.4f);
  fx::Particles smoke;
  count = fx::kSqTrailStart;
  fx::q2_trail(a, b, fx::Q2Trail::smoke, count, 5, {}, &smoke);
  CHECK(!smoke.empty() && smoke[0].fall < 0);
  // A blaster's bolt: a speck every 5 units.
  fx::Particles bolt;
  fx::q2_bolt_trail(a, b, 6, {}, &bolt);
  CHECK(bolt.size() == 20);
}

// Quake II's line effects over 100 units: bubbles (a speck every 32 units, the second kind's every
// 8), a force wall (about seven in ten of a speck every 4 units, falling), a flag's column (every 5
// units) and the ion ripper's specks shaken from side to side.
TEST(quake2_line_effects_space_their_specks_along_the_line) {
  const double a[3] = {0, 0, 0}, b[3] = {100 * 0.025, 0, 0};
  fx::Particles one, two, wall, column, ion;
  fx::q2_bubbles(a, b, false, 3, {}, &one);
  fx::q2_bubbles(a, b, true, 3, {}, &two);
  fx::q2_force_wall(a, b, 208, 3, {}, &wall);
  fx::q2_column_trail(a, b, 242, 3, {}, &column);
  int side = 1;
  fx::q2_ion_trail(a, b, side, 3, {}, &ion);
  CHECK_MSG(one.size() == 4 && two.size() == 13, std::to_string(one.size()));
  CHECK_MSG(wall.size() > 10 && wall.size() < 25, std::to_string(wall.size()));
  CHECK(column.size() == 20 && ion.size() == 20);
  for (const auto& p : one) CHECK(p.v[1] > 0);   // bubbles rise
  for (const auto& p : wall) CHECK(p.v[1] < 0);  // a force wall's specks drift down
  CHECK(ion[0].v[0] == -ion[1].v[0]);            // side to side
}

// Under r_bubbles Quake II's bubbles are the engine's bubble sprites: one where each speck would
// be, moving as it would (map units, z up), from the same seed's numbers; so the switch changes the
// look, never where or how many.
TEST(quake2_bubbles_as_the_engine_s_are_where_the_specks_would_be) {
  const double a[3] = {0, 0, 0}, b[3] = {100 * 0.025, 0, 0};
  const double ma[3] = {0, 0, 0}, mb[3] = {100, 0, 0};
  for (const bool second : {false, true}) {
    fx::Particles specks;
    fx::q2_bubbles(a, b, second, 3, {}, &specks);
    std::vector<fx::RisingBubble> bubbles;
    fx::q2_rising_bubbles(ma, mb, second, 3, &bubbles);
    CHECK(bubbles.size() == specks.size());
    for (size_t i = 0; i < bubbles.size() && i < specks.size(); ++i) {
      // The speck's velocity is in engine metres a second, y up; the bubble's in map units, z up.
      CHECK(std::fabs(bubbles[i].vel[2] - specks[i].v[1] / 0.025) < 1e-3);
      CHECK(bubbles[i].vel[2] > 0);
      CHECK(std::fabs(double(specks[i].life) - bubbles[i].life) < 1e-6);
    }
    double up[3];
    fx::rising_bubble_at(bubbles[0], 0.5, up);
    CHECK(std::fabs(up[2] - (bubbles[0].at[2] + 0.5 * bubbles[0].vel[2])) < 1e-9);
  }
}

// Quake II's bursts: steam's count along its jet, the blue hyperblaster's 40 blue specks, the
// widow's 256 round it, and a plain light whose level is its reach over 128 units.
TEST(quake2_bursts_throw_their_counts_and_lights) {
  const double at[3] = {1, 2, 3}, jet[3] = {0, 0, 50}, up[3] = {0, 0, 1};
  fx::Particles steam, blue, widow;
  fx::q2_steam(at, jet, 10, 8, 40, 5, {}, &steam);
  fx::q2_blue_hit(at, up, 5, {}, &blue);
  fx::q2_widow_splash(at, 5, {}, &widow);
  CHECK(steam.size() == 10 && blue.size() == 40 && widow.size() == 256);
  const fx::Light l = fx::q2_point_light(at, 400, 1, 1, 1);
  CHECK(l.colour[0] > 3.1f && l.colour[0] < 3.2f && l.pos[1] == 2);
  fx::Particles none;
  const double still[3] = {0, 0, 0};
  fx::q2_steam(at, still, 10, 8, 40, 5, {}, &none);
  CHECK(none.empty());
}

// The trap's glow: 13 rising specks in a column and 8 thrown out that fall; the disruptor's
// strands a speck every 3 units, black, rising; a tracker's dark shell of 300 black specks.
TEST(quake2_trap_and_tracker_marks) {
  const double at[3] = {1, 2, 3}, b[3] = {1 + 30 * 0.025, 2, 3};
  fx::Particles trap, strands, shell;
  fx::q2_trap(at, 4, {}, &trap);
  fx::q2_tracker_trail(at, b, 4, {}, &strands);
  fx::q2_tracker_shell(at, 40, 4, {}, &shell);
  CHECK(trap.size() == 21);
  for (size_t i = 0; i < 13; ++i) CHECK(trap[i].fall < 0);   // the column rises
  for (size_t i = 13; i < 21; ++i) CHECK(trap[i].fall > 0);  // the thrown ones fall
  CHECK_MSG(strands.size() == 10, std::to_string(strands.size()));
  for (const auto& p : strands) CHECK(p.v[1] > 0 && p.tint[0] == 0);
  CHECK((strands[0].p[1] > at[1]) != (strands[1].p[1] > at[1]));  // one strand each side
  CHECK(shell.size() == 300);
  for (const auto& p : shell)
    CHECK(std::abs(std::sqrt((p.p[0] - at[0]) * (p.p[0] - at[0]) +
                             (p.p[1] - at[1]) * (p.p[1] - at[1]) +
                             (p.p[2] - at[2]) * (p.p[2] - at[2])) -
                   1.0) < 1e-3);
}

// A power splash: 256 green specks round the box moving out; the widow's beam-out: 300 on a
// sphere that grows to 45 units, still (none of them moving).
TEST(quake2_power_splash_and_beam_out) {
  const double at[3] = {0, 0, 0};
  fx::Particles splash, half, none;
  fx::q2_power_splash(at, 20, 3, {}, &splash);
  fx::q2_beam_out(at, 0.5, 3, {}, &half);
  CHECK(splash.size() == 256 && half.size() == 300);
  for (const auto& p : half) {
    const double r = std::sqrt(p.p[0] * p.p[0] + p.p[1] * p.p[1] + p.p[2] * p.p[2]);
    CHECK(std::abs(r - 22.5 * 0.025) < 1e-3 && p.v[0] == 0 && p.v[1] == 0);
  }
}

TEST(quake2_flies_swarm_up_hold_and_thin_over_a_minute) {
  CHECK(fx::q2_flies_count(0) == 0);
  CHECK(fx::q2_flies_count(10) == 81);
  CHECK(fx::q2_flies_count(30) == fx::kSqFliesMax);
  CHECK(fx::q2_flies_count(50) == 81);
  CHECK(fx::q2_flies_count(60) == 0);
  const double at[3] = {1, 2, 3};
  fx::Particles flies;
  fx::q2_flies(at, 7.5, 30, 0.02, {}, &flies);
  CHECK(flies.size() == 81);
  for (const auto& p : flies) {  // black, within 80 units of the corpse, living the frame
    const double d =
        std::sqrt((p.p[0] - at[0]) * (p.p[0] - at[0]) + (p.p[1] - at[1]) * (p.p[1] - at[1]) +
                  (p.p[2] - at[2]) * (p.p[2] - at[2]));
    CHECK(d <= 80 * 0.025 + 1e-4 && p.tint[0] == 0 && p.life == 0.02f);
  }
}

TEST(v_cshift_tints_the_view_in_open_air_and_not_under_water) {
  double rgba[4];
  for (const bool classic : {false, true}) {
    fx::Screen air;
    air.classic = classic;
    air.air = 128;
    air.air_rgb[0] = 0, air.air_rgb[1] = 0, air.air_rgb[2] = 255;  // a mod's blue
    fx::screen_blend(air, rgba);
    CHECK(rgba[3] > 0.45 && rgba[3] < 0.55);
    CHECK(rgba[2] > 0.99 && rgba[0] < 0.01);
    air.medium = fx::Medium::water;  // the liquid's own tint in its place
    fx::screen_blend(air, rgba);
    CHECK(rgba[0] > rgba[1] || rgba[1] > rgba[0]);  // not the pure blue
    CHECK(!(rgba[2] > 0.99 && rgba[0] < 0.01 && rgba[1] < 0.01));
    fx::Screen clear;  // strength 0, the default: nothing
    clear.classic = classic;
    fx::screen_blend(clear, rgba);
    CHECK(rgba[3] == 0);
  }
}

// The mission packs' explosion2: 512 specks taking the colour run in turn, 0.3 s each, flung out
// faster and faster; a program's burst: its count of specks in its colour's row of 8, all thrown
// along its way.
TEST(explosion2_takes_its_colours_in_turn_and_a_burst_its_colours_row) {
  const std::vector<uint8_t> pal = test_palette();
  const double at[3] = {0, 0, 0};
  fx::Particles blast;
  fx::explosion2(at, 224, 8, 1, pal, &blast);
  CHECK(blast.size() == 512);
  for (size_t i = 0; i < blast.size(); ++i) {
    float c[3];
    fx::palette_rgb(pal, 224 + static_cast<int>(i % 8), c);
    CHECK(blast[i].tint[0] == c[0] && blast[i].tint[1] == c[1]);
    CHECK(blast[i].life == 0.3f && blast[i].drag < 0);
  }
  fx::Particles none;
  fx::explosion2(at, 224, 0, 1, pal, &none);  // a run of no colours throws nothing
  CHECK(none.empty());
  fx::Particles burst;
  const double way[3] = {0.5, 0, 0};
  fx::burst(at, 30, 101, way, 2, pal, &burst);
  CHECK(burst.size() == 30);
  for (const auto& p : burst) {
    bool row = false;
    for (int k = 96; k < 104; ++k) {
      float c[3];
      fx::palette_rgb(pal, k, c);
      row = row || (p.tint[0] == c[0] && p.tint[1] == c[1]);
    }
    CHECK(row);
    CHECK(p.v[0] == 0.5f && p.life <= 0.43f);
  }
}

TEST(a_figure_well_clear_of_a_lights_way_is_passed_over_to_the_same_shade) {
  // The way through a pool is never cut short: one that "crosses" at the lamp itself is the
  // straight way asked in full, so both answers are the same bits, near the figure and far.
  int shaded = 0, clear = 0;
  fx::FigureRounds rounds;
  ge::core::Rng rng = ge::core::make_rng(5);
  const auto at = [&](double span) { return ge::core::range(rng, 0, span); };
  for (int i = 0; i < 4000; ++i) {
    ge::bsp::app::CasterBox box{};
    const double size[3] = {0.2 + at(1), 0.1 + at(2), 0.2 + at(1)};
    for (int k = 0; k < 3; ++k) {
      box.lo[k] = float(at(4));
      box.hi[k] = float(box.lo[k] + size[k]);
    }
    const double lamp[3] = {at(4), at(4), at(4)}, p[3] = {at(4), at(4), at(4)};
    ge::water::Crossing whole;
    whole.crosses = true;
    whole.far = 1;
    for (int k = 0; k < 3; ++k) whole.at[k] = lamp[k];
    const double light = 0.05 + at(0.5);
    const std::span<const ge::bsp::app::CasterBox> one(&box, 1);
    const double quick = fx::figures_pass(one, lamp, p, {}, light);
    CHECK(quick == fx::figures_pass(one, lamp, p, whole, light));
    rounds.take(one);  // and by its ball, told apart in floats
    CHECK(quick == fx::figures_pass(one, lamp, p, {}, light, &rounds));
    (quick < 1 ? shaded : clear)++;
  }
  CHECK(shaded > 100 && clear > 1000);
}
