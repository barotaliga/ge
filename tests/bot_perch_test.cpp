// ON A PERCH (bot/brain/perch.hpp): on a sill by a floor the graph knows, none of its nodes at
// his feet, the nearest edge is walked over; on the graph's own floor, or where the fall comes down
// by no node or by one in harm's way, he stays.
//
// ge:summary Tests: a bot on a sill with no node at his feet walks off over its nearest edge
// ge:keywords test perch perch_edge perch_keys sill shaft fan step-off
// ge:skill shooterbots testing
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/bot_view.hpp"
#include "bot/brain/perch.hpp"
#include "check.hpp"
#include "shooter_loop_bench.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace lb = ge::test::loop;

namespace {

struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

// A floor at 0 and a sill 48 wide along its west side, its top at 40, he on it; a graph of the one
// node given, on the floor beside the sill.
struct Sill {
  lb::Bench bench;
  std::unique_ptr<View> view;
  sb::NavGraph g;
  explicit Sill(sh::Vec3f node = {-66, 0, 24}) {
    bench.start({lb::box({-128, -512, -64}, {512, 512, 0}),
                 lb::box({-128, -512, 0}, {-80, 512, 40}),
                 lb::box({-160, -512, -64}, {-128, 512, 512})});
    view = std::make_unique<View>(bench.sv);
    sh::Edict& me = bench.sv.edicts[1];
    me.origin = {-104, 0, 64.03125f};
    me.flags |= sh::kFlagOnGround;
    g.lo = {-512, -512, -64};
    g.hi = {512, 512, 960};
    g.cols = g.rows = 32;
    g.set.spacing = 32;
    const size_t cells = static_cast<size_t>(g.cols) * static_cast<size_t>(g.rows);
    const size_t at = static_cast<size_t>((node.x - g.lo.x) / 32) * static_cast<size_t>(g.rows) +
                      static_cast<size_t>((node.y - g.lo.y) / 32);
    g.col_first.assign(cells, 0);
    g.col_n.assign(cells, 0);
    g.col_n[at] = 1;
    for (size_t c = at + 1; c < cells; c++) g.col_first[c] = 1;
    sb::NavNode n;
    n.origin = node;
    g.nodes.push_back(n);
  }
  bool edge(sh::Vec3f& to) const { return sb::perch_edge(sb::BotView(*view), g, 1, to); }
};

}  // namespace

TEST(on_a_sill_with_no_node_at_his_feet_he_walks_off_its_nearest_edge) {
  Sill s;
  sh::Vec3f to;
  CHECK_MSG(s.edge(to), "stood on the sill for good: read perch_edge");
  CHECK_MSG(to.x >= -64 && to.x < -40, "over the edge at x " + std::to_string(to.x));
  sh::MoveCmd cmd;  // looking east, over it
  cmd.buttons = sh::kButtonJump;
  CHECK(sb::perch_keys(sb::BotView(*s.view), s.g, 1, cmd));
  CHECK(cmd.forward > 0 && (cmd.buttons & sh::kButtonJump) == 0);
}

TEST(where_the_graph_has_his_floor_or_the_fall_ends_badly_he_stays) {
  sh::Vec3f to;
  Sill known;
  known.g.nodes[0].origin.z = 60;  // about his own height
  CHECK(!known.edge(to));
  Sill hurt;
  hurt.g.harm.assign(1, 1);
  CHECK_MSG(!hurt.edge(to), "walked off onto a node marked as harm");
  Sill far;
  far.bench.sv.edicts[1].flags &= ~sh::kFlagOnGround;
  CHECK(!far.edge(to));
  Sill nowhere({300, 300, 24});  // no node near at all: lost, which the fighter sees to
  CHECK(!nowhere.edge(to));
}
