// The movement script on the player (move_script.hpp): before each picture it looks where he is,
// takes the steps that are due and turns the view by the mouse counts that are still missing.
//
// ge:summary A movement script played picture by picture off where the player is and looks
// ge:keywords move-runner move-script until track aim closed-loop mouse-counts tap hold
// ge:skill input
// ge:test tests/input_move_script_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

#include "input/move_script.hpp"
#include "input/names.hpp"

namespace ge::input {
namespace {

using Kind = MoveStep::Kind;

constexpr DeviceId kKeyboard = kTapeDevice + 1, kMouse = kTapeDevice + 2;
constexpr double kDegrees = 180 / std::numbers::pi;
constexpr double kSettle = 0.5;            // a turning's end waited for, past its time
constexpr double kTrackSpeed = 720;        // degrees a second a tracked point is followed at
constexpr uint64_t kLateNs = 100'000'000;  // behind by more: the pace starts over from here
constexpr int kAtOnce = 1000;              // steps begun in one picture

// The shorter way from yaw `a` to `b`, to the left positive.
double around(double a, double b) { return std::remainder(b - a, 360.0); }

template <class... A>
std::string words(const char* format, A... a) {
  std::array<char, 256> out{};
  std::snprintf(out.data(), out.size(), format, a...);
  return out.data();
}

bool holds(const MoveTest& t, const ControlsSense& s) {
  const auto& p = s.place;
  const double speed = std::hypot(p.velocity[0], p.velocity[1]);
  const auto value = [&] {
    switch (t.of) {
      case 'x':
        return p.at[0];
      case 'y':
        return p.at[1];
      case 'z':
        return p.at[2];
      case 's':
        return speed;
      case 'u':
        return p.velocity[2];
      case 'h':
        return s.health;
      case 'p':
        return p.angles[0];
      default:
        return p.angles[1];
    }
  };
  switch (t.kind) {
    case MoveTest::Kind::more:
      return value() > t.than;
    case MoveTest::Kind::less:
      return value() < t.than;
    case MoveTest::Kind::near: {
      const double flat = std::hypot(p.at[0] - t.at[0], p.at[1] - t.at[1]);
      return (t.flat ? flat : std::hypot(flat, p.at[2] - t.at[2])) <= t.than;
    }
    case MoveTest::Kind::ground:
      return s.on_ground;
    case MoveTest::Kind::air:
      return !s.on_ground;
    case MoveTest::Kind::still:
      return speed < 1 && std::fabs(p.velocity[2]) < 1;
    case MoveTest::Kind::dead:
      return s.dead;
    case MoveTest::Kind::dry:
      return s.in.empty();
    case MoveTest::Kind::in:
      return s.in == t.liquid;
  }
  return false;
}

// Pitch and yaw from the player's eye to a point; `flat` leaves the pitch he has.
std::array<double, 2> toward(const ControlsSense& s, const std::array<double, 3>& to, bool flat) {
  const double x = to[0] - s.place.at[0], y = to[1] - s.place.at[1];
  const double z = to[2] - s.place.at[2] - s.eye, far = std::hypot(x, y);
  return {flat ? s.place.angles[0] : std::atan2(-z, far) * kDegrees,
          far > 0 ? std::atan2(y, x) * kDegrees : s.place.angles[1]};
}

}  // namespace

void MoveRunner::begin(const MoveScript& script, ControlsPace pace, const InputState& live,
                       uint64_t clock_ns, uint64_t wall_ns) {
  *this = {};
  script_ = &script;
  pace_ = pace;
  live_ = live;
  clock0_ns_ = clock_ns;
  wall0_ns_ = wall_ns;
}

uint64_t MoveRunner::due_ns() const {
  return pace_ != ControlsPace::frames || done_ ? 0 : wall0_ns_ + at_ns_ + picture_ns_;
}

std::string MoveRunner::holding() const {
  std::string out;
  for (const Down& d : down_) out += (out.empty() ? "" : " ") + d.button.name;
  return out;
}

void MoveRunner::press(const MoveButton& b, bool down, Queue& q) {
  if (b.mouse)
    q.push(button_event(wall_ns_, kMouse, EventType::mouse_button, b.code, down));
  else
    q.push(key_event(wall_ns_, kKeyboard, b.code, down));
}

void MoveRunner::fail(const MoveStep& s, const std::string& why, const ControlsSense& sense) {
  const auto& p = sense.place;
  failed_line_ = s.line;
  failed_ = "line " + std::to_string(s.line) + ": " + s.words + ": " + why +
            words(" He is at %.1f %.1f %.1f, looks %.1f %.1f, speed %.0f, %s.", p.at[0], p.at[1],
                  p.at[2], p.angles[0], p.angles[1], std::hypot(p.velocity[0], p.velocity[1]),
                  sense.on_ground ? "on the ground" : "in the air");
  done_ = true;
}

// Takes the step on; whether it is over.
bool MoveRunner::step(const MoveStep& s, bool fresh, const ControlsSense& sense, Queue& q) {
  const double now = seconds();
  const auto same = [](const MoveButton& b) {
    return [&b](const Down& d) { return d.button.mouse == b.mouse && d.button.code == b.code; };
  };
  switch (s.kind) {
    case Kind::hold:
    case Kind::tap:
      for (const MoveButton& b : s.buttons) {
        const double until = s.kind == Kind::tap ? now + s.ms / 1000 : -1;
        const auto it = std::ranges::find_if(down_, same(b));
        if (it != down_.end() && s.kind == Kind::hold) {
          it->until = until;
          continue;
        }
        if (it != down_.end()) {  // tapped while down: let go first
          press(b, false, q);
          down_.erase(it);
        }
        press(b, true, q);
        down_.push_back({b, until});
      }
      return true;
    case Kind::release:
      std::erase_if(down_, [&](const Down& d) {
        const bool go = s.buttons.empty() ||
                        std::ranges::any_of(s.buttons, [&](const auto& b) { return same(b)(d); });
        if (go) press(d.button, false, q);
        return go;
      });
      return true;
    case Kind::wait:
      return now - since_ >= s.ms / 1000 - 1e-9;
    case Kind::pictures:
      picture_ns_ = static_cast<uint64_t>(std::llround(s.ms * 1e6));
      return true;
    case Kind::say:
      return true;
    case Kind::run:
      commands_.push_back(s.text);
      return true;
    case Kind::check:
    case Kind::until: {
      const bool so = std::ranges::all_of(s.tests, [&](const auto& t) { return holds(t, sense); });
      if (so) return true;
      if (s.kind == Kind::check)
        fail(s, "it is not so.", sense);
      else if (sense.dead && std::ranges::none_of(s.tests, [](const MoveTest& t) {
                 return t.kind == MoveTest::Kind::dead;
               }))
        fail(s, "he died.", sense);
      else if (now - since_ >= s.limit)
        fail(s, words("not so after %g seconds.", s.limit), sense);
      return false;
    }
    case Kind::turn:
    case Kind::look:
    case Kind::face:
    case Kind::track:
      break;
  }
  if (fresh) {
    const auto& a = sense.place.angles;
    // From where the last turning was to end, so quarter turns add up to a whole one.
    const bool there = gaze_.line != 0 && std::fabs(gaze_.to[0] - a[0]) < 0.2 &&
                       std::fabs(around(gaze_.to[1], a[1])) < 0.2;
    const bool on = !gaze_.track && (gaze_.on || there);
    const std::array<double, 2> base = on ? gaze_.to : std::array<double, 2>{a[0], a[1]};
    gaze_ = {.on = true,
             .track = s.kind == Kind::track,
             .flat = s.flat,
             .from = {a[0], a[1]},
             .to = {},
             .point = s.to,
             .begun = now,
             .over = s.ms / 1000,
             .line = s.line};
    gaze_.to = s.kind == Kind::turn   ? std::array<double, 2>{base[0] + s.to[1],
                                                              a[1] + around(a[1], base[1]) - s.to[0]}
               : s.kind == Kind::look ? std::array<double, 2>{s.to[0], s.to[1]}
                                      : toward(sense, s.to, s.flat);
    // A turning goes the way it says, all the way round if need be; a look the shorter way.
    if (s.kind != Kind::turn) gaze_.to[1] = a[1] + around(a[1], gaze_.to[1]);
    gaze_.to[0] = std::clamp(gaze_.to[0], -90.0, 90.0);
    const bool side = std::fabs(gaze_.to[1] - a[1]) > 0.1,
               down = std::fabs(gaze_.to[0] - a[0]) > 0.1;
    if ((side && sense.degrees_a_count[0] == 0) || (down && sense.degrees_a_count[1] == 0)) {
      fail(s,
           "the mouse does not turn the view here: a key such as +strafe is down, or free look is "
           "off.",
           sense);
      return false;
    }
  }
  if (s.meanwhile) return true;
  if (gaze_.track) return now - gaze_.begun >= gaze_.over;
  return !gaze_.on;
}

void MoveRunner::gaze(const ControlsSense& sense, Queue& q) {
  if (!gaze_.on) return;
  const double now = seconds(), in = now - gaze_.begun;
  const double pitch = sense.place.angles[0], yaw = sense.place.angles[1];
  const double f = gaze_.over > 0 ? std::clamp(in / gaze_.over, 0.0, 1.0) : 1;
  const double eased = f * f * (3 - 2 * f);
  std::array<double, 2> want = gaze_.track ? toward(sense, gaze_.point, gaze_.flat) : gaze_.to;
  if (gaze_.track && f >= 1) {
    const double most = kTrackSpeed * static_cast<double>(picture_ns_) * 1e-9;
    want = {pitch + std::clamp(want[0] - pitch, -most, most),
            yaw + std::clamp(around(yaw, want[1]), -most, most)};
  } else {
    want[1] = gaze_.track ? gaze_.from[1] + around(gaze_.from[1], want[1]) : want[1];
    for (size_t i = 0; i < 2; i++) want[i] = gaze_.from[i] + (want[i] - gaze_.from[i]) * eased;
  }
  // What is missing, in whole counts, as a mouse sends them; what they leave is made up next time.
  const auto& k = sense.degrees_a_count;
  const double right = k[0] == 0 ? 0 : std::round(-around(yaw, want[1]) / k[0]);
  const double down = k[1] == 0 ? 0 : std::round((want[0] - pitch) / k[1]);
  if (right != 0 || down != 0)
    q.push(motion_event(wall_ns_, kMouse, static_cast<float>(right), static_cast<float>(down), 0, 0,
                        true));
  else if (f >= 1 && !gaze_.track)
    gaze_.on = false;
  // A view that cannot get there (looking further up than the game lets him) is as good as there.
  if (f >= 1 && !gaze_.track && in > gaze_.over + kSettle) {
    began_.push_back("line " + std::to_string(gaze_.line) +
                     words(": the view ended %.1f down and %.1f right of where it should",
                           pitch - gaze_.to[0], -around(gaze_.to[1], yaw)));
    gaze_.on = false;
  }
}

uint64_t MoveRunner::frame(uint64_t wall_ns, Queue& q, const ControlsSense& sense) {
  q.clear();
  q.read_ns = wall_ns_ = wall_ns;
  began_.clear();
  commands_.clear();
  if (first_) {
    release_held(live_, wall_ns, q);
    DeviceInfo d;
    d.id = kKeyboard;
    d.kind = DeviceKind::keyboard;
    d.key = "keyboard";
    q.plug(wall_ns, d);
    d.id = kMouse;
    d.kind = DeviceKind::mouse;
    d.key = "mouse";
    q.plug(wall_ns, d);
  }
  if (pace_ == ControlsPace::clock) {
    at_ns_ = std::max(at_ns_, wall_ns - wall0_ns_);
  } else {
    at_ns_ += picture_ns_;
    if (wall_ns > wall0_ns_ + at_ns_ + kLateNs) wall0_ns_ = wall_ns - at_ns_;
  }
  if (first_) since_ = seconds();
  first_ = false;

  std::erase_if(down_, [&](const Down& d) {
    const bool go = d.until >= 0 && seconds() >= d.until - 1e-9;
    if (go) press(d.button, false, q);
    return go;
  });
  const auto& steps = script_->steps;
  for (int n = 0; !done_ && next_ < steps.size() && n < kAtOnce; n++) {
    const MoveStep& s = steps[next_];
    const bool fresh = fresh_;
    if (fresh) {
      since_ = seconds();
      began_.push_back("line " + std::to_string(s.line) + ": " + s.words);
      fresh_ = false;
    }
    if (!step(s, fresh, sense, q)) break;
    next_++;
    fresh_ = true;
  }
  gaze(sense, q);
  // The last tap is let go, the last turning ends and the last command has run before it is over.
  if (next_ >= steps.size() && commands_.empty() &&
      std::ranges::none_of(down_, [](const Down& d) { return d.until >= 0; }) &&
      (!gaze_.on || gaze_.track))
    done_ = true;
  update(tape_, q);
  return clock0_ns_ + at_ns_;
}

void MoveRunner::end(uint64_t wall_ns, Queue& q) {
  release_held(tape_, wall_ns, q);
  for (const DeviceId id : {kKeyboard, kMouse}) q.unplug(wall_ns, id);
  done_ = true;
}

}  // namespace ge::input
