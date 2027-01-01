// A recorded way followed (engine/input/controls_follow.hpp): a walker who starts beside it, runs
// slower or faster than the one recorded, or meets a shut door.
//
// ge:summary Tests: a followed recording comes back to its way, keeps its jumps, says it is lost
// ge:keywords test controls-follow follow steer-back lost slower-player beside-the-start
// ge:skill input testing
#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

#include "check.hpp"
#include "input/controls_follow.hpp"
#include "input/controls_watch.hpp"
#include "input/names.hpp"

namespace gi = ge::input;

namespace {

constexpr double kEach = 0.066;  // degrees a count

struct Walker {
  gi::ControlsPlace p;
  bool ground = true;
  double top = 300;
  double door = 1e9;  // a wall across x
  double pad = 1e9;   // past this x a teleporter takes him to 2000, 0 and turns him to 120
  double drift = 0;   // units a second to lower x and y, as a server that rounds places down

  void step(double yaw, double forward, double side, bool jump, double s) {
    p.angles[1] = yaw;
    auto& v = p.velocity;
    const double a = yaw * std::numbers::pi / 180;
    const double wx = std::cos(a) * forward + std::sin(a) * side,
                 wy = std::sin(a) * forward - std::cos(a) * side, n = std::hypot(wx, wy);
    if (ground) {
      v[0] *= std::max(0.0, 1 - 6 * s);
      v[1] *= std::max(0.0, 1 - 6 * s);
    }
    if (n > 0) {
      const double along = (v[0] * wx + v[1] * wy) / n;
      const double add = std::clamp((ground ? top : 30) - along, 0.0, 3000 * s);
      v[0] += wx / n * add;
      v[1] += wy / n * add;
    }
    if (jump && ground) v[2] = 270;
    v[2] -= 800 * s;
    for (size_t i = 0; i < 3; i++) p.at[i] += v[i] * s;
    for (size_t i = 0; i < 2; i++) p.at[i] -= drift * s;
    ground = p.at[2] <= 0;
    if (ground) p.at[2] = v[2] = 0;
    if (p.at[0] > pad && p.at[0] < 1000) {
      p.at = {2000, 0, 0};
      p.angles[1] = 120;
      v = {300 * std::cos(2 * std::numbers::pi / 3), 300 * std::sin(2 * std::numbers::pi / 3), 0};
    }
    if (p.at[0] > door) {
      p.at[0] = door;
      v[0] = 0;
    }
  }
};

// Along x, a bend to the left, a jump, and on: some 1500 units in 5 seconds.
gi::ControlsFile way() {
  Walker he;
  gi::ControlsWatch rec;
  gi::WatchHands hands;
  hands.degrees_a_count = {kEach, kEach};
  gi::Watched w;
  w.has_commands = true;
  rec.begin({}, hands, {}, w);
  constexpr double s = 0.012;
  for (int i = 0; i * s < 5; i++) {
    const double t = i * s;
    gi::WatchedCommand c{.seconds = s, .also = {}};
    c.yaw = std::clamp((t - 1.5) * 60, 0.0, 70.0);
    c.forward = 1;
    if (t > 3.2 && t < 3.3) c.held = gi::kWatchJump;
    he.step(c.yaw, 1, 0, c.held != 0, s);
    w.t = t + s;
    w.place = he.p;
    w.commands = {c};
    CHECK(rec.add(w));
  }
  return rec.finish();
}

// Six seconds straight on, aslant to both axes.
gi::ControlsFile straight() {
  Walker he;
  he.p.angles[1] = 30;
  gi::ControlsWatch rec;
  gi::WatchHands hands;
  hands.degrees_a_count = {kEach, kEach};
  gi::Watched w;
  w.has_commands = true;
  w.place = he.p;
  rec.begin({}, hands, {}, w);
  constexpr double s = 0.012;
  for (int i = 1; i <= 500; i++) {
    he.step(30, 1, 0, false, s);
    w.t = i * s;
    w.place = he.p;
    w.commands = {{.seconds = s, .yaw = 30, .forward = 1, .also = {}}};
    CHECK(rec.add(w));
  }
  return rec.finish();
}

// Along x into a teleporter, and on from where it lets him out.
gi::ControlsFile through_a_teleporter() {
  Walker he;
  he.pad = 500;
  gi::ControlsWatch rec;
  gi::WatchHands hands;
  hands.degrees_a_count = {kEach, kEach};
  gi::Watched w;
  w.has_commands = true;
  rec.begin({}, hands, {}, w);
  constexpr double s = 0.012;
  for (int i = 1; i <= 330; i++) {
    const double yaw = he.p.angles[1], x = he.p.at[0];
    he.step(yaw, 1, 0, false, s);
    w.t = i * s;
    w.place = he.p;
    w.at_once = he.p.at[0] > x + 1000;
    w.commands = {{.seconds = s, .yaw = yaw, .forward = 1, .also = {}}};
    CHECK(rec.add(w));
  }
  return rec.finish();
}

struct End {
  double off = 0;     // from where the recording ended
  double jumped = 0;  // where he left the ground: how far along the last leg
  double seconds = 0;
  double beside = 0;  // the farthest beside `straight` after its first two seconds
  bool lost = false;
};
End play(const gi::ControlsFile& f, Walker he, bool follow) {
  gi::ControlsPlayer player;
  gi::ControlsFollow guide;
  gi::InputState state;
  gi::Queue q;
  gi::WindowMoment window;
  constexpr uint64_t kStart = 1'000'000'000;
  player.begin(f, gi::ControlsPace::fast, state, kStart, kStart);
  guide.begin(f, gi::ControlsPace::fast);
  const auto key = [](std::string_view n) { return *gi::key_from_name(n); };
  End end;
  uint64_t before = kStart;
  while (!player.done() && !guide.lost()) {
    gi::ControlsSense sense;
    sense.place = he.p;
    sense.degrees_a_count = {kEach, kEach};
    const uint64_t clock = follow ? guide.frame(player, before + 1'000'000, q, window, sense)
                                  : player.frame(before + 1'000'000, q, window, &he.p);
    if (clock - kStart > 2'000'000'000)
      end.beside =
          std::max(end.beside, std::fabs(he.p.at[0] * 0.5 - he.p.at[1] * std::numbers::sqrt3 / 2));
    CHECK(clock > before && clock - before < 30'000'000);
    double yaw = he.p.angles[1];
    for (const gi::Event& e : q.events)
      if (e.type == gi::EventType::mouse_motion) yaw -= static_cast<double>(e.v[0]) * kEach;
    gi::update(state, q);
    const bool jump = gi::key_held(state, key("space"));
    if (jump && he.ground) end.jumped = he.p.at[1];
    he.step(yaw, gi::key_held(state, key("w")) ? 1 : 0, 0, jump,
            static_cast<double>(clock - before) * 1e-9);
    before = clock;
  }
  end.seconds = static_cast<double>(before - kStart) * 1e-9;
  end.off = player.drift().last;
  end.lost = guide.lost();
  return end;
}

}  // namespace

TEST(the_way_itself_is_left_alone) {
  const auto f = way();
  CHECK(f.start.fact("play") == "follow");
  const End e = play(f, {}, true);
  CHECK_MSG(!e.lost && e.off < 2, std::to_string(e.off));
}

TEST(a_start_beside_the_way_is_made_good) {
  const auto f = way();
  for (const double side : {-30.0, 30.0}) {
    Walker he;
    he.p.at = {-15, side, 0};
    he.p.angles[1] = 25;  // and he looks elsewhere
    const End exact = play(f, he, false), e = play(f, he, true);
    CHECK_MSG(exact.off > 30, std::to_string(exact.off));
    CHECK_MSG(!e.lost && e.off < 6, std::to_string(e.off));
  }
}

TEST(a_slower_and_a_faster_player_jump_where_he_did) {
  const auto f = way();
  const double there = play(f, {}, true).jumped;
  for (const double top : {260.0, 330.0}) {
    Walker he;
    he.top = top;
    const End exact = play(f, he, false), e = play(f, he, true);
    CHECK_MSG(std::fabs(exact.jumped - there) > 15, std::to_string(exact.jumped - there));
    CHECK_MSG(!e.lost && std::fabs(e.jumped - there) < 12, std::to_string(e.jumped - there));
    CHECK_MSG(e.off < 15, std::to_string(e.off));
  }
}

TEST(a_way_goes_on_behind_a_teleporter) {
  const auto f = through_a_teleporter();
  for (const double side : {-40.0, 0.0, 40.0}) {
    Walker he;
    he.pad = 500;
    he.p.at = {0, side, 0};
    const End e = play(f, he, true);
    CHECK_MSG(!e.lost && e.off < 6, std::to_string(side) + ": " + std::to_string(e.off));
  }
}

TEST(a_steady_drift_is_steered_out) {
  for (const double drift : {-4.6, 4.6, 9.0}) {
    Walker he;
    he.drift = drift;
    const End e = play(straight(), he, true);
    CHECK_MSG(!e.lost && e.beside < 0.6, std::to_string(e.beside));
  }
}

TEST(a_shut_door_ends_it) {
  Walker he;
  he.door = 300;
  const End e = play(way(), he, true);
  CHECK_MSG(e.lost && e.seconds < 2.5, std::to_string(e.seconds));
}

TEST(a_teleporters_two_ends_have_no_way_between) {
  gi::ControlsFile f;
  f.start.place = gi::ControlsPlace{{0, 0, 0}, {}, {300, 0, 0}};
  for (int i = 1; i <= 3; i++) {
    gi::ControlsFrame& fr = f.frames.emplace_back();
    fr.t_ns = static_cast<uint64_t>(i) * 250'000'000;
    fr.place = gi::ControlsPlace{{i == 3 ? 2000.0 : (i - 1) * 75.0, 0, 0}, {}, {300, 0, 0}};
  }
  gi::ControlsFollow guide;
  guide.begin(f, gi::ControlsPace::fast);
  const auto on = guide.way(0.125);
  CHECK(on && std::fabs(on->at[0] - 37.5) < 1e-9);
  CHECK(!guide.way(0.3) && !guide.way(0.6));
}
