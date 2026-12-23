// The keys along a found way (way_feet.hpp).
//
// ge:summary Walking, leaping, climbing and swimming a found way by its keys, a step at a time
// ge:keywords way feet follow steer leap run-up ladder swim fall lost
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_feet_test.cpp
#include "shooterbots/way_feet.hpp"

#include <algorithm>
#include <cmath>

namespace ge::shooterbots {

namespace {

constexpr float kBeside = 10, kBesideBrink = 4;  // so near across he has reached a place
constexpr float kBesideTight = 1.5f;
constexpr float kStepPatience = 4;  // on his feet to one place, to and fro over it as well, s
constexpr float kGiven = 40;        // on rough ground: so far over a place he is still at it
constexpr float kPatience = 1.6f;   // without a body's length of headway, s
constexpr float kLineAhead = 8;     // beside an edge he makes for the line so far ahead of him
constexpr float kLeapSight = 96;    // how far ahead he looks for a place to leap from, units
constexpr float kHeadway = 24;
constexpr float kLongSwim = 64;  // a swim longer than this keeps to its line
constexpr float kSink = 12;      // how much deeper each second he tries a bank from, units

float across(Vec3f a, Vec3f b) {
  return root_of((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
}

bool on_feet(WayGait g) { return g == WayGait::walk || g == WayGait::stoop; }

}  // namespace

void WayFeet::set(const Way& way, const WayWalker& body) {
  steps_ = way.steps;
  body_ = body;
  next_ = steps_.empty() ? 0 : 1;
  phase_ = Phase::go;
  phase_s_ = stuck_s_ = 0;
  lost_ = false;
  stuck_at_ = steps_.empty() ? Vec3f{} : steps_[0].at;
}

bool WayFeet::reached(const WaySelf& self) const {
  const WayPace& s = steps_[next_];
  const float off = across(self.at, s.at);
  const float up = self.at.z - s.at.z;
  if ((s.marks & kWayWet) != 0) {
    if ((s.marks & kWayTight) != 0) return off < kBesideTight && std::fabs(up) < kBesideTight;
    return off < kBeside * 1.6f && std::fabs(up) < 14;
  }
  const bool then_walks = next_ + 1 >= steps_.size() || on_feet(steps_[next_ + 1].gait);
  // Off a bump of rough ground he flies over a place he walks to: he has been there all the same.
  const bool past = on_feet(s.gait) && then_walks && up > -2 && up < kGiven &&
                    (s.marks & (kWayBrink | kWayTight)) == 0;
  if (!past && std::fabs(up) > body_.step + 4) return false;
  if (!past && !self.ground && s.gait != WayGait::slide && !self.water) return false;
  const bool then_edge = next_ + 1 < steps_.size() && steps_[next_ + 1].gait != WayGait::walk &&
                         steps_[next_ + 1].gait != WayGait::stoop &&
                         steps_[next_ + 1].gait != WayGait::hop;
  if ((s.marks & kWayTight) != 0) return off < kBesideTight;
  // Along an edge no corner is cut: past it may be a wall he slides off by.
  if ((s.marks & kWayBrink) != 0 && !then_edge && next_ + 1 < steps_.size())
    return off < kBesideBrink;
  if (off < (then_edge ? 5 : kBeside)) return true;
  if (then_edge || next_ + 1 >= steps_.size()) return false;
  // A corner cut: this step is behind him once the one after it lies closer by; one he flies past,
  // where he cannot turn, once he is level with it.
  const Vec3f& then = steps_[next_ + 1].at;
  const float beyond =
      (self.at.x - s.at.x) * (then.x - s.at.x) + (self.at.y - s.at.y) * (then.y - s.at.y);
  if (past && !self.ground && off < kBeside * 5 && beyond > 0) return true;
  return off < kBeside * 2.4f && across(self.at, then) < across(s.at, then);
}

void WayFeet::advance(const WaySelf& self) {
  while (next_ < steps_.size() && phase_ != Phase::back && phase_ != Phase::run && reached(self)) {
    next_++;
    phase_ = Phase::go;
    phase_s_ = 0;
  }
}

// The push that makes for `to` at `speed` against what carries him aside, 1 long at `full` speed.
Vec3f WayFeet::push(Vec3f to, float speed, const WaySelf& self, float full) const {
  Vec3f dir{to.x - self.at.x, to.y - self.at.y, 0};
  const float far = normalize(dir);
  if (far < 0.5f) {
    dir = {-self.velocity.x, -self.velocity.y, 0};
    speed = std::min(speed, normalize(dir));
  }
  Vec3f wish = dir * speed;
  Vec3f off{wish.x - self.velocity.x, wish.y - self.velocity.y, 0};
  const WayGait how = steps_[next_].gait;
  if (!self.ground && how != WayGait::climb && how != WayGait::descend) {
    // In the air a push along how he flies already does nothing in some games: only the difference.
    const float need = normalize(off);
    return off * std::clamp(need * 4 / full, 0.f, 1.f);
  }
  wish = mad(wish, self.ground ? 0.5f : 1.f, off);
  const float want = std::min(normalize(wish), std::max(speed, 1.f));
  return wish * std::clamp(want / full, 0.f, 1.f);
}

// The same with his face the way he goes.
void WayFeet::toward(Vec3f to, float speed, const WaySelf& self, WayKeys& keys) const {
  const float full = keys.sprint ? body_.fastest() : body_.run;
  Vec3f wish = push(to, speed, self, full);
  float unused = 0;
  aim_angles({}, wish, keys.yaw, unused);
  keys.pitch = 0;
  keys.ahead = normalize(wish);
}

// How far on he comes to a place he must stop at before he leaps from it: the leap goes to one side
// of how he comes there, or is faster than `speed`, at which he comes, and so asks for a run-up.
// Far off when there is none near.
float WayFeet::rest_to_leap(Vec3f at, float speed) const {
  float rest = across(at, steps_[next_].at);
  for (size_t i = next_; i + 1 < steps_.size() && rest < kLeapSight; i++) {
    if (steps_[i + 1].gait == WayGait::leap) {
      const Vec3f a = steps_[i].at - steps_[i - 1].at, b = steps_[i + 1].at - steps_[i].at;
      const float both = root_of((a.x * a.x + a.y * a.y) * (b.x * b.x + b.y * b.y));
      const bool stops =
          a.x * b.x + a.y * b.y < 0.95f * both || steps_[i + 1].speed * 0.95f > speed;
      return stops ? rest : kWayNever;
    }
    if (steps_[i + 1].gait != WayGait::walk) break;
    rest += across(steps_[i].at, steps_[i + 1].at);
  }
  return kWayNever;
}

void WayFeet::leap(const WaySelf& self, float seconds, WayKeys& keys) {
  const WayPace& to = steps_[next_];
  const Vec3f from = steps_[next_ - 1].at;
  Vec3f dir{to.at.x - from.x, to.at.y - from.y, 0};
  const float far = normalize(dir);
  const Vec3f rel = self.at - from;
  const float along = rel.x * dir.x + rel.y * dir.y;
  const float aside = rel.y * dir.x - rel.x * dir.y;
  const float going = self.velocity.x * dir.x + self.velocity.y * dir.y;
  const float drift = self.velocity.y * dir.x - self.velocity.x * dir.y;
  const float share = to.speed / body_.fastest();
  const bool runs = share > 0.45f || to.speed > body_.air_gain;
  const float need = runs ? body_.run_up * share * share + 8 : 0;
  if (phase_ == Phase::go) {
    const bool straight = std::fabs(aside) < 6 && std::fabs(drift) < 40;
    phase_ = going >= to.speed * 0.95f && straight ? Phase::run : Phase::back;
    phase_s_ = 0;
  }
  if (phase_ == Phase::back) {
    const Vec3f start = mad(from, -need, dir);
    if ((across(self.at, start) < 5 && length(self.velocity) < 60) || phase_s_ > 1.5f) {
      phase_ = Phase::run;
      phase_s_ = 0;
    } else {
      toward(start, std::min(body_.run * 0.5f, across(self.at, start) * 6 + 30), self, keys);
      return;
    }
  }
  // Only the leap itself is worth the sprint.
  keys.sprint = to.speed > body_.run && (phase_ == Phase::run || phase_ == Phase::air);
  if (phase_ == Phase::run) {
    // Along the line, and off at its end; he asks for twice the speed until he has it, for the
    // floor takes much of a small push.
    const float want = std::max(to.speed, 60.f);
    toward(mad(from, std::max(along, 0.f) + 40, dir), going < want * 0.95f ? want * 2 : want, self,
           keys);
    if (self.ground && along + going * seconds >= (need > 0 ? 0.f : -2.f)) {
      keys.jump = !jumped_;
      if (keys.jump) {
        phase_ = Phase::air;
        phase_s_ = 0;
      }
    }
    return;
  }
  if (phase_ == Phase::air) {
    if (self.ground && phase_s_ > 0.15f) {
      // Down again: on the spot, or somewhere else.
      if (across(self.at, to.at) > kBeside * 5 || std::fabs(self.at.z - to.at.z) > 40) lost_ = true;
      phase_ = Phase::hold;
      return;
    }
    // The time he has left in the air says how fast he should go.
    const float g = body_.gravity, v = self.velocity.z, h = self.at.z - to.at.z;
    const float root = v * v + 2 * g * h;
    const float left = root > 0 ? (v + root_of(root)) / g : 0;
    const float rest = far - along;
    // No slower than the leap was tried at before he is over it: he would fall short of its edge.
    const float most = std::max(to.speed, body_.run), least = rest > kBeside ? to.speed : 0;
    const float speed = left > 0.05f ? std::clamp(rest / left, least, most) : least;
    toward(to.at, speed, self, keys);
    return;
  }
  toward(to.at, body_.run * 0.4f, self, keys);
}

void WayFeet::ladder(const WaySelf& self, WayKeys& keys) {
  const WayPace& to = steps_[next_];
  const Vec3f into{to.into_x, to.into_y, 0};
  // At the rungs, turned a little toward the line he should be on.
  const auto face = [&](float pitch) {
    float unused = 0;
    const Vec3f side{-into.y, into.x, 0};
    const float off = dot(to.corner - self.at, side) - 0.1f * dot(self.velocity, side);
    aim_angles({}, mad(into, std::clamp(off * 0.08f, -0.5f, 0.5f), side), keys.yaw, unused);
    keys.pitch = pitch;
    keys.ahead = 1;
  };
  if (to.gait == WayGait::climb) {
    // Over his floor already: off the rungs onto it, hard, for what carries him up soon ends.
    if (self.at.z >= to.at.z + 1 && across(self.at, to.corner) < 60) {
      toward(to.at, self.ground ? body_.run * 0.6f : body_.run, self, keys);
      return;
    }
    // To the rungs' foot first, and there at rest before he takes hold.
    if (phase_ == Phase::go) {
      const float off = across(self.at, to.corner);
      toward(to.corner, std::min(body_.run * 0.6f, off * 6 + 20), self, keys);
      if (off < 6 && std::fabs(dot(self.velocity, Vec3f{-into.y, into.x, 0})) < 40)
        phase_ = Phase::hold;
      return;
    }
    face(-60);
    return;
  }
  // Down: turned to the rungs all the while, slowly out over the edge, then against them.
  const float off = across(self.at, to.corner);
  if (self.at.z > to.corner.z - 6 && phase_ == Phase::hold && self.ground) phase_ = Phase::go;
  if (self.at.z > to.corner.z - 6 && phase_ == Phase::go && !self.ground && off < 4) {
    phase_ = Phase::hold;
    phase_s_ = 0;
  }
  const bool on_edge = self.at.z > to.corner.z - 6 && phase_ == Phase::go;
  if (!on_edge) {
    phase_ = Phase::hold;
    face(60);
    if (self.at.z <= to.corner.z - body_.step - 1) return;
  }
  // While a step would still take him back up he stays out over the edge, against what carries him
  // on; the least push toward the rungs is enough to go down them.
  float unused = 0;
  aim_angles({}, into, keys.yaw, unused);
  const Vec3f wish = push(to.corner, std::min(90.f, off * 5 + 20), self, body_.run);
  const float least = on_edge ? -1 : std::clamp((phase_s_ - 0.15f) * 2, 0.05f, 1.f);
  keys.ahead = std::max(dot(wish, into), least);
  keys.side = wish.x * into.y - wish.y * into.x;
}

void WayFeet::swim(const WaySelf& self, WayKeys& keys) const {
  const WayPace& to = steps_[next_];
  Vec3f dir = to.at - self.at;
  if (to.gait == WayGait::hop) {
    // Out over a bank: at it, with the kick; a low one's face is met from lower in the water, and
    // from lower yet while it does not come: a sloping bank begins under the floor he makes for.
    const float under = body_.bank_lip + 1 + stuck_s_ * kSink;
    const bool high = self.at.z > to.at.z + body_.mins.z - under;
    dir.z = high ? -length(Vec3f{dir.x, dir.y, 0}) * 2 : 0;
    keys.jump = !high;
  } else if ((to.marks & kWayWet) == 0) {
    dir.z = std::max(dir.z, 8.f);
  }
  const Vec3f from = steps_[next_ - 1].at;
  Vec3f line = to.at - from;
  const float far = normalize(line);
  const bool tight = (steps_[next_ - 1].marks & kWayTight) != 0;
  if (to.gait == WayGait::swim && (tight || far > kLongSwim)) {
    // Out of a spot held to exactly, through what is hardly wider than he is, or far across open
    // water and maybe through an opening on the way: along the line itself.
    const float along = std::clamp(dot(self.at - from, line), 0.f, far);
    const Vec3f off = mad(from, along, line) - self.at;
    dir = mad(off * 4, std::min(tight ? kLineAhead : kLineAhead * 3, far - along), line);
  }
  // Against what carries him past it.
  dir = mad(dir, -0.15f, self.velocity);
  aim_angles({}, dir, keys.yaw, keys.pitch);
  keys.ahead = std::clamp(length(dir) / 24, 0.2f, 1.f);
}

// Over the edge and down to a place under him.
void WayFeet::drop(const WaySelf& self, WayKeys& keys) const {
  const WayPace& to = steps_[next_];
  const bool over = across(self.at, to.at) < 3;
  toward(to.at, self.ground ? body_.run * 0.4f : std::min(150.f, across(self.at, to.at) * 8), self,
         keys);
  if (over && self.ground) {
    // Caught on the edge: on past the landing.
    const Vec3f from = steps_[next_ - 1].at;
    toward(mad(to.at, 1, to.at - from), body_.run * 0.4f, self, keys);
  }
}

// On his feet to the next place: at a run, slower beside an edge and before a turn.
void WayFeet::walk(const WaySelf& self, WayKeys& keys) const {
  const WayPace& to = steps_[next_];
  // Along an edge and before one, for he does not stop at once.
  uint16_t near = 0;
  for (size_t i = next_ - 1; i < std::min(next_ + 3, steps_.size()); i++)
    near = static_cast<uint16_t>(near | steps_[i].marks);
  const bool careful = (near & (kWayBrink | kWayTight)) != 0;
  float speed = body_.run * (careful ? 0.6f : 1);
  // A narrow gap's own line is come to at a creep.
  if ((to.marks & kWayTight) != 0) speed = std::min(speed, across(self.at, to.at) * 6 + 12);
  speed = std::min(speed, rest_to_leap(self.at, speed) * 4 + 40);
  Vec3f aim = to.at;
  if (careful && (to.marks & kWayTight) == 0) {
    // Along the line itself, slower the further he is off it.
    const Vec3f from = steps_[next_ - 1].at;
    Vec3f dir{to.at.x - from.x, to.at.y - from.y, 0};
    const float far = normalize(dir);
    const Vec3f rel = self.at - from;
    const float along = rel.x * dir.x + rel.y * dir.y;
    const float aside = std::fabs(rel.y * dir.x - rel.x * dir.y);
    if (far > 1 && along < far) {
      aim = mad(from, std::clamp(along + kLineAhead, 0.f, far), dir);
      aim.z = to.at.z;
      if (aside > 2) speed = std::min(speed, std::max(body_.run * 0.6f - aside * 20, 40.f));
    }
  }
  toward(aim, speed, self, keys);
}

// Whether he still gets on: not stood still too long, nor thrown far off the way.
bool WayFeet::headway(const WaySelf& self, float seconds, bool passed) {
  const WayPace& to = steps_[next_];
  // Headway, up and down only where that is the way to go.
  Vec3f gone = self.at - stuck_at_;
  const bool upright = self.water || to.gait == WayGait::climb || to.gait == WayGait::descend ||
                       to.gait == WayGait::fall;
  if (!upright) gone.z = 0;
  if (length(gone) > kHeadway || passed) {
    stuck_at_ = self.at;
    stuck_s_ = 0;
  } else {
    stuck_s_ += seconds;
    if (stuck_s_ > kPatience * (to.gait == WayGait::leap ? 2.5f : 1)) {
      return false;
    }
  }
  if (on_feet(to.gait) && !self.water && phase_s_ > kStepPatience) return false;
  if (self.ground && across(self.at, to.at) > 96 && to.gait != WayGait::leap &&
      to.gait != WayGait::climb && to.gait != WayGait::descend && to.gait != WayGait::ride) {
    return false;
  }
  return true;
}

WayKeys WayFeet::step(const WaySelf& self, float seconds) {
  WayKeys keys;
  if (lost_ || there()) return keys;
  phase_s_ += seconds;
  const size_t was = next_;
  advance(self);
  if (there()) return keys;
  const WayPace& to = steps_[next_];

  if (!headway(self, seconds, was + 1 < next_)) {
    lost_ = true;
    return keys;
  }

  const bool low = (to.marks & kWayLow) != 0 || (steps_[next_ - 1].marks & kWayLow) != 0 ||
                   to.gait == WayGait::stoop;
  if (to.gait == WayGait::leap) {
    leap(self, seconds, keys);
  } else if (to.gait == WayGait::ride) {
    // Into what will carry him; the ride itself is the level's doing.
    toward(to.corner, body_.run * 0.6f, self, keys);
  } else if (to.gait == WayGait::climb || to.gait == WayGait::descend) {
    ladder(self, keys);
  } else if (self.water) {
    swim(self, keys);
  } else if (to.gait == WayGait::hop) {
    toward(to.at, body_.run * 0.75f, self, keys);
    const bool needs = self.at.z < to.at.z - body_.step * 0.5f;
    keys.jump = needs && self.ground && !jumped_;
  } else if (to.gait == WayGait::fall) {
    drop(self, keys);
  } else {
    walk(self, keys);
  }
  // Up onto a ledge with no room over it he jumps on his feet, and stoops when he is off the floor.
  const bool springs = to.gait == WayGait::hop && self.ground && !self.water &&
                       self.at.z < to.at.z - body_.step * 0.5f;
  keys.low = low && !springs;
  if (keys.low) keys.jump = false;
  jumped_ = keys.jump;
  return keys;
}

MoveCmd way_command(const WayKeys& keys, const WayWalker& body, int msec) {
  MoveCmd c;
  c.msec = static_cast<uint8_t>(msec);
  c.angles = {keys.pitch, keys.yaw, 0};
  const float full = keys.sprint ? body.fastest() : body.run;
  c.forward = static_cast<int16_t>(keys.ahead * full);
  c.side = static_cast<int16_t>(keys.side * full);
  if (keys.low) c.up = -200;
  if (keys.jump) c.buttons |= kButtonJump;
  return c;
}

}  // namespace ge::shooterbots
