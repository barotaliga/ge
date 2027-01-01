// The watched player's moments made into pictures of keys and mouse (controls_watch.hpp).
//
// ge:summary Turns a watched player's commands or movement into keys, mouse and a file's head
// ge:keywords controls-watch commands-to-keys mouse-counts part-of-a-picture weapon-key
// ge:skill input
// ge:test tests/input_controls_watch_test.cpp
#include "input/controls_watch.hpp"

#include <algorithm>
#include <cmath>
#include <map>

#include "core/num_text.hpp"
#include "input/controls_tape.hpp"
#include "input/names.hpp"

namespace ge::input {
namespace {

constexpr DeviceId kKeyboard = 1, kMouse = 2;  // as the file numbers them
constexpr double kSkipped = 1.0;  // the demo's time moved on by more than this: it was wound

// A teleporter's turn: how late it may come (a server tells it apart from the new place), and the
// degrees it is at least, as a step and as a speed, so that a hand's own turn is not taken for it.
constexpr double kTurnLate = 0.3, kTurnLeast = 20, kTurnSpeed = 400;

// The keys of the file: the event's name, the console's name for it.
struct Key {
  std::string_view name, bound;
};
enum Which : uint8_t {
  forward,
  back,
  left,
  right,
  jump,
  attack,
  crouch,
  walk,
  use,
  up,
  down,
  kAll
};
constexpr std::array<Key, kAll> kHandKeys = {{{"w", "w"},
                                              {"s", "s"},
                                              {"a", "a"},
                                              {"d", "d"},
                                              {"space", "space"},
                                              {"mouse_left", "mouse1"},
                                              {"c", "c"},
                                              {"left_shift", "shift"},
                                              {"e", "e"},
                                              {"r", "r"},
                                              {"f", "f"}}};
// For the commands he gave beside them, one key each in the order met.
constexpr std::array<std::string_view, 16> kSpare = {"1", "2", "3", "4", "5", "6", "7", "8",
                                                     "9", "0", "t", "g", "v", "b", "n", "m"};

double turn(double from, double to) { return std::remainder(to - from, 360.0); }

ControlsPlace between(const ControlsPlace& a, const ControlsPlace& b, double k) {
  ControlsPlace p;
  for (size_t i = 0; i < 3; i++) {
    p.at[i] = a.at[i] + (b.at[i] - a.at[i]) * k;
    p.velocity[i] = a.velocity[i] + (b.velocity[i] - a.velocity[i]) * k;
    p.angles[i] = a.angles[i] + turn(a.angles[i], b.angles[i]) * k;
  }
  return p;
}

std::string one_line(std::string_view s) {
  std::string out;
  for (const char c : s) out += static_cast<unsigned char>(c) < 32 || c == 127 ? ' ' : c;
  return out;
}

// The pictures given one by one: what is held, how far the view has come.
struct Hands {
  const WatchHands& of;
  ControlsStart& start;
  std::array<bool, kAll> held{};
  double pitch = 0, yaw = 0;  // where the mouse sent so far has turned him
  std::map<std::string, std::string_view> spare{};
  std::string_view tapped{};

  static void put(ControlsFrame& f, std::string_view name, bool down, uint64_t age) {
    const uint64_t t = f.t_ns - std::min(age, f.t_ns);
    if (name.starts_with("mouse_")) {
      if (const auto b = mouse_button_from_name(name.substr(6)))
        f.q.push(button_event(t, kMouse, EventType::mouse_button, static_cast<uint16_t>(*b), down));
    } else if (const auto k = key_from_name(name)) {
      f.q.push(key_event(t, kKeyboard, *k, down));
    }
  }

  // A key held for `part` of the picture (0 to 1): one that begins is pressed that long before the
  // picture's end, one that ends is let go that long after its start.
  void hold(ControlsFrame& f, Which k, double part, uint64_t length) {
    const auto of_it = [&](double p) {
      return static_cast<uint64_t>(
          std::llround(std::clamp(p, 0.0, 1.0) * static_cast<double>(length)));
    };
    if (!held[k] && part > 0) {
      put(f, kHandKeys[k].name, true, of_it(part));
      held[k] = true;
    } else if (held[k] && part < 1) {
      put(f, kHandKeys[k].name, false, of_it(1 - part));
      held[k] = false;
    }
  }

  void look(ControlsFrame& f, double to_pitch, double to_yaw) {
    const auto [r, d] = of.degrees_a_count;
    // As the file keeps them; what that leaves out goes into the next one.
    const auto counts = [](double degrees, double each) {
      return each == 0 ? 0.0 : std::round(degrees / each * 1000) / 1000;
    };
    const double x = counts(-turn(yaw, to_yaw), r), y = counts(to_pitch - pitch, d);
    yaw -= x * r;
    pitch += y * d;
    if (x != 0 || y != 0)
      f.q.push(
          motion_event(f.t_ns, kMouse, static_cast<float>(x), static_cast<float>(y), 0, 0, true));
  }

  void also(ControlsFrame& f, const std::string& command, uint64_t length) {
    if (!tapped.empty()) put(f, tapped, false, length);
    tapped = {};
    if (command.empty()) return;
    auto it = spare.find(command);
    if (it == spare.end()) {
      if (spare.size() == kSpare.size()) return;
      it = spare.emplace(command, kSpare[spare.size()]).first;
      start.binds.push_back({"game", std::string(it->second), command});
    }
    tapped = it->second;
    put(f, tapped, true, length);
  }
};

}  // namespace

void ControlsWatch::begin(ControlsStart start, const WatchHands& hands, FitStep step,
                          const Watched& first) {
  *this = {};
  start_ = std::move(start);
  hands_ = hands;
  step_ = std::move(step);
  last_ = first;
  name_ = one_line(first.name);
  exact_ = first.has_commands;
  start_.settings = hands_.settings;
  start_.place = first.place;
  tick_t_ = first.t;
  way_ = first.place;
  pitch_ = first.place.angles[0];
  yaw_ = first.place.angles[1];
}

void ControlsWatch::picture(Picture p, const ControlsPlace* before) {
  if (us_ >= next_place_us_ && (us_ == 0 || before != nullptr)) {
    if (us_ > 0) p.place = *before;
    next_place_us_ = us_ + kPlaceEveryNs / 1000;
  }
  us_ += static_cast<uint64_t>(std::llround(p.seconds * 1e6));
  pitch_ = p.pitch;
  yaw_ = p.yaw;
  pictures_.push_back(std::move(p));
}

bool ControlsWatch::turned_by_map(double pitch, double yaw, double seconds) {
  const double step = std::max(std::fabs(turn(yaw_, yaw)), std::fabs(pitch - pitch_));
  if (us_ >= turn_until_us_ || step < std::max(kTurnLeast, kTurnSpeed * seconds)) return false;
  turn_until_us_ = 0;  // it turns him once
  return true;
}

bool ControlsWatch::add(const Watched& w) {
  if (!ended_.empty()) return false;
  const double passed = w.t - last_.t;
  if (w.player != last_.player)
    ended_ = "You watch another player now.";
  else if (passed < -1e-6 || passed > kSkipped)
    ended_ = "Time was skipped here.";
  else if (w.dead)
    ended_ = "The player died.";
  if (!ended_.empty()) return false;

  if (w.at_once) turn_until_us_ = us_ + static_cast<uint64_t>(kTurnLate * 1e6);

  if (exact_) {
    // Where he was is known before the first one only.
    const ControlsPlace* before = &last_.place;
    // He most likely went on doing what he did.
    if (w.lost > 0 && !pictures_.empty()) {
      Picture same = pictures_.back();
      same.also.clear();
      same.given = false;
      same.place.reset();
      for (int i = 0; i < std::min(w.lost, 1000); i++) {
        picture(same, before);
        before = nullptr;
      }
    }
    lost_ += w.lost;
    for (const WatchedCommand& c : w.commands) {
      if (!(c.seconds > 0)) {
        // No time, so no picture of its own: what it asked for beside moving goes with the last.
        if (!c.also.empty() && !pictures_.empty() && pictures_.back().also.empty())
          pictures_.back().also = c.also;
        continue;
      }
      const bool given = turned_by_map(c.pitch, c.yaw, c.seconds);
      picture({c.seconds, c.pitch, c.yaw, c.forward, c.side, c.held, one_line(c.also), {}, given},
              before);
      before = nullptr;
    }
    last_ = w;
    return true;
  }
  if (passed > 0) add_ways(w);
  return true;
}

// The way from the last moment to this one, cut into pictures.
void ControlsWatch::add_ways(const Watched& w) {
  Watched to = w;
  to.at_once |= last_.at_once;
  if (to.also.empty()) to.also = last_.also;
  const double passed = to.t - last_.t;
  if (!to.knows_speed && !to.at_once)
    for (size_t i = 0; i < 3; i++)
      to.place.velocity[i] = (to.place.at[i] - last_.place.at[i]) / passed;
  if (!to.knows_speed && to.at_once) to.place.velocity = last_.place.velocity;
  if (!fitting_) {
    // His speed as he begins is only known once he has gone somewhere.
    if (!last_.knows_speed) last_.place.velocity = to.place.velocity;
    start_.place = way_ = last_.place;
    fit_.begin({last_.place, last_.on_ground, last_.own}, step_);
    fitting_ = true;
  }
  bool at_once = to.at_once;
  std::string also = one_line(to.also);
  // The map turns him in one picture, however far apart the demo's moments are.
  bool given =
      tick_t_ + hands_.picture <= to.t + 1e-9 &&
      turned_by_map(to.place.angles[0], to.place.angles[1], to.at_once ? 0.0 : to.t - tick_t_);
  if (given) last_.place.angles = to.place.angles;
  for (; tick_t_ + hands_.picture <= to.t + 1e-9; tick_t_ += hands_.picture) {
    // A teleporter's two ends have no way between them.
    const double k = to.at_once ? 1.0 : (tick_t_ + hands_.picture - last_.t) / passed;
    const ControlsPlace at = between(last_.place, to.place, std::clamp(k, 0.0, 1.0));
    fit_.step(at, hands_.picture, to.held, std::exchange(at_once, false));
    picture({hands_.picture,
             at.angles[0],
             at.angles[1],
             0,
             0,
             to.held,
             std::exchange(also, {}),
             {},
             std::exchange(given, false)},
            &way_);
    way_ = at;
  }
  // Moments closer than a picture: what they told waits for the next.
  last_ = to;
  last_.at_once = at_once;
  last_.also = also;
}

ControlsFile ControlsWatch::finish() {
  ControlsFile file;
  if (!exact_) {
    const std::vector<FitKeys> keys = fit_.keys();
    for (size_t i = 0; i < keys.size() && i < pictures_.size(); i++) {
      pictures_[i].forward = keys[i].forward;
      pictures_[i].side = keys[i].side;
      pictures_[i].held = keys[i].held;
    }
  }
  start_.set_fact("player", name_);
  start_.set_fact("play", "follow");  // to go where he went, not to repeat a fault
  if (exact_) {
    start_.set_fact("controls", "the player's own, command by command");
    if (lost_ > 0)
      start_.set_fact("strays", std::to_string(lost_) + (lost_ == 1 ? " command" : " commands") +
                                    " lost on the way here, filled in with the one before");
  } else {
    start_.set_fact("controls", "worked out from the movement: the keys pressed are not known");
    std::string strays = "at most " + core::num::to_fixed(fit_.worst(), 1) + " units";
    if (fit_.moved() > 0)
      strays += "; moved by something else " + std::to_string(fit_.moved()) +
                (fit_.moved() == 1 ? " time" : " times");
    start_.set_fact("strays", strays);
  }

  Hands h{hands_, start_};
  if (start_.place) {
    h.pitch = start_.place->angles[0];
    h.yaw = start_.place->angles[1];
  }
  uint64_t us = 0;
  std::array<bool, kAll> used{};
  file.frames.reserve(pictures_.size() + 1);
  const auto parts = [](const Picture& p) {
    const auto on = [&](uint32_t b) { return p.held & b ? 1.0 : 0.0; };
    std::array<double, kAll> out{};
    out[forward] = std::max(p.forward, 0.0);
    out[back] = std::max(-p.forward, 0.0);
    out[right] = std::max(p.side, 0.0);
    out[left] = std::max(-p.side, 0.0);
    out[jump] = on(kWatchJump);
    out[attack] = on(kWatchAttack);
    out[crouch] = on(kWatchCrouch);
    out[walk] = on(kWatchWalk);
    out[use] = on(kWatchUse);
    out[up] = on(kWatchUp);
    out[down] = on(kWatchDown);
    return out;
  };
  // The last picture lets go of everything.
  if (!pictures_.empty()) {
    Picture rest;
    rest.seconds = pictures_.back().seconds;
    rest.pitch = pictures_.back().pitch;
    rest.yaw = pictures_.back().yaw;
    rest.place = exact_ ? last_.place : way_;  // where he came to
    pictures_.push_back(rest);
  }
  for (const Picture& p : pictures_) {
    const auto length = static_cast<uint64_t>(std::llround(p.seconds * 1e6));
    us += length;
    ControlsFrame& f = file.frames.emplace_back();
    f.t_ns = us * 1000;
    f.place = p.place;
    h.also(f, p.also, length * 1000);
    const auto part = parts(p);
    for (uint8_t k = 0; k < kAll; k++) {
      used[k] |= part[k] > 0;
      h.hold(f, static_cast<Which>(k), part[k], length * 1000);
    }
    std::ranges::stable_sort(f.q.events, {}, &Event::t_ns);
    if (p.given) {
      h.pitch = p.pitch;
      h.yaw = p.yaw;
    }
    h.look(f, p.pitch, p.yaw);
  }
  const std::array<const std::string*, kAll> commands = {
      &hands_.forward, &hands_.back, &hands_.left, &hands_.right, &hands_.jump, &hands_.attack,
      &hands_.crouch,  &hands_.walk, &hands_.use,  &hands_.up,    &hands_.down};
  for (size_t k = 0; k < kAll; k++)
    if (used[k]) start_.binds.push_back({"game", std::string(kHandKeys[k].bound), *commands[k]});
  file.start = std::move(start_);
  file.complete = true;
  return file;
}

}  // namespace ge::input
