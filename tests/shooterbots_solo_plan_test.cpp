// A LEVEL'S STEPS AS TEXT (kits/shooterbots/solo_plan.hpp): what is read, what is refused and how.
//
// ge:summary Tests: a level's steps read from lines, a wrong word refused with its line
// ge:keywords test solo plan steps parse fault line lacks
// ge:skill shooterbots testing
#include "check.hpp"
#include "shooterbots/solo_plan.hpp"

namespace sb = ge::shooterbots;

TEST(steps_are_read_a_line_each_and_the_last_is_the_way_out) {
  sb::SoloPlan p;
  std::string error;
  CHECK_MSG(sb::solo_plan("# the gate\n"
                          "touch gate_near near 10 -20 30\n"
                          "\n"
                          "  work lever2 from 1 2 3   # through the bars\n"
                          "stand 5 6 7.5 stay 3\n"
                          "ride train1 to 100 200 300\n"
                          "slay chief later\n"
                          "rush\n"
                          "clear gate9\n",
                          &p, &error),
            error);
  CHECK(p.steps.size() == 8);
  CHECK(p.steps[0].what == sb::SoloDo::touch && p.steps[0].who == "gate_near");
  CHECK(p.steps[0].has_spot && p.steps[0].spot.y == -20 && p.steps[0].line == 2);
  CHECK(p.steps[1].has_from && !p.steps[1].has_spot && p.steps[1].from.z == 3);
  CHECK(p.steps[2].stay == 3 && p.steps[2].spot.z == 7.5f);
  CHECK(p.steps[3].what == sb::SoloDo::ride && p.steps[3].spot.x == 100);
  CHECK(p.steps[4].later);
  CHECK(p.steps[5].what == sb::SoloDo::mood && p.steps[5].mood == sb::SoloMood::rush);
  CHECK(p.steps[6].who == "gate9");
  CHECK(p.steps[7].what == sb::SoloDo::leave);
}

TEST(a_plan_with_nothing_in_it_is_the_way_out) {
  sb::SoloPlan p;
  std::string error;
  CHECK(sb::solo_plan("", &p, &error));
  CHECK(p.steps.size() == 1 && p.steps[0].what == sb::SoloDo::leave);
}

TEST(a_wrong_line_is_refused_by_its_number) {
  const struct {
    const char* text;
    const char* says;
  } wrong[] = {
      {"leave\nfly away", "line 2: no step is called 'fly'"},
      {"touch", "line 1: touch wants a name"},
      {"stand 1 2", "line 1: stand wants a place: x y z"},
      {"\nride train 1 2 3", "line 2: ride wants where it goes: to x y z"},
      {"work a near 1 2 c", "line 1: near wants a place: x y z"},
      {"touch a stay 3", "line 1: 'stay' says nothing after touch"},
      {"mood", "line 1: no step is called 'mood'"},
  };
  for (const auto& w : wrong) {
    sb::SoloPlan p;
    std::string error;
    CHECK(!sb::solo_plan(w.text, &p, &error));
    CHECK_MSG(error == w.says, error);
  }
}

TEST(names_the_level_does_not_have_are_told_before_it_is_played) {
  sb::SoloPlan p;
  std::string error;
  CHECK(sb::solo_plan("touch a\nwork b\ntouch door\nslay chief later\ntouch key7", &p, &error));
  sb::SoloThing things[3];
  things[0].name = "a";
  things[1].sort = "door";
  things[2].target = "b";
  const auto lacks = sb::solo_plan_lacks(p, things);
  CHECK(lacks.size() == 1 && lacks[0] == "line 5: key7");
}
