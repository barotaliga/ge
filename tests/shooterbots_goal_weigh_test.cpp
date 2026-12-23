// WHAT A GOAL GIVES AGAINST HOW LONG IT TAKES (kits/shooterbots/goal_weigh.hpp): near beats far and
// dear beats cheap; a goal behind a bar is remembered as the best there is no way to and lends its
// worth to what opens the bar, no more than that; the goal held is kept over one as good; one left
// alone is chosen by nobody until its time is up.
//
// ge:summary Tests: worth over way, an opener worth what lies behind, goals held and left alone
// ge:keywords test goal-weight opener barred best-unreachable leave-goal goal-hysteresis
// ge:skill shooterbots testing
#include "check.hpp"
#include "shooterbots/goal_weigh.hpp"

namespace sb = ge::shooterbots;

TEST(worth_counts_by_the_way_there) {
  sb::GoalWeigher w;
  w.offer({.id = 1, .worth = 100, .seconds = 20});
  w.offer({.id = 2, .worth = 50, .seconds = 2});
  w.offer({.id = 3, .worth = 0, .seconds = 0});
  CHECK(w.choose(0).goal == 2);
  w.begin();
  w.offer({.id = 1, .worth = 100, .seconds = 5});
  w.offer({.id = 2, .worth = 50, .seconds = 5});
  w.let_go();
  CHECK(w.choose(0).goal == 1);
  w.begin();
  CHECK(!w.choose(0));
}

TEST(what_opens_a_way_is_weighed_by_what_lies_behind_it) {
  sb::GoalWeigher w;
  const auto fill = [&](float behind, float work) {
    w.begin();
    w.let_go();
    w.offer({.id = 1, .worth = 20, .seconds = 5});
    w.offer({.id = 2, .worth = behind, .seconds = 8, .bar = 40, .past = 3});
    w.opener({.id = 9, .bar = 40, .seconds = 4, .work = work});
    w.opener({.id = 10, .bar = 41, .seconds = 1, .work = 0});  // nothing lies behind that one
  };
  fill(200, 5);
  sb::GoalChoice c = w.choose(0);
  CHECK(c.opener == 9);
  CHECK(c.goal == 2);
  CHECK(c.missed == 2);
  CHECK(c.missed_weight > c.weight);  // it would be better still with the way open

  fill(200, 200);  // too long a work
  c = w.choose(0);
  CHECK(c.opener == -1);
  CHECK(c.goal == 1);
  CHECK(c.missed == 2);

  fill(5, 5);  // too little behind
  CHECK(w.choose(0).goal == 1);
}

TEST(with_no_opener_the_best_there_is_no_way_to_is_only_remembered) {
  sb::GoalWeigher w;
  w.offer({.id = 2, .worth = 300, .seconds = 8, .bar = 40});
  const sb::GoalChoice c = w.choose(0);
  CHECK(!c);
  CHECK(c.missed == 2);
}

TEST(the_goal_held_is_kept_over_one_a_little_better) {
  sb::GoalWeigher w;
  w.offer({.id = 1, .worth = 100, .seconds = 7});
  CHECK(w.choose(0).goal == 1);
  w.offer({.id = 2, .worth = 110, .seconds = 7});
  CHECK(w.choose(1).goal == 1);
  w.offer({.id = 3, .worth = 200, .seconds = 7});
  CHECK(w.choose(2).goal == 3);
}

TEST(one_left_alone_waits_and_lends_nothing_to_an_opener) {
  sb::GoalWeigher w;
  w.offer({.id = 1, .worth = 20, .seconds = 5});
  w.offer({.id = 2, .worth = 200, .seconds = 8, .bar = 40});
  w.opener({.id = 9, .bar = 40, .seconds = 4});
  w.leave_goal(2, 30);
  CHECK(w.choose(10).goal == 1);
  CHECK(w.held().missed == -1);
  CHECK(w.choose(31).opener == 9);
  w.leave_opener(9, 60);
  CHECK(w.choose(32).opener == -1);
  CHECK(w.held().missed == 2);
  w.forget();
  CHECK(!w.opener_left(9, 33));
}

TEST(a_game_with_an_order_of_deeds_takes_the_way_off_the_worth) {
  sb::GoalWeigher w({.form = sb::GoalForm::less_way, .hold = 40, .most_left = 2});
  w.offer({.id = 1, .worth = 450, .seconds = 30});
  w.offer({.id = 2, .worth = 260, .seconds = 1});
  w.offer({.id = 3, .worth = 60, .seconds = 100});
  sb::GoalChoice c = w.choose(0);
  CHECK(c.goal == 1);
  CHECK(c.weight == 300);
  w.leave_goal(1, 25);
  w.leave_goal(2, 25);
  c = w.choose(1);
  CHECK(c.goal == 3);
  CHECK(c.weight == 1);  // far, yet better than none
  w.leave_goal(3, 25);   // a third: the first is taken again
  CHECK(w.choose(2).goal == 1);
}

TEST(an_opener_that_names_no_bar_has_a_share_of_the_worthiest_barred) {
  sb::GoalWeigher w({.form = sb::GoalForm::less_way, .hold = 40});
  w.offer({.id = 1, .worth = 60, .seconds = 2});
  w.offer({.id = 2, .worth = 320, .bar = 1});
  w.offer({.id = 3, .worth = 450, .bar = 1});
  w.opener({.id = 8, .bar = -1, .seconds = 1, .share = 0.7f});
  w.opener({.id = 9, .bar = -1, .seconds = 10, .share = 0.9f});
  const sb::GoalChoice c = w.choose(0);
  CHECK(c.opener == 9);
  CHECK(c.missed_worth == 450);
  CHECK(c.weight == 355);
  // Nothing barred: nobody opens anything.
  w.begin();
  w.let_go();
  w.offer({.id = 1, .worth = 60, .seconds = 2});
  w.opener({.id = 9, .bar = -1, .seconds = 1, .share = 0.9f});
  CHECK(w.choose(1).goal == 1);
}
