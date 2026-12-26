// The view of a running bot (bot/brain/openings.hpp): into the opening its way comes to next.
//
// ge:summary Tests looking into the openings: the bins, the pick held, a side passage looked into
// ge:keywords test openings opening_choose opening_look side-passage look-ahead view
// ge:skill shooterbots testing
#include "bot/brain/openings.hpp"

#include <memory>
#include <string>
#include <vector>

#include "bot/brain/fighter.hpp"
#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter_loop_bench.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace lb = ge::test::loop;

TEST(a_bearing_and_its_bin_agree) {
  for (int b = 0; b < sb::kOpeningBins; b++) CHECK(sb::opening_bin(sb::opening_yaw(b)) == b);
  CHECK(sb::opening_bin(180) == sb::opening_bin(-180));
}

TEST(the_direction_that_opens_most_is_looked_into_and_kept) {
  sb::OpeningBins bins;
  CHECK(sb::opening_choose(bins, -1) == -1);
  bins.weight[4] = 0.4;  // too little to look for
  CHECK(sb::opening_choose(bins, -1) == -1);
  bins.weight[4] = 3;
  bins.weight[16] = 3.5;
  CHECK(sb::opening_choose(bins, -1) == 16);
  CHECK(sb::opening_choose(bins, 4) == 4);  // not clearly better: the view stays
  bins.weight[16] = 6;
  CHECK(sb::opening_choose(bins, 4) == 16);
}

namespace {

struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

// A corridor east with a side passage north from x 300 to 420, places down both; `shut`: the
// passage walled off.
struct Corridor {
  lb::Bench bench;
  std::unique_ptr<View> view;
  std::unique_ptr<sb::Fighter> f = std::make_unique<sb::Fighter>();
  sb::NavGraph g;
  explicit Corridor(bool shut) {
    std::vector<sh::Brush> walls{lb::box({-1024, -1024, -64}, {1024, 1024, 0}),
                                 lb::box({-1024, 64, 0}, {300, 80, 256}),
                                 lb::box({420, 64, 0}, {1024, 80, 256})};
    if (shut) walls.push_back(lb::box({300, 64, 0}, {420, 80, 256}));
    bench.start(walls);
    sh::spawn_edict(bench.sv);
    view = std::make_unique<View>(bench.sv);
    for (int i = 0; i < 16; i++) node(static_cast<float>(i * 48), 0);
    for (int i = 0; i < 30; i++)
      node(360 + static_cast<float>(i % 3), 150 + 12.f * static_cast<float>(i));
    sb::Pilot& p = f->bot.pilot.pilot;
    p.g = &g;
    p.route = {4, 15};
    p.k = 0;
    f->bot.senses.set.view_height = 22;
  }
  void node(float x, float y) {
    sb::NavNode n;
    n.origin = {x, y, 24};
    g.nodes.push_back(n);
  }
  bool look(sh::Vec3f at, sh::Vec3f& spot) {
    return sb::opening_look(*f, sb::BotView(*view), 1, at, {at.x, at.y, at.z + 22}, 10, spot);
  }
};

}  // namespace

TEST(a_side_passage_coming_up_is_looked_into) {
  Corridor c(false);
  sh::Vec3f spot;
  CHECK(c.look({220, 0, 24}, spot));
  CHECK(spot.y > 100);  // up the passage, not along the corridor
  CHECK(spot.x > 220);
}

TEST(a_way_with_nothing_opening_leaves_the_view_to_the_pilot) {
  Corridor c(true);
  sh::Vec3f spot;
  CHECK(!c.look({220, 0, 24}, spot));
}
