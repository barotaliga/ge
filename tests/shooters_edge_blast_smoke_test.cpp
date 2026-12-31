// The player's setting of how fast a blast's smoke clears (`r_explosions_smoke_speed`) from the
// console to the blasts drawn, those already in the air too.
//
// ge:summary Test: r_explosions_smoke_speed reaches every blast in the air and how long it is kept
// ge:keywords test blast smoke r_explosions_smoke_speed fx_switches step_fx classic_mode
// ge:keywords vid_classic
// ge:skill testing shooter
#include <cstddef>
#include <string>

#include "check.hpp"
#include "console/console.hpp"
#include "render/explosion.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/classic/classic_mode.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"

namespace cl = shooters_edge::client;
namespace lk = ge::classic::look;

namespace {

ge::render::Blast rocket_at(double t) {
  ge::render::Blast b;
  b.look = ge::render::blast_look_by_id("explosion.rocket");
  b.born_s = t;
  return b;
}

struct Air {
  cl::FxScene scene;
  cl::FxState state;
  cl::FxFrame out;
  size_t drawn(double t) {
    cl::step_fx(scene, state, t, 0.01, out);
    return out.puffs.size();
  }
};

}  // namespace

TEST(the_smokes_speed_reaches_the_blasts_already_in_the_air) {
  ge::console::Console con;
  lk::Picture p;
  lk::add_cvars(con, p);
  const double life = ge::render::blast_life(rocket_at(0));
  Air a;
  a.state.on = cl::fx_switches(p);
  CHECK(a.state.on.smoke_speed == 1);
  a.state.blasts = {rocket_at(10)};
  CHECK(a.drawn(10 + life * 0.7) == 1 && a.out.puffs[0].smoke_speed == 1);
  con.execute("r_explosions_smoke_speed 4");
  a.state.on = cl::fx_switches(p);
  CHECK(a.drawn(10 + life * 0.71) == 0 && a.state.blasts.empty());
  con.execute("r_explosions_smoke_speed 0.5");
  a.state.on = cl::fx_switches(p);
  a.state.blasts = {rocket_at(10)};
  CHECK(a.drawn(10 + life * 1.3) == 1 && a.out.puffs[0].smoke_speed == 0.5);
  // Classic mode holds it as each blast was made.
  ge::classic::hold_classic_mode(con.cvars(), true);
  CHECK(p.smoke_speed == 1);
}
