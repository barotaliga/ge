// Lasers across a way (bot/brain/beams.hpp): one seen shuts the walks through it and stops the feet
// before it, one that only stings does neither, and it is forgotten once its place is seen dark.
//
// ge:summary Tests the lasers a bot knows of: noted, the links shut, the feet held, forgotten
// ge:keywords test beams beams_note beam_links beams_hold laser
// ge:skill shooterbots bots testing
#include "bot/brain/beams.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "bot/brain/bot_view.hpp"
#include "check.hpp"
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

// A floor, him at the middle of it facing east, a laser from north to south 100 east of him, waist
// high; a node either side of it and one on his own.
struct Hall {
  lb::Bench bench;
  View view{bench.sv};
  sb::NavGraph g;
  sb::SeenBeams seen;
  int laser = 0;
  explicit Hall(bool wall = false, bool trench = false, bool side = false, bool door = false) {
    std::vector<sh::Brush> world{lb::box({-1024, -1024, -64}, {1024, 1024, trench ? -24.f : 0})};
    if (trench) world.push_back(lb::box({-1024, -1024, -24}, {60, 1024, 0}));
    if (wall) world.push_back(lb::box({50, -1024, 0}, {60, 1024, 256}));
    if (door) world.push_back(lb::box({40, -1024, 0}, {50, 8, 256}));
    if (side) world.push_back(lb::box({-1024, 20, 0}, {1024, 60, 256}));
    bench.start(world);
    laser = bench.spawn_box({100, 200, 40}, {0, 0, 0}, {0, 0, 0}, sh::kSolidNot, 0);
    view.world.entities.resize(static_cast<size_t>(bench.sv.num_edicts));
    view.world.entities[1].free = false;
    bench.ent(1).origin = {0, 0, 24};
    light(true);
    g.nodes.resize(3);
    g.nodes[0].origin = {0, 0, 24};
    g.nodes[1].origin = {64, 0, 24};
    g.nodes[2].origin = {136, 0, 24};
    sb::NavLink on;
    on.to = 1;
    g.links.push_back(on);
    on.to = 2;
    g.links.push_back(on);
    g.nodes[0].links = 1;
    g.nodes[1].first_link = 1;
    g.nodes[1].links = 1;
  }
  void light(bool on) {
    sh::WorldEntity& w = view.world.entities[static_cast<size_t>(laser)];
    w.free = !on;
    w.render_fx = 128;
    w.origin = {100, 200, 40};
    w.beam_end = {100, -200, 40};
  }
  void note(double t, const std::vector<sh::Vec3f>& mild = {}) {
    sb::beams_note(seen, sb::BotView(view), 1, t, mild);
  }
};

}  // namespace

TEST(a_laser_shuts_the_walk_through_it_until_it_is_seen_dark) {
  Hall h;
  h.note(1);
  CHECK(sb::beam_links(h.g, h.seen.beams) == (std::vector<int32_t>{1}));
  const int32_t lit = h.seen.changes;
  h.note(2);
  CHECK(h.seen.changes == lit);
  h.light(false);
  h.note(3);
  CHECK(h.seen.beams.empty() && h.seen.changes == lit + 1);
}

TEST(one_out_of_sight_is_remembered_a_while) {
  Hall h(true);
  h.note(1);
  h.light(false);
  h.note(1 + sb::kBeamKept_s / 2);
  CHECK(h.seen.beams.size() == 1);
  h.note(2 + sb::kBeamKept_s);
  CHECK(h.seen.beams.empty());
}

TEST(his_feet_stop_before_it) {
  Hall h;
  h.note(1);
  sh::MoveCmd cmd;
  cmd.forward = 400;
  CHECK(!sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd));  // not near it yet
  h.bench.ent(1).velocity = {300, 0, 0};
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd));
  CHECK(cmd.forward < 0);  // braked
  h.bench.ent(1).velocity = {};
  h.bench.ent(1).origin = {70, 0, 24};
  cmd.forward = 400;
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd) && cmd.forward == 0);
  cmd.forward = -400;  // away from it
  CHECK(!sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd) && cmd.forward == -400);
  h.bench.ent(1).origin = {100, 0, 24};  // in it: out of it either way
  cmd.forward = 400;
  CHECK(!sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd));
}

TEST(one_under_the_rim_of_a_trench_stops_him_at_the_rim) {
  Hall h(false, true);
  h.view.world.entities[static_cast<size_t>(h.laser)].origin.z = -16;
  h.view.world.entities[static_cast<size_t>(h.laser)].beam_end.z = -16;
  h.note(1);
  h.bench.ent(1).velocity = {300, 0, 0};
  sh::MoveCmd cmd;
  cmd.forward = 400;
  CHECK(!sb::beams_hold(h.seen, sb::BotView(h.view), 1, false, 1, cmd));  // a jump flies over it
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd));
}

TEST(one_at_his_ankles_is_leapt_at_a_run) {
  Hall h;
  h.view.world.entities[static_cast<size_t>(h.laser)].origin.z = 10;
  h.view.world.entities[static_cast<size_t>(h.laser)].beam_end.z = 10;
  h.note(1);
  CHECK(sb::beam_links(h.g, h.seen.beams).empty());  // the way stays open
  h.bench.ent(1).flags = sh::kFlagOnGround;
  h.bench.ent(1).velocity = {300, 0, 0};
  sh::MoveCmd cmd;
  cmd.forward = 400;
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd));
  CHECK((cmd.buttons & sh::kButtonJump) != 0 && cmd.forward == 400);
  h.bench.ent(1).flags = 0;  // in the air he flies as he left the floor
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1.2, cmd) && cmd.forward == 0);
  // Walking up to it: a hop at that pace, no run needed.
  h.bench.ent(1).flags = sh::kFlagOnGround;
  h.bench.ent(1).velocity = {120, 0, 0};
  h.bench.ent(1).origin = {60, 0, 24};
  cmd = {};
  cmd.forward = 400;
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 2.5, cmd));
  CHECK((cmd.buttons & sh::kButtonJump) != 0 && cmd.forward > 0);
  h.bench.ent(1).velocity = {};
  h.bench.ent(1).origin = {70, 0, 24};
  // Too high for that: back for the run, then at it again.
  h.view.world.entities[static_cast<size_t>(h.laser)].origin.z = 28;
  h.view.world.entities[static_cast<size_t>(h.laser)].beam_end.z = 28;
  h.note(3);
  cmd = {};
  cmd.forward = 400;
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 3, cmd) && cmd.forward < 0);
  cmd = {};
  cmd.forward = 400;
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 3.1, cmd) && cmd.forward < 0);
  h.bench.ent(1).origin = {0, 0, 24};
  CHECK(!sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 3.5, cmd));
}

// A wall close behind him and its door a step to his left: over to it first, then back for the run.
TEST(with_a_wall_behind_him_he_steps_aside_to_where_there_is_room) {
  Hall h(false, false, false, true);
  h.view.world.entities[static_cast<size_t>(h.laser)].origin = {100, 200, 28};
  h.view.world.entities[static_cast<size_t>(h.laser)].beam_end = {100, -200, 28};
  h.note(1);
  h.bench.ent(1).flags = sh::kFlagOnGround;
  h.bench.ent(1).origin = {70, 0, 24};
  sh::MoveCmd cmd;
  cmd.forward = 400;
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd));
  CHECK(cmd.side < 0 && cmd.forward == 0);
  h.bench.ent(1).origin = {70, 40, 24};
  cmd = {};
  cmd.forward = 400;
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1.3, cmd) && cmd.forward < 0);
}

// jail1's hall: the two too near each other to land between, so over both from the last inches.
TEST(two_close_behind_each_other_are_leapt_in_one) {
  Hall h;
  const int other = h.bench.spawn_box({180, 200, 10}, {0, 0, 0}, {0, 0, 0}, sh::kSolidNot, 0);
  h.view.world.entities.resize(static_cast<size_t>(h.bench.sv.num_edicts));
  for (const int laser : {h.laser, other}) {
    sh::WorldEntity& w = h.view.world.entities[static_cast<size_t>(laser)];
    const float x = laser == other ? 180.0f : 100.0f;
    w.free = false;
    w.render_fx = 128;
    w.origin = {x, 200, 10};
    w.beam_end = {x, -200, 10};
  }
  h.note(1);
  h.bench.ent(1).flags = sh::kFlagOnGround;
  h.bench.ent(1).velocity = {300, 0, 0};
  sh::MoveCmd cmd;
  cmd.forward = 400;
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd));
  CHECK_MSG((cmd.buttons & sh::kButtonJump) == 0 && cmd.forward == 400, "not yet, and no brake");
  h.bench.ent(1).origin = {36, 0, 24};
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1.2, cmd));
  CHECK((cmd.buttons & sh::kButtonJump) != 0 && cmd.forward == 400);
}

// jail1: on a dead soldier over the laser, the floor under it no ledge: he hops off its top.
TEST(from_a_body_over_one_he_hops_off_its_top) {
  Hall h;
  h.view.world.entities[static_cast<size_t>(h.laser)].origin = {100, 200, 8};
  h.view.world.entities[static_cast<size_t>(h.laser)].beam_end = {100, -200, 8};
  h.note(1);
  h.bench.ent(1).flags = sh::kFlagOnGround;
  h.bench.ent(1).origin = {92, 0, 40};
  sh::MoveCmd cmd;
  cmd.forward = 400;
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd));
  CHECK((cmd.buttons & sh::kButtonJump) != 0 && cmd.forward > 0);
}

// Off the floor faster than he meant, he holds back in the air until he comes down between them.
TEST(a_leap_that_would_come_down_in_one_is_held_back_in_the_air) {
  Hall h;
  h.view.world.entities[static_cast<size_t>(h.laser)].origin = {200, 200, 10};
  h.view.world.entities[static_cast<size_t>(h.laser)].beam_end = {200, -200, 10};
  h.note(1);
  h.seen.leapt_at = 1;
  h.seen.leaps_until = 2;
  h.bench.ent(1).origin = {60, 0, 50};
  const auto keys = [&](float pace) {
    h.bench.ent(1).velocity = {pace, 0, 100};
    sh::MoveCmd cmd;
    cmd.forward = 400;
    CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1.3, cmd));
    return cmd.forward;
  };
  CHECK(keys(150) == 0);
  CHECK(keys(270) < 0);
}

// Two 96 units apart leave a run no room to come down between them: he creeps up crouched, stands
// and hops from there.
TEST(two_with_room_between_are_crept_up_to_and_hopped_from_a_stand) {
  Hall h;
  const int other = h.bench.spawn_box({236, 200, 10}, {0, 0, 0}, {0, 0, 0}, sh::kSolidNot, 0);
  h.view.world.entities.resize(static_cast<size_t>(h.bench.sv.num_edicts));
  for (const int laser : {h.laser, other}) {
    sh::WorldEntity& w = h.view.world.entities[static_cast<size_t>(laser)];
    const float x = laser == other ? 236.0f : 140.0f;
    w.free = false;
    w.render_fx = 128;
    w.origin = {x, 200, 10};
    w.beam_end = {x, -200, 10};
  }
  h.note(1);
  sh::Edict& him = h.bench.ent(1);
  him.flags = sh::kFlagOnGround;
  him.origin = {70, 0, 24};
  bool crept = false, hopped = false;
  constexpr float kStep_s = 0.0125f;
  for (int k = 0; k < 400 && !hopped; k++) {
    sh::MoveCmd cmd;
    cmd.forward = 400;
    sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1 + k * 0.0125, cmd);
    crept = crept || cmd.up < 0;
    hopped = (cmd.buttons & sh::kButtonJump) != 0;
    if (hopped) break;
    // A step of the floor's: the keys' pace, a crouch's being the slower, taken up in some steps.
    const float pace = cmd.up < 0 ? 100.0f : 200.0f;
    const float wish = cmd.forward > 0 ? pace : cmd.forward < 0 ? -pace : 0.0f;
    him.velocity.x += std::clamp(wish - him.velocity.x, -20.0f, 20.0f);
    him.origin.x += him.velocity.x * kStep_s;
    CHECK(him.origin.x + 16 < 140);
  }
  CHECK_MSG(hopped, "he stood before them at " + std::to_string(him.origin.x));
  CHECK_MSG(crept && std::fabs(him.velocity.x) < 60, "from a stand, not on the run");
}

// jail1: a guard stood in a laser and kept it off the bot, who walked on past him, and it had him
// as the guard fell.
TEST(one_cut_short_by_a_body_is_known_to_its_wall) {
  Hall h;
  h.view.world.entities[static_cast<size_t>(h.laser)].beam_end.y = 120;
  h.note(1);
  h.bench.ent(1).velocity = {300, 0, 0};
  sh::MoveCmd cmd;
  cmd.forward = 400;
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd));
}

// Off a stair he is in the air for a step or two, and a jump pressed there does nothing: he takes
// it from the flat before the stair, or not at all.
TEST(no_leap_is_begun_off_a_stair) {
  Hall h(false, true);  // the floor ends at 60, 24 units down
  h.view.world.entities[static_cast<size_t>(h.laser)].origin.z = -16;
  h.view.world.entities[static_cast<size_t>(h.laser)].beam_end.z = -16;
  h.note(1);
  h.bench.ent(1).flags = sh::kFlagOnGround;
  h.bench.ent(1).velocity = {300, 0, 0};
  h.bench.ent(1).origin = {66, 0, 24};  // his heels still on it
  sh::MoveCmd cmd;
  cmd.forward = 400;
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd));
  CHECK((cmd.buttons & sh::kButtonJump) == 0 && cmd.forward < 0);
  h.bench.ent(1).origin = {30, 0, 24};
  cmd = {};
  cmd.forward = 400;
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 2, cmd));
  CHECK((cmd.buttons & sh::kButtonJump) != 0);
}

// Going too fast to stop before that stair, with one across the bed below it: over it from there.
TEST(where_he_can_no_longer_stop_he_leaps) {
  Hall h(false, true);
  h.view.world.entities[static_cast<size_t>(h.laser)].origin = {120, 200, -16};
  h.view.world.entities[static_cast<size_t>(h.laser)].beam_end = {120, -200, -16};
  h.note(1);
  h.bench.ent(1).flags = sh::kFlagOnGround;
  h.bench.ent(1).velocity = {200, 0, 0};
  h.bench.ent(1).origin = {60, 0, 24};
  sh::MoveCmd cmd;
  cmd.side = 400;  // (his keys already turned another way)
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd));
  CHECK((cmd.buttons & sh::kButtonJump) != 0);
}

// A hop he takes for its own sake is let go when it would come down in one.
TEST(no_hop_comes_down_in_one) {
  Hall h;
  h.view.world.entities[static_cast<size_t>(h.laser)].origin.z = 10;
  h.view.world.entities[static_cast<size_t>(h.laser)].beam_end.z = 10;
  h.note(1);
  h.bench.ent(1).flags = sh::kFlagOnGround;
  h.bench.ent(1).velocity = {150, 0, 0};
  sh::MoveCmd cmd;
  cmd.buttons = sh::kButtonJump;
  sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd);
  CHECK((cmd.buttons & sh::kButtonJump) == 0);
}

// Nor when a wall beside him turns him along it on the way: that is no landing.
TEST(no_hop_slides_along_a_wall_into_one) {
  Hall h(false, false, true);
  h.view.world.entities[static_cast<size_t>(h.laser)].origin = {100, -200, 10};
  h.view.world.entities[static_cast<size_t>(h.laser)].beam_end = {100, 19, 10};
  h.note(1);
  h.bench.ent(1).flags = sh::kFlagOnGround;
  h.bench.ent(1).velocity = {150, 60, 0};
  sh::MoveCmd cmd;
  cmd.buttons = sh::kButtonJump;
  sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd);
  CHECK((cmd.buttons & sh::kButtonJump) == 0);
}

// Slid toward one from a walk another way, he brakes: no run is taken from there.
TEST(a_slide_toward_one_is_braked_whatever_the_keys_say) {
  Hall h;
  h.view.world.entities[static_cast<size_t>(h.laser)].origin.z = 10;
  h.view.world.entities[static_cast<size_t>(h.laser)].beam_end.z = 10;
  h.note(1);
  h.bench.ent(1).flags = sh::kFlagOnGround;
  h.bench.ent(1).velocity = {200, 0, 0};
  h.bench.ent(1).origin = {20, 0, 24};
  sh::MoveCmd cmd;
  cmd.side = 400;  // facing east, off to the south
  CHECK(sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd));
  CHECK(cmd.forward < 0 && cmd.side == 0 && (cmd.buttons & sh::kButtonJump) == 0);
}

TEST(one_that_only_stings_is_walked_through) {
  Hall h;
  h.note(1, {{100, 200, 40}});
  CHECK(sb::beam_links(h.g, h.seen.beams).empty());
  sh::MoveCmd cmd;
  cmd.forward = 400;
  h.bench.ent(1).velocity = {300, 0, 0};
  CHECK(!sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, 1, cmd));
}

// boss1's plate: a beam goes round it once in 3 s, a thousand health a touch.
TEST(a_beam_that_swings_is_watched_for_a_round_and_gone_past_behind_it) {
  Hall h;
  const auto end_at = [](double t) {  // round a square 64 wide about (160, 0), a quarter each 0.8 s
    const double round = std::fmod(t, 3.2) / 0.8;
    const int side = static_cast<int>(round);
    const float u = static_cast<float>(round - side) * 64 - 32;
    const sh::Vec3f ends[4] = {{160 + u, 32, 0}, {192, -u, 0}, {160 - u, -32, 0}, {128, u, 0}};
    return ends[side];
  };
  const auto light = [&](double t) {
    sh::WorldEntity& w = h.view.world.entities[static_cast<size_t>(h.laser)];
    w.origin = {160, 0, 400};
    w.beam_end = end_at(t);
  };
  sh::Edict& he = h.bench.ent(1);
  he.origin = {96, 0, 24};
  he.flags |= sh::kFlagOnGround;
  int waits = 0, goes = 0;
  // He watched it go round from where he came in sight of it. Then, before it with his key held on,
  // he goes only while the beam is well past the side he goes in by.
  for (int i = 0; i < 70; i++) {
    const double t = i * 0.1;
    light(t);
    h.note(t);
    if (t < 3.5) continue;
    sh::MoveCmd cmd;
    cmd.forward = 400;
    const bool held = sb::beams_hold(h.seen, sb::BotView(h.view), 1, true, t, cmd);
    if (held) {
      CHECK(cmd.forward <= 0);
      waits++;
      continue;
    }
    // Not on the west side in front of him as he crosses it.
    const sh::Vec3f there = end_at(t + 0.25);
    CHECK_MSG(there.x > 128 || std::fabs(there.y) > 24, "he went at " + std::to_string(t));
    goes++;
  }
  CHECK(waits > 10 && goes > 3);
  CHECK(sb::beam_links(h.g, h.seen.beams).empty());  // it shuts no way
}
