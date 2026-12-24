// A map's chart (bot/brain/way_chart.hpp): a line read as a stop or told as a fault, a stop named
// for the plan's own step nearest its point, a place given a step of its own, the first stop not
// done taken only once a route leads there, and every chart compiled in read without a fault.
//
// ge:summary Tests a campaign map's chart: its lines, its stops as steps, the built-in ones
// ge:keywords test way_chart chart waypoint campaign buttons exit built_in_ways
// ge:skill shooterbots bots testing
#include "bot/brain/way_chart.hpp"

#include <memory>
#include <string>
#include <vector>

#include "bot/brain/fighter.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/way_book.hpp"
#include "bot/brain/way_parts.hpp"
#include "check.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

sb::WayStep step(sb::WayKind kind, sh::Vec3f at, int32_t node) {
  sb::WayStep st;
  st.kind = kind;
  st.lo = at - sh::Vec3f{8, 8, 8};
  st.hi = at + sh::Vec3f{8, 8, 8};
  st.node = node;
  return st;
}

// Three floor nodes in a row, 0 -> 1 -> 2.
void row(sb::MapNav& nav) {
  sb::NavGraph& g = nav.graph;
  for (int k = 0; k < 3; k++) {
    sb::NavNode n;
    n.origin = {static_cast<float>(k) * 200, 0, 24};
    g.nodes.push_back(n);
  }
  const sb::NavExtraLink links[] = {{0, 1, sb::NavKind::walk, 1}, {1, 2, sb::NavKind::walk, 1}};
  sb::nav_add_links(g, links);
}

}  // namespace

TEST(a_chart_line_is_a_stop_or_a_fault_that_names_it) {
  std::vector<std::string> faults;
  const std::vector<sb::ChartStop> stops = sb::way_chart_read(
      "# the way\nbutton 1 -2 3  # opens the door\n\nlever 1 2 3\ngo 4 5\nexit 7 8 9 10\n"
      "go 4 5 6\n",
      faults);
  CHECK(stops.size() == 2);
  CHECK(stops[0].kind == sb::WayKind::button && !stops[0].place && stops[0].line == 2);
  CHECK(stops[0].at.y == -2);
  CHECK(stops[1].place && stops[1].at.z == 6);
  CHECK(faults.size() == 3);
  CHECK(faults[0].find("line 4") == 0 && faults[0].find("'lever'") != std::string::npos);
}

TEST(a_stop_is_the_plans_own_step_by_it_and_a_place_one_of_its_own) {
  auto nav = std::make_unique<sb::MapNav>();
  row(*nav);
  auto f = std::make_unique<sb::Fighter>();
  auto w = std::make_unique<sb::WayThrough>();
  w->steps = {step(sb::WayKind::trigger, {0, 0, 24}, 0),
              step(sb::WayKind::trigger, {400, 0, 24}, 2)};
  std::vector<std::string> faults;
  sb::way_chart_apply(*w, *f, *nav, sb::way_chart_read("trigger 390 10 24\ngo 210 0 24", faults));
  CHECK(w->chart.size() == 2);
  CHECK(w->chart[0] == 1);
  CHECK(w->chart[1] == 2 && w->steps.size() == 3 && w->steps[2].node == 1);
  CHECK(sb::way_chart_line(*f, w->steps[2]) == "go 210 0 24");
  // The first not done, once a route leads there.
  sb::way_parts::reach_past(nav->graph, 0, {}, std::vector<int32_t>(3, -1), {}, w->search);
  CHECK(sb::way_chart_step(*w, *f, 1) == 1);
  w->steps[1].done = true;
  CHECK(sb::way_chart_step(*w, *f, 1) == 2);
  sb::way_parts::reach_past(nav->graph, 2, {}, std::vector<int32_t>(3, -1), {}, w->search);
  CHECK(sb::way_chart_step(*w, *f, 1) == -1);  // (the row leads one way)
}

// e1m4's chart ends at the secret level's exit; a run of the whole episode leaves that one alone.
TEST(an_exit_the_run_leaves_alone_is_no_place_to_walk_to) {
  auto nav = std::make_unique<sb::MapNav>();
  row(*nav);
  auto f = std::make_unique<sb::Fighter>();
  auto w = std::make_unique<sb::WayThrough>();
  w->steps = {step(sb::WayKind::trigger, {0, 0, 24}, 0), step(sb::WayKind::exit, {4000, 0, 24}, 2)};
  std::vector<std::string> faults;
  sb::way_chart_apply(*w, *f, *nav, sb::way_chart_read("trigger 0 0 24\nexit 400 0 24", faults));
  CHECK(w->chart.size() == 1 && w->chart[0] == 0);
  CHECK(w->steps.size() == 2);
}

TEST(a_door_shut_again_that_leads_nowhere_is_opened_anew_only_so_often) {
  auto nav = std::make_unique<sb::MapNav>();
  row(*nav);
  auto f = std::make_unique<sb::Fighter>();
  f->button_spots.resize(1);
  f->button_spots[0].in_time = true;
  auto w = std::make_unique<sb::WayThrough>();
  // From node 1: the timed door's button by him, the stop behind him where no way leads.
  w->steps = {step(sb::WayKind::button, {200, 0, 24}, 1),
              step(sb::WayKind::trigger, {0, 0, 24}, 0)};
  w->steps[0].button = 0;
  w->steps[0].ever = true;
  w->chart = {0, 1};
  sb::way_parts::reach_past(nav->graph, 1, {}, std::vector<int32_t>(3, -1), {}, w->search);
  const auto nowhere = [](int, int32_t) { return false; };
  int opened = 0;
  for (int k = 0; k < 10; k++) {
    if (sb::way_chart_step(*w, *f, k, nowhere) != 0) break;
    CHECK(sb::way_chart_step(*w, *f, k, nowhere) == 0);  // gone for till it is done
    w->steps[0].ever = true;
    opened++;
  }
  CHECK(opened > 0 && opened < 10);
  // The way there behind that door: opened as often as it shuts.
  CHECK(sb::way_chart_step(*w, *f, 20, [](int, int32_t) { return true; }) == 0);
}

TEST(a_field_back_on_before_a_stop_is_turned_off_again) {
  auto nav = std::make_unique<sb::MapNav>();
  row(*nav);
  auto f = std::make_unique<sb::Fighter>();
  f->button_spots.resize(1);
  auto w = std::make_unique<sb::WayThrough>();
  w->steps = {step(sb::WayKind::button, {0, 0, 24}, 0), step(sb::WayKind::key, {400, 0, 24}, 2)};
  w->steps[0].button = 0;
  w->steps[0].ever = true;  // pressed once, and the field is on again: neither done nor reached
  w->chart = {0, 1};
  sb::way_parts::reach_past(nav->graph, 0, {}, std::vector<int32_t>(3, -1), {}, w->search);
  w->steps[1].node = -1;
  CHECK(sb::way_chart_step(*w, *f, 1) == -1);  // a lift's button is not gone back to
  w->steps[0].flips = true;
  CHECK(sb::way_chart_step(*w, *f, 1) == 0);
  CHECK(!w->steps[0].ever);
}

TEST(a_way_out_the_plan_leaves_by_another_step_is_no_stop) {
  auto nav = std::make_unique<sb::MapNav>();
  row(*nav);
  auto f = std::make_unique<sb::Fighter>();
  auto w = std::make_unique<sb::WayThrough>();
  w->steps = {step(sb::WayKind::trigger, {200, 0, 24}, 1)};
  w->steps[0].leaves = true;  // the strip that carries him out, on a map come back to
  std::vector<std::string> faults;
  sb::way_chart_apply(*w, *f, *nav, sb::way_chart_read("trigger 200 0 24\nexit 200 0 900", faults));
  CHECK(w->steps.size() == 1 && w->chart == std::vector<int>{0});
  sb::way_parts::reach_past(nav->graph, 0, {}, std::vector<int32_t>(3, -1), {}, w->search);
  CHECK(sb::way_chart_step(*w, *f, 1) == -1);  // taken last, by the plan
}

TEST(every_chart_compiled_in_reads_without_a_fault) {
  CHECK(!sb::built_in_ways().empty());
  for (const sb::BuiltInWay& way : sb::built_in_ways()) {
    std::vector<std::string> faults;
    const auto stops = sb::way_chart_read(sb::built_in_way(way.game, way.map), faults);
    const std::string name = std::string(way.game) + "/" + way.map + ".way: ";
    CHECK_MSG(faults.empty(), (name + (faults.empty() ? "" : faults[0])).c_str());
    CHECK_MSG(!stops.empty(), (name + "no stop").c_str());
  }
}
