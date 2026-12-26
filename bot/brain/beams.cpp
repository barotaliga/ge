// Lasers across a way (beams.hpp).
//
// ge:summary Lasers across a way: a beam noted and forgotten, a walk through one, the feet held
// ge:keywords laser beam beams_keep beams_note beam_links beams_hold beam_across line_meets_box
// ge:skill shooterbots bots
// ge:test tests/bot_beams_test.cpp
#include "bot/brain/beams.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/pmove.hpp"
#include "shooter/trace.hpp"

namespace ge::shooterbots {

namespace {

namespace sh = ge::shooter;
using sh::Vec3f;

constexpr int kBeamRender = 128;     // the render bit of a beam's row
constexpr float kBeamFar = 2048;     // no beam goes farther, units
constexpr float kEye = 22;           // his eye over his origin, units
constexpr float kClear = 4;          // kept this clear of it, units
constexpr float kStep = 12;          // a walk is tried this often along it, units
constexpr float kRun_s = 0.4f;       // his run is looked along this far ahead, s
constexpr float kReach = 32;         // and the keys' way this far, units
constexpr float kShort = 1.75f;      // and on a floor this much farther, times that
constexpr float kDown = 64;          // a step down is looked into this deep, units
constexpr float kStands = 40;        // slower than this he is not braked, units/s
constexpr float kKeys = 400;         // a key's whole speed
constexpr float kAnkles = 34;        // lifted this much he is clear of one he can leap, units
constexpr float kLeap = 270;         // a jump's speed up, units/s
constexpr float kGravity = 800;      // and what takes it, units/s2
constexpr double kFlight_s = 1.2;    // no longer in the air, down a stair on the far side too
constexpr float kSlides_s = 0.1f;    // come down, his run carries him on so long at the least, s
constexpr double kDown_s = 0.2;      // on the floor so long after the key, the leap is over, s
constexpr float kTick_s = 0.04f;     // his flight is looked at this often, s
constexpr int kTicks = 25;           // as far as a fall into a trench takes
constexpr int kStepsOn = 10;         // so many steps on is a leap looked for
constexpr float kKey_s = 0.04f;      // a key pressed now is down this much later, s
constexpr float kKeyLate_s = 0.07f;  // or as late as this, s
constexpr float kInch = 12;          // room left behind him as he steps back, units
constexpr float kStop_s = 0.2f;      // and what his pace back needs to stop, s
constexpr float kHalt_s = 0.1f;      // nor sooner than this can he stop running on, s
constexpr double kBraked_s = 0.03;   // he was braking so lately that the floor still slows him, s
constexpr float kBrakes = 0.7f;      // and leaves him this much of his pace as he takes off
constexpr float kRunUp = 100;        // slower than this no leap carries over, units/s
constexpr float kFullPace = 300;     // his whole running pace, units/s
constexpr float kFastest = 325;      // and what a turn as he takes off makes of it, units/s
constexpr float kGathers = 60;       // and how much of it he gains between the key and the air
constexpr float kHop = 160;       // his pace a step on from a stand, or walked up to one, units/s
constexpr float kPaced = 50;      // and so much of it he may gain as the key lands, units/s
constexpr float kAirGain = 270;   // a key held in the air is worth so much, units/s2
constexpr float kSpares = 0.7f;   // a hop is planned with so much of the key
constexpr float kNoKey = 2;       // no key helps
constexpr float kSquare = 0.9f;   // and he goes no more aslant than that as he hops
constexpr double kPaces_s = 0.6;  // so long is a walk up to one kept to, s
constexpr int kPacesBack = 3;     // or so many steps back
constexpr double kPaceBack_s = 0.08;  // each so long, s
constexpr float kWalksUp = 120;       // walked up to from so far, units
constexpr float kTooFast = 200;       // faster than this he brakes for that walk, units/s
constexpr int kPaces = 5;             // so many steps on is a place for it looked for
constexpr double kBack_s = 0.35;      // so long back for a run at it, s
constexpr double kRunAt_s = 0.9;      // and so long for the run itself, s
constexpr float kKeyShare = 0.414f;   // the smaller key counts past this share of the greater
constexpr float kAslant = 0.3f;       // one he goes along more than across is not squared up to
constexpr float kStepDown = 20;       // a floor behind him no lower than a stair, units
constexpr float kStairUp = 18;        // and a stair up behind him is backed onto, units
constexpr int kStepsBack = 4;         // with so many steps of floor behind him
constexpr int kStandAside = 9;        // a place to hop from is looked for to either side
constexpr float kStandWide = 8;       // so many of these, units
constexpr float kStandStep = 6;       // and this often on along his way, units
constexpr int kStandBack = 4;         // from so many of those steps behind him
constexpr int kStandOn = 20;          // to so many ahead
constexpr float kStandHop = 60;       // no farther than this does a hop from a stand go, units
constexpr float kStandSlack = 2;      // so near the place either way it must do as well, units
constexpr float kStandInch = 4;       // a step behind it is looked for this often, units
constexpr float kStandThere = 3;      // and is there, units
constexpr float kStandLeft = 8;       // and farther than this off it again, units
constexpr float kStandTurn = 6;       // the view brought round so fast, degrees a command
constexpr int16_t kCrouch = -320;     // the crouch key
constexpr float kCrept = 130;         // faster than he goes with it held, units/s
constexpr float kSlows = 1200;        // twice what the floor slows him by then, units/s2
constexpr float kCreeps = 105;        // and about as fast as he goes then, units/s
constexpr int kSailSteps = 7;         // a step is looked for so many inches back
constexpr float kThrown = 100;        // rising faster than this he was thrown or hopped, units/s
constexpr double kDegrees = 180 / ge::core::kPi;
constexpr double kStand_s = 4;       // so long for the whole of it, s
constexpr double kStandAgain_s = 1;  // and none looked for again so soon, s
constexpr int kStepsAside = 6;       // and so many aside looked for a place that has them

bool same(Vec3f a, Vec3f b) {
  return std::fabs(a.x - b.x) < 1 && std::fabs(a.y - b.y) < 1 && std::fabs(a.z - b.z) < 1;
}

// Where he stands once the floor has him, stepping off at `at`: straight down as far as a stair
// or a trench goes (jail1's lasers run 8 units over the bed of one, 24 under its rim).
Vec3f settled(const BotView& s, int me, Vec3f at) {
  const sh::HullTrace tr = sh::trace_move(s.sv, at, sh::kPlayerMins, sh::kPlayerMaxs,
                                          at - Vec3f{0, 0, kDown}, sh::kTraceNoMonsters, me);
  return tr.startsolid || tr.fraction >= 1 ? at : tr.endpos;
}

// Whether a beam crosses his way from `a` to `b` or stands where he comes down along it.
bool runs_into(std::span<const SeenBeam> beams, const BotView& s, int me, Vec3f a, Vec3f b,
               bool walks) {
  if (beam_across(beams, a, b)) return true;
  if (!walks) return false;
  const Vec3f way = b - a;
  const int steps =
      1 + static_cast<int>(std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z) / kStep);
  for (int k = 1; k <= steps; k++) {
    const Vec3f at = a + way * (static_cast<float>(k) / static_cast<float>(steps));
    if (beam_across(beams, at, settled(s, me, at))) return true;
  }
  return false;
}

struct Flight {
  bool down = false, meets = false;  // the floor has him again; a beam touched him before or there
  Vec3f lands;                       // where he stands then
};

// A jump now, at `run` (or the rest of one that `rises` so fast still), until the floor has him,
// wherever that is. A wall he meets on the way turns him along it (jail1: taken for a landing by a
// doorway's jamb, the hop slid on into the lasers). `leans`: the key held in the air, a unit vector
// on or back along his way.
Flight flight(const SeenBeams& seen, const BotView& s, int me, Vec3f at, Vec3f run,
              float rises = kLeap, Vec3f leans = {}) {
  constexpr float kFloorZ = 0.7f;  // a floor's normal, and no wall's
  Flight out;
  Vec3f was = at, v{run.x, run.y, rises};
  for (int i = 1; i <= kTicks && !out.down && !out.meets; i++) {
    if (v.x * leans.x + v.y * leans.y < kFullPace) v = v + leans * (kAirGain * kTick_s);
    Vec3f now = was + v * kTick_s;
    now.z -= kGravity * kTick_s * kTick_s / 2;
    v.z -= kGravity * kTick_s;
    const sh::HullTrace tr =
        sh::trace_move(s.sv, was, sh::kPlayerMins, sh::kPlayerMaxs, now, sh::kTraceNoMonsters, me);
    if (tr.startsolid) return out;
    out.down = tr.fraction < 1 && tr.plane.normal.z >= kFloorZ;
    out.meets = beam_across(seen.beams, was, tr.endpos);
    if (tr.fraction < 1 && !out.down) {
      const float into =
          v.x * tr.plane.normal.x + v.y * tr.plane.normal.y + v.z * tr.plane.normal.z;
      v = v - tr.plane.normal * into;
    }
    was = tr.endpos;
  }
  if (!out.down) return out;
  // Where he stands, and where he has stopped at the soonest.
  out.lands = settled(s, me, was);
  const Vec3f stops = out.lands + Vec3f{v.x, v.y, 0} * kSlides_s;
  if (beam_across(seen.beams, was, out.lands) || beam_across(seen.beams, out.lands, stops))
    out.meets = true;
  return out;
}

// The key that brings the rest of a flight along `on` at `pace` down clear: none (0), on (1) or
// back (-1) against it, or half of that, tapped; kNoKey where none does. `over`: only over a beam,
// not short of it. `most`: with no more of the key than this.
float steers(const SeenBeams& seen, const BotView& s, int me, Vec3f at, Vec3f on, float pace,
             float rises, bool over, float most) {
  for (const float key : {0.0f, most / 2, -most / 2, most, -most}) {
    const Flight f = flight(seen, s, me, at, on * pace, rises, on * key);
    if (f.down && !f.meets && (!over || beam_across(seen.beams, at, f.lands))) return key;
  }
  return kNoKey;
}

// The key held to a side, or a side and on or back, that brings the rest of a flight down clear,
// into `leans`; left as it is where none does (jail1's crossed pair: held back over the middle of
// it, he came down in both).
void leans_aside(const SeenBeams& seen, const BotView& s, int me, Vec3f at, Vec3f run, float rises,
                 Vec3f& leans) {
  constexpr float kAslantKey = 0.7071f;
  const float pace = std::sqrt(run.x * run.x + run.y * run.y);
  const Vec3f ahead = pace > 1 ? run * (1 / pace) : Vec3f{1, 0, 0}, side{-ahead.y, ahead.x, 0};
  for (const Vec3f way :
       {side, side * -1.0f, (side + ahead) * kAslantKey, (side * -1.0f + ahead) * kAslantKey,
        (side - ahead) * kAslantKey, (side + ahead) * -kAslantKey}) {
    const Flight f = flight(seen, s, me, at, run, rises, way);
    if (!f.down || f.meets) continue;
    leans = way;
    return;
  }
}

// Whether a hop from `at` along `on` at a walk or less, steered in the air, comes down over a beam
// and clear of every other, with some of the key to spare for what he misjudges: between two lasers
// 96 units apart there is room to land such a hop, and none to land a run (jail1, where he ran up,
// braked and ran up again until he was in one).
bool hop_clears(const SeenBeams& seen, const BotView& s, int me, Vec3f at, Vec3f on, float pace) {
  return steers(seen, s, me, at, on, pace, kLeap, true, kSpares) != kNoKey &&
         steers(seen, s, me, at, on, pace + kPaced, kLeap, true, kSpares) != kNoKey;
}

// Whether a jump now, at `run`, flies clear of every beam and comes down. Tried a little slower as
// well, since the keys and a wall's corner cost him some of it, and faster while he still gathers
// pace (jail1: meant to come down between two, he met the second).
bool leap_clears(const SeenBeams& seen, const BotView& s, int me, Vec3f at, Vec3f run) {
  const float pace = std::sqrt(run.x * run.x + run.y * run.y);
  const float most = std::fmax(std::fmin(pace + kGathers, kFastest), pace);
  const float more = pace > 0 ? most / pace : 1.0f;
  for (const float share : {1.0f, 0.9f, more}) {
    const Flight f = flight(seen, s, me, at, run * share);
    if (!f.down || f.meets) return false;
  }
  return true;
}

// How high his feet are over a stair he ran off at `pace`, units on from its lip: he sails over the
// steps under it. The drops of a whole flight count as one (jail1's three stairs of eight units,
// each taken for a hop of its own, were cleared a yard later than reckoned, in the first laser).
struct Sail {
  float lip = 0, top = 0;  // where the floor left him, units along, and how high it was
  bool in_air = false;

  // At a floor `z` high, `far` along, the last one `was` high: whether he is on it.
  bool stands(float far, float z, float was, float pace) {
    if (!in_air && z < was - 1) {
      in_air = true;
      lip = far - kStep;
      top = was;
    }
    if (!in_air) return true;
    const float fell_s = (far - lip) / pace;
    if (top - kGravity * fell_s * fell_s / 2 <= z) in_air = false;
    return !in_air;
  }
};

// Whether running on along `run` a little, at his whole pace by then, brings him to a place such a
// jump is clear from: the last inches before a beam, for a leap over two of them (jail1's hall, 96
// units between its lasers).
bool leaps_later(const SeenBeams& seen, const BotView& s, int me, Vec3f at, Vec3f run) {
  const float pace = std::sqrt(run.x * run.x + run.y * run.y);
  const float whole = std::fmax(kFullPace, pace);
  const Vec3f on = run * (kStep / pace), full = run * (whole / pace);
  Vec3f was = settled(s, me, at);
  Sail sail;  // off a stair he is in the air, and can't jump there
  for (int i = 1; i <= kStepsOn; i++) {
    const float far = kStep * static_cast<float>(i);
    const Vec3f now = settled(s, me, at + on * static_cast<float>(i));
    if (now.z < was.z - kStepDown || beam_across(seen.beams, was, now)) return false;
    const bool stands = sail.stands(far, now.z, was.z, whole);
    const bool flat = settled(s, me, now + on).z > now.z - 1;
    if (stands && flat && leap_clears(seen, s, me, now, full)) return true;
    was = now;
  }
  return false;
}

// Whether walking on along `on` a few steps brings him to a floor such a hop goes from.
bool paces_up(const SeenBeams& seen, const BotView& s, int me, Vec3f at, Vec3f on) {
  Vec3f was = settled(s, me, at);
  Sail sail;
  for (int i = 0; i <= kPaces; i++) {
    const float far = kStep * static_cast<float>(i);
    const Vec3f now = settled(s, me, at + on * far);
    if (now.z < was.z - kStepDown || beam_across(seen.beams, was, now)) return false;
    const bool stands = sail.stands(far, now.z, was.z, kHop);
    const bool flat = settled(s, me, now + on * kStep).z > now.z - 1;
    if (stands && flat && hop_clears(seen, s, me, now, on, i == 0 ? 0 : kHop / 2)) return true;
    was = now;
  }
  return false;
}

// Whether he can go back that way: nothing behind him but stairs he backs up, and a floor all the
// way (jail1's trench between two lasers has its rim two stairs up, a step behind him: he stood
// in it for good).
bool walk_back_clear(const BotView& s, int me, Vec3f at, Vec3f back) {
  Vec3f was = at;
  for (int k = 0; k < kStepsBack; k++) {
    bool went = false;
    for (const float lift : {0.0f, kStairUp}) {
      const Vec3f from = was + Vec3f{0, 0, lift}, to = from + back * kStep;
      const sh::HullTrace way =
          sh::trace_move(s.sv, from, sh::kPlayerMins, sh::kPlayerMaxs, to, sh::kTraceNormal, me);
      went = !way.startsolid && way.fraction >= 1;
      if (!went) continue;
      was = settled(s, me, to);
      break;
    }
    if (!went || was.z <= at.z - kStepDown) return false;
  }
  return true;
}

// Whether he has the room behind him for a run at a beam, and none lies in it.
bool backs_clear(const SeenBeams& seen, const BotView& s, int me, Vec3f at, Vec3f back) {
  return walk_back_clear(s, me, at, back) &&
         !runs_into(seen.beams, s, me, at, at + back * (kStep * kStepsBack), true);
}

// The way to step aside, along the beam, to the nearest place that has that room; none when there
// is no such place (jail1: past its doorway he stood with the wall beside the door behind him, the
// door itself a step to his left, and stood there for good).
Vec3f aside_for_run(const SeenBeams& seen, const BotView& s, int me, Vec3f at, Vec3f back) {
  const Vec3f along{-back.y, back.x, 0};
  for (int k = 1; k <= kStepsAside; k++) {
    for (const float hand : {1.0f, -1.0f}) {
      const Vec3f way = along * hand, to = at + way * (kStep * static_cast<float>(k));
      const sh::HullTrace tr =
          sh::trace_move(s.sv, at, sh::kPlayerMins, sh::kPlayerMaxs, to, sh::kTraceNormal, me);
      if (tr.startsolid || tr.fraction < 1 || settled(s, me, to).z < at.z - kStepDown) continue;
      if (!runs_into(seen.beams, s, me, at, to, true) &&
          (backs_clear(seen, s, me, to, back) || paces_up(seen, s, me, to, back * -1.0f)))
        return way;
    }
  }
  return {};
}

// Whether he can walk straight from `a` to `b`: no wall, no drop deeper than a stair, no beam.
bool walks_straight(const SeenBeams& seen, const BotView& s, int me, Vec3f a, Vec3f b) {
  const Vec3f way{b.x - a.x, b.y - a.y, 0};
  const float length = std::sqrt(way.x * way.x + way.y * way.y);
  const int steps = 1 + static_cast<int>(length / kStep);
  Vec3f was = a;
  for (int i = 1; i <= steps; i++) {
    const Vec3f to = a + way * (static_cast<float>(i) / static_cast<float>(steps));
    bool went = false;
    for (const float lift : {0.0f, kStairUp}) {
      const Vec3f up{0, 0, lift};
      const sh::HullTrace tr = sh::trace_move(s.sv, was + up, sh::kPlayerMins, sh::kPlayerMaxs,
                                              {to.x, to.y, was.z + lift}, sh::kTraceNormal, me);
      if (tr.startsolid || tr.fraction < 1) continue;
      went = true;
      const Vec3f now = settled(s, me, tr.endpos);
      if (now.z < was.z - kStepDown || beam_across(seen.beams, was, now)) return false;
      was = now;
      break;
    }
    if (!went) return false;
  }
  return true;
}

// Whether, creeping from `at` to `spot`, he comes off a step so near it that he is still in the air
// over it (jail1's trench: off its rim, 20 units up, he came down in the laser behind the place).
bool sails_past(const BotView& s, int me, Vec3f at, Vec3f spot) {
  const Vec3f way{at.x - spot.x, at.y - spot.y, 0};
  const float far = std::sqrt(way.x * way.x + way.y * way.y);
  for (int i = 1; i <= kSailSteps; i++) {
    const float back = kStandInch * static_cast<float>(i);
    if (back > far) return false;
    const Vec3f there = spot + way * (back / far);
    const float high = settled(s, me, {there.x, there.y, at.z}).z - spot.z;
    if (high > 1 && back < kCreeps * std::sqrt(2 * high / kGravity)) return true;
  }
  return false;
}

// Whether a hop from a stand at `at`, the key along `on` held from the start, comes down over a
// beam and clear of every other; and as well a little faster, should he not have stood quite still.
bool stand_clears(const SeenBeams& seen, const BotView& s, int me, Vec3f at, Vec3f on) {
  return steers(seen, s, me, at, on, 0, kLeap, true, 1) != kNoKey &&
         steers(seen, s, me, at, on, kStands / 2, kLeap, true, 1) != kNoKey;
}

// A place near `at` to hop along `on` from a stand: a hop from there, or a few units short of it or
// past it, comes down over a beam and clear of every other. The nearest he can walk straight to
// (jail1's hall: two lasers under a flight of stairs, a crossed pair behind them; a run sails off
// the stairs into the first, a stand on the floor below them clears it every time).
bool find_stand(const SeenBeams& seen, const BotView& s, int me, Vec3f at, Vec3f on,
                BeamStand& stand) {
  const Vec3f along{-on.y, on.x, 0};
  float nearest = -1;
  for (int k = 0; k <= 2 * kStandAside; k++) {
    const int lane = (k + 1) / 2;
    const float shift = kStandWide * static_cast<float>(lane) * (k % 2 == 0 ? 1.0f : -1.0f);
    if (nearest >= 0 && std::fabs(shift) >= nearest) break;
    for (int i = -kStandBack; i <= kStandOn; i++) {
      const float far = kStandStep * static_cast<float>(i);
      const float off = std::sqrt(far * far + shift * shift);
      if (nearest >= 0 && off >= nearest) continue;
      const Vec3f from = settled(s, me, at + along * shift + on * far);
      if (!beam_across(seen.beams, from, from + on * kStandHop)) continue;
      const auto hops = [&](float more) {
        const Vec3f there = settled(s, me, from + on * more);
        return std::fabs(there.z - from.z) < 1 && !beam_across(seen.beams, there, there) &&
               stand_clears(seen, s, me, there, on);
      };
      if (!hops(0) || !hops(kStandSlack) || !hops(-kStandSlack) ||
          !walks_straight(seen, s, me, at, from) || sails_past(s, me, at, from))
        continue;
      stand.spot = from;
      stand.on = on;
      nearest = off;
      break;
    }
  }
  return nearest >= 0;
}

// The way straight across the beam that `keys` lead him into, or theirs where he goes along it: a
// leap needs all of his pace across it.
Vec3f square_on(std::span<const SeenBeam> beams, const BotView& s, int me, Vec3f at, Vec3f keys) {
  const Vec3f ahead = keys * (1 / kReach);
  for (const SeenBeam& b : beams) {
    if (!runs_into({&b, 1}, s, me, at, at + keys * kShort, true)) continue;
    const Vec3f line{b.to.x - b.from.x, b.to.y - b.from.y, 0};
    const float length = std::sqrt(line.x * line.x + line.y * line.y);
    if (length < 1) continue;
    const Vec3f along = line * (1 / length);
    const Vec3f across = ahead - along * (ahead.x * along.x + ahead.y * along.y);
    const float share = std::sqrt(across.x * across.x + across.y * across.y);
    return share > kAslant ? across * (1 / share) : ahead;
  }
  return ahead;
}

// The way the keys nearest `way` push him: one of the eight round his view.
Vec3f by_keys(const sh::ViewAxes& look, Vec3f way) {
  const float ahead = way.x * look.forward.x + way.y * look.forward.y,
              side = way.x * look.right.x + way.y * look.right.y;
  const float least = kKeyShare * std::fmax(std::fabs(ahead), std::fabs(side));
  Vec3f out;
  if (std::fabs(ahead) > least) out = out + look.forward * std::copysign(1.0f, ahead);
  if (std::fabs(side) > least) out = out + look.right * std::copysign(1.0f, side);
  const float length = std::sqrt(out.x * out.x + out.y * out.y);
  return length > 0 ? out * (1 / length) : Vec3f{};
}

// The way off a beam that stands within a hand's breadth of him, straight away from it; none for
// one he is well inside of.
Vec3f off_beam(std::span<const SeenBeam> beams, Vec3f at) {
  for (const SeenBeam& b : beams) {
    if (!beam_across({&b, 1}, at, at)) continue;
    const Vec3f line{b.to.x - b.from.x, b.to.y - b.from.y, 0};
    const float length = std::sqrt(line.x * line.x + line.y * line.y);
    Vec3f away{at.x - b.from.x, at.y - b.from.y, 0};
    if (length >= 1) {
      const float along = (away.x * line.x + away.y * line.y) / (length * length);
      away = away - line * along;
    }
    const float far = std::sqrt(away.x * away.x + away.y * away.y);
    return far > sh::kPlayerMaxs.x / 2 ? away * (1 / far) : Vec3f{};
  }
  return {};
}

bool in_view(const BotView& s, int me, const SeenBeam& b) {
  const sh::Vec3f o = s.sv.edicts[static_cast<size_t>(me)].origin;
  const Vec3f eye{o.x, o.y, o.z + kEye};
  for (const float k : {0.1f, 0.5f, 0.9f}) {
    const Vec3f at = b.from + (b.to - b.from) * k;
    if (sh::trace_move(s.sv, eye, {}, {}, at, sh::kTraceNoMonsters, me).fraction >= 1) return true;
  }
  return false;
}

// Where a beam seen from `from` to `to` ends once whoever stands in it is gone: at the map's wall.
// (jail1: a guard held one off him, and it killed him as the guard fell.)
Vec3f whole_beam(const BotView& s, int me, Vec3f from, Vec3f to) {
  const Vec3f way = to - from;
  const float length = std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z);
  if (length < 1) return to;
  const sh::HullTrace tr =
      sh::trace_move(s.sv, to, {}, {}, to + way * (kBeamFar / length), sh::kTraceNoMonsters, me);
  return tr.startsolid ? to : tr.endpos;
}

}  // namespace

bool line_meets_box(Vec3f from, Vec3f to, Vec3f lo, Vec3f hi) {
  const Vec3f way = to - from;
  float in = 0, out = 1;
  for (int i = 0; i < 3; i++) {
    if (std::fabs(way[i]) < 1e-4f) {
      if (from[i] < lo[i] || from[i] > hi[i]) return false;
      continue;
    }
    const float u = (lo[i] - from[i]) / way[i], v = (hi[i] - from[i]) / way[i];
    in = std::fmax(in, std::fmin(u, v));
    out = std::fmin(out, std::fmax(u, v));
  }
  return in <= out;
}

bool beam_across(std::span<const SeenBeam> beams, Vec3f a, Vec3f b) {
  const Vec3f lo = sh::kPlayerMins - Vec3f{kClear, kClear, kClear},
              hi = sh::kPlayerMaxs + Vec3f{kClear, kClear, kClear};
  const Vec3f least{std::fmin(a.x, b.x), std::fmin(a.y, b.y), std::fmin(a.z, b.z)},
      most{std::fmax(a.x, b.x), std::fmax(a.y, b.y), std::fmax(a.z, b.z)};
  for (const SeenBeam& beam : beams) {
    if (beam.mild || beam.swings || !line_meets_box(beam.from, beam.to, least + lo, most + hi))
      continue;
    const Vec3f way = b - a;
    const int steps =
        1 + static_cast<int>(std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z) / kStep);
    for (int k = 0; k <= steps; k++) {
      const Vec3f at = a + way * (static_cast<float>(k) / static_cast<float>(steps));
      if (line_meets_box(beam.from, beam.to, at + lo, at + hi)) return true;
    }
  }
  return false;
}

void beams_note(SeenBeams& seen, const BotView& s, int me, double t, std::span<const Vec3f> mild) {
  const std::vector<sh::WorldEntity>& rows = s.world.entities;
  const auto most = std::min(rows.size(), static_cast<size_t>(s.sv.num_edicts));
  for (size_t e = static_cast<size_t>(s.sv.set.maxclients) + 1; e < most; e++) {
    const sh::WorldEntity& w = rows[e];
    if (w.free || (w.render_fx & kBeamRender) == 0) continue;
    const auto it = std::find_if(seen.beams.begin(), seen.beams.end(),
                                 [&](const SeenBeam& b) { return b.ent == static_cast<int>(e); });
    SeenBeam now{static_cast<int>(e), w.origin, whole_beam(s, me, w.origin, w.beam_end), t, false};
    now.mild = std::any_of(mild.begin(), mild.end(), [&](Vec3f m) { return same(m, w.origin); });
    if (it == seen.beams.end()) {
      seen.beams.push_back(now);
      seen.changes += now.mild ? 0 : 1;
      continue;
    }
    const bool moved = same(it->from, now.from) && !same(it->to, now.to);
    now.swings = !now.mild && swing_note(seen.swings, now.ent, now.from, now.to, t, moved);
    if (!now.swings)
      std::erase_if(seen.swings, [&](const SwingBeam& b) { return b.ent == now.ent; });
    // (A beam that swings shuts no way: only its first move changes any.)
    if (!now.mild && (now.swings ? !it->swings : !(same(it->from, now.from) && !moved)))
      seen.changes++;
    *it = now;
  }
  const auto gone = [&](const SeenBeam& b) {
    if (b.at >= t) return false;
    const bool over = t - b.at > kBeamKept_s || in_view(s, me, b);
    if (over && !b.mild) seen.changes++;
    if (over && b.swings)
      std::erase_if(seen.swings, [&](const SwingBeam& w) { return w.ent == b.ent; });
    return over;
  };
  seen.beams.erase(std::remove_if(seen.beams.begin(), seen.beams.end(), gone), seen.beams.end());
}

std::vector<int32_t> beam_links(const NavGraph& g, std::span<const SeenBeam> beams) {
  std::vector<int32_t> out;
  if (std::all_of(beams.begin(), beams.end(), [](const SeenBeam& b) { return b.mild || b.swings; }))
    return out;
  for (const NavNode& n : g.nodes)
    for (int32_t k = 0; k < n.links; k++) {
      const int32_t li = n.first_link + k;
      const NavLink& l = g.links[static_cast<size_t>(li)];
      if (l.teleport) continue;
      const Vec3f to = g.nodes[static_cast<size_t>(l.to)].origin, up{0, 0, kAnkles};
      if (beam_across(beams, n.origin, to) && beam_across(beams, n.origin + up, to + up))
        out.push_back(li);
    }
  return out;
}

bool beams_hold(SeenBeams& seen, const BotView& s, int me, bool walks, double t, sh::MoveCmd& cmd) {
  if (seen.beams.empty()) return false;
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(me)];
  const bool grounded = (d.flags & sh::kFlagOnGround) != 0;
  if (grounded && t - seen.leapt_at > kDown_s) seen.leaps_until = -1e9;  // down again
  // Off the floor otherwise (a blast, a hop pressed before he saw it): steered down as a leap is.
  if (!grounded && walks && t >= seen.leaps_until && d.velocity.z > kThrown) {
    seen.leaps_until = t + kFlight_s;
    seen.leap = {};
    seen.leans = {};
    seen.stand.leg = BeamStand::Leg::none;
    seen.stand.looked_until = t;
  }
  if (!grounded && t < seen.leaps_until) {
    // He flies as he left the floor (keys held would push him on into the next one), unless that
    // is what comes down in one: he left it faster or slower than he meant, and holds back or
    // leans on in the air until where he comes down is clear.
    const Vec3f on{d.velocity.x, d.velocity.y, 0};
    const float pace = std::sqrt(on.x * on.x + on.y * on.y);
    const Vec3f ahead = pace > kStands ? on * (1 / pace) : seen.leap * (1 / kHop);
    // (What he holds already first, or a hop from a stand would come down where it began. No key
    // on or back helps: one to a side, off the end of a beam or into the gap beside it.)
    if (const Flight f = flight(seen, s, me, d.origin, on, d.velocity.z, seen.leans);
        !f.down || f.meets) {
      const float key = steers(seen, s, me, d.origin, ahead, pace, d.velocity.z, false, 1);
      if (key != kNoKey)
        seen.leans = ahead * key;
      else
        leans_aside(seen, s, me, d.origin, on, d.velocity.z, seen.leans);
    }
    const sh::ViewAxes view = sh::angle_vectors({0, cmd.angles.y, 0});
    const Vec3f way = seen.leans * kKeys;
    cmd.forward = static_cast<int16_t>(way.x * view.forward.x + way.y * view.forward.y);
    cmd.side = static_cast<int16_t>(way.x * view.right.x + way.y * view.right.y);
    return true;
  }
  if (walks && grounded && swings_hold(seen, s, me, t, cmd)) return true;
  const Vec3f run{d.velocity.x, d.velocity.y, 0};
  const sh::ViewAxes look = sh::angle_vectors({0, cmd.angles.y, 0});
  const auto press = [&](Vec3f way) {  // the keys along `way`, a whole key's length
    cmd.forward = static_cast<int16_t>(way.x * look.forward.x + way.y * look.forward.y);
    cmd.side = static_cast<int16_t>(way.x * look.right.x + way.y * look.right.y);
  };
  // On along `way` at a walk: a key is all or nothing and lands late, so it is tapped (held, it had
  // him at 250 units/s by jail1's stairs, and he sailed off them into the first laser).
  const auto pace_on = [&](Vec3f way) {
    press(run.x * way.x + run.y * way.y < kHop / 2 ? way * kKeys : Vec3f{});
  };
  if (beam_across(seen.beams, d.origin, d.origin)) {
    const Vec3f away = off_beam(seen.beams, d.origin);
    if (!grounded || !walks || (away.x == 0 && away.y == 0)) return false;
    press(away * kKeys);
    cmd.buttons &= static_cast<uint8_t>(~sh::kButtonJump);
    return true;
  }
  if (grounded && walks && t - seen.leapt_at < static_cast<double>(kKeyLate_s)) {
    press(seen.leap);  // straight on until the key takes him off
    cmd.buttons |= sh::kButtonJump;
    return true;
  }
  // A place to hop from: walked to, faced, and hopped from once he stands.
  if (BeamStand& stand = seen.stand; stand.leg != BeamStand::Leg::none) {
    const Vec3f to{stand.spot.x - d.origin.x, stand.spot.y - d.origin.y, 0};
    const float far = std::sqrt(to.x * to.x + to.y * to.y);
    const float pace = std::sqrt(run.x * run.x + run.y * run.y);
    if (t > stand.until || !walks) {
      stand.leg = BeamStand::Leg::none;
      stand.looked_until = t;
    } else {
      cmd.buttons &= static_cast<uint8_t>(~(sh::kButtonJump | sh::kButtonAttack));
      cmd.forward = 0;
      cmd.side = 0;
      if (stand.leg == BeamStand::Leg::walk) stand.yaw = cmd.angles.y;
      if (far > (stand.leg == BeamStand::Leg::walk ? kStandThere : kStandLeft)) {
        // Crouched, as one creeps up to a laser: a stair at a walk he would sail off, into it.
        stand.leg = BeamStand::Leg::walk;
        const Vec3f way = to * (1 / far);
        cmd.up = kCrouch;
        // The keys let go as soon as he slides there by himself, a hand's lag reckoned in.
        const float along = std::fmax(run.x * way.x + run.y * way.y, 0.0f);
        const float slides = along * kKeyLate_s + along * along / kSlows;
        if (pace > kCrept)
          press(run * (-kKeys / pace));
        else if (slides < far)
          press(way * kKeys);
        return true;
      }
      stand.leg = BeamStand::Leg::turn;
      cmd.up = kCrouch;
      const float yaw =
          static_cast<float>(ge::core::libm::atan2(stand.on.y, stand.on.x) * kDegrees);
      const float left = std::remainder(yaw - stand.yaw, 360.0f);
      stand.yaw = std::fabs(left) <= kStandTurn ? yaw : stand.yaw + std::copysign(kStandTurn, left);
      cmd.angles = {0, stand.yaw, 0};
      if (pace > kStands / 2) {
        press(run * (-kKeys / pace));
      } else if (grounded && stand.yaw == yaw) {
        stand.leg = BeamStand::Leg::none;
        if (stand_clears(seen, s, me, d.origin, stand.on)) {
          cmd.up = 0;
          cmd.buttons |= sh::kButtonJump;
          seen.leap = stand.on * kKeys;
          seen.leaps_until = t + kFlight_s;
          seen.leapt_at = t;
          seen.leans = stand.on;
          seen.run_until = t;
        } else {
          stand.looked_until = t;
        }
      }
      return true;
    }
  }
  if (t < seen.back_until) {
    // (Another may lie behind him: jail1's, 96 units apart. No nearer it than he can stop.)
    const float going = run.x * seen.back.x + run.y * seen.back.y;
    const float room = kInch + std::fmax(going, 0.0f) * kStop_s;
    if (!runs_into(seen.beams, s, me, d.origin, d.origin + seen.back * room, true)) {
      press(seen.back * kKeys);
      return true;
    }
    seen.back_until = t;
  }
  if (t < seen.run_until && grounded && walks) {
    if (leaps_later(seen, s, me, d.origin, seen.back * -kFullPace))
      press(seen.back * -kKeys);
    else
      seen.run_until = t;  // he found no room to run it
  }
  const float forward = static_cast<float>(cmd.forward), side = static_cast<float>(cmd.side);
  Vec3f keys = look.forward * forward + look.right * side;
  const float wish = std::sqrt(keys.x * keys.x + keys.y * keys.y);
  keys = wish > 0 ? keys * (kReach / wish) : Vec3f{};
  const Vec3f slid = d.origin + run * kRun_s;
  const bool runs_in = runs_into(seen.beams, s, me, d.origin, slid, walks);
  // (A stair down before it, and he would sail off that into it: he stops well short.)
  const bool keys_in =
      runs_into(seen.beams, s, me, d.origin, d.origin + keys * (walks ? kShort : 1), walks);
  // A hop for any other reason comes down in none of them either.
  if (walks && grounded && (cmd.buttons & sh::kButtonJump) != 0 &&
      (flight(seen, s, me, d.origin, run).meets ||
       flight(seen, s, me, d.origin, keys * (kFullPace / kReach)).meets))
    cmd.buttons &= static_cast<uint8_t>(~sh::kButtonJump);
  const float speed = std::sqrt(run.x * run.x + run.y * run.y);
  // A place to hop from a stand looked for, along `way`: taken from the next command on.
  const auto takes_stand = [&](Vec3f way) {
    if (t < seen.stand.looked_until || speed > kTooFast) return false;
    seen.stand.looked_until = t + kStandAgain_s;
    Vec3f across = square_on(seen.beams, s, me, d.origin, way * (kWalksUp / kShort));
    across = across * (1 / std::sqrt(across.x * across.x + across.y * across.y));
    if (!find_stand(seen, s, me, d.origin, across, seen.stand)) return false;
    seen.stand.leg = BeamStand::Leg::walk;
    seen.stand.until = t + kStand_s;
    cmd.forward = 0;
    cmd.side = 0;
    cmd.buttons &= static_cast<uint8_t>(~sh::kButtonJump);
    return true;
  };
  // One ahead that a run at it does not clear (another close behind it) is walked up to from afar,
  // to be hopped at that pace: braked only as he got to it, he came off jail1's stair into it.
  if (walks && grounded && wish > 0 && !runs_in && !keys_in && t >= seen.run_until) {
    const Vec3f way = keys * (1 / kReach);
    const bool ahead = runs_into(seen.beams, s, me, d.origin, d.origin + way * kWalksUp, walks);
    const float along = run.x * way.x + run.y * way.y;
    if (ahead && !leaps_later(seen, s, me, d.origin, along > kRunUp ? run : way * kFullPace)) {
      if (takes_stand(way)) return true;
      cmd.buttons &= static_cast<uint8_t>(~sh::kButtonJump);
      if (speed > kTooFast) {
        press(run * (-kKeys / speed));
        seen.braked_at = t;
      } else {
        pace_on(way);
        seen.paces_until = t + kPaces_s;
      }
      return true;
    }
  }
  if (!runs_in && !keys_in) return false;
  const Vec3f up{0, 0, kAnkles};
  if (walks && grounded && wish > 0) {
    // One at his ankles: over it, or back for the run it takes.
    const float along = (run.x * keys.x + run.y * keys.y) / kReach;
    // From where the key finds him: a leap asked for on the lip itself comes a step past it.
    // (Standing on a body, jail1's dead soldier over a laser, he leaps from its top.)
    const float floor = settled(s, me, d.origin).z - 1;
    const bool on_body = speed < kStands && floor < d.origin.z - 2;
    const Vec3f then = on_body ? d.origin : settled(s, me, d.origin + run * kKey_s);
    // Off the brake the floor may still take a share of his pace before he is in the air, or may
    // not (jail1: a leap reckoned at 200 u/s left at 142 and came down in the laser): clear at
    // both.
    const bool braked = t - seen.braked_at < kBraked_s;
    const bool paced = t < seen.paces_until;
    const auto clears = [&](Vec3f way) {
      return leap_clears(seen, s, me, then, way) &&
             (!braked || leap_clears(seen, s, me, then, way * kBrakes));
    };
    const bool fast = along >= kRunUp;
    // (Stepping off a stair he is in the air, and the key does nothing: from the flat before it.)
    const bool flat = then.z > floor && settled(s, me, d.origin + run * kKeyLate_s).z > floor;
    const auto leap = [&](Vec3f way) {
      cmd.buttons |= sh::kButtonJump;
      seen.leaps_until = t + kFlight_s;
      seen.leapt_at = t;
      seen.leap = way;
      seen.leans = {};
      seen.run_until = t;
      press(seen.leap);
    };
    if (!fast && takes_stand(keys * (1 / kReach))) return true;
    // From a walk or a stand: the hop as soon as it clears, else on to where one does.
    const Vec3f on = square_on(seen.beams, s, me, d.origin, keys);
    if (const float pace = run.x * on.x + run.y * on.y;
        flat && speed <= kTooFast && pace >= speed * kSquare - 1 &&
        hop_clears(seen, s, me, then, on, std::fmax(pace, 0.0f))) {
      leap(on * kHop);
      return true;
    }
    // The keys may turn him before he is off: clear either way, or not yet.
    if (fast && !paced && flat && clears(run) && clears(by_keys(look, run) * speed)) {
      leap(run * (kKeys / speed));
      return true;
    }
    if (fast && !paced && leaps_later(seen, s, me, d.origin, run)) {
      cmd.buttons &= static_cast<uint8_t>(~sh::kButtonJump);
      press(run * (kKeys / speed));
      return true;
    }
    // Too near the edge of a drop with it below, or it itself, to stop: over it as he is, if that
    // clears it at all, and the key finds him still on this floor (pressed on the stair's lip he
    // only sailed off it).
    const Vec3f halt = d.origin + run * kHalt_s;
    if (runs_in && flat && speed > kStands &&
        (settled(s, me, halt).z < d.origin.z - 1 ||
         runs_into(seen.beams, s, me, d.origin, halt, true))) {
      const auto over = [&](Vec3f way) {
        const Flight f = flight(seen, s, me, then, way);
        return f.down && !f.meets;
      };
      if (over(run) && over(run * kBrakes)) {  // (slower by the time he is off)
        leap(run * (kKeys / speed));
        return true;
      }
    }
    if (!fast && keys_in && speed > kStands && run.x * on.x + run.y * on.y < speed * kSquare &&
        paces_up(seen, s, me, d.origin, on)) {  // sliding aslant: he stops first
      cmd.buttons &= static_cast<uint8_t>(~sh::kButtonJump);
      press(run * (-kKeys / speed));
      seen.braked_at = t;
      return true;
    }
    if ((!fast || paced) && keys_in && paces_up(seen, s, me, d.origin, on)) {
      seen.paces_until = t + kPaces_s;
      cmd.buttons &= static_cast<uint8_t>(~sh::kButtonJump);
      pace_on(on);
      return true;
    }
    // Too near it to gather that pace before the place: a step or two back first (between jail1's
    // hall and its crossed pair he stood for good).
    for (int k = 1; !fast && keys_in && !runs_in && k <= kPacesBack; k++) {
      const Vec3f at = settled(s, me, d.origin - on * (kStep * static_cast<float>(k)));
      if (at.z < d.origin.z - kStepDown || beam_across(seen.beams, d.origin, at) ||
          sh::trace_move(s.sv, d.origin, sh::kPlayerMins, sh::kPlayerMaxs, {at.x, at.y, d.origin.z},
                         sh::kTraceNoMonsters, me)
                  .fraction < 1)
        break;
      if (!paces_up(seen, s, me, at, on)) continue;
      seen.back = on * -1.0f;
      seen.back_until = t + kPaceBack_s * k;
      cmd.buttons &= static_cast<uint8_t>(~sh::kButtonJump);
      press(seen.back * kKeys);
      return true;
    }
    // (Not while his run is what takes him there, sliding on from another way: that is braked.)
    const Vec3f back = on * -1.0f;
    const bool ankles = !fast && keys_in && !(runs_in && along < 0) &&
                        !beam_across(seen.beams, d.origin + up, d.origin + keys + up);
    if (ankles && backs_clear(seen, s, me, d.origin, back)) {
      seen.back_until = t + kBack_s;
      seen.run_until = seen.back_until + kRunAt_s;
      seen.back = back;
      press(back * kKeys);
      return true;
    }
    // (Not while his run takes him in: that is braked first.)
    if (const Vec3f aside =
            ankles && (!runs_in || on_body) ? aside_for_run(seen, s, me, d.origin, back) : Vec3f{};
        aside.x != 0 || aside.y != 0) {
      cmd.buttons &= static_cast<uint8_t>(~sh::kButtonJump);
      press(aside * kKeys);
      return true;
    }
  }
  seen.run_until = t;
  cmd.forward = 0;
  cmd.side = 0;
  cmd.buttons &= static_cast<uint8_t>(~sh::kButtonJump);
  if (runs_in && speed > kStands) {
    press(run * (-kKeys / speed));
    seen.braked_at = t;
  }
  return true;
}

bool beams_keep(const SeenBeams& seen, const BotView& s, int me, double t, const sh::MoveCmd& his,
                sh::MoveCmd& cmd) {
  if (seen.beams.empty() || (cmd.forward == his.forward && cmd.side == his.side &&
                             cmd.buttons == his.buttons && same(cmd.angles, his.angles)))
    return false;
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(me)];
  const bool leaps = (d.flags & sh::kFlagOnGround) == 0 && t < seen.leaps_until;
  const sh::ViewAxes look = sh::angle_vectors({0, cmd.angles.y, 0});
  const Vec3f keys = by_keys(look, look.forward * static_cast<float>(cmd.forward) +
                                       look.right * static_cast<float>(cmd.side));
  if (!leaps &&
      !runs_into(seen.beams, s, me, d.origin, d.origin + keys * (kReach * kShort), true) &&
      (!swing_meets(seen, s, me, t, cmd) || swing_meets(seen, s, me, t, his)))
    return false;
  cmd = his;
  return true;
}

}  // namespace ge::shooterbots
