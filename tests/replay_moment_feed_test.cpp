// The moments of a match still being played (engine/replay/moment_feed.hpp): each handed out once,
// when its window is in and a run of kills can no longer grow; what the finished match is scanned
// to is what the feed ended with.
//
// ge:summary Tests: a live match's moments settle, grow and are handed out once
// ge:keywords test replay live moment-feed settled grow run handed-out
// ge:skill replay testing
// ge:test tests/replay_moment_feed_test.cpp
#include <span>
#include <vector>

#include "check.hpp"
#include "replay/moment_feed.hpp"

namespace gr = ge::replay;

namespace {

struct Kill {
  double t;
  int who;
};

// Three or more kills by one player, each within 6 s of the one before.
void find_runs(std::span<const Kill> kills, std::vector<gr::Highlight>& out) {
  for (size_t i = 0; i < kills.size(); i++) {
    std::vector<double> beats;
    bool first = true;
    for (size_t j = 0; j < kills.size(); j++) {
      if (kills[j].who != kills[i].who) continue;
      if (j < i && kills[i].t - kills[j].t <= 6) first = false;
      if (j < i) continue;
      if (!beats.empty() && kills[j].t - beats.back() > 6) break;
      beats.push_back(kills[j].t);
    }
    if (!first || beats.size() < 3) continue;
    gr::Highlight h =
        gr::highlight_at(beats.back(), static_cast<double>(beats.size()), kills[i].who, "run");
    h.since_s = beats.front();
    h.beats = beats;
    out.push_back(h);
  }
}

gr::MomentFeed<Kill> feed() {
  return {{{"run", "hot streak", 0xffffffffu, 3, 2, 1, 6}}, {{"run", find_runs}}};
}

}  // namespace

TEST(a_run_is_handed_out_once_when_it_can_grow_no_more) {
  gr::MomentFeed<Kill> f = feed();
  for (const double t : {10.0, 14.0, 19.0}) f.add({t, 1});
  f.step(19);
  CHECK(f.list().size() == 1);
  CHECK(f.take_settled().empty());
  f.add({24, 1});  // it grew
  f.step(24.5);
  f.step(29.9);
  CHECK(f.take_settled().empty());
  f.step(30);
  const std::vector<gr::Highlight> got = f.take_settled();
  CHECK(got.size() == 1);
  CHECK(got[0].weight == 4 && got[0].from_s == 7 && got[0].to_s == 26);
  CHECK((got[0].beats == std::vector<double>{10, 14, 19, 24}));
  f.add({40, 2});
  f.step(60);
  CHECK(f.take_settled().empty());
}

TEST(slow_kills_are_no_run_and_another_player_has_his_own) {
  gr::MomentFeed<Kill> f = feed();
  for (int i = 0; i < 10; i++) f.add({i * 60.0, 1});
  f.step(700);
  CHECK(f.list().empty());
  gr::MomentFeed<Kill> two = feed();
  for (const double t : {1.0, 2.0, 3.0}) {
    two.add({t, 1});
    two.add({t + 0.5, 2});
  }
  two.step(20);
  CHECK(two.take_settled().size() == 2);
}

TEST(the_end_of_the_match_settles_what_is_left_inside_it) {
  gr::MomentFeed<Kill> f = feed();
  for (const double t : {1.0, 2.0, 3.0}) f.add({t, 1});
  f.step(3.5);
  CHECK(f.take_settled().empty());
  f.step(3.5, true);
  const std::vector<gr::Highlight> got = f.take_settled();
  CHECK(got.size() == 1 && got[0].to_s == 3.5);
}
