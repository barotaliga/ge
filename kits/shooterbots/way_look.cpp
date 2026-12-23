// Looking round from a place on foot (way_look.hpp): strides, stoops, falls, hops, narrow gaps, and
// what is done with every leg before it is kept.
//
// ge:summary The way search's legs on foot, narrow gaps, zones and carries, and keeping them
// ge:keywords way look-round stride stoop fall slide hop gap tight brink zone crosses carry
// ge:skill shooterbots
// ge:test tests/shooterbots_way_test.cpp
#include "shooterbots/way_look.hpp"

#include <algorithm>
#include <cmath>

namespace ge::shooterbots {

namespace {

constexpr float kFlat = 4;      // a rise under this is no step
constexpr float kOntoEdge = 4;  // how far over a narrow ledge he comes down
constexpr float kInside = 2;    // how far past a gap's near face its sides are felt for
constexpr float kAside = 0.3f;  // how much of a side's lean is to his left or right, at least
constexpr float kStride = 1;  // what he travels in a tick at the least, when he comes to it slowly

// The eight ways round, the four square ones first.
constexpr int32_t kRound[8][2] = {{1, 0}, {0, 1},  {-1, 0},  {0, -1},
                                  {1, 1}, {-1, 1}, {-1, -1}, {1, -1}};

float level_length(Vec3f v) { return root_of(v.x * v.x + v.y * v.y); }

}  // namespace

WayLook::WayLook(const WayLevel& level, WayMemory& memory)
    : level_(level), memory_(memory), body_(memory.body()) {}

WayTouch WayLook::sweep(Vec3f from, Vec3f to, WayPose pose) {
  const WayTouch t = level_.sweep(level_.ctx, from, to, pose, level_.barred_open);
  const Vec3f end = t.inside ? from : t.at;
  const bool body = pose != WayPose::point;
  for (int k = 0; k < 3; k++) {
    const float mn = body ? body_.mins[k] : 0, mx = body ? body_.maxs[k] : 0;
    lo_[k] = std::min(lo_[k], std::min(from[k], end[k]) + mn);
    hi_[k] = std::max(hi_[k], std::max(from[k], end[k]) + mx);
  }
  return t;
}

float WayLook::top_of_water(Vec3f under, float over) const {
  float wet = under.z, dry = over;
  for (int i = 0; i < 12 && dry - wet > 0.25f; i++) {
    const float mid = (wet + dry) * 0.5f;
    (liquid({under.x, under.y, mid}) != WayLiquid::none ? wet : dry) = mid;
  }
  return wet - body_.afloat;
}

uint16_t WayLook::marks_at(Vec3f at, WayPose pose) {
  uint16_t m = 0;
  if (burns(at) || liquid(at + Vec3f{0, 0, body_.waist}) == WayLiquid::burning) m |= kWayBurning;
  if (swims(at)) {
    m |= kWayWet;
    if (liquid(at + Vec3f{0, 0, body_.eyes}) == WayLiquid::none) m |= kWayBreath;
  }
  if (pose == WayPose::low && !fits(at, WayPose::stand)) m |= kWayLow;
  return m;
}

WayLeg* WayLook::add(const Vec3f& to, uint16_t marks, WayGait gait, float seconds, float harm,
                     Vec3f corner) {
  // Into the fire goes only one who is in it already, and it costs him.
  if ((marks & kWayBurning) != 0) {
    if (!p_.is(kWayBurning)) return nullptr;
    harm += 40 * seconds + 5;
  }
  WayLeg l;
  l.to = memory_.settle(to, marks);
  if (l.to == self_) return nullptr;
  l.gait = gait;
  l.seconds = seconds;
  l.harm = harm;
  l.corner = corner;
  for (WayLeg& o : legs_) {
    if (o.to != l.to) continue;
    if (o.seconds + o.harm <= l.seconds + l.harm) return nullptr;
    o = l;
    return &o;
  }
  legs_.push_back(l);
  return &legs_.back();
}

WayLook::Landing WayLook::across(Vec3f to, float lift, WayPose pose, float down) {
  Landing l;
  l.pose = pose;
  const Vec3f over = p_.at + Vec3f{0, 0, lift};
  l.met = sweep(over, {to.x, to.y, over.z}, pose);
  if (!l.met.free()) return l;
  const Vec3f there{to.x, to.y, over.z};
  const WayTouch floor = sweep(there, there - Vec3f{0, 0, lift + down}, pose);
  // He slides down a steep side, but holds on to one with rungs: that is a ladder, not a floor.
  const float least = floor.rungs ? body_.floor : 0.3f;
  if (floor.free() || floor.inside || floor.normal.z < least || floor.slick) return l;
  l.ok = true;
  l.at = floor.at;
  l.normal = floor.normal;
  return l;
}

bool WayLook::has_middle(Vec3f at) {
  const float under = body_.mins.z - body_.step;
  return !sweep(at, at + Vec3f{0, 0, under}, WayPose::point).free();
}

// Whether a step's lift takes him up there: a move goes up a step only when what it comes down on,
// one tick's travel on, is a floor. Out of a crease between two rocks it is the rock's steep side.
bool WayLook::treads(const Landing& l) {
  if (l.at.z - p_.at.z < kFlat || l.pose == WayPose::low || p_.is(kWaySteep) ||
      l.normal.z < body_.floor)
    return true;
  const WayTouch flat = sweep(p_.at, {l.at.x, l.at.y, p_.at.z}, WayPose::stand);
  if (flat.free() || flat.inside) return true;
  Vec3f dir{l.at.x - p_.at.x, l.at.y - p_.at.y, 0};
  const float far = normalize(dir);
  // A slope that falls away on the way there leaves him lower at the step's face than he set out.
  const WayTouch under = sweep(flat.at, flat.at - Vec3f{0, 0, body_.step}, WayPose::stand);
  const Vec3f face = under.free() || under.inside ? flat.at : under.at;
  if (l.at.z - face.z > body_.step) return false;
  const Vec3f at = face + Vec3f{0, 0, raised_[0]};
  const WayTouch on = sweep(at, mad(at, std::min(kStride, far), dir), WayPose::stand);
  const WayTouch floor = sweep(on.at, on.at - Vec3f{0, 0, raised_[0]}, WayPose::stand);
  return floor.free() || floor.inside || floor.normal.z >= body_.floor;
}

// What a landing beside him makes of itself: the leg, or none he can use. True: the way is open on
// foot, so nothing else need be tried there.
bool WayLook::take(const Landing& l, WayGait gait) {
  const float run = level_length(l.at - p_.at);
  const float drop = p_.at.z - l.at.z;
  if (p_.is(kWaySteep) && drop < 1) return false;
  uint16_t marks = marks_at(l.at, l.pose);
  Vec3f to = l.at;
  if ((marks & kWayWet) != 0) {
    // He comes down on the water, not on what lies under it.
    const float rest =
        top_of_water(l.at + Vec3f{0, 0, body_.waist}, std::max(p_.at.z, l.at.z) + body_.maxs.z);
    to.z = std::max(l.at.z, std::min(rest, std::max(p_.at.z, l.at.z)));
    marks = static_cast<uint16_t>(kWayWet | (marks & kWayBurning));
    if (liquid(to + Vec3f{0, 0, body_.eyes}) == WayLiquid::none) marks |= kWayBreath;
    const float fell = p_.at.z - to.z;
    if (fell > body_.step)
      add(to, marks, WayGait::fall, run / body_.run + fell / 400 + kSpareFall, 0,
          {to.x, to.y, p_.at.z});
    else
      add(to, marks, WayGait::swim, run / body_.swim, 0, p_.at);
    return true;
  }
  const bool steep = l.normal.z < body_.floor;
  if (steep) marks |= kWaySteep;
  const bool low = l.pose == WayPose::low;
  float seconds = run / (low ? body_.low : body_.run);
  if (!steep && l.normal.z < body_.sure_floor) seconds *= kSlopeTimes;
  if (drop > body_.step) {
    const float fell = root_of(2 * drop / body_.gravity);
    add(to, marks, WayGait::fall, seconds + fell + kSpareFall, body_.fall_harm(drop),
        {to.x, to.y, p_.at.z});
    return true;
  }
  if (steep) {
    if (drop > 0) add(to, marks, WayGait::slide, seconds + kSpareFall, 0, p_.at);
    return true;
  }
  add(to, marks, low ? WayGait::stoop : gait, seconds, 0, p_.at);
  return true;
}

// The way straight on is shut to his body: is there a gap in it, off his own line? `drop_to` is 0
// for a gap in a wall, else how far under his origin the line runs, for a hole in the floor.
void WayLook::gap(Vec3f dir, float drop_to) {
  const float half_way = body_.half() + kWayCell * 0.5f;
  if (drop_to == 0) {
    // Felt for between the very faces that stop him: they may stand anywhere in the next column.
    const Vec3f over = p_.at + Vec3f{0, 0, std::max(0.f, raised_[0])};
    float last = half_way;
    for (const WayPose pose : {WayPose::stand, WayPose::low}) {
      if (pose == WayPose::low && !body_.stoops()) break;
      const WayTouch face = sweep(over, mad(over, kWayCell, dir), pose);
      if (face.free() || face.inside) continue;
      const float deep = body_.half() + face.share * kWayCell + kInside;
      if (std::fabs(deep - last) < 1) continue;
      if (gap_at(dir, deep, 0)) return;
      last = deep;
    }
  }
  gap_at(dir, half_way, drop_to);
}

// The same, with the sides felt for `deep` ahead of his middle. True: a spot before it was found.
bool WayLook::gap_at(Vec3f dir, float deep, float drop_to) {
  const Vec3f eye = p_.at - Vec3f{0, 0, drop_to};
  const Vec3f in = mad(eye, deep, dir);
  if (drop_to == 0) {
    if (!sweep(eye, in, WayPose::point).free()) return false;
  } else if (!sweep(in + Vec3f{0, 0, drop_to}, in, WayPose::point).free()) {
    return false;
  }
  const Vec3f side{-dir.y, dir.x, 0};
  const float reach = body_.half() * 2 + 2;
  const float left = sweep(in, mad(in, reach, side), WayPose::point).share * reach;
  const float right = sweep(in, mad(in, -reach, side), WayPose::point).share * reach;
  const float room = left + right;
  if (room < body_.half() * 2 || room > body_.half() * 2 + kWayCell) return false;
  return stand_aside(dir, (left - right) * 0.5f, drop_to);
}

// A step on lands him on a steep side: is there a strip of floor at its foot, too narrow for a
// column's middle to lie on it? The spot before it, then.
void WayLook::strip(Vec3f dir, const Landing& l) {
  const Vec3f side{-dir.y, dir.x, 0};
  const float lean = dot(l.normal, side);
  if (std::fabs(lean) < kAside) return;
  // Down the side to its foot, and level from there to the foot of the other one.
  const Vec3f out = side * (lean > 0 ? 1.f : -1.f);
  const Vec3f down = out - Vec3f{0, 0, std::fabs(lean) / l.normal.z};
  const Vec3f off = l.at + Vec3f{0, 0, 0.5f};  // clear of it, so that it does not stop him itself
  const WayTouch foot = sweep(off, mad(off, kWayCell, down), WayPose::stand);
  if (foot.free() || foot.inside || foot.normal.z < body_.floor) return;
  const WayTouch other = sweep(foot.at, mad(foot.at, kWayCell, out), WayPose::stand);
  if (other.free() || other.inside) return;
  stand_aside(dir, dot((foot.at + other.at) * 0.5f - p_.at, side), 0);
}

// He stands `aside` of where he is, for what lies on along `dir` from there. False: he can not, or
// it leads nowhere.
bool WayLook::stand_aside(Vec3f dir, float aside, float drop_to) {
  const Vec3f side{-dir.y, dir.x, 0};
  if (std::fabs(aside) <= kWaySame * 0.5f || std::fabs(aside) > kWayCell) return false;
  const Vec3f spot = mad(p_.at, aside, side);
  const float lift = std::max(0.f, raised_[0]);
  Landing l = across(spot, lift, WayPose::stand, body_.step);
  if (!l.ok && body_.stoops()) l = across(spot, 0, WayPose::low, body_.step);
  if (!l.ok || l.normal.z < body_.floor || swims(l.at)) return false;
  // A niche is no gap: from there he gets on, on his feet, stooped or up by a jump.
  const auto on = [&](float up, WayPose pose) {
    const Vec3f at = l.at + Vec3f{0, 0, up};
    return sweep(at, mad(at, kWayCell, dir), pose).free();
  };
  if (drop_to == 0 && !on(lift, WayPose::stand) && !on(0, WayPose::stand) &&
      !(body_.stoops() && (on(0, WayPose::low) || on(body_.step, WayPose::low))) &&
      !on(body_.jump_onto, WayPose::stand))
    return false;
  add(l.at, static_cast<uint16_t>(marks_at(l.at, l.pose) | kWayTight),
      l.pose == WayPose::low ? WayGait::stoop : WayGait::walk, std::fabs(aside) / body_.low, 0,
      p_.at);
  return true;
}

void WayLook::hop(Vec3f to) {
  if (p_.is(kWaySteep)) return;
  if (raised_[1] < 0)
    raised_[1] =
        sweep(p_.at, p_.at + Vec3f{0, 0, body_.jump_onto}, WayPose::stand).share * body_.jump_onto;
  Landing l = across(to, raised_[1], WayPose::stand, 0);
  if (!l.ok && body_.stoops() && body_.low_in_air) l = across(to, raised_[1], WayPose::low, 0);
  // A ledge narrower than a column, with more wall behind it: just onto its edge.
  if (!l.met.free()) {
    Vec3f dir{to.x - p_.at.x, to.y - p_.at.y, 0};
    normalize(dir);
    const WayTouch face = sweep(p_.at, {to.x, to.y, p_.at.z}, WayPose::stand);
    if (!face.free() && !face.inside)
      l = across(mad(face.at, kOntoEdge, dir), raised_[1], WayPose::stand, 0);
  }
  if (!l.ok || l.normal.z < body_.floor || swims(l.at)) return;
  const float rise = l.at.z - p_.at.z;
  add(l.at, marks_at(l.at, l.pose), WayGait::hop,
      0.4f + rise / body_.jump + kSpareHop + (has_middle(l.at) ? 0 : kSpareCorner), 0, p_.at);
}

void WayLook::on_foot(int way) {
  const Vec3f dir =
      way < 4 ? Vec3f{static_cast<float>(kRound[way][0]), static_cast<float>(kRound[way][1]), 0}
              : Vec3f{static_cast<float>(kRound[way][0]) * 0.70710678f,
                      static_cast<float>(kRound[way][1]) * 0.70710678f, 0};
  const Vec3f middle{way_middle(way_cell(p_.at.x) + kRound[way][0]),
                     way_middle(way_cell(p_.at.y) + kRound[way][1]), 0};
  if (raised_[0] < 0)
    raised_[0] = sweep(p_.at, p_.at + Vec3f{0, 0, body_.step}, WayPose::stand).share * body_.step;

  // Standing with a step's lift, standing without, stooped the same two ways; to the column's
  // middle, and where that is shut, straight on along his own line.
  const Vec3f on = mad(p_.at, kWayCell, dir);
  const bool off_line =
      std::fabs(on.x - middle.x) > kWaySame || std::fabs(on.y - middle.y) > kWaySame;
  Vec3f to = middle;
  const auto step_to = [&](Vec3f there) {
    Landing near;
    near.met.share = 0;
    for (const WayPose pose : {WayPose::stand, WayPose::low}) {
      if (pose == WayPose::low && !body_.stoops()) break;
      if (pose == WayPose::stand && p_.is(kWayLow)) continue;
      near = across(there, pose == WayPose::stand ? raised_[0] : body_.step, pose, body_.deepest);
      if (!near.met.free()) near = across(there, 0, pose, body_.deepest);
      if (near.met.free()) break;
    }
    return near;
  };
  Landing l = step_to(middle);
  // Up onto a steep side: beside it there may be a strip of floor, on along his own line.
  const auto steep_up = [&](const Landing& on_it) {
    return on_it.met.free() && on_it.ok && on_it.normal.z < body_.floor && on_it.at.z > p_.at.z - 1;
  };
  bool aside = way < 4 && !p_.is(kWayLow | kWaySteep) && steep_up(l);
  if (off_line && way < 4 && (aside || !l.met.free())) {
    const Vec3f along{on.x, on.y, 0};
    const Landing straight = step_to(along);
    if (!aside || (straight.met.free() && straight.ok && straight.normal.z >= body_.floor)) {
      l = straight;
      to = along;
      aside = false;
    }
  }
  if (aside) strip(dir, l);

  Ladder ladder;
  const bool shut = !l.met.free();
  if (shut) walled_++;
  if (way < 4 && rungs_ahead(p_.at, dir, body_.half() + kWayCell + 2, ladder)) climb(ladder);
  if (shut) {
    if (way < 4 && !p_.is(kWayLow | kWaySteep)) gap(dir, 0);
    hop(to);
    return;
  }
  if (l.ok && !treads(l)) {
    hop(to);
    return;
  }
  // Aslant between a wall's corner and a floor's: is there floor under the middle of it?
  if (way >= 4 && l.ok && walled_ > 0 && (marks_ & kWayBrink) != 0 && !p_.is(kWaySteep)) {
    const Vec3f half = (p_.at + l.at) * 0.5f;
    if (sweep(half, half - Vec3f{0, 0, body_.step}, l.pose).free()) return;
  }
  const float drop = l.ok ? p_.at.z - l.at.z : body_.deepest;
  if (l.ok) take(l, WayGait::walk);
  if (p_.is(kWaySteep)) return;
  const bool wet = l.ok && swims(l.at);
  const bool burning = l.ok && (marks_at(l.at, l.pose) & kWayBurning) != 0;
  if (burning || (!wet && (!l.ok || drop > body_.jump_onto * 2 || l.normal.z < body_.floor)))
    marks_ |= kWayBrink;
  if (drop <= body_.step && !burning) return;
  // The floor ends here.
  if (way < 4 && drop > body_.jump_onto) descend(dir);
  leaps(dir);
}

void WayLook::rides() {
  const Vec3f lo = p_.at + body_.mins, hi = p_.at + body_.maxs;
  for (const WayCarry& c : level_.carries) {
    if (hi.x < c.lo.x || lo.x > c.hi.x || hi.y < c.lo.y || lo.y > c.hi.y || hi.z < c.lo.z ||
        lo.z > c.hi.z)
      continue;
    // Set down on the floor under where it leaves him, or held there (a lift's top, gone now).
    Vec3f to = c.to;
    const WayTouch floor = sweep(to, to - Vec3f{0, 0, body_.step * 2}, WayPose::stand);
    if (!floor.free() && !floor.inside) to = floor.at;
    if (WayLeg* leg = add(to, marks_at(to, WayPose::stand), WayGait::ride, c.seconds, 0, p_.at))
      leg->thing = c.thing;
  }
}

void WayLook::round(WayPlace p) {
  p_ = p;
  legs_.clear();
  marks_ = 0;
  walled_ = 0;
  raised_[0] = raised_[1] = -1;
  lo_ = p.at + body_.mins;
  hi_ = p.at + body_.maxs;
  if (p.is(kWayWet)) {
    in_water();
  } else {
    if (p.is(kWayLow)) raised_[0] = 0;
    for (int way = 0; way < 8; way++) on_foot(way);
    // Off the middle of his own column: the middle too.
    const Vec3f own{way_middle(way_cell(p.at.x)), way_middle(way_cell(p.at.y)), 0};
    if (std::fabs(own.x - p.at.x) > kWaySame || std::fabs(own.y - p.at.y) > kWaySame) {
      const WayPose pose = p.is(kWayLow) ? WayPose::low : WayPose::stand;
      const Landing l = across(own, std::max(0.f, raised_[0]), pose, body_.step);
      if (l.ok && treads(l))
        take(l, WayGait::walk);
      else if (l.ok)
        hop(own);
    }
  }
  if (!level_.carries.empty()) rides();
  finish(p);
}

bool way_crosses(const WayLevel& level, const WayWalker& body, const WayZone& z, Vec3f a, Vec3f b,
                 WayPose pose) {
  const float top = pose == WayPose::low ? body.low_top : body.maxs.z;
  for (int k = 0; k < 3; k++) {
    const float lo = std::min(a[k], b[k]) + body.mins[k];
    const float hi = std::max(a[k], b[k]) + (k == 2 ? top : body.maxs[k]);
    if (hi <= z.lo[k] || lo >= z.hi[k]) return false;
  }
  return level.crosses == nullptr || level.crosses(level.ctx, z, a, b, pose);
}

// The zones the legs go through, and what the place itself makes every leg from it cost.
void WayLook::finish(const WayPlace& p) {
  const float beside = ((marks_ & kWayBrink) != 0 ? kSpareBrink : walled_ > 0 ? kSpareWall : 0);
  for (WayLeg& l : legs_)
    if (l.gait != WayGait::ride && l.gait != WayGait::swim) l.seconds += beside;
  for (const WayZone& z : level_.zones) {
    if (z.kind == WayZoneKind::bar && !level_.barred_open) continue;
    if (hi_.x <= z.lo.x || lo_.x >= z.hi.x || hi_.y <= z.lo.y || lo_.y >= z.hi.y ||
        hi_.z <= z.lo.z || lo_.z >= z.hi.z)
      continue;
    const WayPose here = p.is(kWayLow) ? WayPose::low : WayPose::stand;
    const bool in_it = way_crosses(level_, body_, z, p.at, p.at, here);
    for (WayLeg& l : legs_) {
      if (l.gait == WayGait::ride) continue;  // carried, not gone through
      const WayPose pose =
          l.gait == WayGait::stoop || memory_.place(l.to).is(kWayLow) ? WayPose::low : here;
      const Vec3f end = memory_.place(l.to).at;
      if (!way_crosses(level_, body_, z, p.at, l.corner, pose) &&
          !way_crosses(level_, body_, z, l.corner, end, pose))
        continue;
      // One who stands in it already pays for getting out, and is let out of the worst of it.
      if (in_it && !(z.seconds < kWayNever)) {
        l.seconds += 1;
        continue;
      }
      // Its price is paid once, going in.
      if (!in_it) l.seconds += z.seconds;
      if (z.kind == WayZoneKind::risk) continue;
      if (z.kind == WayZoneKind::bar || !l.barred) l.thing = z.thing;
      l.barred = l.barred || z.kind == WayZoneKind::bar;
    }
  }
  std::erase_if(legs_, [](const WayLeg& l) { return !(l.seconds < kWayNever); });
}

void WayLook::look(int32_t place) {
  self_ = place;
  round(memory_.place(place));
  memory_.keep(place, legs_, marks_, lo_, hi_);
}

bool WayLook::start(Vec3f from, Start& out) {
  self_ = -1;
  lo_ = from + body_.mins;
  hi_ = from + body_.maxs;
  WayPose pose = WayPose::stand;
  if (!fits(from, pose)) {
    if (body_.stoops() && fits(from, WayPose::low)) {
      pose = WayPose::low;
    } else {
      // Held a hair inside something: the nearest spot that is free.
      bool freed = false;
      for (const float by : {1.f, 2.f, 4.f})
        for (int k = 0; k < 6 && !freed; k++) {
          Vec3f d;
          d[2 - k / 2] = k % 2 == 0 ? by : -by;
          freed = fits(from + d, pose);
          if (freed) from = from + d;
        }
      if (!freed) return false;
    }
  }
  if (!swims(from)) {
    const WayTouch floor = sweep(from, from - Vec3f{0, 0, body_.deepest}, pose);
    if (floor.free()) return false;
    Vec3f to = floor.at;
    if (swims(to) && from.z > to.z)
      to.z = std::max(to.z, std::min(from.z, top_of_water(to + Vec3f{0, 0, body_.waist},
                                                          from.z + body_.maxs.z)));
    from = to;
    out.at.marks = marks_at(from, pose);
    if (!out.at.is(kWayWet) && floor.normal.z < body_.floor) out.at.marks |= kWaySteep;
  } else {
    out.at.marks = marks_at(from, pose);
  }
  out.at.at = from;
  round(out.at);
  out.at.marks |= static_cast<uint16_t>(marks_ | kWayLooked);
  out.at.lo = lo_;
  out.at.hi = hi_;
  out.legs = legs_;
  return true;
}

}  // namespace ge::shooterbots
