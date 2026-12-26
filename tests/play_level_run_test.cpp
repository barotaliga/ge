// A level played through with saves (engine/play/level_run.hpp): the shelf's choices one by one, a
// scripted game for each way a run ends, and the sample level held to its kept rows.
//
// ge:summary Tests of the level run: the shelf, every end, the goal's clock, the kept rows
// ge:keywords test level run saves shelf stuck death kept row reach sample level
// ge:skill testing agent-interface
#include <cstdint>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "check.hpp"
#include "play/level_report.hpp"
#include "play/level_run.hpp"
#include "play/sample_level.hpp"

using namespace ge::play;

namespace {

LevelSave save_at(double s, int goal = 0) {
  LevelSave out;
  out.at_s = s;
  out.goal = goal;
  return out;
}

TEST(a_save_is_due_in_a_quiet_moment) {
  SaveShelf shelf{SaveRules{}};
  CHECK(shelf.due(0, 0, 0.1));  // the first, whatever goes on
  shelf.put(save_at(0));
  CHECK(shelf.due(2, 10, 1));
  CHECK(!shelf.due(1, 10, 1));    // threatened a moment ago
  CHECK(!shelf.due(2, 9, 1));     // too soon
  CHECK(!shelf.due(2, 30, 0.4));  // hurt: rarer
  CHECK(shelf.due(2, 60, 0.4));
  CHECK(!shelf.due(99, 99, 0.2));  // dying: never
}

TEST(a_worn_save_is_given_up_and_the_first_never) {
  SaveShelf shelf{SaveRules{}};
  for (int i = 0; i < 6; i++) shelf.put(save_at(10 * i));
  for (int i = 1; i <= 4; i++) CHECK(shelf.after_death()->tries == i);
  CHECK(shelf.after_death()->at_s == 40.0);  // one back
  for (int i = 0; i < 3; i++) shelf.after_death();
  CHECK(shelf.after_death()->at_s == 20.0);  // two back from then on
  for (int i = 0; i < 200; i++) CHECK(shelf.after_death() != nullptr);
  CHECK(shelf.held().size() == 1);
  CHECK(shelf.held()[0].at_s == 0.0);
  // Further than ever: one back again.
  shelf.put(save_at(50, 1));
  shelf.put(save_at(60, 1));
  for (int i = 0; i < 4; i++) shelf.after_death();
  CHECK(shelf.after_death()->at_s == 50.0);
}

TEST(a_stuck_goal_gives_up_what_was_saved_in_it) {
  SaveShelf shelf{SaveRules{}};
  for (int i = 0; i < 6; i++) shelf.put(save_at(10 * i));
  CHECK(shelf.before_goal(25)->at_s == 20.0);
  CHECK(shelf.given_up() == 3);
  CHECK(shelf.drop_newest());
  CHECK(shelf.drop_newest());
  CHECK(!shelf.drop_newest());
  CHECK(shelf.after_death() == nullptr);
}

TEST(a_full_shelf_thins_the_old) {
  SaveRules rules;
  rules.most = 6;
  rules.latest = 3;
  SaveShelf shelf{rules};
  for (int i = 0; i < 40; i++) shelf.put(save_at(10 * i));
  CHECK(shelf.held().size() == 6);
  CHECK(shelf.held().front().at_s == 0.0);
  CHECK(shelf.held()[3].at_s == 370.0);
  CHECK(shelf.held()[5].at_s == 390.0);
  CHECK(shelf.held()[1].at_s > 0 && shelf.held()[1].at_s < shelf.held()[2].at_s);
}

// One second a beat; what happens is set by the fields.
class Scripted : public LevelGame {
 public:
  struct Clock : Kept {
    double s = 0;
  };
  double s = 0;
  double dies_at = 1e9, leaves_at = 1e9, progress_every = 0;
  double scene_from = 1e9, scene_to = 1e9;
  bool frozen = false, refuses = false;
  mutable bool deny_keep = false;
  std::string fault;
  std::vector<double> waits;

  void beat() override {
    if (!frozen) s++;
  }
  Standing standing() const override {
    Standing now;
    now.level_s = s;
    now.alive = s < dies_at;
    now.left = s >= leaves_at;
    now.held = s > scene_from && s <= scene_to;
    now.goals = 1;
    now.progress = progress_every > 0 ? static_cast<int>(s / progress_every) : 0;
    now.fault = fault;
    return now;
  }
  void trail(Trail& t) const override { t.add(s); }
  std::shared_ptr<const Kept> keep() const override {
    if (deny_keep) return nullptr;
    auto c = std::make_shared<Clock>();
    c->s = s;
    return c;
  }
  bool go_back(const Kept& kept, double wait_s) override {
    if (refuses) return false;
    s = static_cast<const Clock&>(kept).s;
    waits.push_back(wait_s);
    return true;
  }
};

TEST(every_end_has_its_reason) {
  {
    Scripted g;
    g.leaves_at = 500;
    g.progress_every = 100;
    const LevelResult r = play_level(g, {});
    CHECK(r.end == LevelEnd::left);
    CHECK(r.beats == 500);
    CHECK(r.why.empty());
  }
  {
    Scripted g;  // nothing ever happens
    const LevelResult r = play_level(g, {});
    CHECK(r.end == LevelEnd::stuck);
    CHECK(r.stuck == 3);
    CHECK(r.returns == 2);
  }
  {
    Scripted g;
    g.scene_from = 100;
    g.scene_to = 400;  // he is held: not his fault
    g.leaves_at = 500;
    CHECK(play_level(g, {}).end == LevelEnd::left);
  }
  {
    Scripted g;
    g.progress_every = 100;
    CHECK(play_level(g, {}).end == LevelEnd::no_time);
  }
  {
    Scripted g;
    g.dies_at = 35;
    LevelRules rules;
    rules.most_returns = 50;
    const LevelResult r = play_level(g, rules);
    CHECK(r.end == LevelEnd::no_returns);
    CHECK(r.returns == 50);
    CHECK(r.deaths.size() == 51);
    CHECK(r.why.find("51 of 51 deaths at goal 0") != std::string::npos);
    CHECK_BITS(g.waits[0], 0.9);  // longer each time the same save is used
    CHECK_BITS(g.waits[1], 1.8);
  }
  {
    Scripted g;  // dies early every time: only what is played tells that he gets nowhere
    g.dies_at = 35;
    g.progress_every = 10;
    LevelRules rules;
    rules.goal_played_s = 400;
    const LevelResult r = play_level(g, rules);
    CHECK(r.end == LevelEnd::stuck);
    CHECK(r.stuck == 3);
    CHECK(r.played_s > 1200 && r.played_s < 1400);
    CHECK(r.why.find("deaths at goal 0") != std::string::npos);
  }
  {
    Scripted g;  // slow, but always something new
    g.leaves_at = 1700;
    g.progress_every = 200;
    LevelRules rules;
    rules.goal_played_s = 210;
    CHECK(play_level(g, rules).end == LevelEnd::left);
  }
  {
    Scripted g;
    g.dies_at = 35;
    g.refuses = true;
    CHECK(play_level(g, {}).end == LevelEnd::no_save);
  }
  {
    Scripted g;
    g.dies_at = 35;
    g.deny_keep = true;
    CHECK(play_level(g, {}).end == LevelEnd::no_save);
  }
  {
    Scripted g;
    g.frozen = true;
    CHECK(play_level(g, {}).end == LevelEnd::frozen);
  }
  {
    Scripted g;
    g.fault = "the level has no lift";
    const LevelResult r = play_level(g, {});
    CHECK(r.end == LevelEnd::fault);
    CHECK(r.why.find("no lift") != std::string::npos && r.why.find("next:") != std::string::npos);
  }
  {
    Scripted g;  // begins only at its start
    const LevelStart start;
    LevelRules rules;
    rules.start = &start;
    CHECK(play_level(g, rules).end == LevelEnd::fault);
  }
}

LevelResult sample(const std::string& plan, int skill, const LevelRules& rules = {}) {
  SampleLevel game(sample_level_map(), plan, skill, 7);
  return play_level(game, rules);
}

// On a meant change of the rules the failure prints the new row.
TEST(the_sample_level_ends_at_every_skill_as_kept) {
  std::ifstream in(ge::test::root_path("tests/golden/play_level_run.txt"));
  std::string line;
  int skill = 0;
  while (std::getline(in, line)) {
    const std::optional<LevelRow> kept = read_level_row(line);
    if (!kept) continue;
    const LevelResult r = sample("abE", skill);
    CHECK(r.end == LevelEnd::left);
    const std::optional<LevelRow> now = level_row("skill-" + std::to_string(skill), r);
    CHECK(now.has_value());
    if (!now) continue;
    CHECK_MSG(to_text(*now) == line,
              "kept " + line + "\n  now " + to_text(*now) + "\n  " + hold_level(*kept, *now).text);
    skill++;
  }
  CHECK(skill == 4);
}

TEST(a_plan_that_forgets_a_switch_is_told_which) {
  const LevelResult r = sample("bE", 0);
  CHECK(r.end == LevelEnd::stuck);
  CHECK(r.why.find("door A shuts off 2, opened by switch a") != std::string::npos);
  const std::vector<ReachPlace> places = by_way(r.reach);
  CHECK(places[0].name == "switch a");
  CHECK(places[1].name == "exit");
  CHECK(places[1].shut_by.size() == 2);
  CHECK(places[1].shut_by[0] == "door A");
  CHECK(sample("acE", 0).end == LevelEnd::fault);
}

TEST(a_run_from_part_of_the_way_is_not_kept) {
  const LevelStart start{2, {17.5 * 64, 9.5 * 64, 0}};
  LevelRules rules;
  rules.start = &start;
  const LevelResult r = sample("abE", 1, rules);
  CHECK(r.end == LevelEnd::left);
  CHECK(!r.whole);
  CHECK(!level_row("x", r).has_value());
  const LevelStart wall{0, {0, 0, 0}};
  rules.start = &wall;
  CHECK(sample("abE", 1, rules).end == LevelEnd::fault);
}

TEST(a_moved_run_is_told_from_a_broken_one) {
  const auto row = [](const std::string& line) {
    return read_level_row(line).value_or(LevelRow{});
  };
  const LevelRow kept = row("lab.2 left 3 900 00000000000000aa 0:01 1:02 2:03");
  LevelRow now = kept;
  CHECK(hold_level(kept, now).hold == Hold::same);
  now.trail++;
  now.marks[1].second++;
  Held held = hold_level(kept, now);
  CHECK(held.hold == Hold::moved);
  CHECK(held.parted == 1);
  now.left = false;
  now.end = "stuck";
  CHECK(hold_level(kept, now).hold == Hold::broken);
  CHECK(hold_level(now, kept).hold == Hold::mended);
  CHECK(to_text(row(to_text(kept))) == to_text(kept));
  CHECK(!read_level_row("# a comment line of words").has_value());
  CHECK(!read_level_row("lab.2 left three 900 aa").has_value());
}

}  // namespace
