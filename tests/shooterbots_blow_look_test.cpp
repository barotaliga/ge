// The turn to a hit from someone he does not see (bot/brain/blow_look.hpp): a blow from behind or
// beside him has a bearing to look down; one from before him, from under him or from straight over
// him has none, and an aim in hand is not taken from him.
//
// ge:summary Tests the turn to an unseen hit: which blows have a bearing, when the look is set
// ge:keywords test blow-kick blow_spot view-kick
// ge:keywords test blow_look blow_bearing blowlook hit behind turn damage-direction
// ge:skill shooterbots bots testing
#include "bot/brain/blow_look.hpp"

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/fighter.hpp"
#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter_loop_bench.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
namespace lb = ge::test::loop;

namespace {

struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

}  // namespace

TEST(a_hit_from_behind_or_beside_has_a_bearing_and_one_from_in_view_has_none) {
  const sh::Vec3f self{100, 100, 24};
  sh::Vec3f at;
  CHECK(sb::blow_bearing(self, 0, {-200, 100, 24}, at));  // behind him
  CHECK(at.x < self.x - 100);
  CHECK(sb::blow_bearing(self, 0, {100, 400, 60}, at));  // to his left, a step up
  CHECK(at.y > self.y + 100);
  CHECK(!sb::blow_bearing(self, 0, {500, 150, 24}, at));  // what he looks at already
  // A view turned round and round is the same view.
  CHECK(!sb::blow_bearing(self, 720, {500, 150, 24}, at));
  CHECK(!sb::blow_bearing(self, 0, {98, 100, 0}, at));    // a blast at his feet
  CHECK(!sb::blow_bearing(self, 0, {60, 100, 400}, at));  // from over his head
}

TEST(the_look_at_a_hit_waits_a_moment_ends_and_leaves_an_aim_alone) {
  lb::Bench bench;
  bench.start({lb::box({-512, -512, -512}, {512, 512, -24})});
  View view(bench.sv);
  view.world.entities.resize(static_cast<size_t>(bench.sv.num_edicts) + 1);
  auto f = std::make_unique<sb::Fighter>();
  f->blow_at = {-200, 0, 22};
  f->blow_from_t = 5.2;
  f->blow_until = 6;
  const auto looks = [&](double t) {
    f->bot.look = false;
    sb::blow_look(*f, sb::BotView(view), 1, t);
    return f->bot.look;
  };
  CHECK(!looks(5.1));  // not felt yet
  CHECK(looks(5.3));
  CHECK(f->bot.look_at.x == -200);
  CHECK(!looks(6.1));  // looked long enough
  // The boss he cannot hurt is looked at whenever nothing else is.
  f->eyes_on = bench.sv.num_edicts - 1;
  sh::WorldEntity& boss = view.world.entities[static_cast<size_t>(f->eyes_on)];
  boss.free = false;
  boss.modelindex = 1;
  boss.origin = {300, 0, 0};
  CHECK(looks(6.1));
  CHECK(f->bot.look_at.x == 300);
  boss.free = true;  // dead and gone
  CHECK(!looks(6.1));
  f->bot.aiming = true;
  CHECK(!looks(5.3));  // he has someone in his sights
}

TEST(a_hit_by_what_is_gone_turns_him_all_round_and_a_hard_landing_does_not) {
  lb::Bench bench;
  bench.start({lb::box({-512, -512, -512}, {512, 512, -24})});
  View view(bench.sv);
  view.world.entities.resize(static_cast<size_t>(bench.sv.num_edicts) + 1);
  auto f = std::make_unique<sb::Fighter>();
  f->features.set(sb::Feature::blowlook, true);
  sh::WorldEntity& him = view.world.entities[1];
  him.velocity = {0, 0, -600};
  sb::blow_note(*f, sb::BotView(view), 1, 5);
  him.velocity = {};
  f->hurt_from = {{0, 0, 0}};
  sb::blow_note(*f, sb::BotView(view), 1, 5.1);
  CHECK(f->blow_until < 0);
  sb::blow_note(*f, sb::BotView(view), 1, 8);
  // Turned a third at a time, back to where he looked: one behind him to either side comes in view.
  bool left = false, right = false, ahead = false;
  for (int i = 0; i < 26; i++) {
    sb::blow_look(*f, sb::BotView(view), 1, 8.2 + 0.05 * i);
    const sh::Vec3f to = f->bot.look_at - him.origin;
    left |= to.x < -50 && to.y > 100;
    right |= to.x < -50 && to.y < -100;
    ahead |= to.x > 200;
  }
  CHECK(left);
  CHECK(right);
  CHECK(ahead);
}

TEST(the_side_of_a_blow_is_read_off_the_kick_of_his_view) {
  sb::BlowKick blow;
  const sh::Vec3f self{100, 100, 24}, still;
  sh::Vec3f from;
  CHECK(!blow.read(100, self, still, 0, {0, 0, 0}, from));
  // Looking east: hit from the south, his view rolls right; from the west, it is thrown forward.
  CHECK(blow.read(97, self, still, 0, {0, 0, 1.5f}, from));
  CHECK(from.y < self.y - 100 && std::fabs(from.x - self.x) < 1);
  CHECK(blow.read(94, self, still, 0, {1.5f, 0, 0}, from));
  CHECK(from.x < self.x - 100 && std::fabs(from.y - self.y) < 1);
  CHECK(!blow.read(94, self, still, 0, {1.2f, 0, 0}, from));  // the kick fading, no new hit
  // The tilt of his own run to the right is none of it: what is left came from before him.
  CHECK(blow.read(90, self, {0, -300, 0}, 0, {-1.5f, 0, 1.5f}, from));
  CHECK(from.x > self.x + 100 && std::fabs(from.y - self.y) < 1);
  CHECK(!blow.read(88, self, {0, -300, 0}, 0, {0, 0, 1.5f}, from));  // slime: no kick
}

TEST(a_blow_known_by_its_way_alone_lies_some_steps_down_it) {
  const sh::Vec3f at = sb::blow_spot({10, 20, 30}, {0, 2, 0});
  CHECK(at.x == 10 && at.y > 200 && at.z == 30);
}
