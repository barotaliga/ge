// The step off a shot's line (bot/brain/shot_dodge.hpp): a rocket coming at him in his view is
// watched a moment, then he steps across its course to the side he is on already, and holds the
// step until it has gone by; on his way somewhere he goes on as near that way as clears it. One
// that misses him, one behind his back and one behind a wall move nobody. A grenade come to rest
// within its blast of him is run from until its fuse is out.
//
// ge:summary Tests the sidestep off a shot in view: when, to which side, and when not
// ge:keywords test shot_dodge shot_pass sidestep incoming rocket projectile
// ge:skill shooterbots bots testing
#include "bot/brain/shot_dodge.hpp"

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/fighter.hpp"
#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter_loop_bench.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace lb = ge::test::loop;

namespace {

struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{"", "rocket", "gib", "nail", "barrel"}, sounds{""};
  std::string map_name = "test";
};

constexpr double kFrame_s = 0.0139;

// Him at the origin looking east, on an open floor or with a wall between him and the shot.
struct Floor {
  lb::Bench bench;
  std::unique_ptr<View> view;
  std::unique_ptr<sb::Fighter> f = std::make_unique<sb::Fighter>();
  sb::BotArsenal arsenal;
  int shot = 0;
  explicit Floor(bool walled = false) {
    std::vector<sh::Brush> brushes{lb::box({-1024, -1024, -64}, {1024, 1024, 0})};
    if (walled) brushes.push_back(lb::box({200, -200, 0}, {216, 200, 128}));
    bench.start(brushes);
    shot = sh::spawn_edict(bench.sv);
    view = std::make_unique<View>(bench.sv);
    view->world.entities.resize(static_cast<size_t>(bench.sv.num_edicts));
    sh::WorldEntity& me = view->world.entities[1];
    me.free = false;
    me.origin = {0, 0, 24};
    me.flags = sh::kFlagOnGround;
    arsenal.shot_room = [](std::string_view model) {
      return model == "rocket" ? 110.f : model == "nail" ? 28.f : 0.f;
    };
    arsenal.burst_room = [](std::string_view model) { return model == "barrel" ? 190.f : 0.f; };
    f->arsenal = &arsenal;
    f->features.set(sb::Feature::shotdodge, true);
    f->bot.senses.set.view_height = 22;
  }
  // A shot from `from` at `speed` along `course`, `seconds` of it; his keys at the last command.
  sh::MoveCmd fly(sh::Vec3f from, sh::Vec3f course, double seconds, int model = 1,
                  sh::MoveCmd keys = {}) {
    sh::MoveCmd cmd;
    sh::WorldEntity& w = view->world.entities[static_cast<size_t>(shot)];
    w.free = false;
    w.modelindex = model;
    for (int i = 0; i * kFrame_s < seconds; i++) {
      w.origin = from + course * static_cast<float>(i * kFrame_s);
      cmd = keys;
      sb::shot_dodge(*f, sb::BotView(*view), 1, 5 + i * kFrame_s, cmd);
    }
    return cmd;
  }
};

}  // namespace

TEST(a_shot_passes_where_its_course_and_his_run_say) {
  const sb::ShotPass p = sb::shot_pass({600, 30, 24}, {-600, 0, 0}, {0, 0, 24}, {});
  CHECK(std::fabs(p.in_s - 1) < 1e-3);
  CHECK(std::fabs(p.off.y + 30) < 1e-2);
  CHECK(sb::shot_pass({600, 0, 24}, {600, 0, 0}, {0, 0, 24}, {}).in_s < 0);  // flying off
}

TEST(a_rocket_in_view_is_stepped_out_of_after_a_moment_to_the_side_he_is_on) {
  {
    Floor h;
    CHECK(h.fly({700, 10, 40}, {-600, 0, 0}, 0.15).side == 0);  // not seen for long enough
  }
  {
    Floor h;  // its line passes to his left (+y): he goes right
    const sh::MoveCmd cmd = h.fly({700, 10, 40}, {-600, 0, 0}, 0.5);
    CHECK_MSG(cmd.side > 0 && cmd.forward == 0,
              "side " + std::to_string(cmd.side) + " forward " + std::to_string(cmd.forward));
    CHECK(h.f->stats.shots_dodged == 1);
  }
  {
    Floor h;
    CHECK(h.fly({700, -10, 40}, {-600, 0, 0}, 0.5).side < 0);
  }
}

TEST(on_his_way_he_steps_out_of_it_the_way_he_goes) {
  sh::MoveCmd left;
  left.side = -400;
  {
    Floor h;  // its line passes to his left: he is on his way over it, and clear in time
    const sh::MoveCmd cmd = h.fly({700, 10, 40}, {-600, 0, 0}, 0.5, 1, left);
    CHECK_MSG(cmd.side < 0 && h.f->stats.shots_dodged == 1, "side " + std::to_string(cmd.side));
  }
  {
    Floor h;  // straight at it: aside, not back
    sh::MoveCmd on;
    on.forward = 400;
    const sh::MoveCmd cmd = h.fly({700, 10, 40}, {-600, 0, 0}, 0.5, 1, on);
    CHECK_MSG(cmd.side != 0 && cmd.forward >= 0,
              "side " + std::to_string(cmd.side) + " forward " + std::to_string(cmd.forward));
  }
}

TEST(a_barrel_beside_him_is_left_while_a_monster_has_him_in_sight) {
  const auto beside = [](bool campaign, bool seen, sh::Vec3f at) {
    Floor h;
    h.f->range_fall = campaign;
    h.f->bot.target = 9;
    sb::Contact k;
    k.ent = 9, k.visible = seen;
    h.f->bot.senses.contacts.push_back(k);
    return h.fly(at, {}, 0.05, 4);
  };
  CHECK(beside(true, true, {60, 0, 24}).forward < 0);  // before him: he backs off
  CHECK(beside(true, true, {0, 60, 24}).side > 0);     // at his left: he goes right
  CHECK(beside(true, true, {250, 0, 24}).forward == 0);
  CHECK(beside(true, false, {60, 0, 24}).forward == 0);  // no fight: his way may lead past it
  CHECK(beside(false, true, {60, 0, 24}).forward == 0);
}

TEST(a_shot_that_misses_is_unseen_or_is_no_shot_moves_nobody) {
  {
    Floor h;
    CHECK(h.fly({700, 300, 40}, {-600, 0, 0}, 0.5).side == 0);  // wide of him
  }
  {
    Floor h;
    const sh::MoveCmd cmd = h.fly({-700, 10, 40}, {600, 0, 0}, 0.5);  // behind his back
    CHECK(cmd.side == 0 && cmd.forward == 0);
  }
  {
    Floor h(true);
    CHECK(h.fly({700, 10, 40}, {-600, 0, 0}, 0.5).side == 0);  // behind the wall
  }
  {
    Floor h;
    CHECK(h.fly({700, 10, 40}, {-600, 0, 0}, 0.5, 2).side == 0);  // a gib
  }
}

TEST(his_own_grenade_is_not_run_on_after_while_it_flies) {
  // Thrown from his hand and 150 off after half a second, still bouncing: his run after it takes
  // him to where it bursts. One that somebody else threw is only a lob going away from him.
  for (const bool own : {true, false}) {
    Floor h;
    h.view->world.entities[1].velocity = {320, 0, 0};
    const sh::MoveCmd cmd = h.fly({own ? 20.f : 100.f, 0, 24}, {250, 0, 0}, 0.5);
    CHECK_MSG(
        own ? cmd.forward < 0 : cmd.forward == 0,
        std::string(own ? "his own" : "another's") + ": forward " + std::to_string(cmd.forward));
  }
}

TEST(a_grenade_at_rest_by_him_is_run_from_and_a_far_one_is_let_lie) {
  {
    Floor h;  // before him: he backs off it
    const sh::MoveCmd cmd = h.fly({60, 0, 4}, {}, 0.5);
    CHECK_MSG(cmd.forward < 0 && cmd.side == 0,
              "side " + std::to_string(cmd.side) + " forward " + std::to_string(cmd.forward));
  }
  {
    Floor h;
    CHECK(h.fly({60, 0, 4}, {}, 0.15).forward == 0);  // not seen for long enough
  }
  {
    Floor h;
    CHECK(h.fly({200, 0, 4}, {}, 0.5).forward == 0);  // its blast does not reach him
  }
  {
    Floor h;
    h.f->range_fall = true;
    h.f->blast_near = 240;  // a campaign, the quad on him: the edge of it is enough
    CHECK(h.fly({200, 0, 4}, {}, 0.5).forward < 0);
  }
}

TEST(a_trap_s_nails_are_stepped_out_of_once_one_has_struck_him) {
  const auto steps = [](bool campaign, bool struck) {
    Floor r;
    r.f->range_fall = campaign;
    if (struck) r.f->blow_from_t = 4.5;
    const sh::MoveCmd cmd = r.fly({-240, 0, 30}, {500, 0, 0}, 0.4, 3);  // from behind him
    return cmd.forward != 0 || cmd.side != 0;
  };
  CHECK_MSG(steps(true, true), "he stands in the line of a trap that has just struck him");
  CHECK(!steps(true, false));  // nothing told him of it
  CHECK(!steps(false, true));  // a match: a player's nails are the fight's
}

TEST(a_shot_past_a_barrel_may_meet_it_beside_the_line_or_behind_the_target) {
  const sh::Vec3f eye{0, 0, 22}, foe{200, 0, 0};
  CHECK(sb::near_shot(eye, foe, {150, 30, 0}, 48));
  CHECK(sb::near_shot(eye, foe, {300, 20, -10}, 48));  // a miss flies on into it
  CHECK(!sb::near_shot(eye, foe, {150, 90, 0}, 48));
  CHECK(!sb::near_shot(eye, foe, {-40, 0, 0}, 48));  // behind him
  CHECK(!sb::near_shot(eye, eye, {10, 0, 0}, 48));
}

TEST(among_barrels_on_several_sides_he_steps_where_they_reach_him_least) {
  Floor h;
  std::vector<int> barrels{h.shot};
  for (int i = 0; i < 2; i++) barrels.push_back(sh::spawn_edict(h.bench.sv));
  h.view->world.entities.resize(static_cast<size_t>(h.bench.sv.num_edicts));
  // Two ahead to the left and right, one close behind him: the pushes all but cancel out.
  const sh::Vec3f at[] = {{70, 70, 24}, {70, -70, 24}, {-60, 0, 24}};
  for (size_t i = 0; i < barrels.size(); i++) {
    sh::WorldEntity& w = h.view->world.entities[static_cast<size_t>(barrels[i])];
    w.free = false;
    w.modelindex = 4;
    w.origin = at[i];
  }
  sh::MoveCmd cmd;
  CHECK(sb::step_off_bursts(*h.f, sb::BotView(*h.view), 1, cmd));
  // Back and to a side, past the one behind him.
  CHECK_MSG(cmd.side != 0, "forward " + std::to_string(cmd.forward));
  // None about: nothing to step off.
  for (const int b : barrels) h.view->world.entities[static_cast<size_t>(b)].free = true;
  CHECK(!sb::step_off_bursts(*h.f, sb::BotView(*h.view), 1, cmd));
}

TEST(what_stands_behind_a_barrel_is_shot_at_from_out_of_its_blast) {
  Floor h;
  sh::WorldEntity& w = h.view->world.entities[static_cast<size_t>(h.shot)];
  w.free = false;
  w.modelindex = 4;
  bool near = false;
  const auto before = [&](float x, float y) {
    w.origin = {x, y, 24};
    return sb::burst_before(*h.f, sb::BotView(*h.view), 1, {0, 0, 46}, {400, 0, 40}, near);
  };
  CHECK(before(100, 10) && near);
  CHECK(before(300, 10) && !near);
  CHECK(!before(100, 90) && !near);
}
