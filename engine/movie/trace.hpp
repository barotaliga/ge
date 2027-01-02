// A FILM IN NUMBERS (docs/movies.md § What looks wrong): the camera and everything in the picture,
// 60 times a second, with how each changed since the picture before, and on top what a viewer
// would call a fault: a camera that shakes, jerks or stands in a wall, a body that leaps, slides
// on still feet, flickers or skips in its animation. So whoever writes a film without seeing it
// move knows before anyone watches it. What the film asks for is no fault: its cuts, its shakes and
// the hand that holds the camera, a move that begins suddenly.
//
// No picture is drawn. The film's own actors are known here; a recording's players, their
// weapons and whatever else the game would draw come from its `drawn`.
//
// ge:summary movie_trace: camera and models picture by picture with their changes, and the faults
// ge:keywords movie trace debug jitter shake jerk jump slide flicker skip wall camera delta tsv
// ge:keywords fault movie_trace drawn tail missile rocket trail
// ge:skill movie debug
// ge:test tests/movie_trace_test.cpp
#pragma once

#include <array>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "movie/moment.hpp"

namespace ge::movie {

// What a missile trails: where its flame or its smoke starts and the way that points, as handed to
// the renderer. It has a place of its own because it can go wrong on its own.
struct Tail {
  Vec3 pos{0, 0, 0};
  double yaw = 0, pitch = 0;
};

// One model the game would draw in a moment.
struct Drawn {
  std::string name;  // the same for the same thing from picture to picture
  std::string model;
  std::string animation;  // "" for what has none
  Vec3 pos{0, 0, 0};      // the engine's axes
  double yaw = 0, pitch = 0, roll = 0;
  int frame = 0, last_frame = 0;
  double mix = 0;        // the share of `last_frame` still left
  bool moved = false;    // a respawn or a teleporter took it here since the picture before
  bool carried = false;  // it rides on another thing, which does the walking
  std::optional<Tail> tail{};
};
// Asked in rising time, `kTraceRate` a second.
using DrawnAt = std::function<void(const Moment&, std::vector<Drawn>&)>;
inline constexpr int kTraceRate = 60;

struct Fault {
  double from_s = 0, to_s = 0;
  std::string who, says;
};

class Trace {
 public:
  Trace(const Plan& plan, double from_s, double to_s, DrawnAt drawn = {});
  bool finished() const { return next_ > last_; }
  double time() const { return double(next_) / kTraceRate; }
  void next();
  size_t pictures() const { return size_t(next_ - first_); }

  std::vector<Fault> faults() const;  // by time; one that goes on is one
  std::string summary() const;        // a line a fault, or that there is none
  // The summary as lines of `#`, then a row a thing a picture, tab between.
  std::string text() const;

 private:
  struct Seen {  // a thing in the pictures before
    Vec3 pos{0, 0, 0}, step{0, 0, 0};
    double yaw = 0, pitch = 0, turn = 0, nod = 0;
    // A camera's change of step and of turn, the last two pictures': smooth, one is as its
    // neighbours are.
    std::array<Vec3, 2> bend{}, swing{};
    int pictures = 0;  // in a row
    int64_t at = -1;
    std::string animation;
    int frame = 0, lowest = 0;
    double yaw0 = 0, pitch0 = 0, went = 0, bent = 0;  // since it was first seen
    Vec3 way0{0, 0, 0};
    bool turned = false;
    Vec3 step0{0, 0, 0};  // the step before `step`
    std::optional<Tail> tail{};
    double still = 0;  // pictures at the recording's own speed, over the ground on one frame
  };
  struct Going {  // a fault that may not be over
    const char* kind = "";
    Fault fault;
    int count = 0;
    double most = 0, turn = 0;
  };
  void camera(const Moment& m);
  void thing(const Moment& m, const Drawn& d, bool recorded);
  void never_turns(const Moment& m, const Drawn& d, Seen& s, const Vec3& step);
  void missile(const Moment& m, const Drawn& d, const Seen& s, const Vec3& step);
  void row(const Moment& m, const char* kind, const std::string& name, const Vec3& pos, double yaw,
           double pitch, double roll, const Vec3& step, double turn, double change,
           const std::string& rest);
  void fault(const char* kind, const std::string& who, double t, double most, double turn = 0,
             const std::string& more = "");
  // A cut to another recording, or to another time of it: nothing goes on from before.
  void hidden(const Moment& m, const std::string& camera);
  void cut_to(const Source& now);
  bool asked(const Moment& m) const;
  bool in_wall(const Moment& m) const;

  const Plan& plan_;
  DrawnAt drawn_;
  int64_t first_ = 0, next_ = 0, last_ = 0;
  Seen lens_;
  int shot_ = -1;
  int filmed_ = -1;  // the shot of the picture before
  Source source_;
  std::map<std::string, Seen> seen_;
  std::vector<Going> faults_;
  std::string rows_;
};

}  // namespace ge::movie
