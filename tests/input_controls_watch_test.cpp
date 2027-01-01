// The watched player of a demo made into controls (engine/input/controls_watch.hpp): his own
// commands picture by picture, or keys worked out by a movement, both played back on that movement.
//
// ge:summary Tests: a watched player's commands and movement become a recording that moves alike
// ge:keywords test controls-watch controls-fit demo watched-player worked-out exact
// ge:skill input testing
#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>

#include "check.hpp"
#include "input/controls_tape.hpp"
#include "input/controls_watch.hpp"
#include "input/names.hpp"

namespace gi = ge::input;

namespace {

// A walker on a floor with a step up at x 400: runs, slides to a stop, jumps when the key is new,
// and turns a little in the air. own[0]: the jump key is still down.
gi::FitBody walk(const gi::FitBody& b, double forward, double side, uint32_t held, double s) {
  gi::FitBody o = b;
  auto& v = o.place.velocity;
  const double yaw = b.place.angles[1] * std::numbers::pi / 180;
  const double wx = std::cos(yaw) * forward + std::sin(yaw) * side,
               wy = std::sin(yaw) * forward - std::cos(yaw) * side, n = std::hypot(wx, wy);
  const double most = b.on_ground ? 300 : 40, gain = b.on_ground ? 3000 : 2500;
  if (b.on_ground) {
    const double keep = std::max(0.0, 1 - 6 * s);
    v[0] *= keep;
    v[1] *= keep;
  }
  if (n > 0) {
    const double along = (v[0] * wx + v[1] * wy) / n;
    const double add = std::clamp(most - along, 0.0, gain * s);
    v[0] += wx / n * add;
    v[1] += wy / n * add;
  }
  const bool jump = (held & gi::kWatchJump) != 0;
  if (jump && b.on_ground && b.own[0] == 0) v[2] = 270;
  o.own[0] = jump ? 1 : 0;
  v[2] -= 800 * s;
  for (size_t i = 0; i < 3; i++) o.place.at[i] += v[i] * s;
  const double floor = o.place.at[0] > 400 ? 16 : 0;
  o.on_ground = o.place.at[2] <= floor;
  if (o.on_ground) {
    o.place.at[2] = floor;
    v[2] = 0;
  }
  return o;
}
gi::FitBody by_keys(const gi::FitBody& b, const gi::FitKeys& k, double s) {
  return walk(b, k.forward, k.side, k.held, s);
}

gi::WatchHands hands() {
  gi::WatchHands h;
  h.settings = {{"sensitivity", "3"}, {"m_accel", "0"}};
  h.degrees_a_count = {0.066, 0.066};
  return h;
}

// What he does: runs, jumps with a turn in the air and a step to the side, runs back a little.
gi::WatchedCommand command_at(double t, double s) {
  gi::WatchedCommand c{.seconds = s, .pitch = 5 * std::sin(t), .also = {}};
  c.yaw = t < 1 ? 0 : std::min(60.0, (t - 1) * 90);
  c.forward = t < 2.5 ? 1 : t < 3 ? 0 : -1;
  c.side = t > 1 && t < 1.6 ? -1 : 0;
  if (t > 0.9 && t < 1.1) c.held |= gi::kWatchJump;
  if (t > 2 && t < 2.2) c.held |= gi::kWatchAttack;
  if (t > 2 && t < 2 + s) c.also = "impulse 7";
  return c;
}

// The recording's file played on the walker as a game would: the keys by their binds, a key's part
// of a picture by when it went down.
struct Played {
  gi::FitBody body;
  double worst = 0;
  bool fired = false, weapon = false;
};
Played play(const gi::ControlsFile& f) {
  Played p;
  p.body.place = *f.start.place;
  p.body.on_ground = true;
  std::map<uint16_t, uint64_t> down;  // since when
  const auto key = [](std::string_view n) { return *gi::key_from_name(n); };
  uint64_t before = 0;
  for (const gi::ControlsFrame& fr : f.frames) {
    if (fr.place) p.worst = std::max(p.worst, gi::apart(*fr.place, p.body.place));
    const double length = static_cast<double>(fr.t_ns - before);
    std::map<uint16_t, double> part;
    for (const auto& [k, t] : down) part[k] = 1;
    for (const gi::Event& e : fr.q.events) {
      const double left = static_cast<double>(fr.t_ns - e.t_ns) / length;
      if (e.type == gi::EventType::mouse_motion) {
        p.body.place.angles[1] -= static_cast<double>(e.v[0]) * 0.066;
        p.body.place.angles[0] += static_cast<double>(e.v[1]) * 0.066;
      } else if (e.type == gi::EventType::key) {
        if (e.v[0] != 0) {
          down[e.code] = e.t_ns;
          part[e.code] += left;
        } else {
          down.erase(e.code);
          part[e.code] -= left;
        }
      } else if (e.type == gi::EventType::mouse_button) {
        p.fired |= e.v[0] != 0;
      }
    }
    for (const auto& b : f.start.binds)
      if (b.command == "impulse 7") p.weapon |= part[key(b.key)] > 0;
    p.body = walk(p.body, part[key("w")] - part[key("s")], part[key("d")] - part[key("a")],
                  part[key("space")] > 0.01 ? gi::kWatchJump : 0u, length * 1e-9);
    before = fr.t_ns;
  }
  return p;
}

gi::Watched seen(const gi::FitBody& b, double t) {
  gi::Watched w;
  w.player = 3;
  w.name = "Fifi";
  w.t = t;
  w.place = b.place;
  w.on_ground = b.on_ground;
  w.own = b.own;
  return w;
}

gi::ControlsFile through_text(const gi::ControlsFile& f) {
  gi::ControlsFile out;
  std::string error;
  const bool ok = gi::read_controls(gi::write_controls(f), out, error);
  CHECK_MSG(ok, error);
  return out;
}

}  // namespace

TEST(a_demo_with_commands_gives_them_back_exactly) {
  gi::FitBody he;
  he.on_ground = true;
  gi::ControlsWatch rec;
  gi::Watched w = seen(he, 10);
  w.has_commands = true;
  gi::ControlsStart start;
  start.set_fact("map", "dm3");
  rec.begin(start, hands(), {}, w);
  double t = 0;
  // Pictures of uneven length, two commands to a moment, and a pause in the middle.
  for (int i = 0; t < 4; i++) {
    std::vector<gi::WatchedCommand> commands;
    for (int k = 0; k < 2; k++) {
      const double s = i % 3 == 0 ? 0.013 : 0.007;
      auto c = command_at(t, s);
      if (i == 20) c.forward = 0.5;  // a key half the picture down
      he.place.angles = {c.pitch, c.yaw, 0};
      he = walk(he, c.forward, c.side, c.held, s);
      commands.push_back(c);
      t += s;
    }
    w = seen(he, 10 + t);
    w.has_commands = true;
    w.commands = commands;
    CHECK(rec.add(w));
    if (i == 50) {
      w.commands.clear();
      for (int k = 0; k < 30; k++) CHECK(rec.add(w));
    }
  }
  CHECK(rec.exact() && std::abs(rec.seconds() - t) < 1e-3);
  const auto f = through_text(rec.finish());
  CHECK(f.start.fact("player") == "Fifi" && f.start.fact("map") == "dm3");
  CHECK(f.start.fact("strays").empty());
  const Played p = play(f);
  CHECK_MSG(p.worst < 0.1, std::to_string(p.worst));
  CHECK(p.fired && p.weapon);
}

TEST(commands_lost_on_the_way_are_filled_in_and_counted) {
  gi::FitBody he;
  he.on_ground = true;
  gi::ControlsWatch rec;
  gi::Watched w = seen(he, 0);
  w.has_commands = true;
  rec.begin({}, hands(), {}, w);
  double t = 0;
  for (int i = 0; i < 100; i++) {
    const gi::WatchedCommand c{.seconds = 0.01, .forward = 1, .also = {}};
    he = walk(he, 1, 0, 0, 0.01);
    t += 0.01;
    w = seen(he, t);
    w.has_commands = true;
    if (i == 50 || i == 51) continue;
    w.commands = {c};
    w.lost = i == 52 ? 2 : 0;
    CHECK(rec.add(w));
  }
  CHECK(rec.lost() == 2 && std::abs(rec.seconds() - t) < 1e-6);
  const auto f = through_text(rec.finish());
  CHECK(f.start.fact("strays").starts_with("2 commands"));
  CHECK(play(f).worst < 0.1);
}

TEST(a_demo_of_places_alone_gives_keys_worked_out) {
  for (const double each : {0.013, 0.05}) {  // a server's rates: 77 and 20 a second
    gi::FitBody he;
    he.on_ground = true;
    gi::ControlsWatch rec;
    rec.begin({}, hands(), by_keys, seen(he, 0));
    double t = 0, next = each;
    const double s = 0.0025;  // he moves in finer steps than anything recorded
    while (t < 4) {
      const auto c = command_at(t, s);
      he.place.angles = {c.pitch, c.yaw, 0};
      he = walk(he, c.forward, c.side, c.held, s);
      t += s;
      if (t + 1e-9 < next) continue;
      next += each;
      gi::Watched w = seen(he, t);
      for (double& x : w.place.at) x = std::round(x * 8) / 8;  // as a demo rounds it
      CHECK(rec.add(w));
    }
    CHECK(!rec.exact());
    CHECK_MSG(rec.worst() < 6, std::to_string(rec.worst()));
    CHECK(rec.moved() == 0);
    const auto f = through_text(rec.finish());
    CHECK(f.start.fact("controls").find("worked out") != std::string_view::npos);
    CHECK(!f.start.fact("strays").empty());
    const Played p = play(f);
    CHECK_MSG(p.worst < 8, std::to_string(p.worst));
    CHECK(p.body.place.at[0] > 400);  // the step was jumped
  }
}

TEST(what_no_key_explains_is_counted_and_passed) {
  gi::FitBody he;
  he.on_ground = true;
  gi::ControlsWatch rec;
  rec.begin({}, hands(), by_keys, seen(he, 0));
  for (int i = 1; i <= 100; i++) {
    he = walk(he, 1, 0, 0, 0.014);
    if (i == 40) he.place.at[1] += 100;  // a teleporter
    gi::Watched w = seen(he, i * 0.014);
    w.at_once = i == 40;
    CHECK(rec.add(w));
  }
  CHECK(rec.moved() == 1);
  CHECK_MSG(rec.worst() < 4, std::to_string(rec.worst()));
}

// A teleporter turns him 90 degrees, in the moment he arrives or a few later (`late`), while his
// own hand turns him 2 more: only those 2 are the mouse's.
TEST(a_teleporters_turn_is_the_maps) {
  for (const bool exact : {true, false}) {
    for (const int late : {0, 3}) {
      gi::FitBody he;
      he.on_ground = true;
      gi::ControlsWatch rec;
      gi::Watched w = seen(he, 0);
      w.has_commands = exact;
      rec.begin({}, hands(), by_keys, w);
      constexpr double s = 0.014;
      for (int i = 1; i <= 100; i++) {
        if (i == 40) he.place.at[1] += 300;
        if (i == 40 + late) he.place.angles[1] += 90;
        if (i == 70) he.place.angles[1] += 2;
        he = walk(he, 1, 0, 0, s);
        w = seen(he, i * s);
        w.at_once = i == 40;
        w.has_commands = exact;
        if (exact)
          w.commands = {{.seconds = s, .yaw = he.place.angles[1], .forward = 1, .also = {}}};
        CHECK(rec.add(w));
      }
      double turned = 0;
      for (const gi::ControlsFrame& f : rec.finish().frames)
        for (const gi::Event& e : f.q.events)
          if (e.type == gi::EventType::mouse_motion) turned -= static_cast<double>(e.v[0]) * 0.066;
      CHECK_MSG(std::fabs(turned - 2) < 0.01, std::to_string(turned));
    }
  }
}

// A flick of the hand long after a teleporter, or without one, stays the hand's.
TEST(a_flick_of_the_hand_stays_his) {
  for (const int teleported : {0, 10}) {
    gi::FitBody he;
    gi::ControlsWatch rec;
    gi::Watched w = seen(he, 0);
    w.has_commands = true;
    rec.begin({}, hands(), {}, w);
    for (int i = 1; i <= 60; i++) {
      if (i == 50) he.place.angles[1] = 90;
      w = seen(he, i * 0.014);
      w.has_commands = true;
      w.at_once = i == teleported;
      w.commands = {{.seconds = 0.014, .yaw = he.place.angles[1], .also = {}}};
      CHECK(rec.add(w));
    }
    double turned = 0;
    for (const gi::ControlsFrame& f : rec.finish().frames)
      for (const gi::Event& e : f.q.events)
        if (e.type == gi::EventType::mouse_motion) turned -= static_cast<double>(e.v[0]) * 0.066;
    CHECK_MSG(std::fabs(turned - 90) < 0.01, std::to_string(turned));
  }
}

TEST(it_ends_when_it_is_no_longer_one_players_one_way) {
  gi::FitBody he;
  const auto after = [&](auto change) {
    gi::ControlsWatch rec;
    rec.begin({}, hands(), by_keys, seen(he, 5));
    CHECK(rec.add(seen(he, 5.1)));
    gi::Watched w = seen(he, 5.2);
    change(w);
    const bool goes_on = rec.add(w);
    CHECK(goes_on == rec.ended().empty());
    CHECK(!rec.finish().frames.empty());
    return goes_on;
  };
  CHECK(!after([](gi::Watched& w) { w.player = 4; }));
  CHECK(!after([](gi::Watched& w) { w.t = 2; }));
  CHECK(!after([](gi::Watched& w) { w.t = 60; }));
  CHECK(!after([](gi::Watched& w) { w.dead = true; }));
  CHECK(after([](gi::Watched& w) { w.t = 5.1; }));
}
