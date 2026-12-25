// The dead pits (bot/brain/map_nav_pits.cpp): a small floor only falls lead to and nothing leads
// out of is marked as harm; one with a use, a lift, water or a way in on foot by it is not.
//
// ge:summary Tests: which pits with no way out are marked as harm
// ge:keywords test mark_dead_pits dead-pit pit fall trap harm campaign
// ge:skill shooterbots bots testing
#include <functional>
#include <vector>

#include "bot/brain/map_nav_parts.hpp"
#include "check.hpp"

namespace sb = ge::shooterbots;
namespace parts = ge::shooterbots::map_nav_parts;

namespace {

// The map's floor (0, 1) with a pit's two nodes (2, 3) `deep` under it, a fall from 1 to 2, and
// what `change` makes of them; how many nodes are marked.
struct Pit {
  std::vector<sb::NavNode> nodes;
  std::vector<std::vector<sb::NavLink>> links;
  std::vector<sb::NavBox> use;
  std::vector<uint8_t> trap{0, 0, 1, 1};
  void link(int from, int to, const std::function<void(sb::NavLink&)>& with = {}) {
    sb::NavLink l;
    l.to = to;
    if (with) with(l);
    links[static_cast<size_t>(from)].push_back(l);
  }
};

int64_t marked(float deep, const std::function<void(Pit&)>& change = {}) {
  Pit p;
  p.nodes.resize(4);
  p.links.resize(4);
  p.nodes[0].origin = {0, 0, 24};
  p.nodes[1].origin = {32, 0, 24};
  p.nodes[2].origin = {64, 0, 24 - deep};
  p.nodes[3].origin = {96, 0, 24 - deep};
  p.link(0, 1);
  p.link(1, 0);
  p.link(1, 2);
  p.link(2, 3);
  p.link(3, 2);
  if (change) change(p);
  sb::NavGraph g;
  g.nodes = p.nodes;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    g.nodes[n].first_link = static_cast<int32_t>(g.links.size());
    g.nodes[n].links = static_cast<int32_t>(p.links[n].size());
    g.links.insert(g.links.end(), p.links[n].begin(), p.links[n].end());
  }
  std::vector<uint8_t> harm(g.nodes.size(), 0);
  const int64_t n = parts::mark_dead_pits(g, p.trap, p.use, harm);
  CHECK(harm[0] == 0 && harm[1] == 0);
  CHECK(n == harm[2] + harm[3]);
  return n;
}

}  // namespace

TEST(a_pit_only_falls_lead_to_and_nothing_leads_out_of_is_harm) {
  CHECK(marked(270) == 2);
  CHECK(marked(32) == 0);  // a step down
}

TEST(a_pit_with_something_to_use_in_it_is_not) {
  CHECK(marked(270, [](Pit& p) { p.use.push_back({{100, -8, -240}, {130, 8, -200}}); }) == 0);
  CHECK(marked(270, [](Pit& p) { p.use.push_back({{100, -8, 40}, {130, 8, 80}}); }) ==
        2);  // far up
  CHECK(marked(270, [](Pit& p) { p.nodes[3].swim = true; }) == 0);
  CHECK(marked(270, [](Pit& p) { p.nodes[3].ride = 5; }) == 0);
  CHECK(marked(270, [](Pit& p) { p.link(3, 0, [](sb::NavLink& l) { l.teleport = true; }); }) == 0);
}

TEST(an_end_of_the_map_walked_down_into_is_not) {
  // A floor on the way there (4), a trap too, stepped down from the map's own: no pit.
  CHECK(marked(270, [](Pit& p) {
          sb::NavNode foot;
          foot.origin = {128, 0, -230};
          p.nodes.push_back(foot);
          p.links.emplace_back();
          p.trap.push_back(0);
          p.link(4, 3);
        }) == 0);
}

TEST(a_pit_beside_the_maps_floor_is_harm_though_no_fall_into_it_was_proven) {
  const auto cut = [](Pit& p) { p.links[1].pop_back(); };
  CHECK(marked(270, cut) == 2);
  CHECK(marked(270, [&](Pit& p) {
          cut(p);
          p.nodes[2].origin.x = 400;
          p.nodes[3].origin.x = 432;
        }) == 0);  // far from any
}
