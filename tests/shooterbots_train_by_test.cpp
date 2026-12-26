// A train to and fro across his way let by (bot/brain/train_by.hpp): he steps out of its track once
// it has held him up, waits there while it stands on his way, and has his keys back as it leaves.
//
// ge:summary Stepping out of a train's track and going in behind it
// ge:keywords train_by train track step-aside shoved let-by test
// ge:skill shooterbots bots testing
#include "bot/brain/train_by.hpp"

#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooter/client.hpp"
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

// Him at the origin with his way west under a slab 96 long and across that goes to and fro along x,
// from 200 west of him to 200 east, a strip beside its track to his right hand (y -100).
struct Passage {
  lb::Bench bench;
  std::unique_ptr<View> view;
  sb::NavGraph g;
  ge::shooter::BrushModel model;
  std::unique_ptr<sb::Fighter> f = std::make_unique<sb::Fighter>();
  int train = 0;
  double t = 1;
  explicit Passage(const std::vector<sh::Brush>& map = {
                       lb::box({-1024, -1024, -64}, {1024, 1024, 0})}) {
    bench.start(map);
    train = sh::spawn_edict(bench.sv);
    view = std::make_unique<View>(bench.sv);
    bench.sv.edicts[1].origin = {0, 0, 24};
    sb::NavMover m;
    m.ent = train;
    m.model = &model;
    m.stops = {{-200, 0, 48}, {200, 0, 48}};
    g.movers.push_back(m);
    for (const sh::Vec3f p :
         {sh::Vec3f{16, 0, 24}, sh::Vec3f{-60, 0, 24}, sh::Vec3f{-60, -100, 24}}) {
      sb::NavNode n;
      n.origin = p;
      g.nodes.push_back(n);
    }
    f->ledge_guard = true;
    f->bot.pilot.pilot.g = &g;
    f->bot.pilot.pilot.route = {0, 1};
  }
  // Its middle at `x`, going at `v`, for `s` seconds; whether it had the keys at the end.
  bool pass(float x, float v, double s, sh::MoveCmd& cmd) {
    sh::Edict& e = bench.sv.edicts[static_cast<size_t>(train)];
    e.origin = {x, 0, 48};
    e.absmin = {x - 48, -48, 0};
    e.absmax = {x + 48, 48, 96};
    e.velocity = {v, 0, 0};
    bool took = false;
    for (const double end = t + s; t < end; t += 0.05) {
      cmd = {};
      cmd.forward = 400;
      took = sb::train_by(*f, sb::BotView(*view), 1, t, cmd);
    }
    return took;
  }
};

}  // namespace

TEST(a_train_that_holds_him_up_is_let_by_from_beside_its_track) {
  Passage p;
  sh::MoveCmd cmd;
  CHECK(!p.pass(-70, 0, 1, cmd) && cmd.forward == 400);  // not at once: it may be on its way
  CHECK(p.pass(-70, 0, 1, cmd));
  CHECK(p.f->train.spot.y == -100);
  CHECK(cmd.side > 0);  // to his right, where the strip is
  p.bench.sv.edicts[1].origin = {-60, -100, 24};
  CHECK(p.pass(-70, 0, 1, cmd) && cmd.forward == 0 && cmd.side == 0);  // waited for there
  CHECK(p.pass(-40, 120, 0.1, cmd));                                   // still over his way on
  CHECK(!p.pass(60, 120, 0.1, cmd) && cmd.forward == 400);             // gone from it: in he goes
}

TEST(a_train_that_is_not_in_his_way_or_is_his_ride_leaves_his_keys_alone) {
  sh::MoveCmd cmd;
  Passage off;
  CHECK(!off.pass(-160, 0, 3, cmd));  // not at him yet
  Passage match;
  match.f->ledge_guard = false;  // no campaign
  CHECK(!match.pass(-70, 0, 3, cmd));
  Passage nowhere;
  nowhere.g.nodes[2].origin = {-60, -30, 24};  // no place clear of its track
  CHECK(!nowhere.pass(-70, 0, 3, cmd));
}

TEST(one_that_goes_up_and_down_in_its_place_is_not_waited_for_beside) {
  Passage p;
  p.g.movers[0].stops = {{0, 0, 48}, {0, 0, 300}};
  sh::MoveCmd cmd;
  CHECK(!p.pass(-70, 0, 3, cmd));
}

TEST(a_train_he_stands_on_is_no_longer_let_by) {
  Passage p;
  sh::MoveCmd cmd;
  CHECK(p.pass(-70, 0, 2, cmd));
  // Aboard it, with nothing said of what he stands on: his keys back, on his way with it.
  p.bench.sv.edicts[1].origin = {-70, 0, 120};
  p.bench.sv.edicts[1].flags |= sh::kFlagOnGround;
  CHECK(!p.pass(-70, 0, 0.1, cmd) && cmd.forward == 400);
}

// fact2's lift, carried past the floor: it stood under the top of its shaft with him on it.
TEST(on_a_lift_he_holds_up_with_his_head_he_goes_to_where_there_is_room) {
  // Aboard it at the origin, an edge over him from x -10 on; room west of it.
  Passage p(
      {lb::box({-1024, -1024, -64}, {1024, 1024, 0}), lb::box({-10, -512, 160}, {512, 512, 256})});
  sh::Edict& him = p.bench.sv.edicts[1];
  him.origin = {0, 0, 124};
  him.flags |= sh::kFlagOnGround;
  int ents[sh::kMaxSolids];
  sh::MoveWorld world;
  sh::build_player_world(p.bench.sv, 1, him.origin, world, ents);
  p.f->bot.pilot.world = &world;
  sh::MoveCmd cmd;
  CHECK(!p.pass(0, 0, 0.5, cmd) && cmd.forward == 400);  // it may be about to go on
  CHECK(p.pass(0, 0, 0.5, cmd) && cmd.forward < 0);      // facing east: back, to the west
  CHECK(!p.pass(20, 0, 0.1, cmd));                       // it goes on again
}
