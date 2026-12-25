// Lasers across a way (beams.hpp).
//
// ge:summary Lasers across a way: a beam noted and forgotten, a walk through one, the feet held
// ge:keywords laser beam beams_note beam_links beams_hold beam_across line_meets_box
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
constexpr double kFlight_s = 0.68;   // so long in the air
constexpr float kTick_s = 0.04f;     // his flight is looked at this often, s
constexpr int kTicks = 25;           // as far as a fall into a trench takes
constexpr int kStepsOn = 10;         // so many steps on is a leap looked for
constexpr float kKey_s = 0.04f;      // a key pressed now is down this much later, s
constexpr float kKeyLate_s = 0.07f;  // or as late as this, s
constexpr float kInch = 12;          // room left behind him as he steps back, units
constexpr float kStop_s = 0.2f;      // and what his pace back needs to stop, s
constexpr float kRunUp = 100;        // slower than this no leap carries over, units/s
constexpr float kFullPace = 300;     // his whole running pace, units/s
constexpr float kGathers = 60;       // and how much of it he gains between the key and the air
constexpr float kHop = 160;          // his pace a step on from a stand, units/s
constexpr double kBack_s = 0.35;     // so long back for a run at it, s
constexpr double kRunAt_s = 0.9;     // and so long for the run itself, s
constexpr float kKeyShare = 0.414f;  // the smaller key counts past this share of the greater
constexpr float kAslant = 0.3f;      // one he goes along more than across is not squared up to
constexpr float kStepDown = 20;      // a floor behind him no lower than a stair, units
constexpr float kStairUp = 18;       // and a stair up behind him is backed onto, units
constexpr int kStepsBack = 4;        // with so many steps of floor behind him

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
};

// A jump now, at `run`, until the floor has him, wherever that is.
Flight flight(const SeenBeams& seen, const BotView& s, int me, Vec3f at, Vec3f run) {
  Flight out;
  Vec3f was = at;
  for (int i = 1; i <= kTicks && !out.down && !out.meets; i++) {
    const float in = kTick_s * static_cast<float>(i);
    Vec3f now = at + run * in;
    now.z = at.z + kLeap * in - kGravity * in * in / 2;
    const sh::HullTrace tr =
        sh::trace_move(s.sv, was, sh::kPlayerMins, sh::kPlayerMaxs, now, sh::kTraceNoMonsters, me);
    if (tr.startsolid) return out;
    out.down = tr.fraction < 1;
    out.meets = beam_across(seen.beams, was, tr.endpos);
    was = tr.endpos;
  }
  if (out.down && beam_across(seen.beams, was, settled(s, me, was))) out.meets = true;
  return out;
}

// Whether a jump now, at `run`, flies clear of every beam and comes down. Tried a little slower as
// well, since the keys and a wall's corner cost him some of it, and faster while he still gathers
// pace (jail1: meant to come down between two, he met the second).
bool leap_clears(const SeenBeams& seen, const BotView& s, int me, Vec3f at, Vec3f run) {
  const float pace = std::sqrt(run.x * run.x + run.y * run.y);
  const float most = std::fmax(std::fmin(pace + kGathers, kFullPace), pace);
  const float more = pace > 0 ? most / pace : 1.0f;
  for (const float share : {1.0f, 0.9f, more}) {
    const Flight f = flight(seen, s, me, at, run * share);
    if (!f.down || f.meets) return false;
  }
  return true;
}

// Whether running on along `run` a little, at his whole pace by then, brings him to a place such a
// jump is clear from: the last inches before a beam, for a leap over two of them (jail1's hall, 96
// units between its lasers).
bool leaps_later(const SeenBeams& seen, const BotView& s, int me, Vec3f at, Vec3f run) {
  const float pace = std::sqrt(run.x * run.x + run.y * run.y);
  const float whole = std::fmax(kFullPace, pace);
  const Vec3f on = run * (kStep / pace), full = run * (whole / pace);
  Vec3f was = settled(s, me, at);
  float lands = 0;  // off a stair he is in the air until so far on, and can't jump there
  for (int i = 1; i <= kStepsOn; i++) {
    const float far = kStep * static_cast<float>(i);
    const Vec3f now = settled(s, me, at + on * static_cast<float>(i));
    if (now.z < was.z - kStepDown || beam_across(seen.beams, was, now)) return false;
    const float drop = was.z - now.z;
    if (drop > 1) lands = far + whole * std::sqrt(2 * drop / kGravity);
    const bool flat = settled(s, me, now + on).z > now.z - 1;
    if (far >= lands && flat && leap_clears(seen, s, me, now, full)) return true;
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
    if (beam.mild || !line_meets_box(beam.from, beam.to, least + lo, most + hi)) continue;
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
    if (!now.mild && !(same(it->from, now.from) && same(it->to, now.to))) seen.changes++;
    *it = now;
  }
  const auto gone = [&](const SeenBeam& b) {
    if (b.at >= t) return false;
    const bool over = t - b.at > kBeamKept_s || in_view(s, me, b);
    if (over && !b.mild) seen.changes++;
    return over;
  };
  seen.beams.erase(std::remove_if(seen.beams.begin(), seen.beams.end(), gone), seen.beams.end());
}

std::vector<int32_t> beam_links(const NavGraph& g, std::span<const SeenBeam> beams) {
  std::vector<int32_t> out;
  if (std::all_of(beams.begin(), beams.end(), [](const SeenBeam& b) { return b.mild; })) return out;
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
  if (!grounded && t < seen.leaps_until) {
    // He flies as he left the floor: keys held would push him on into the next one.
    cmd.forward = 0;
    cmd.side = 0;
    return true;
  }
  const Vec3f run{d.velocity.x, d.velocity.y, 0};
  const sh::ViewAxes look = sh::angle_vectors({0, cmd.angles.y, 0});
  const auto press = [&](Vec3f way) {  // the keys along `way`, a whole key's length
    cmd.forward = static_cast<int16_t>(way.x * look.forward.x + way.y * look.forward.y);
    cmd.side = static_cast<int16_t>(way.x * look.right.x + way.y * look.right.y);
  };
  if (beam_across(seen.beams, d.origin, d.origin)) {
    const Vec3f away = off_beam(seen.beams, d.origin);
    if (!grounded || !walks || (away.x == 0 && away.y == 0)) return false;
    press(away * kKeys);
    cmd.buttons &= static_cast<uint8_t>(~sh::kButtonJump);
    return true;
  }
  if (grounded && walks && t - seen.leapt_at < static_cast<double>(kKeyLate_s)) {
    press(seen.leap * kKeys);  // straight on until the key takes him off
    cmd.buttons |= sh::kButtonJump;
    return true;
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
  if (!runs_in && !keys_in) return false;
  const float speed = std::sqrt(run.x * run.x + run.y * run.y);
  const Vec3f up{0, 0, kAnkles};
  if (walks && grounded && wish > 0) {
    // One at his ankles: over it, or back for the run it takes.
    const float along = (run.x * keys.x + run.y * keys.y) / kReach;
    // From where the key finds him: a leap asked for on the lip itself comes a step past it.
    const Vec3f then = settled(s, me, d.origin + run * kKey_s);
    const bool fast = along >= kRunUp;
    // (Stepping off a stair he is in the air, and the key does nothing: from the flat before it.)
    const bool flat =
        then.z > d.origin.z - 1 && settled(s, me, d.origin + run * kKeyLate_s).z > d.origin.z - 1;
    // The keys may turn him before he is off: clear either way, or not yet.
    if (fast && flat && leap_clears(seen, s, me, then, run) &&
        leap_clears(seen, s, me, then, by_keys(look, run) * speed)) {
      cmd.buttons |= sh::kButtonJump;
      seen.leaps_until = t + kFlight_s;
      seen.leapt_at = t;
      seen.leap = run * (1 / speed);
      seen.run_until = t;
      press(seen.leap * kKeys);
      return true;
    }
    if (fast && leaps_later(seen, s, me, d.origin, run)) {
      cmd.buttons &= static_cast<uint8_t>(~sh::kButtonJump);
      press(run * (kKeys / speed));
      return true;
    }
    // From a stand a step is enough for one alone (the 96 units between jail1's two).
    const Vec3f on = square_on(seen.beams, s, me, d.origin, keys);
    const Vec3f off = settled(s, me, d.origin + on * kStep);
    if (!fast && keys_in && off.z > d.origin.z - 1 && leap_clears(seen, s, me, off, on * kHop)) {
      cmd.buttons &= static_cast<uint8_t>(~sh::kButtonJump);
      press(on * kKeys);
      return true;
    }
    // (Not while his run is what takes him there, sliding on from another way: that is braked.)
    const Vec3f back = on * -1.0f;
    if (!fast && keys_in && !(runs_in && along < 0) &&
        !beam_across(seen.beams, d.origin + up, d.origin + keys + up) &&
        walk_back_clear(s, me, d.origin, back) &&
        !runs_into(seen.beams, s, me, d.origin, d.origin + back * (kStep * kStepsBack), true)) {
      seen.back_until = t + kBack_s;
      seen.run_until = seen.back_until + kRunAt_s;
      seen.back = back;
      press(back * kKeys);
      return true;
    }
  }
  seen.run_until = t;
  cmd.forward = 0;
  cmd.side = 0;
  cmd.buttons &= static_cast<uint8_t>(~sh::kButtonJump);
  if (runs_in && speed > kStands) press(run * (-kKeys / speed));
  return true;
}

}  // namespace ge::shooterbots
