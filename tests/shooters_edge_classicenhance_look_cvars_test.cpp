// Classic enhance's settings over the classic look (classicenhance/app/look_cvars.hpp): the levels
// take the game's Picture as their defaults, and the last switches reach the modern look's options.
//
// ge:summary Tests classic enhance's settings over the look: the levels' defaults, the switches
// ge:keywords test classicenhance look_cvars add_look_cvars r_water_quality r_flicker r_ao
// ge:skill classicenhance testing
#include <cmath>
#include <string>

#include "check.hpp"
#include "classic/app/look.hpp"
#include "console/console.hpp"
#include "console/words.hpp"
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
