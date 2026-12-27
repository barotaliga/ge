// games/shooters_edge/classic/app/look: the picture's cvars take the game's Picture as their
// defaults (a game that sets a classic look and other strengths keeps them, and its values text
// never names another default), the shared defaults are the modern look's, and the teamcolor words
// parse; vid_ref picks the renderer the classic look draws as: soft or gl.
//
// ge:summary Tests a shooter's picture cvars: a game's own defaults, the shared ones, colours
// ge:keywords test look picture-settings game-defaults vid_classic r_fx_lights values_for_default
// ge:keywords vid_ref gl-look
// ge:skill shooter testing
#include <cmath>
#include <string>

#include "check.hpp"
#include "console/console.hpp"
#include "console/words.hpp"
#include "shooters_edge/classic/app/classic_specks.hpp"
#include "shooters_edge/classic/app/look.hpp"

namespace lk = ge::classic::look;
namespace con = ge::console;

namespace {

// The cvar `name` registered on `c`; a test fails (and an empty one stands in) when it is not.
const con::Cvar& cvar(const con::Console& c, const char* name) {
  static const con::Cvar kNone;
  const con::Cvar* v = c.cvars().find(name);
  CHECK_MSG(v != nullptr, std::string(name) + " is not registered");
  return v != nullptr ? *v : kNone;
}

}  // namespace

TEST(the_shared_defaults_are_the_modern_looks_tuning) {
  con::Console c;
  lk::Picture p;
  lk::add_cvars(c, p);
  const con::Cvar& look = cvar(c, "vid_classic");
  CHECK(look.fallback == "0" && !p.classic);
  CHECK(con::stated_default(look.values) == "0");
  CHECK(cvar(c, "r_fx_lights").fallback == "0.2");
  for (const con::Cvar* v : c.cvars().sorted())
    CHECK_MSG(con::words_fault(*v).empty(), v->name + ": " + con::words_fault(*v));
}

TEST(a_game_keeps_its_own_defaults) {
  con::Console c;
  lk::Picture p;
  p.classic = true;  // a game whose picture starts classic, its effects at full strength
  p.fx_lights = 1;
  p.dynamic = false;
  p.base_skin = "";
  lk::add_cvars(c, p);
  const con::Cvar& look = cvar(c, "vid_classic");
  CHECK(look.fallback == "1" && look.is_default() && p.classic);
  // Its words name no other default: modern's mark is gone, none put in its place.
  CHECK(look.values.find("the default") == std::string::npos);
  CHECK(con::stated_default(cvar(c, "r_fx_lights").values).empty());
  CHECK(cvar(c, "r_fx_lights").fallback == "1" && p.fx_lights == 1);
  CHECK(cvar(c, "r_dynamic").fallback == "0" && !p.dynamic);
  CHECK(cvar(c, "baseskin").values.find("the default") == std::string::npos);
  for (const con::Cvar* v : c.cvars().sorted())
    CHECK_MSG(con::words_fault(*v).empty(), v->name + ": " + con::words_fault(*v));
  // The player's setting moves off the game's default and back.
  c.execute("vid_classic 0");
  CHECK(!p.classic && lk::look_of(p) == lk::Look::modern);
  c.execute("reset vid_classic");
  CHECK(p.classic && lk::look_of(p) == lk::Look::classic);
}

TEST(the_centre_message_stays_as_long_as_scr_centertime_says) {
  con::Console c;
  lk::Picture p;
  lk::add_cvars(c, p);
  CHECK(cvar(c, "scr_centertime").fallback == "2" && p.centre_time == 2);
  c.execute("scr_centertime 5");
  CHECK(p.centre_time == 5);
  c.execute("scr_centertime 100");  // past its range: held at the most
  CHECK(p.centre_time == 60);
}

TEST(r_fullbright_is_a_cheat_that_lights_every_face_as_painted) {
  con::Console c;
  lk::Picture p;
  lk::add_cvars(c, p);
  c.execute("r_fullbright 1");  // refused: sv_cheats is 0
  CHECK(!p.fullbright && !lk::world_options(lk::Look::classic, {}, p).fullbright);
  c.execute("sv_cheats 1");
  c.execute("r_fullbright 1");
  CHECK(p.fullbright);
  CHECK(lk::world_options(lk::Look::classic, {}, p).fullbright);
  CHECK(lk::world_options(lk::Look::modern, {}, p).fullbright);
  c.execute("sv_cheats 0");  // the permission gone, the cheat goes with it
  CHECK(!p.fullbright);
}

TEST(a_forced_colour_is_off_one_colour_or_top_and_bottom) {
  int top = 0, bottom = 0;
  CHECK(lk::parse_forced_colours("4", "", &top, &bottom) && top == 4 && bottom == 4);
  CHECK(lk::parse_forced_colours("2", "16", &top, &bottom) && top == 2 && bottom == 13);
  CHECK(!lk::parse_forced_colours("red", "", &top, &bottom) && top == 2);
  CHECK(lk::parse_forced_colours("off", "", &top, &bottom) && top == -1 && bottom == -1);
}

TEST(the_lights_throw_the_figures_shadows_or_the_game_draws_its_own_never_both) {
  lk::Picture picture;
  CHECK(lk::figures_cast(picture));
  // Low: the lamps' own light throws them; without it (and without rays) nobody does.
  picture.shadows_quality = "low";
  CHECK(lk::figures_cast(picture));
  picture.living = 0;
  CHECK(!lk::figures_cast(picture));
  picture.shadows_quality = "medium";
  CHECK(lk::figures_cast(picture));
  picture.ce.shadows = false;
  CHECK(!lk::figures_cast(picture));
  picture = {};
  picture.classic = true;
  CHECK(!lk::figures_cast(picture));
}

TEST(r_waterwarp_switches_the_wobble_under_water) {
  lk::Picture p;
  CHECK(lk::world_options(lk::Look::modern, {}, p).water_warp);
  p.water_warp = false;
  CHECK(!lk::world_options(lk::Look::modern, {}, p).water_warp);
}

// r_colored_lights: 0 every light grey, 1 every light in its colour, 2 (r_quality 0's) as each
// game's own renderer first drew it: Quake grey unless a .lit colours it, Quake II grey in its
// software look and coloured in its 3D-card look, Quake III Arena coloured.
TEST(r_colored_lights_greys_the_light_where_the_game_first_drew_it_grey) {
  using F = ge::brush::Family;
  con::Console c;
  lk::Picture p;
  lk::add_cvars(c, p);
  CHECK(cvar(c, "r_colored_lights").fallback == "1");
  for (const F f : {F::v29, F::bsp2, F::v38, F::v46}) CHECK(lk::lights_coloured(p, f));
  p.colored_lights = 0;
  for (const F f : {F::v29, F::bsp2, F::v38, F::v46}) CHECK(!lk::lights_coloured(p, f));
  p.colored_lights = 2;
  p.load_lit = false;
  CHECK(!lk::lights_coloured(p, F::v29) && !lk::lights_coloured(p, F::v38));
  CHECK(lk::lights_coloured(p, F::v46));
  p.load_lit = true;
  p.vid_ref = "gl";
  CHECK(lk::lights_coloured(p, F::v29) && lk::lights_coloured(p, F::v38));
}

// The classic look is shown as worked out (no exposure, no tone curve), and neither look's tone
// curve has its toe, which turned the classic games' dark greys and blues brown.
TEST(the_classic_look_is_shown_as_worked_out_and_neither_has_the_toe) {
  namespace look = ge::classic::look;
  const ge::render::PostSettings c = look::post_settings(look::Look::classic);
  const ge::render::PostSettings m = look::post_settings(look::Look::modern);
  CHECK(c.display == ge::brush::app::Options{}.brightness && m.display == 0);
  CHECK(!c.toe && !m.toe);
  CHECK(ge::render::PostSettings{}.toe && ge::render::PostSettings{}.display == 0);  // the engine's
  const look::Picture p;
  CHECK(look::light_scale(p) == 1);  // intensity 2, r_modulate 1
  const ge::brush::app::Options o = look::world_options(look::Look::classic, {}, p);
  CHECK(o.classic_light == 1 && o.classic_lift == 0);
}

// The sharpen is on only while the picture is smoothed (r_scale_smooth), at r_scale_sharpen's
// strength held to 0..1; else it is 0, which the post pass skips. At full size the modern look
// alone is smoothed, and only by a way that works there.
TEST(the_sharpen_is_on_only_while_the_picture_is_smoothed) {
  namespace look = ge::classic::look;
  look::Picture p;
  CHECK(look::resolves(p) && look::upscale_sharpen(p) == 0.5);  // full size, smoothed over time
  p.scale_smooth = 2;                                           // enlarging alone: nothing to do
  CHECK(!look::resolves(p) && look::upscale_sharpen(p) == 0);
  p.scale_smooth = 1;
  p.classic = true;
  CHECK(!look::resolves(p));                     // the classic look keeps its edges
  CHECK(look::resolves(p, look::Look::modern));  // a modern world until it is made again
  p.classic = false;
  p.scale_smooth = 0;
  CHECK(!look::resolves(p) && look::upscale_sharpen(p) == 0);
  p.render_scale = 0.5;
  CHECK(look::resolves(p) &&
        look::upscale_sharpen(p) == 0);  // crisp squares (r_scale_smooth 0): never sharpened
  p.scale_smooth = 1;
  CHECK(look::upscale_sharpen(p) == 0.5);
  p.scale_sharpen = 3;
  CHECK(look::upscale_sharpen(p) == 1);
  p.scale_sharpen = 0;
  CHECK(look::upscale_sharpen(p) == 0);
}

// r_scale draws at whole ratios only, the nearest of 1, 0.5 and 0.25 by ratio.
TEST(r_scale_draws_at_whole_ratios_only) {
  namespace look = ge::classic::look;
  look::Picture p;
  for (const auto& [asked, drawn] : {std::pair{1.0, 1.0},
                                     {0.75, 1.0},
                                     {0.7, 0.5},
                                     {0.5, 0.5},
                                     {0.36, 0.5},
                                     {0.35, 0.25},
                                     {0.25, 0.25}}) {
    p.render_scale = asked;
    CHECK(look::render_step(p) == drawn);
  }
}

TEST(quake_iis_picture_reaches_the_world_and_another_games_change_nothing) {
  // Another game's defaults: the sky drawn and smoothed, the textures as painted, the renderer's
  // own four taps; r_anisotropy (every game's) the textures' taps.
  lk::Picture p;
  ge::brush::app::Options o = lk::world_options(lk::Look::modern, {}, p);
  CHECK(!o.fast_sky && !o.crisp_sky && o.saturation == 1 && !o.invert && o.anisotropy == 4);
  p.anisotropy = 8;
  for (const lk::Look look : {lk::Look::classic, lk::Look::modern})
    CHECK(lk::world_options(look, {}, p).anisotropy == 8);
}

TEST(quake_iis_light_counts_the_models_twice) {
  // Every other game: the walls at light_scale, the models at 1, the renderer's own falloff.
  lk::Picture p;
  CHECK(lk::light_scale(p) == 1 && lk::model_light(p, lk::Look::classic) == 1);
  ge::brush::app::Options o = lk::world_options(lk::Look::classic, {}, p);
  CHECK(o.dlight_falloff == 0 && !o.lerp_styles && o.lightmap_saturation == 1);
  // r_modulate 2: the models twice as bright, four times with Quake II's light counted twice; in
  // the modern look over the world's own modulate.
  p.light_modulate = 2;
  CHECK(lk::model_light(p, lk::Look::classic) == 2);
  p.q2fx.double_light = true;
  CHECK(lk::model_light(p, lk::Look::classic) == 4);
  CHECK(lk::model_light(p, lk::Look::modern) == 2);
  // Quake II's soft flash edge (1), the hard (0).
  p.q2fx.dlight_falloff = 1;
  CHECK(lk::world_options(lk::Look::modern, {}, p).dlight_falloff == 1);
  p.q2fx.dlight_falloff = 0;
  CHECK(lk::world_options(lk::Look::classic, {}, p).dlight_falloff == 2);
}

TEST(vid_ref_picks_the_renderer_the_classic_look_draws_as) {
  con::Console c;
  lk::Picture p;
  lk::add_cvars(c, p);
  // The default: the software renderer's: crisp texels lit through the colormap.
  ge::brush::app::Options o = lk::world_options(lk::Look::classic, {}, p);
  CHECK(o.software && o.crisp && !o.classic_filtered && o.gl_glow);
  CHECK(c.cvars().find("vid_ref")->value == "soft");
  // vid_ref gl: the 3D-card renderer's: filtered from the nearest mip, no texel lighting itself.
  c.execute("vid_ref gl");
  CHECK(!p.software());
  o = lk::world_options(lk::Look::classic, {}, p);
  CHECK(!o.software && !o.crisp && o.classic_filtered && o.gl_mip_nearest && !o.gl_glow);
  // A trilinear mode asked for by name blends the mips; a nearest one keeps the texels square.
  c.execute("r_texturemode GL_LINEAR_MIPMAP_LINEAR");
  o = lk::world_options(lk::Look::classic, {}, p);
  CHECK(o.classic_filtered && !o.gl_mip_nearest);
  c.execute("r_texturemode GL_NEAREST");
  CHECK(lk::world_options(lk::Look::classic, {}, p).crisp);
  // vid_ref soft again; the modern look keeps its own filter either way.
  c.execute("r_texturemode \"\"");
  c.execute("vid_ref soft");
  CHECK(p.software() && lk::world_options(lk::Look::classic, {}, p).software);
  CHECK(!lk::world_options(lk::Look::modern, {}, p).crisp);
}

TEST(the_classic_looks_specks_are_as_small_as_the_originals) {
  // 640 wide: 512 / depth pixels, held between 2 and 8.
  CHECK(ge::classic::soft_speck_pixels(32, 640) == 8);
  CHECK(ge::classic::soft_speck_pixels(128, 640) == 4);
  CHECK(ge::classic::soft_speck_pixels(1000, 640) == 2);
  // 320 wide: 1 to 4 pixels.
  CHECK(ge::classic::soft_speck_pixels(1000, 320) == 1);
  // A far speck in software: two pixels of a 640-wide view with a 90-degree view (focal 320 px)
  // are 6.25 units at 1000, drawn 1.6 times that as the engine's soft dot.
  CHECK(std::fabs(ge::classic::classic_speck_scale(true, 1000, 640, 320) - 1.6 * 6.25 / 2) < 1e-9);
  // Wider than 640: the 640-wide view's square, scaled up with the picture.
  CHECK(std::fabs(ge::classic::classic_speck_scale(true, 1000, 2560, 1280) - 1.6 * 6.25 / 2) <
        1e-9);
  // The 3D card's dot: 1.03 units near, 5 times that at 1000; half the thrown speck or more.
  CHECK(std::fabs(ge::classic::classic_speck_scale(false, 10, 640, 320) - 0.515) < 1e-9);
  // Quake's 3D-card dot: 0.75 units within 20 of the eye (a quad of 0.865 for the sharp dot),
  // grown by 0.004 of the depth past them.
  CHECK(std::fabs(ge::classic::quake_gl_dot_scale(10) - 0.4325) < 1e-9);
  CHECK(std::fabs(ge::classic::quake_gl_dot_scale(1000) - 0.4325 * 5) < 1e-9);
  CHECK(std::fabs(ge::classic::classic_speck_scale(false, 1000, 640, 320) - 0.515 * 5) < 1e-9);
}
