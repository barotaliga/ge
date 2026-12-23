// FOLLOWING A FOUND WAY WITH THE KEYS (way.hpp): for each moment, where to look and what to press
// so that the player's own move takes him along it. It reads nothing but where he is and how he
// moves, so it serves any game whose player walks, jumps, swims and climbs; a game turns `WayKeys`
// into its command (`way_command` does it for the shooter kit's).
//
// HOW EACH LEG IS GONE. On foot he makes for the next place, or for one further on once he is past
// it, steering against what carries him aside. Up onto a ledge where he can only stoop he jumps
// standing and stoops once he is off the ground. A leap is run at from as far back as its speed
// asks and let go at the edge; in the air he keeps to the speed that lands him on the spot. He
// walks off an edge slowly and holds himself over the landing. On a ladder he faces the rungs,
// looks up or down it, and steps off at the floor he wants. Down one he turns to the rungs first
// and goes out over the edge backwards (or sideways, as they stand), so that a game whose ladder
// holds only one who faces it has him from the first moment. In the water he looks where he swims.
//
// He is LOST (`WayFeet::lost`) when he has got no nearer for a while, or has come down somewhere
// else: the caller then asks for a new way from where he is.
//
// ge:summary The keys that take a player along a found way, leg by leg, and when he has lost it
// ge:keywords way follow feet keys steer run-up take-off landing ladder swim stoop lost stuck
// ge:keywords way_feet way_keys way_command
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_feet_test.cpp
#pragma once

#include <cstddef>
#include <vector>

#include "shooter/pmove.hpp"
#include "shooterbots/way.hpp"

namespace ge::shooterbots {

struct WayKeys {
  float yaw = 0, pitch = 0;  // degrees, pitch down
  float ahead = 0;           // -1..1 of his full speed, the way he looks; under 0 backwards
  float side = 0;            // the same to his right
  bool sprint = false;       // the two are of his leaping speed (`WayWalker::leap`), not his run
  bool jump = false;
  bool low = false;
};

// What of him the feet read.
struct WaySelf {
  Vec3f at, velocity;
  bool ground = false;  // stands on something
  bool water = false;   // swims
};

class WayFeet {
 public:
  void set(const Way& way, const WayWalker& body);
  // The keys for the next `seconds`.
  WayKeys step(const WaySelf& self, float seconds);
  [[nodiscard]] bool there() const { return next_ >= steps_.size(); }
  [[nodiscard]] bool lost() const { return lost_; }
  [[nodiscard]] size_t next() const { return next_; }  // the step he makes for

 private:
  enum class Phase : uint8_t { go, back, run, air, hold };
  [[nodiscard]] bool reached(const WaySelf& self) const;
  [[nodiscard]] float rest_to_leap(ge::shooter::Vec3f at, float speed) const;
  void advance(const WaySelf& self);
  [[nodiscard]] Vec3f push(Vec3f to, float speed, const WaySelf& self, float full) const;
  void toward(Vec3f to, float speed, const WaySelf& self, WayKeys& keys) const;
  void leap(const WaySelf& self, float seconds, WayKeys& keys);
  void ladder(const WaySelf& self, WayKeys& keys);
  void swim(const WaySelf& self, WayKeys& keys) const;
  void drop(const WaySelf& self, WayKeys& keys) const;
  void walk(const WaySelf& self, WayKeys& keys) const;
  bool headway(const WaySelf& self, float seconds, bool passed);

  std::vector<WayPace> steps_;
  WayWalker body_;
  size_t next_ = 0;
  Phase phase_ = Phase::go;
  float phase_s_ = 0;
  bool lost_ = false;
  bool jumped_ = false;  // the key was down the last time
  float stuck_s_ = 0;
  Vec3f stuck_at_;
};

// The shooter kit's command for those keys, `msec` long.
MoveCmd way_command(const WayKeys& keys, const WayWalker& body, int msec);

}  // namespace ge::shooterbots
