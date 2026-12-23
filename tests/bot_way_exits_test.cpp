// The steps of a way through that hang in the air (bot/brain/way_exits.hpp): an exit down a shaft
// is fallen through, a trigger on a moving platform's way is ridden through.
//
// ge:summary Tests an exit fallen through and a trigger ridden through
// ge:keywords test way_fall_exits way_ride_triggers exit shaft drop trigger platform ride
// ge:skill shooterbots bots testing
#include "bot/brain/way_exits.hpp"

#include <vector>

#include "check.hpp"
#include "shooter/brush_hull.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

int32_t node(sb::NavGraph& g, sh::Vec3f at, int32_t mover = -1, int32_t stop = -1) {
  sb::NavNode n;
  n.origin = at;
  n.mover = mover;
  n.stop = stop;
  g.nodes.push_back(n);
  return static_cast<int32_t>(g.nodes.size()) - 1;
}

// The last node's own link (its links lie together).
void link(sb::NavGraph& g, int32_t from, int32_t to, sb::NavKind kind, int32_t mover = -1,
          int32_t stop = -1) {
  sb::NavLink l;
  l.to = to;
  l.kind = kind;
  l.time_s = 1;
  l.mover = mover;
  l.stop = stop;
  sb::NavNode& n = g.nodes[static_cast<size_t>(from)];
  if (n.links++ == 0) n.first_link = static_cast<int32_t>(g.links.size());
  g.links.push_back(l);
}

sb::WayStep step(sb::WayKind kind, sh::Vec3f lo, sh::Vec3f hi, int32_t at) {
  sb::WayStep st;
  st.kind = kind;
  st.lo = lo;
  st.hi = hi;
  st.node = at;
  return st;
}

}  // namespace

TEST(an_exit_down_a_shaft_is_taken_by_the_fall_through_it) {
  sb::NavGraph g;
  const int32_t rim = node(g, {0, 0, 24});
  const int32_t foot = node(g, {48, 0, -488});
  const int32_t next_door = node(g, {128, 0, -232});  // nearest the exit, through a wall
  link(g, rim, foot, sb::NavKind::drop);
  sb::WayThrough w;
  w.steps.push_back(step(sb::WayKind::exit, {16, -32, -256}, {80, 32, -240}, next_door));
  w.steps.back().reach_in = true;
  ge::ai::Search reach;
  sb::nav_reach(g, rim, reach);
  sb::way_fall_exits(w, g, reach);
  CHECK(w.steps[0].node == foot && !w.steps[0].reach_in);
  // From the foot nobody falls through it.
  w.steps[0].node = next_door;
  w.steps[0].reach_in = true;
  sb::nav_reach(g, next_door, reach);
  sb::way_fall_exits(w, g, reach);
  CHECK(w.steps[0].node == next_door);
}

TEST(a_trigger_on_a_platforms_way_is_ridden_through) {
  sb::NavGraph g;
  const int32_t kCart = 7;
  const int32_t low = node(g, {0, 0, 24}, kCart, 0);
  const int32_t high = node(g, {0, 0, 536}, kCart, 1);
  link(g, low, high, sb::NavKind::ride, kCart, 1);
  sb::NavMover cart;
  cart.ent = kCart;
  const sh::BrushModel top{};
  cart.model = &top;
  cart.stops = {{0, 0, 0}, {0, 0, 512}};
  g.movers.push_back(cart);
  sb::WayThrough w;
  w.steps.push_back(step(sb::WayKind::trigger, {-64, -64, 256}, {64, 64, 264}, low));
  w.steps.push_back(step(sb::WayKind::trigger, {200, -64, 256}, {264, 64, 264}, low));
  sb::way_ride_triggers(w, g);
  CHECK(w.steps[0].node == high);
  CHECK(w.steps[1].node == low);  // beside the shaft: nothing rides through it
}
