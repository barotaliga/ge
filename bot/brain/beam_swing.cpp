// A beam that swings (beam_swing.hpp).
//
// ge:summary A laser that swings: its places kept, its beat found, his walk gone over against it
// ge:keywords laser beam swing beat swing_note swing_end swing_meets swings_hold walk ahead
// ge:skill shooterbots bots
// ge:test tests/bot_beams_test.cpp
#include "bot/brain/beam_swing.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "bot/brain/beams.hpp"
#include "shooter/pmove.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;
using sh::Vec3f;

constexpr double kKept_s = 12;  // the places it has been are kept so long: rounds of 5 s twice
constexpr double kLeastBeat_s = 0.8;  // a round is no shorter than this, s
constexpr double kLost_s = 1;         // not seen for so long, its beat is no more to go by, s
constexpr double kStill_s = 1.5;      // not moved for so long, it is one that stands, s
constexpr float kSamePlace = 9;       // back where it was, units: a tenth of a second of it
constexpr float kNear = 260;          // one with its end no nearer than this is let be, units
constexpr float kClear = 8;           // kept this clear of it, units
constexpr float kPace = 300;          // his running pace, units/s
constexpr float kPicksUp = 9;         // his pace nears what his keys ask at this rate, 1/s
constexpr double kLook_s = 0.8;       // his walk is gone over so far ahead: across and well clear
constexpr double kTick_s = 0.05;      // in steps of this, s
constexpr int kTicks = 16;            // so many of them
constexpr float kThere = 16;          // this near where he is bound he is there, units
constexpr float kStepUp = 18;         // a stair he walks up, units
constexpr float kStepDown = 24;       // and a drop he does not step down in getting out of the way
constexpr float kFallen = 2;          // the floor this far under his feet, he is off it, units
constexpr float kGravity = 800;       // units/s^2
constexpr float kKeys = 400;          // a key's whole speed

float flat2(Vec3f v) { return v.x * v.x + v.y * v.y; }

// One round of `b`, by the last time its end was where it is now and went on the same way; 0 when
// it has not been round yet.
double beat_of(const SwingBeam& b) {
  const size_t n = b.been.size();
  if (n < 4) return 0;
  const SwingBeam::Place& now = b.been[n - 1];
  const Vec3f goes = now.to - b.been[n - 2].to;
  double best = 0;
  float nearest = kSamePlace * kSamePlace;
  for (size_t i = n - 2; i-- > 0;) {
    if (now.t - b.been[i + 1].t < kLeastBeat_s) continue;
    const Vec3f went = b.been[i + 1].to - b.been[i].to;
    const float off = flat2(b.been[i + 1].to - now.to);
    if (off < nearest && went.x * goes.x + went.y * goes.y > 0) {
      nearest = off;
      best = now.t - b.been[i + 1].t;
    } else if (best > 0 && off > 4 * kSamePlace * kSamePlace) {
      break;  // past the latest round: an older one tells less
    }
  }
  return best;
}

// Whether `b` touches a player standing at `at` at time `t` (`now` the time he looks ahead from).
bool touches(const SwingBeam& b, Vec3f at, double t, double now) {
  const Vec3f room{kClear, kClear, 0};
  const Vec3f lo = at + sh::kPlayerMins - room, hi = at + sh::kPlayerMaxs + room;
  if (b.beat_s > 0 && now - b.at < kLost_s) return line_meets_box(b.from, swing_end(b, t), lo, hi);
  return std::any_of(b.been.begin(), b.been.end(), [&](const SwingBeam::Place& p) {
    return line_meets_box(b.from, p.to, lo, hi);
  });
}

bool treads(const sh::Edict& plate, Vec3f at) {
  constexpr float kFoot = 16 - 3;  // half his width, a little of it on the plate
  return at.x + kFoot > plate.absmin.x && at.x - kFoot < plate.absmax.x &&
         at.y + kFoot > plate.absmin.y && at.y - kFoot < plate.absmax.y;
}

// The floor plate his way ends on (null: none): a mover right under where he would stand.
const sh::Edict* plate_of(const SeenBeams& seen, const BotView& s) {
  constexpr float kUnder = 12;  // its top so far off his feet there, units
  if (!seen.bound) return nullptr;
  const Vec3f at = *seen.bound;
  const int most = s.sv.num_edicts;
  for (int e = s.sv.set.maxclients + 1; e < most; e++) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (d.free || d.modelindex <= 0 || !treads(d, at)) continue;
    if (std::fabs(d.absmax.z - (at.z - 24)) < kUnder) return &d;
  }
  return nullptr;
}

// How long he walks before a swinging beam has him, asking for `wish` (units/s): `kLook_s` when
// none does. One he is in already counts from when he is out of it.
double walks_clear_for(const SeenBeams& seen, const BotView& s, int me, double t,
                       const sh::Edict* plate, Vec3f wish) {
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(me)];
  Vec3f at = d.origin, v{d.velocity.x, d.velocity.y, 0};
  const float gain = std::fmin(1.0f, kPicksUp * static_cast<float>(kTick_s));
  double lands = 0;  // off the floor until then: his keys turn nothing in the air
  for (int i = 0; i < kTicks; i++) {
    const double ahead = i * kTick_s;
    // There, he stands: what he came for is pressed by then, and the beam often out with it.
    if (seen.bound && flat2(*seen.bound - at) < kThere * kThere) wish = {};
    // Down a step, as by both of boss1's plates, he falls on as he was going.
    if (ahead >= lands) {
      const Vec3f down = at - Vec3f{0, 0, kStepDown};
      const sh::HullTrace floor = sh::trace_move(s.sv, at, sh::kPlayerMins, sh::kPlayerMaxs, down,
                                                 sh::kTraceNoMonsters, me);
      const float drop = floor.startsolid ? 0 : at.z - floor.endpos.z;
      if (drop > kFallen) {
        lands = ahead + std::sqrt(static_cast<double>(2 * drop / kGravity));
        at.z = floor.endpos.z;
      }
    }
    const bool falls = ahead < lands;
    // A floor plate is pressed by its nearest edge, and he is back off it at once.
    if (plate != nullptr && !falls && treads(*plate, at)) {
      wish = wish * -1.0f;
      plate = nullptr;
    }
    for (const SwingBeam& b : seen.swings)
      if (touches(b, at, t + ahead, t)) return ahead;
    if (!falls) v = v + (wish - v) * gain;
    const Vec3f on = at + v * static_cast<float>(kTick_s);
    const Vec3f up{0, 0, kStepUp};
    const sh::HullTrace tr = sh::trace_move(s.sv, at + up, sh::kPlayerMins, sh::kPlayerMaxs,
                                            on + up, sh::kTraceNoMonsters, me);
    if (tr.startsolid || tr.fraction < 1) {
      v = {};  // a wall stops him there
      continue;
    }
    at = on;
  }
  return kLook_s;
}

bool near_one(const SeenBeams& seen, Vec3f at, double t) {
  return std::any_of(seen.swings.begin(), seen.swings.end(), [&](const SwingBeam& b) {
    return !b.been.empty() && t - b.at < kBeamKept_s &&
           flat2(b.been.back().to - at) < kNear * kNear;
  });
}

Vec3f asked(const sh::ViewAxes& look, const sh::MoveCmd& cmd) {
  Vec3f way =
      look.forward * static_cast<float>(cmd.forward) + look.right * static_cast<float>(cmd.side);
  way.z = 0;
  const float wish = std::sqrt(flat2(way));
  return wish > kPace ? way * (kPace / wish) : way;
}

}  // namespace

Vec3f swing_end(const SwingBeam& b, double t) {
  if (b.been.empty()) return b.from;
  double then = t;
  while (b.beat_s > 0 && then > b.been.back().t) then -= b.beat_s;
  const auto next = std::lower_bound(b.been.begin(), b.been.end(), then,
                                     [](const SwingBeam::Place& p, double at) { return p.t < at; });
  if (next == b.been.end()) return b.been.back().to;
  if (next == b.been.begin()) return next->to;
  const SwingBeam::Place& was = *(next - 1);
  const double span = next->t - was.t;
  return span > 0 ? was.to + (next->to - was.to) * static_cast<float>((then - was.t) / span)
                  : next->to;
}

bool swing_note(std::vector<SwingBeam>& swings, int ent, Vec3f from, Vec3f to, double t,
                bool moved) {
  auto it =
      std::find_if(swings.begin(), swings.end(), [&](const SwingBeam& b) { return b.ent == ent; });
  if (it == swings.end()) {
    if (!moved) return false;
    swings.push_back({});
    it = swings.end() - 1;
    it->ent = ent;
  }
  it->from = from;
  // (Out of his sight a while: where it has been since is not known, the beat is found anew.)
  if (!it->been.empty() && t - it->at > kLost_s) it->been.clear();
  it->at = t;
  // (The same frame's; or it has stopped, and stands across the way like any other.)
  if (!it->been.empty() && flat2(it->been.back().to - to) < 1)
    return t - it->been.back().t < kStill_s;
  it->been.push_back({t, to});
  while (it->been.size() > 2 && t - it->been.front().t > kKept_s) it->been.erase(it->been.begin());
  it->beat_s = beat_of(*it);
  return true;
}

bool swing_meets(const SeenBeams& seen, const BotView& s, int me, double t,
                 const sh::MoveCmd& cmd) {
  if (!near_one(seen, s.sv.edicts[static_cast<size_t>(me)].origin, t)) return false;
  const sh::ViewAxes look = sh::angle_vectors({0, cmd.angles.y, 0});
  return walks_clear_for(seen, s, me, t, plate_of(seen, s), asked(look, cmd)) < kLook_s;
}

bool swings_hold(SeenBeams& seen, const BotView& s, int me, double t, sh::MoveCmd& cmd) {
  if (!swing_meets(seen, s, me, t, cmd)) return false;
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(me)];
  if ((d.flags & sh::kFlagOnGround) == 0) return false;
  if (t - seen.waited_at > kLost_s) seen.waits_since = t;
  seen.waited_at = t;
  const sh::ViewAxes look = sh::angle_vectors({0, cmd.angles.y, 0});
  const Vec3f his = asked(look, cmd);
  const auto press = [&](Vec3f way) {
    cmd.forward = static_cast<int16_t>(way.x * look.forward.x + way.y * look.forward.y);
    cmd.side = static_cast<int16_t>(way.x * look.right.x + way.y * look.right.y);
    cmd.buttons &= static_cast<uint8_t>(~sh::kButtonJump);
  };
  const auto floor_on = [&](Vec3f way) {
    // From a step over it: the hollow's rim beside him is floor too.
    const Vec3f at = d.origin + way * (32 / kPace) + Vec3f{0, 0, kStepUp};
    const sh::HullTrace tr =
        sh::trace_move(s.sv, at, sh::kPlayerMins, sh::kPlayerMaxs,
                       at - Vec3f{0, 0, kStepUp + kStepDown}, sh::kTraceNoMonsters, me);
    return !tr.startsolid && tr.fraction < 1;
  };
  // Standing first (his run braked), then the eight ways a person's keys go, nearest his own first.
  double longest = walks_clear_for(seen, s, me, t, nullptr, {});
  Vec3f best{};
  if (longest < kLook_s) {
    const Vec3f on = flat2(his) > 1 ? his * (kPace / std::sqrt(flat2(his))) : look.forward * kPace;
    constexpr float kHalf = 0.70710678f;
    static constexpr float kWays[8][2] = {{1, 0},  {kHalf, kHalf},  {kHalf, -kHalf},  {0, 1},
                                          {0, -1}, {-kHalf, kHalf}, {-kHalf, -kHalf}, {-1, 0}};
    for (const float* w : kWays) {
      const Vec3f way{on.x * w[0] - on.y * w[1], on.y * w[0] + on.x * w[1], 0};
      const double lasts = walks_clear_for(seen, s, me, t, nullptr, way);
      if (lasts <= longest || !floor_on(way)) continue;
      longest = lasts;
      best = way;
      if (lasts >= kLook_s) break;
    }
  }
  const float pace = std::sqrt(flat2(d.velocity));
  if (flat2(best) > 1)
    press(best * (kKeys / kPace));
  else if (pace > 40)
    press({d.velocity.x * (-kKeys / pace), d.velocity.y * (-kKeys / pace), 0});
  else
    press({});
  return true;
}

}  // namespace ge::shooterbots
