// The play-back's log (controls_log.hpp): each picture's standing held against the last one's.
//
// ge:summary Works out landings, hurt, stuck and the rest from how the player stands each picture
// ge:keywords controls-log landed hurt stuck took-off teleported entered-liquid
// ge:skill input
// ge:test tests/input_move_script_test.cpp
#include "input/controls_log.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <utility>

namespace ge::input {
namespace {

constexpr double kStep = 0.1;    // off the ground for less is a stair, not a jump
constexpr double kStuck = 0.5;   // no way made for this long with a key down
constexpr double kNoWay = 2.0;   // how far is no way, units
constexpr double kCarried = 64;  // farther in a picture than his speed took him

template <class... A>
std::string words(const char* format, A... a) {
  std::array<char, 320> out{};
  std::snprintf(out.data(), out.size(), format, a...);
  return out.data();
}

double flat(const std::array<double, 3>& v) { return std::hypot(v[0], v[1]); }
std::string at(const ControlsPlace& p) {
  return words("at %.1f %.1f %.1f", p.at[0], p.at[1], p.at[2]);
}
double whole(double v) { return std::round(v) + 0.0; }  // never "-0"

}  // namespace

void ControlsLog::say(double t, std::string_view what) {
  lines_.push_back(words("controls %.3f ", t) + std::string(what));
}

std::vector<std::string> ControlsLog::take() { return std::exchange(lines_, {}); }

bool ControlsLog::frame(double t, const ControlsSense& s, std::string_view holding) {
  const ControlsPlace& p = s.place;
  if (first_) {
    first_ = false;
    last_ = took_off_ = rested_ = p;
    health_ = s.health;
    rested_at_ = took_off_at_ = last_t_ = t;
    in_ = s.in;
    dead_ = s.dead;
    air_ = told_air_ = !s.on_ground;
    next_ = t;
  }
  const double dt = t - last_t_;
  const bool was_stuck = stuck_;
  const double fastest = std::max(std::hypot(flat(p.velocity), p.velocity[2]),
                                  std::hypot(flat(last_.velocity), last_.velocity[2]));
  if (apart(p, last_) > kCarried + 2 * fastest * dt) {
    say(t, "carried to" + at(p).substr(2) + " from" + at(last_).substr(2));
    took_off_ = p;
    took_off_at_ = t;
  }
  if (!s.on_ground && !air_) {
    air_ = true;
    told_air_ = false;
    took_off_ = last_;
    took_off_.velocity = p.velocity;
    took_off_at_ = last_t_;
  }
  if (air_ && !told_air_ && t - took_off_at_ >= kStep) {
    told_air_ = true;
    say(took_off_at_,
        "left the ground " + at(took_off_) +
            words(", speed %.0f, up %.0f", flat(took_off_.velocity), whole(took_off_.velocity[2])));
  }
  if (s.on_ground && air_) {
    air_ = false;
    if (told_air_)
      say(t, "landed " + at(p) +
                 words(": %.2f s in the air, %.0f across, %.0f up", t - took_off_at_,
                       std::hypot(p.at[0] - took_off_.at[0], p.at[1] - took_off_.at[1]),
                       whole(p.at[2] - took_off_.at[2])));
  }
  if (s.in != in_) {
    if (!in_.empty()) say(t, "left " + in_ + " " + at(p));
    if (!s.in.empty()) say(t, "entered " + std::string(s.in) + " " + at(p));
    in_ = s.in;
  }
  if (s.health < health_)
    say(t, words("hurt %.0f, health %.0f", health_ - s.health, s.health) +
               (s.in.empty() ? "" : ", in " + std::string(s.in)));
  health_ = s.health;
  if (s.dead && !dead_) say(t, "died " + at(p));
  dead_ = s.dead;
  if (holding.empty() || dead_ || apart(p, rested_) > kNoWay) {
    if (stuck_ && !dead_ && apart(p, rested_) > kNoWay) say(t, "moving again " + at(p));
    stuck_ = false;
    rested_ = p;
    rested_at_ = t;
  } else if (!stuck_ && t - rested_at_ >= kStuck) {
    stuck_ = true;
    say(t, "stuck " + at(p) + words(": no way made in %.1f s, holding ", kStuck) +
               std::string(holding));
  }
  if (every_ > 0 && t >= next_) {
    say(t, at(p) +
               words(" look %.1f %.1f speed %.0f up %.0f %s health %.0f", p.angles[0], p.angles[1],
                     flat(p.velocity), whole(p.velocity[2]),
                     !s.in.empty() ? ("in " + std::string(s.in)).c_str()
                     : s.on_ground ? "ground"
                                   : "air",
                     s.health) +
               (holding.empty() ? "" : " holding " + std::string(holding)));
    next_ = t + every_;
  }
  last_ = p;
  last_t_ = t;
  return stuck_ && !was_stuck;
}

}  // namespace ge::input
