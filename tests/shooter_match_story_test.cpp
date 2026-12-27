// A match's story (genres/shooter/match_story.hpp) and its timeline drawn.
//
// ge:summary Tests: lead changes held and swapped back, power runs, the moments kept, the timeline
// ge:keywords test match-story lead-change power-run moments timeline
// ge:skill shooter testing
#include "shooter/match_story.hpp"

#include <string>
#include <vector>

#include "check.hpp"
#include "shooter/match_timeline.hpp"

namespace gs = ge::shooter;

TEST(a_lead_is_a_moment_once_it_is_held) {
  gs::LeadWatch w;
  const auto look = [&](int red, int blue, double now) {
    w.look(std::vector<gs::LeadWatch::Side>{{"red", red}, {"blue", blue}}, now);
  };
  look(0, 0, 0);
  look(1, 0, 10);  // the first lead passes nobody
  look(1, 2, 20);  // swapped back at once: none
  look(3, 2, 25);
  look(3, 4, 40);  // held
  look(3, 6, 51);
  gs::MatchStory s;
  w.finish(s);
  CHECK(s.moments.size() == 1);
  CHECK(s.moments[0].at_s == 40 && s.moments[0].from_s == 35 && s.moments[0].who == "blue");
  CHECK_MSG(s.moments[0].what == "takes the lead 4-3", s.moments[0].what);
  CHECK(s.sides.size() == 2 && s.sides[0].name == "blue" && s.sides[0].scores.size() == 4);
}

TEST(a_power_run_is_a_bar_and_with_kills_a_moment) {
  gs::PowerRuns p;
  p.holds(3, "quad", 10);
  p.holds(3, nullptr, 11);  // out of sight, not lost
  p.holds(3, "quad", 12);
  p.holds(3, nullptr, 20);
  p.holds(1, "quad", 30);
  p.finish();
  CHECK(p.runs.size() == 2);
  gs::MatchStory s;
  s.sides = {{"red", {{0, 5}}}, {"blue", {{0, 3}}}};
  const std::vector<gs::StoryKill> kills{{11, 3, 0}, {12.5, 3, 1}, {12, 3, 3}, {30, 1, 3}};
  gs::tell_powers(
      p.runs, kills, [](int slot) { return std::string(slot == 3 ? "blue" : "red"); },
      [](int slot) { return "p" + std::to_string(slot); }, s);
  CHECK(s.powers.size() == 2 && s.powers[0].side == 1 && s.powers[1].side == 0);
  CHECK(s.moments.size() == 1 && s.moments[0].slot == 3);
  CHECK_MSG(s.moments[0].what == "quad, 2 kills", s.moments[0].what);
}

TEST(the_best_moments_are_kept_in_time_order) {
  gs::MatchStory s;
  for (int i = 0; i < 100; i++)
    s.moments.push_back({100.0 - i, 0, -1, static_cast<double>(i % 10), "", ""});
  gs::settle_moments(s);
  CHECK(s.moments.size() == static_cast<size_t>(gs::kMostMoments));
  for (size_t i = 0; i < s.moments.size(); i++) {
    CHECK(s.moments[i].worth >= 4);
    CHECK(i == 0 || s.moments[i - 1].at_s <= s.moments[i].at_s);
  }
}

TEST(a_timeline_is_drawn_once_a_score_has_changed) {
  gs::MatchStory s;
  s.length_s = 60;
  s.sides = {{"red", {{0, 0}}}};
  CHECK(!gs::has_timeline(s));
  s.sides[0].scores.push_back({30, 1});
  CHECK(gs::has_timeline(s));
}
