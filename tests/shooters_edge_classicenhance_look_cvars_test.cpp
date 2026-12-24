// Classic enhance's settings over the classic look (classicenhance/app/look_cvars.hpp): the levels
// take the game's Picture as their defaults, and the last switches reach the modern look's options.
//
// ge:summary Tests classic enhance's settings over the look: the levels' defaults, the switches
// ge:keywords test classicenhance look_cvars add_look_cvars r_water_quality r_flicker r_ao
// ge:skill classicenhance testing
#include <cmath>
#include <string>

#include "check.hpp"
#include "console/console.hpp"
#include "console/words.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/classicenhance/app/look_cvars.hpp"

namespace lk = ge::classic::look;
namespace con = ge::console;

namespace {

void add_both(con::Console& c, lk::Picture& p) {
  lk::add_cvars(c, p);
  ge::classicenhance::add_look_cvars(c, p);
}

}  // namespace

TEST(the_levels_take_the_games_defaults) {
  for (const char* level : {"high", "low"}) {
    con::Console c;
    lk::Picture p;
    p.water_quality = level;
    add_both(c, p);
    const con::Cvar* v = c.cvars().find("r_water_quality");
    CHECK(v != nullptr && v->fallback == level);
    for (const con::Cvar* w : c.cvars().sorted())
      CHECK_MSG(con::words_fault(*w).empty(), w->name + ": " + con::words_fault(*w));
  }
}

TEST(the_last_classic_enhance_switches_reach_the_modern_looks_options) {
  con::Console c;
  lk::Picture p;
  add_both(c, p);
  const auto modern = [&] { return lk::world_options(lk::Look::modern, {}, p); };
  CHECK(modern().flicker && modern().reflections > 0);
  c.execute("r_flicker 0");
  c.execute("r_reflections 0");
  CHECK(!modern().flicker && modern().reflections == 0);
  // The classic look draws none of them.
  c.execute("r_reflections 1");
  CHECK(lk::world_options(lk::Look::classic, {}, p).reflections == 0);
  // r_ao: the contact shade at its strength and its radius in metres, the classic look none.
  CHECK(modern().ao == 0.8 && std::abs(modern().ao_radius_m - 48 * 0.025) < 1e-12);
  c.execute("r_ao_strength 0.5");
  c.execute("r_ao_radius 64");
  CHECK(modern().ao == 0.5 && std::abs(modern().ao_radius_m - 1.6) < 1e-12);
  c.execute("r_ao 0");
  CHECK(modern().ao == 0);
  c.execute("r_ao 1");
  CHECK(lk::world_options(lk::Look::classic, {}, p).ao == 0);
}

// A level's program changes the fog as the player walks: the `fog` line it stuffs him is run, one
// that reads as no fog changes nothing.
TEST(a_server_may_change_the_fog) {
  con::Console c;
  lk::Picture p;
  add_both(c, p);
  c.execute("\nfog 0.03 0.8 0.5 0.25\n", con::Source::server);
  CHECK(p.fog_serial == 1 && p.fog == "0.03 0.8 0.5 0.25 1 0");
  c.execute("fog thick", con::Source::server);
  CHECK(p.fog_serial == 1);
}

// The modern look keeps the classic's light at every quality level: the map's lightmaps,
// multiplied with the painted colours as the classic games multiplied them, a fully lit face
// showing its painted colour. r_shadows_live only adds the figures' shadows to it, so a level
// without them (quality 1, 2 and 5) is no brighter than the levels beside it.
TEST(the_modern_look_is_lit_by_the_maps_lightmaps_with_or_without_shadows) {
  con::Console c;
  lk::Picture p;
  add_both(c, p);
  using ge::brush::app::Lighting;
  const auto modern = [&] { return lk::world_options(lk::Look::modern, {}, p); };
  CHECK(modern().lighting == Lighting::lightmaps && modern().painted_light);
  CHECK(modern().lightmap_shadows && modern().shadowed > 0);
  const double lit = modern().brightness;
  CHECK(std::abs(lit * 0.78 - 1) < 1e-12);  // the exposure's white key times it: as painted
  c.execute("r_shadows_live 0");
  CHECK(modern().lighting == Lighting::lightmaps && modern().shadowed == 0);
  CHECK(modern().brightness == lit);
}

TEST(the_shadowing_lights_follow_their_cvars_at_medium_and_high) {
  con::Console c;
  lk::Picture p;
  add_both(c, p);
  const auto modern = [&] { return lk::world_options(lk::Look::modern, {}, p); };
  // The defaults: 12 lights with the figures' cubes among 24 round the eye, two moving lights.
  CHECK(modern().caster_lights == 12 && modern().overlay_lights == 24);
  CHECK(modern().moving_casters == 2);
  c.execute("r_shadows_lights 16");
  c.execute("r_shadows_moving 4");
  CHECK(modern().caster_lights == 16 && modern().overlay_lights == 32);
  CHECK(modern().moving_casters == 4);
  // Low: the walls' cubes alone, no figure's shadow and no moving light's.
  c.execute("r_shadows_live_quality low");
  CHECK(modern().caster_lights == 0 && modern().moving_casters == 0);
}

// A fog belongs to the level it was given on: on the next one the command says the map's own again.
TEST(the_fog_command_answers_for_the_level_drawn) {
  lk::Picture p;
  con::Console c;
  add_both(c, p);
  c.execute("fog 0.03 0.8 0.5 0.25; fog");
  CHECK_MSG(c.output().back() == "The fog was last set to 0.03 0.8 0.5 0.25 1 0.",
            c.output().back());
  p.fog_level = p.fog_serial;  // the next level's world shown (client/map_load.cpp)
  c.execute("fog");
  CHECK_MSG(c.output().back() == "The fog is the map's own.", c.output().back());
}
