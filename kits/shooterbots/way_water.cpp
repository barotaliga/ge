// The way search in water (way_look.hpp): a swimmer's places two columns apart and as far apart up
// and down, the air over him, and the ways out onto a floor or a bank.
//
// OPEN WATER, deep and with nothing beside it, is gone along its top and along its floor only, and
// straight down and up between them (`open_water`): a way out of its middle needs something for an
// opening to be in, and beside that every height is felt out as in a narrow pool.
//
// Heights under water are kept to a grid of their own, so that two ways into one pool find the same
// places. An opening he fits only between two of those heights gets a place of its own, square
// before it (`opening`). How long he has been under is the search's to count (way.cpp).
//
// ge:summary The way search's swimming: through the water, up to the air, out onto a floor or bank
// ge:keywords way swim water dive surface breath bank climb-out pool underwater flooded-opening
// ge:keywords tight-spot open-water deep-water
// ge:skill shooterbots
// ge:test tests/shooterbots_way_test.cpp
#include <algorithm>
#include <cmath>

#include "shooterbots/way_look.hpp"

namespace ge::shooterbots {

namespace {

constexpr int32_t kSwim[8][2] = {{1, 0}, {0, 1},  {-1, 0},  {0, -1},
                                 {1, 1}, {-1, 1}, {-1, -1}, {1, -1}};
constexpr float kTwo = 2 * kWayCell;
constexpr float kAcross = 512;  // the longest swim across open water in one leg
constexpr float kDeep = 32;     // between two heights under water
constexpr float kInside = 2;    // how far past an opening's near face its room is felt for
constexpr float kClear = 4;     // from the rim of an opening, where there is so much room

// How far he must move along a line to fit between what lies `over` and `under` a point of it, his
// body reaching `top` and `foot` either way from there; not at all where he has `grid` of play or
// more, for then one of the places so far apart fits by itself. False: he does not fit.
bool fits_between(float over, float under, float top, float foot, float grid, float& by) {
  const float least = foot - under, most = over - top;
  if (least > most) return false;
  if (most - least >= grid) return true;
  const float clear = std::min(kClear, (most - least) * 0.5f);
  by = std::clamp(0.f, least + clear, most - clear);
  return true;
}

}  // namespace

// Out of the water with a kick, onto a floor over it.
void WayLook::bank(Vec3f to) {
  if (raised_[1] < 0)
    raised_[1] =
        sweep(p_.at, p_.at + Vec3f{0, 0, body_.bank_up}, WayPose::stand).share * body_.bank_up;
  const Landing l = across(to, raised_[1], WayPose::stand, 0);
  if (!l.ok || l.normal.z < body_.floor || swims(l.at)) return;
  add(l.at, marks_at(l.at, l.pose), WayGait::hop, 0.8f + kSpareHop, 0, p_.at);
}

// A swim straight to there. `tight`: to the very spot (`kWayTight`), not to the place known near
// it.
void WayLook::swim_to(Vec3f to, uint16_t tight) {
  const float far = length(to - p_.at);
  if (far < (tight != 0 ? kWaySameTight : 2) || !swims(to)) return;
  uint16_t marks = static_cast<uint16_t>(marks_at(to, WayPose::stand) | tight);
  if (tight == 0 && p_.is(kWayTight)) {
    // Out of an opening: the place known there may lie a little over or under where he fits.
    const int32_t known = memory_.settle(to, marks);
    const Vec3f at = memory_.place(known).at;
    if (known != self_ && !(at == to) && !sweep(p_.at, at, WayPose::stand).free())
      marks |= kWayTight;
  }
  add(to, marks, WayGait::swim, (p_.is(kWayBreath) ? 1 : kUnderTimes) * far / body_.swim, 0, p_.at);
}

// The way straight on is shut where he swims: is there an opening in it that he fits, a little to
// one side of him, over or under him?
void WayLook::opening(Vec3f dir) {
  const float met = sweep(p_.at, mad(p_.at, kWayCell, dir), WayPose::stand).share * kWayCell;
  const Vec3f in = mad(p_.at, body_.half() + met + kInside, dir);
  if (!sweep(p_.at, in, WayPose::point).free()) return;
  const auto room = [&](Vec3f way, float reach) {
    return sweep(in, mad(in, reach, way), WayPose::point).share * reach;
  };
  const Vec3f side{-dir.y, dir.x, 0}, up{0, 0, 1};
  const float half = body_.half(), wide = half * 2 + kWayCell;
  const float top = body_.maxs.z, foot = -body_.mins.z;
  float aside = 0, rise = 0;
  if (!fits_between(room(side, wide), room(-side, wide), half, half, kWayCell, aside) ||
      !fits_between(room(up, top + kDeep), room(-up, foot + kDeep), top, foot, kDeep, rise))
    return;
  if (std::fabs(aside) < kWaySameTight && std::fabs(rise) < kWaySameTight) return;
  const Vec3f spot = mad(p_.at, aside, side) + Vec3f{0, 0, rise};
  if (!sweep(p_.at, spot, WayPose::stand).free()) return;
  // From there his body does get in, and it is no niche.
  if (!sweep(spot, mad(spot, kWayCell, dir), WayPose::stand).free()) return;
  swim_to(spot, kWayTight);
}

// The open water he is in, from its floor to its top: so deep, with nothing standing or hanging
// beside it, that no opening can lead out of its middle. False: it is not.
bool WayLook::open_water(float& floor, float& top) {
  const Vec3f deep{0, 0, body_.deepest};
  const float tall = body_.maxs.z - body_.mins.z;
  floor = sweep(p_.at, p_.at - deep, WayPose::stand).at.z;
  top = p_.at.z;
  if (!p_.is(kWayBreath)) {
    const Vec3f over = sweep(p_.at, p_.at + deep, WayPose::stand).at;
    top = over.z;
    if (liquid(over + Vec3f{0, 0, body_.eyes}) == WayLiquid::none)
      top = std::max(
          p_.at.z, std::min(top, top_of_water(p_.at + Vec3f{0, 0, body_.waist}, top + body_.eyes)));
  }
  if (top - floor < tall * 2 + kDeep) return false;
  for (int way = 0; way < 4; way++) {
    const float x = p_.at.x + kTwo * static_cast<float>(kSwim[way][0]);
    const float y = p_.at.y + kTwo * static_cast<float>(kSwim[way][1]);
    if (!sweep({x, y, top - tall}, {x, y, floor + tall}, WayPose::stand).free()) return false;
  }
  return true;
}

// In open water every second column will do, the same ones for all who come there: along its top
// and along its floor, and straight between the two. From its middle also straight across to
// whatever stands there.
void WayLook::across_open(float floor, float top) {
  const Vec3f at = p_.at;
  const int32_t x = way_cell(at.x), y = way_cell(at.y);
  const Vec3f own{way_middle(x - (x & 1)), way_middle(y - (y & 1)), at.z};
  const float from_floor = at.z - floor, from_top = top - at.z;
  const bool middle = from_floor > kDeep * 0.5f && from_top > kDeep * 0.5f;
  for (const float z : {floor, top}) {
    if (std::fabs(at.z - z) < 1) continue;
    const Vec3f to{own.x, own.y, z};
    swim_to(sweep(at, to, WayPose::stand).free() ? to : Vec3f{at.x, at.y, z}, 0);
  }
  for (int way = 0; way < (middle ? 4 : 8); way++) {
    const Vec3f dir{static_cast<float>(kSwim[way][0]), static_cast<float>(kSwim[way][1]), 0};
    if (!middle) {
      const Vec3f two = mad(own, kTwo, dir);
      if (sweep(at, two, WayPose::stand).free()) {
        swim_to(two, 0);
        continue;
      }
    }
    if (way >= 4) continue;
    const WayTouch end = sweep(at, mad(at, kAcross, dir), WayPose::stand);
    if (end.free()) continue;
    float far = std::floor(end.share * kAcross / kTwo) * kTwo;
    while (far > 0 && !swims(mad(at, far, dir))) far -= kTwo;
    if (far > 0) swim_to(mad(at, far, dir), 0);
  }
}

void WayLook::in_water() {
  const bool breath = p_.is(kWayBreath);
  float floor = 0, top = 0;
  if (!p_.is(kWayTight) && open_water(floor, top)) {
    across_open(floor, top);
    return;
  }
  const int32_t x = way_cell(p_.at.x), y = way_cell(p_.at.y);
  for (int way = 0; way < 8; way++) {
    const Vec3f dir{static_cast<float>(kSwim[way][0]), static_cast<float>(kSwim[way][1]), 0};
    const Vec3f two{way_middle(x + 2 * kSwim[way][0]), way_middle(y + 2 * kSwim[way][1]), p_.at.z};
    const Vec3f one{way_middle(x + kSwim[way][0]), way_middle(y + kSwim[way][1]), p_.at.z};
    if (sweep(p_.at, two, WayPose::stand).free() && swims(two)) {
      swim_to(two, 0);
      continue;
    }
    bool open = way >= 4;
    if (way < 4 && sweep(p_.at, one, WayPose::stand).free()) {
      open = true;
      swim_to(one, 0);
    }
    // Through an opening off the columns' middles: straight on along his own line.
    if (!open && p_.is(kWayTight)) {
      for (const float far : {2 * kWayCell, kWayCell}) {
        const Vec3f on = mad(p_.at, far, dir);
        if (!sweep(p_.at, on, WayPose::stand).free() || !swims(on)) continue;
        open = true;
        swim_to(on, kWayTight);
        break;
      }
    }
    // Onto what he can walk up on, or out over a bank.
    const Landing l = across(one, body_.step, WayPose::stand, body_.step);
    if (l.ok && l.normal.z >= body_.floor && !swims(l.at)) {
      take(l, WayGait::walk);
      continue;
    }
    Ladder ladder;
    if (way < 4 && rungs_ahead(p_.at, dir, body_.half() + kWayCell + 2, ladder)) climb(ladder);
    if (breath) {
      bank(one);
      bank(mad(one, 1, one - p_.at));
    }
    if (!open) opening(dir);
  }
  // Down and up by the grid's heights, or as far as there is room.
  const auto upright = [&](float z) {
    const Vec3f to{p_.at.x, p_.at.y, z};
    const WayTouch t = sweep(p_.at, to, WayPose::stand);
    return t.free() ? to : t.at;
  };
  const float level = std::floor(p_.at.z / kDeep);
  float down = level * kDeep;
  if (p_.at.z - down < kDeep * 0.5f) down -= kDeep;
  swim_to(upright(down), 0);
  if (breath) return;
  float up = (level + 1) * kDeep;
  if (up - p_.at.z < kDeep * 0.5f) up += kDeep;
  Vec3f over = upright(up);
  if (liquid(over + Vec3f{0, 0, body_.eyes}) == WayLiquid::none) {
    // The air is nearer than that: he comes to rest at the top.
    const float rest = top_of_water(p_.at + Vec3f{0, 0, body_.waist}, over.z + body_.eyes);
    over.z = std::max(p_.at.z, std::min(over.z, rest));
  }
  swim_to(over, 0);
}

void WayLook::meet(Vec3f spot) {
  lo_ = spot + body_.mins;
  hi_ = spot + body_.maxs;
  if (!swims(spot) || !fits(spot, WayPose::stand)) return;
  const int32_t there = memory_.settle(spot, marks_at(spot, WayPose::stand));
  if (memory_.place(there).is(kWayLooked)) return;
  look(there);
  const std::vector<WayLeg> away = legs_;
  for (const WayLeg& l : away) {
    if (l.gait != WayGait::swim || l.thing >= 0) continue;
    if (!memory_.place(l.to).is(kWayLooked)) look(l.to);
    const Vec3f from = memory_.place(l.to).at;
    if (!sweep(from, memory_.place(there).at, WayPose::stand).free()) continue;
    WayLeg back = l;
    back.to = there;
    back.corner = from;
    memory_.more(l.to, back);
  }
}

}  // namespace ge::shooterbots
