// A scene camera's file read and its view worked out (rtcw_camera_path.hpp).
//
// ge:summary Return to Castle Wolfenstein's .camera files read, and the view along their paths
// ge:keywords rtcw camera cutscene scene spline path target feather wait fov
// ge:skill camera shooter
// ge:test tests/rtcw_camera_path_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_camera_path.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "gen3/angles.hpp"
#include "gen3/oob.hpp"
#include "gen3/words.hpp"

namespace ge::classic {

namespace {

using ge::shooter::Vec3f;

constexpr int32_t kFeatherMs = 1000;    // how long a camera takes to gather or lose its speed
constexpr size_t kMostCorners = 65536;  // of one way: a finer one is a damaged file
constexpr float kFinestStep = 0.001f;
constexpr float kCoarseStep = 0.025f;  // a curve's when the file gives none

// The kinds of event that do something; a file may hold others.
enum EventKind : uint8_t {
  kWaits = 1,
  kLooksAt = 4,
  kZooms = 6,
  kStops = 9,
  kFadesOut = 11,
  kFadesIn = 12,
  kFeathers = 13,
};
struct Event {
  std::string text;
  int32_t kind = 0;
  int32_t at_ms = 0;
};

int32_t in_ms(float seconds) { return static_cast<int32_t>(seconds * 1000.0f); }
float number(const std::string& word) { return std::strtof(word.c_str(), nullptr); }

float apart(Vec3f a, Vec3f b) {
  const Vec3f d = b - a;
  return ge::shooter::root_of(d.x * d.x + d.y * d.y + d.z * d.z);
}

class File {
 public:
  File(std::string_view text, std::string& error) : words_(text), error_(error) {}

  bool read(RtcwCameraPath& path) {
    while (next()) {
      if (word_ == "}") return ready(path);
      const std::string_view key = word_;
      if (key == "time") {
        if (!next()) break;
        seconds_ = number(word_);
      } else if (key.starts_with("camera_")) {
        has_way_ = true;
        if (!way(path.way)) return false;
      } else if (key.starts_with("target_")) {
        if (!way(path.targets.emplace_back())) return false;
      } else if (key == "event") {
        if (!event(events_.emplace_back())) return false;
      } else if (key == "fov") {
        if (!fov(path.fov)) return false;
      }
    }
    return broken("the file ends inside a block");
  }

 private:
  // The next word; a bracket that closes right after a number is a word of its own.
  bool next(bool cross_lines = true) {
    if (closes_) {
      closes_ = false;
      word_ = ")";
      return true;
    }
    if (!words_.next(word_, cross_lines)) return false;
    closes_ = word_.size() > 1 && word_.back() == ')';
    if (closes_) word_.pop_back();
    return true;
  }
  bool broken(const char* what) {
    error_ = "line " + std::to_string(words_.line()) + ": " + what;
    return false;
  }
  bool opens() { return (next() && word_ == "{") || broken("expected {"); }

  // The rest of a `( x y z )` whose bracket is read.
  bool place(Vec3f& at) {
    for (float* n : {&at.x, &at.y, &at.z}) {
      if (!next()) return broken("a place needs three numbers");
      *n = number(word_);
    }
    return (next() && word_ == ")") || broken("expected ) after a place");
  }

  bool way(RtcwCameraWay& w) {
    if (!opens()) return false;
    while (next()) {
      if (word_ == "}") return true;
      if (word_ == "target") {
        if (!curve(w)) return false;
      } else if (word_ == "(") {
        if (!place(w.corners.emplace_back())) return false;
      } else if (word_ == "name" || word_ == "time") {
        // A name may be left out, and the line then ends.
        const bool named = word_ == "name";
        if (!next(false)) break;
        if (named)
          w.name = word_;
        else
          w.time_ms = std::atoi(word_.c_str());
      }
    }
    return broken("the file ends inside a camera's way");
  }

  bool curve(RtcwCameraWay& w) {
    if (!opens()) return false;
    std::vector<Vec3f> through;
    float step = kCoarseStep;
    while (next()) {
      if (word_ == "}") return bend(through, step, w);
      if (word_ == "(") {
        if (!place(through.emplace_back())) return false;
      } else if (word_ == "granularity") {
        if (!next()) break;
        step = number(word_);
      }
    }
    return broken("the file ends inside a curve");
  }

  // The curve through each four of the points in turn, cut into steps.
  bool bend(const std::vector<Vec3f>& through, float step, RtcwCameraWay& w) {
    if (through.size() < 4) return broken("a curve needs four points or more");
    if (!(step >= kFinestStep)) return broken("a curve's granularity is too fine");
    for (size_t first = 0; first + 4 <= through.size(); ++first) {
      const Vec3f* p = &through[first];
      float t = 0;
      while (t < 1.001f) {
        const float left = 1 - t, t2 = t * t, t3 = t2 * t;
        w.corners.push_back(p[0] * (left * left * left / 6) + p[1] * ((3 * t3 - 6 * t2 + 4) / 6) +
                            p[2] * ((3 * t2 - 3 * t3 + 3 * t + 1) / 6) + p[3] * (t3 / 6));
        t += step;
      }
      if (w.corners.size() > kMostCorners) return broken("a curve has too many steps");
    }
    return true;
  }

  bool event(Event& e) {
    if (!opens()) return false;
    while (next()) {
      if (word_ == "}") return true;
      const std::string key = word_;
      if (!next()) break;
      if (key == "type") e.kind = std::atoi(word_.c_str());
      if (key == "param") e.text = word_;
      if (key == "time") e.at_ms = std::atoi(word_.c_str());
    }
    return broken("the file ends inside an event");
  }

  bool fov(float& across) {
    if (!opens()) return false;
    while (next()) {
      if (word_ == "}") return true;
      const bool own = word_ == "fov";
      if (!next()) break;
      if (own) across = number(word_);
    }
    return broken("the file ends inside the fov");
  }

  // What the events make of the ways, now that all is read.
  bool ready(RtcwCameraPath& path) {
    if (!has_way_ || path.way.corners.empty()) return broken("the file names no camera");
    measure(path.way);
    // The whole scene's length, whatever the way itself says: a searchlight's says nothing.
    path.way.time_ms = in_ms(seconds_);
    for (RtcwCameraWay& t : path.targets) {
      if (t.corners.empty()) return broken("a target has no place");
      measure(t);
    }
    float seconds = seconds_;
    int32_t stops_ms = -1;
    for (const Event& e : events_) {
      const float value = number(e.text);
      switch (e.kind) {
        case kFeathers:
          path.ramps.push_back({0, 1, 0, kFeatherMs});
          path.ramps.push_back({1, 0, in_ms(seconds_) - kFeatherMs, kFeatherMs});
          break;
        case kWaits:
          waits(path, e.at_ms, in_ms(value));
          seconds += value;
          break;
        case kLooksAt:
          path.turns.push_back({target(path, e.text), e.at_ms, 0});
          break;
        case kZooms: {
          const size_t gap = e.text.find_first_of(" \t,");
          const float over = gap == std::string::npos ? 0 : number(e.text.substr(gap + 1));
          // A change that takes no time never happens.
          if (over > 0) path.zooms.push_back({value, e.at_ms, in_ms(over)});
          break;
        }
        case kFadesOut:
        case kFadesIn:
          path.fades.push_back({e.kind == kFadesOut, e.at_ms, in_ms(value)});
          break;
        case kStops:
          stops_ms = stops_ms < 0 ? e.at_ms : std::min(stops_ms, e.at_ms);
          break;
        default:
          break;
      }
    }
    path.ends_ms = (static_cast<int32_t>(seconds) + 1) * 1000;
    if (stops_ms >= 0) path.ends_ms = std::min(path.ends_ms, stops_ms);
    // Each target's way is run until the next is looked at; the last takes what is left.
    int32_t left = in_ms(seconds);
    for (size_t n = 0; n < path.turns.size(); ++n) {
      RtcwCameraTurn& turn = path.turns[n];
      turn.over_ms = n + 1 < path.turns.size() ? path.turns[n + 1].at_ms : left;
      left -= turn.over_ms;
    }
    return true;
  }

  static void waits(RtcwCameraPath& path, int32_t at, int32_t stand) {
    const int32_t slows = std::min(at, kFeatherMs);
    path.ramps.push_back({1, 0, at - slows, slows});
    path.ramps.push_back({0, 0, at, stand});
    path.ramps.push_back({0, 1, at + stand, kFeatherMs});
  }

  // A name no target has leaves the camera on the one it looked at.
  static int32_t target(const RtcwCameraPath& path, const std::string& name) {
    for (size_t n = 0; n < path.targets.size(); ++n)
      if (ge::gen3::same_word(path.targets[n].name, name)) return static_cast<int32_t>(n);
    return path.turns.empty() ? 0 : path.turns.back().target;
  }

  static void measure(RtcwCameraWay& w) {
    for (size_t n = 1; n < w.corners.size(); ++n) w.length += apart(w.corners[n - 1], w.corners[n]);
  }

  ge::gen3::WordReader words_;
  std::string& error_;
  std::string word_;
  std::vector<Event> events_;
  float seconds_ = 0;
  bool has_way_ = false;
  bool closes_ = false;
};

// The place `far` along the way.
Vec3f along(const RtcwCameraWay& w, float far) {
  for (size_t n = 1; n < w.corners.size(); ++n) {
    const Vec3f a = w.corners[n - 1], b = w.corners[n];
    const float step = apart(a, b);
    if (far < step) return a + (b - a) * (std::max(far, 0.0f) / step);
    far -= step;
  }
  return w.corners.back();
}

// How much of `ms` a way runs at full speed, the ramps' losses taken off.
float at_speed(const std::vector<RtcwCameraRamp>& ramps, int32_t ms) {
  float run = static_cast<float>(ms);
  for (const RtcwCameraRamp& r : ramps) {
    const auto over = static_cast<float>(r.over_ms);
    const float in = std::clamp(static_cast<float>(ms - r.at_ms), 0.0f, over);
    if (in > 0) run -= in * (1 - r.from) - in * in * (r.to - r.from) / (2 * over);
  }
  return std::max(run, 0.0f);
}

float far_in(const RtcwCameraWay& w, float ms, int32_t over_ms) {
  return over_ms > 0 ? w.length * (ms / static_cast<float>(over_ms)) : 0;
}

}  // namespace

bool rtcw_camera_read(std::string_view text, RtcwCameraPath& path, std::string& error) {
  path = {};
  return File(text, error).read(path);
}

RtcwCameraView rtcw_camera_view(const RtcwCameraPath& path, int32_t ms) {
  RtcwCameraView view;
  view.at = along(path.way, far_in(path.way, at_speed(path.ramps, ms), path.way.time_ms));

  view.fov = path.fov;
  for (const RtcwCameraZoom& z : path.zooms) {
    if (ms < z.at_ms) continue;
    const float done = static_cast<float>(ms - z.at_ms) / static_cast<float>(z.over_ms);
    view.fov += (z.fov - view.fov) * std::min(done, 1.0f);
  }

  if (path.targets.empty()) return view;
  RtcwCameraTurn turn;
  for (const RtcwCameraTurn& t : path.turns)
    if (ms >= t.at_ms) turn = t;
  const RtcwCameraWay& looks = path.targets[static_cast<size_t>(turn.target)];
  const Vec3f to =
      along(looks, far_in(looks, static_cast<float>(ms - turn.at_ms), turn.over_ms)) - view.at;
  if (to.x != 0 || to.y != 0 || to.z != 0) view.angles = ge::gen3::to_angles(to);
  return view;
}

std::string rtcw_camera_file(std::string_view name) {
  const size_t slash = name.find_last_of("/\\");
  const size_t dot = name.find_last_of('.');
  if (dot != std::string_view::npos && (slash == std::string_view::npos || dot > slash))
    name = name.substr(0, dot);
  return "cameras/" + std::string(name) + ".camera";
}

}  // namespace ge::classic
