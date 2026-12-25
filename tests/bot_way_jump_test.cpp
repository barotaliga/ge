// Into a trigger hung overhead (bot/brain/way_hands.cpp `way_reach_in`): jumped straight up into
// from under it when a jump at the map's gravity reaches it, and left when none does. And onto what
// is touched from the floor beside it (`way_touch`).
//
// ge:summary Tests the jump into a trigger hung over his head, by the map's gravity
// ge:keywords test way_reach_in way_jump_into trigger overhead gravity space low-gravity
// ge:skill shooterbots bots testing
#include <string>
#include <vector>

#include "bot/brain/map_nav.hpp"
#include "bot/brain/way_through.hpp"
#include "check.hpp"
#include "shooter_loop_bench.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
namespace lb = ge::test::loop;

namespace {

struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

// On a floor at 0 under a trigger from 296 up to 304, 64 across, at `gravity`; a slab under it with
// `lidded`. The command he is given, walking on; `run`: the speed he comes under it with.
sh::MoveCmd under(float gravity, float x = 0, bool lidded = false, sh::Vec3f run = {}) {
  lb::Bench bench;
  std::vector<sh::Brush> solids{lb::box({-256, -256, -16}, {256, 256, 0})};
  if (lidded) solids.push_back(lb::box({-64, -64, 200}, {64, 64, 208}));
  bench.start(solids);
  View view(bench.sv);
  bench.sv.set.move.gravity = gravity;
  sh::Edict& e = bench.sv.edicts[1];
  e.free = false;
  e.health = 100;
  e.origin = {x, 0, 24};
  e.flags = sh::kFlagOnGround;
  e.velocity = run;
  view.world.entities.resize(2);
  view.world.entities[1].origin = e.origin;
  sb::MapNav nav;
  nav.graph.nodes.resize(1);
  nav.graph.nodes[0].origin = {0, 0, 24};
  sb::WayThrough w;
  sb::WayStep st;
  st.kind = sb::WayKind::trigger;
  st.lo = {-32, -32, 296};
  st.hi = {32, 32, 304};
  st.node = 0;
  w.steps.push_back(st);
  w.step = 0;
  sh::MoveCmd cmd;
  cmd.forward = 320;
  sb::way_reach_in(w, nav, sb::BotView(view), 1, cmd);
  return cmd;
}

bool jumps(const sh::MoveCmd& c) { return (c.buttons & sh::kButtonJump) != 0 && c.forward == 0; }

}  // namespace

TEST(a_trigger_a_jump_reaches_is_jumped_into_from_under_it) { CHECK(jumps(under(100))); }

TEST(one_too_high_or_not_over_him_or_behind_a_slab_is_not) {
  CHECK(!jumps(under(800)));           // an earthly jump rises 45
  CHECK(!jumps(under(100, 128)));      // beside it
  CHECK(!jumps(under(100, 0, true)));  // a slab in between
  CHECK(under(800).forward == 320);    // his own keys kept
}

// The air stops nobody: jumped at a run, he sailed out over the shaft beside space's ledge.
TEST(a_run_under_it_is_braked_before_the_jump) {
  const sh::MoveCmd c = under(100, 0, false, {0, 298, 0});
  CHECK((c.buttons & sh::kButtonJump) == 0);
  CHECK(c.side > 300);  // facing +x, the run to the left: the key to the right
  CHECK(c.forward < 20 && c.forward > -20);
  CHECK(jumps(under(100, 0, false, {0, 20, 0})));
}

// A key on a shelf as high as his chest: taken only pressed right up against the shelf (ware1's
// cube, stood 47 units from at his way's last node).
TEST(a_key_on_a_shelf_is_walked_up_against) {
  const auto keys = [](sb::WayKind kind, float shelf) {
    lb::Bench bench;
    bench.start(
        {lb::box({-256, -256, -16}, {256, 256, 0}), lb::box({shelf, -64, 0}, {128, 64, 40})});
    View view(bench.sv);
    sh::Edict& e = bench.sv.edicts[1];
    e.health = 100;
    e.origin = {-14, 0, 24};
    sb::WayThrough w;
    sb::WayStep st;
    st.kind = kind;
    st.lo = {32.5f, -16, 40};
    st.hi = {64, 16, 72};
    w.steps.push_back(st);
    w.step = 0;
    sh::MoveCmd cmd;
    return sb::way_touch(w, sb::BotView(view), 1, cmd) && cmd.forward > 0;
  };
  CHECK(keys(sb::WayKind::key, 32));
  CHECK(!keys(sb::WayKind::key, 12));     // too deep on the shelf to be reached
  CHECK(!keys(sb::WayKind::button, 32));  // its own hand's
}
