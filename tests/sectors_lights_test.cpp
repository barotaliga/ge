// Lights that change by themselves (kits/sectors/lights.hpp): each rule's values and times, and how
// it goes on from a light somebody else has set.
//
// ge:summary Tests a flicker, a blink, a glow and a fire, tic by tic
// ge:keywords test sectors lights flicker blink strobe glow fire light-level
// ge:skill sectors testing
#include "sectors/lights.hpp"

#include <vector>

#include "check.hpp"
#include "sectors/sample.hpp"

namespace sc = ge::sectors;

namespace {

struct Rig {
  sc::Form form = sc::sample_form();
  sc::Changes changes;
  int asked = 0;

  std::vector<int> run(sc::Light& light, int tics, int chance = 0) {
    std::vector<int> seen;
    for (int i = 0; i < tics; i++) {
      sc::step_light(light, form, changes, [&] {
        asked++;
        return chance;
      });
      seen.push_back(form.rooms[0].light);
    }
    return seen;
  }
};

}  // namespace

TEST(a_blink_keeps_its_times_and_asks_no_chance) {
  Rig rig;
  rig.form.rooms[0].light = 200;
  sc::Light blink;
  blink.bright = 200;
  blink.dark = 100;
  blink.bright_for = 2;
  blink.dark_for = 3;
  CHECK((rig.run(blink, 7) == std::vector<int>{100, 100, 100, 200, 200, 100, 100}));
  CHECK(rig.asked == 0);
  rig.form.rooms[0].light = 50;  // neither of its values: dark next
  CHECK(rig.run(blink, 2).back() == 100);
}

TEST(a_flicker_takes_one_chance_for_each_change) {
  Rig rig;
  rig.form.rooms[0].light = 200;
  sc::Light flicker;
  flicker.rule = sc::LightRule::flicker;
  flicker.bright = 200;
  flicker.dark = 100;
  flicker.bright_mask = 64;
  flicker.dark_mask = 7;
  CHECK((rig.run(flicker, 4, 2) == std::vector<int>{100, 100, 100, 200}));
  CHECK(rig.asked == 2);
  rig.form.rooms[0].light = 50;  // neither of its values: bright next
  CHECK(rig.run(flicker, 1).back() == 200);
}

TEST(a_glow_never_touches_its_ends) {
  Rig rig;
  rig.form.rooms[0].light = 116;
  sc::Light glow;
  glow.rule = sc::LightRule::glow;
  glow.bright = 116;
  glow.dark = 100;
  glow.step = 8;
  CHECK((rig.run(glow, 5) == std::vector<int>{108, 108, 108, 108, 108}));
  glow.dark = 92;
  CHECK((rig.run(glow, 6) == std::vector<int>{100, 100, 108, 108, 100, 100}));
}

TEST(a_fire_drops_by_steps) {
  Rig rig;
  rig.form.rooms[0].light = 200;
  sc::Light fire;
  fire.rule = sc::LightRule::fire;
  fire.bright = 200;
  fire.dark = 150;
  fire.step = 16;
  fire.bright_for = 4;
  CHECK((rig.run(fire, 5, 2) == std::vector<int>{168, 168, 168, 168, 150}));
  CHECK(rig.run(fire, 4, 3).back() == 150);  // from the light as it is
  CHECK(rig.asked == 3);
}
