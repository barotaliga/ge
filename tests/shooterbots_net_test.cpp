// The bots' small net (kits/shooterbots/net.hpp) and what it sees and answers (net_view.hpp):
// the weights file written and read back, a run's bits, a damaged file refused with what is
// wrong, the turn bins, a command as picks and scores as a command, and the view on an open floor.
//
// ge:summary Tests: the .genet file's round trip and refusals, net_run's bits, bins, picks, view
// ge:keywords test net neural-net genet read_net net_run net_view net_labels net_action bins
// ge:skill shooterbots bots testing
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooter/brush_hull.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/net_view.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

// 3 inputs -> 2 (relu) -> 2.
sb::Net small() {
  sb::Net n;
  n.view_version = 7;
  n.inputs = 3;
  n.layers.push_back({3, 2, true, {1, 2, 3, -1, -1, -1}, {0.5f, 0.25f}});
  n.layers.push_back({2, 2, false, {2, 1, -3, 0.5f}, {1, -1}});
  return n;
}

struct OpenFloor {
  sh::HullData point, clip;
  sh::MoveWorld world;
  OpenFloor() {
    sh::Brush b;
    b.planes = {{{1, 0, 0}, 4096},  {{-1, 0, 0}, 4096}, {{0, 1, 0}, 4096},
                {{0, -1, 0}, 4096}, {{0, 0, 1}, 0},     {{0, 0, -1}, 64}};
    const std::vector<sh::Brush> brushes = {b};
    point = sh::build_point_hull(brushes);
    clip = sh::build_box_hull(brushes, sh::kPlayerMins, sh::kPlayerMaxs);
    world.solids[0].point_hull = point.hull();
    world.solids[0].clip_hull = clip.hull();
    world.solids[0].mins = {-4096, -4096, -64};
    world.solids[0].maxs = {4096, 4096, 0};
    world.count = 1;
  }
};

}  // namespace

TEST(a_net_is_written_and_read_back_the_same) {
  const sb::Net n = small();
  const std::vector<uint8_t> bytes = sb::write_net(n);
  sb::Net back;
  std::string error;
  CHECK_MSG(sb::read_net(bytes, back, error), error.c_str());
  CHECK(back.view_version == 7 && back.inputs == 3 && back.layers.size() == 2);
  CHECK(back.layers[0].relu && !back.layers[1].relu);
  CHECK(back.layers[0].weights == n.layers[0].weights);
  CHECK(back.layers[1].biases == n.layers[1].biases);
  CHECK(back.outputs() == 2 && back.widest() == 3 && back.weights() == 14);
}

TEST(a_run_adds_in_order_and_cuts_at_the_relu) {
  const sb::Net n = small();
  sb::NetScratch s;
  sb::net_prepare(n, s);
  const float in[3] = {1, 2, 3};
  float out[2] = {};
  sb::net_run(n, in, out, s);
  // Layer 0: 0.5 + 1 + 4 + 9 = 14.5; 0.25 - 6 = -5.75 cut to 0. Layer 1: 1 + 29 = 30; -1 - 43.5.
  CHECK_BITS(static_cast<double>(out[0]), 30.0);
  CHECK_BITS(static_cast<double>(out[1]), -44.5);
}

TEST(a_damaged_net_file_is_refused_with_what_is_wrong) {
  const std::vector<uint8_t> good = sb::write_net(small());
  sb::Net n;
  std::string error;
  std::vector<uint8_t> bad = good;
  bad[0] = 'X';
  CHECK(!sb::read_net(bad, n, error) && error.find("GENET1") != std::string::npos);
  bad = good;
  bad.resize(bad.size() - 3);
  CHECK(!sb::read_net(bad, n, error) && error.find("ends inside") != std::string::npos);
  bad = good;
  bad.push_back(0);
  CHECK(!sb::read_net(bad, n, error) && error.find("after its last layer") != std::string::npos);
  bad = good;
  bad[28 + 3] = 0x7F;  // the first weight's top byte: with 0x80 below it, not finite
  bad[28 + 2] = 0x80;
  CHECK(!sb::read_net(bad, n, error) && error.find("not finite") != std::string::npos);
  bad = good;
  bad[16] = 99;  // layers
  CHECK(!sb::read_net(bad, n, error) && error.find("out of range") != std::string::npos);
}

TEST(the_turn_bins_double_away_from_zero_both_ways) {
  CHECK(sb::net_yaw_bin(0) == 0 && sb::net_yaw_bin(1) == 7.5f && sb::net_yaw_bin(2) == -7.5f);
  CHECK(sb::net_yaw_bin(19) == 3840 && sb::net_yaw_bin(20) == -3840);
  CHECK(sb::net_pitch_bin(7) == 120 && sb::net_pitch_bin(8) == -120);
}

TEST(a_command_becomes_five_picks) {
  sb::NetAction a;
  a.forward = 1;
  a.side = -1;
  a.jump = true;
  a.yaw_rate = 100;    // nearest 120: bin 9
  a.pitch_rate = -20;  // nearest -15: bin 2
  const sb::NetLabels l = sb::net_labels(a);
  CHECK(l.pick[0] == 6 && l.pick[1] == 1 && l.pick[2] == 0);  // ahead and left: 3 x 2 + 0
  CHECK(l.pick[3] == 9 && sb::net_yaw_bin(9) == 120);
  CHECK(l.pick[4] == 2);
  // Fire: held is 0, a weapon slot is its pick, a weapon not told is left out of training.
  a.fire = 7;
  CHECK(sb::net_labels(a).pick[2] == 7);
  a.fire = -1;
  CHECK(sb::net_labels(a).pick[2] == sb::kNetPickUnknown);
}

TEST(scores_become_a_command_with_a_smooth_turn) {
  std::vector<float> s(static_cast<size_t>(sb::kNetOutputs), 0.0f);
  s[6] = 5;   // move: ahead and left
  s[10] = 5;  // jump: yes
  s[11] = 5;  // fire: hold
  constexpr size_t kYaw = 11 + sb::kNetFirePicks;
  s[kYaw + 9] = 30;  // yaw: 120 a second, far above its neighbours
  sb::NetAction a = sb::net_action(s);
  CHECK(a.forward == 1 && a.side == -1 && a.jump && a.fire == 0);
  CHECK(std::fabs(a.yaw_rate - 120) < 0.001f);
  CHECK(a.pitch_rate == 0);
  // Two bins beside each other equally sure: the turn is between them, never across zero.
  s[kYaw + 9] = 30;
  s[kYaw + 11] = 30;  // 240
  a = sb::net_action(s);
  CHECK(a.yaw_rate > 120 && a.yaw_rate < 240);
  // A left and a right equally sure: one of them, not their mean.
  std::fill(s.begin() + kYaw, s.begin() + kYaw + sb::kNetYawBins, 0.0f);
  s[kYaw + 9] = 30;
  s[kYaw + 10] = 30;  // -120
  a = sb::net_action(s);
  CHECK(std::fabs(a.yaw_rate - 120) < 0.001f);
}

TEST(drawn_picks_follow_the_odds) {
  std::vector<float> s(static_cast<size_t>(sb::kNetOutputs), 0.0f);
  s[6] = 40;   // move: ahead and left, all but certain
  s[10] = 40;  // jump: yes
  ge::core::Rng rng = ge::core::make_rng(7);
  for (int i = 0; i < 50; ++i) {
    const sb::NetAction a = sb::net_draw(s, rng);
    CHECK(a.forward == 1 && a.side == -1 && a.jump);
  }
  // Two moves equally sure: each is drawn about half the time, and nothing else.
  s[6] = 0;
  s[0] = 40;  // back and left
  s[8] = 40;  // ahead and right
  int back = 0, ahead = 0;
  for (int i = 0; i < 400; ++i) {
    const sb::NetAction a = sb::net_draw(s, rng);
    if (a.forward == -1 && a.side == -1) ++back;
    if (a.forward == 1 && a.side == 1) ++ahead;
  }
  CHECK(back + ahead == 400 && back > 150 && ahead > 150);
  // The same seed draws the same picks.
  ge::core::Rng r1 = ge::core::make_rng(3), r2 = ge::core::make_rng(3);
  for (int i = 0; i < 20; ++i) CHECK(sb::net_draw(s, r1).forward == sb::net_draw(s, r2).forward);
}

TEST(the_view_on_an_open_floor) {
  const OpenFloor f;
  sb::NetSelf self;
  self.origin = {0, 0, 24};
  self.velocity = {0, 300, 0};
  self.yaw = 90;  // looking along +y
  self.pitch = 9;
  self.goal_near = {0, 256, 24};
  self.goal_far = {-512, 2000, 24};
  std::vector<float> v(static_cast<size_t>(sb::kNetInputs), -9.0f);
  sb::net_view(f.world, self, v);
  CHECK(std::fabs(v[0] - 0.75f) < 1e-4f && std::fabs(v[1]) < 1e-4f && v[2] == 0);
  CHECK(std::fabs(v[3] - 0.75f) < 1e-4f);
  CHECK(v[4] == 1);
  CHECK(std::fabs(v[5] - 0.1f) < 1e-6f);
  for (int k = 0; k < sb::kNetRays; ++k) CHECK(v[static_cast<size_t>(6 + k)] == 1);
  for (int k = 0; k < 2 * sb::kNetDrops; ++k)
    CHECK(v[static_cast<size_t>(6 + sb::kNetRays + k)] < 0.01f);
  const size_t g = size_t{6} + sb::kNetRays + 2 * size_t{sb::kNetDrops};
  CHECK(std::fabs(v[g] - 0.5f) < 1e-4f && std::fabs(v[g + 1]) < 1e-4f && v[g + 2] == 0);
  CHECK(v[g + 3] == 2);                       // 2000 ahead, held to 2
  CHECK(std::fabs(v[g + 4] - 1.0f) < 1e-4f);  // 512 to his left
  // The ground: head room, level, dry, every cell of the grid level with his feet.
  const size_t ground = g + 6;
  CHECK(v[ground] == 1 && std::fabs(v[ground + 1]) < 1e-6f && std::fabs(v[ground + 2]) < 1e-6f);
  CHECK(v[ground + 3] == 0);
  for (size_t c = 0; c < 2 * size_t{sb::kNetGridSide} * sb::kNetGridSide; c += 2)
    CHECK(std::fabs(v[ground + 4 + c]) < 1e-3f && v[ground + 5 + c] == 0);
  // Standing and dry; the match not told: every match input 0.
  const size_t high = ground + 4 + 2 * size_t{sb::kNetGridSide} * sb::kNetGridSide;
  CHECK(std::fabs(v[high]) < 1e-3f && v[high + 1] == 0);
  const size_t arms = high + 2 + sb::kNetMatchInputs;
  CHECK(arms + sb::kNetArmsInputs + sb::kNetTalkInputs + sb::kNetSpotInputs ==
        size_t{sb::kNetInputs});
  for (int k = 0; k < sb::kNetMatchInputs; ++k) CHECK(v[high + 2 + static_cast<size_t>(k)] == 0);
  for (int k = 0; k < sb::kNetArmsInputs; ++k) CHECK(v[arms + static_cast<size_t>(k)] == 0);
  // His arms told: the shotgun and the rocket launcher, 25 shells, 250 rockets (held to 2).
  self.arms = {true, static_cast<uint8_t>(1u << 0 | 1u << 5), 25, 0, 250, 0, 100, 50};
  sb::net_view(f.world, self, v);
  const std::vector<float> carried = {1, 1, 0, 0, 0, 0, 1, 0, 0.25f, 0, 2, 0, 1, 0.5f};
  for (size_t k = 0; k < carried.size(); ++k) CHECK(std::fabs(v[arms + k] - carried[k]) < 1e-6f);
  self.arms = {};
  // A duel he leads by 5 with ten minutes left: first of two, 5 ahead of the other.
  self.match = {sb::NetMode::duel, true, 5, 600, 0, 2, 5};
  sb::net_view(f.world, self, v);
  const std::vector<float> want = {1, 0, 0, 0, 0.25f, 1, 0.5f, 1, 0, 0.25f};
  for (size_t k = 0; k < want.size(); ++k) CHECK(std::fabs(v[high + 2 + k] - want[k]) < 1e-6f);
  // In the air nothing is under him; he is 176 units over the floor.
  self.origin = {0, 0, 200};
  sb::net_view(f.world, self, v);
  CHECK(v[4] == 0);
  CHECK(std::fabs(v[high] - 176.0f / 512) < 1e-3f);
  // ... and the grid finds the floor 176 units under him; 400 up, it is out of reach: -3.
  CHECK(std::fabs(v[ground + 4] + 176.0f / 64) < 1e-3f);
  self.origin = {0, 0, 400};
  sb::net_view(f.world, self, v);
  CHECK(std::fabs(v[ground + 4] + 3.0f) < 1e-3f);
}

TEST(a_mode_by_its_name) {
  for (const sb::NetMode m :
       {sb::NetMode::duel, sb::NetMode::two, sb::NetMode::four, sb::NetMode::ffa}) {
    sb::NetMode back = sb::NetMode::unknown;
    CHECK(sb::net_mode_of(sb::net_mode_name(m), back) && back == m);
  }
  sb::NetMode none = sb::NetMode::duel;
  CHECK(!sb::net_mode_of("ctf", none) && none == sb::NetMode::duel);
}

TEST(a_mates_words_reach_the_view_by_their_age) {
  const OpenFloor f;
  sb::NetSelf self;
  self.origin = {0, 0, 24};
  self.goal_near = {0, 256, 24};
  self.goal_far = {0, 1000, 24};
  std::vector<float> v(static_cast<size_t>(sb::kNetInputs), -9.0f);
  const size_t talk = size_t{sb::kNetInputs} - sb::kNetSpotInputs - sb::kNetTalkInputs;
  sb::net_view(f.world, self, v);
  for (int k = 0; k < sb::kNetTalkInputs; ++k) CHECK(v[talk + static_cast<size_t>(k)] == 0);
  // At 100 s: a report (rl, 150 health, 100 red armour, 40 rockets), help with two enemies,
  // quad in 20 s, and "camp ra and rl".
  sb::Said report;
  report.kind = sb::SayKind::report;
  report.status = {"ra", "rl", 100, 150, 40, false};
  sb::net_hear(self.talk, report, 100);
  sb::Said help;
  help.kind = sb::SayKind::help;
  help.enemies = 2;
  sb::net_hear(self.talk, help, 100);
  sb::Said timer;
  timer.kind = sb::SayKind::timer;
  timer.item = "quad";
  timer.secs = 20;
  sb::net_hear(self.talk, timer, 100);
  sb::Said plan;
  plan.kind = sb::SayKind::plan;
  plan.plan = sb::Plan::camp;
  sb::net_hear(self.talk, plan, 100);
  self.now = 106;  // six seconds on
  sb::net_view(f.world, self, v);
  const std::vector<float> want = {1, 0.2f,       1.5f, 1, 1, 0, 0.4f, 0,  // status
                                   1, 0.2f,       1,    0, 0, 0, 0.5f, 0,  // alarm: danger
                                   1, 14.0f / 60, 1,    0, 0, 0,           // quad in 14 s
                                   0, 1,          0};                      // camp
  for (size_t k = 0; k < want.size(); ++k) CHECK(std::fabs(v[talk + k] - want[k]) < 1e-5f);
  // Forty seconds on: the status and the alarm are stale, the quad is 26 s overdue, the plan holds.
  self.now = 140;
  sb::net_view(f.world, self, v);
  for (size_t k = 0; k < 22; ++k) CHECK(v[talk + k] == 0);
  CHECK(v[talk + 23] == 1);
}

TEST(the_places_mates_name_reach_the_view_where_they_are_from_him) {
  const OpenFloor f;
  sb::NetSelf self;
  self.origin = {0, 0, 24};
  self.yaw = 90;  // facing +y
  std::vector<float> v(static_cast<size_t>(sb::kNetInputs), -9.0f);
  const size_t spots = size_t{sb::kNetInputs} - sb::kNetSpotInputs;
  // "lost ra" (the red armour's place, 1024 ahead) at 100 s, then "mega safe" (512 to his right)
  // at 102 s, then "lost ra" again at 104 s: it moves up and the mega's place follows.
  sb::Said lost;
  lost.kind = sb::SayKind::lost;
  lost.item = "ra";
  const ge::shooter::Vec3f ra{0, 1024, 24}, mega{512, 0, 24};
  sb::net_hear(self.talk, lost, 100, &ra);
  sb::Said safe;
  safe.kind = sb::SayKind::safe;
  safe.item = "mh";
  sb::net_hear(self.talk, safe, 102, &mega);
  sb::net_hear(self.talk, lost, 104, &ra);
  // A status alone names no place: nothing moves.
  sb::Said report;
  report.kind = sb::SayKind::help;
  sb::net_hear(self.talk, report, 105, nullptr);
  self.now = 106;
  sb::net_view(f.world, self, v);
  const std::vector<float> want = {1, 1, 0,     0, 0, 1, 0, 0, 0, 2.0f / 30,   // ra lost, ahead
                                   1, 0, -0.5f, 0, 1, 0, 0, 0, 0, 4.0f / 30};  // mega ours, right
  for (size_t k = 0; k < want.size(); ++k) CHECK(std::fabs(v[spots + k] - want[k]) < 1e-5f);
  for (size_t k = want.size(); k < size_t{sb::kNetSpotInputs}; ++k) CHECK(v[spots + k] == 0);
}
