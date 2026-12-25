// A wall put up for good (bot/brain/way_wreck.hpp): the links through its sides are shut and the
// hole in its middle is gone into no more; round it, over a low piece of it and on its top the way
// stays open.
//
// ge:summary A wreck shuts the links across it and into its holes, and nothing else
// ge:keywords way_wreck wreck func_wall appears hole pocket test
// ge:skill shooterbots bots testing
#include "bot/brain/way_wreck.hpp"

#include <algorithm>
#include <vector>

#include "check.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter_loop_bench.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
using ge::test::loop::box;

namespace {

// Four walls 64 high round a hole at the origin, from 48 out to 80, and a low sill east of them.
struct Wreck {
  sh::HullData point, clip;
  sh::MoveWorld world;
  sb::NavGraph g;
  sb::WayWreck found;

  Wreck() {
    const std::vector<sh::Brush> brushes = {
        box({-80, -80, 0}, {-48, 80, 64}), box({48, -80, 0}, {80, 80, 64}),
        box({-48, -80, 0}, {48, -48, 64}), box({-48, 48, 0}, {48, 80, 64}),
        box({160, -80, 0}, {192, 80, 12})};
    point = sh::build_point_hull(brushes);
    clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    world.solids[0].mins = {-80, -80, 0};
    world.solids[0].maxs = {192, 80, 64};
    world.count = 1;
  }
  int32_t node(sh::Vec3f at) {
    sb::NavNode n;
    n.origin = at;
    n.first_link = static_cast<int32_t>(g.links.size());
    g.nodes.push_back(n);
    return static_cast<int32_t>(g.nodes.size()) - 1;
  }
  // A link out of the node made last.
  void link(int32_t to, sb::NavKind kind = sb::NavKind::walk) {
    sb::NavLink l;
    l.to = to;
    l.kind = kind;
    g.links.push_back(l);
    g.nodes.back().links++;
  }
  bool shut(int32_t from, int32_t to) const {
    for (size_t k = 0; k < found.links.size(); k++)
      if (found.froms[k] == from && g.links[static_cast<size_t>(found.links[k])].to == to)
        return true;
    return false;
  }
};

}  // namespace

TEST(a_wreck_shuts_the_ways_through_its_sides_and_into_its_hole) {
  // 0 west of it, 1 in its hole, 2 on its west wall, 3 east of it, 4 past the sill, 5 south.
  Wreck w;
  w.node({-160, 0, 24});
  w.link(1), w.link(5), w.link(2, sb::NavKind::jump);
  w.node({0, 0, 24});
  w.link(0), w.link(3);
  w.node({-64, 0, 88});
  w.link(1, sb::NavKind::drop), w.link(0, sb::NavKind::drop);
  w.node({112, 0, 24});
  w.link(1), w.link(4);
  w.node({240, 0, 24});
  w.link(3);
  w.node({-160, -160, 24});
  w.link(0);
  sb::way_wreck_links(w.g, w.world, w.world.solids[0].mins, w.world.solids[0].maxs, w.found);
  CHECK(w.shut(0, 1));   // through its side
  CHECK(w.shut(3, 1));   // from the other
  CHECK(w.shut(1, 0));   // and out
  CHECK(w.shut(2, 1));   // off its top into the hole, with no way out of it
  CHECK(!w.shut(2, 0));  // off its top outside
  CHECK(!w.shut(0, 2));  // up onto it
  CHECK(!w.shut(3, 4));  // over the sill
  CHECK(!w.shut(4, 3));
  CHECK(!w.shut(0, 5));  // past it
}

TEST(a_fall_that_ends_on_the_wreck_is_shut) {
  Wreck w;
  w.node({-160, 0, 200});
  w.link(1, sb::NavKind::drop), w.link(2, sb::NavKind::drop);
  w.node({-64, 0, 24});
  w.link(2);
  w.node({-160, 0, 24});
  w.link(1);
  sb::way_wreck_links(w.g, w.world, w.world.solids[0].mins, w.world.solids[0].maxs, w.found);
  CHECK(w.shut(0, 1));
  CHECK(!w.shut(0, 2));
}
