// The way search in water (way_look.hpp): a swimmer's places two columns apart and as far apart up
// and down, the air over him, and the ways out onto a floor or a bank.
//
// Heights under water are kept to a grid of their own, so that two ways into one pool find the same
// places. How long he has been under is the search's to count (way.cpp).
//
// ge:summary The way search's swimming: through the water, up to the air, out onto a floor or bank
// ge:keywords way swim water dive surface breath bank climb-out pool underwater
// ge:skill shooterbots
// ge:test tests/shooterbots_way_test.cpp
#include <algorithm>
#include <cmath>

#include "shooterbots/way_look.hpp"

namespace ge::shooterbots {

namespace {

constexpr int32_t kSwim[8][2] = {{1, 0}, {0, 1},  {-1, 0},  {0, -1},
                                 {1, 1}, {-1, 1}, {-1, -1}, {1, -1}};
constexpr float kDeep = 32;  // between two heights under water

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

void WayLook::in_water() {
  const bool breath = p_.is(kWayBreath);
  const float slow = breath ? 1 : kUnderTimes;
  const auto swim_to = [&](Vec3f to) {
    const float far = length(to - p_.at);
    if (far < 2 || !swims(to)) return;
    add(to, marks_at(to, WayPose::stand), WayGait::swim, slow * far / body_.swim, 0,
        {p_.at.x, p_.at.y, p_.at.z});
  };
  const int32_t x = way_cell(p_.at.x), y = way_cell(p_.at.y);
  for (int way = 0; way < 8; way++) {
    const Vec3f two{way_middle(x + 2 * kSwim[way][0]), way_middle(y + 2 * kSwim[way][1]), p_.at.z};
    const Vec3f one{way_middle(x + kSwim[way][0]), way_middle(y + kSwim[way][1]), p_.at.z};
    if (sweep(p_.at, two, WayPose::stand).free() && swims(two)) {
      swim_to(two);
      continue;
    }
    if (way < 4 && sweep(p_.at, one, WayPose::stand).free()) swim_to(one);
    // Onto what he can walk up on, or out over a bank.
    const Landing l = across(one, body_.step, WayPose::stand, body_.step);
    if (l.ok && l.normal.z >= body_.floor && !swims(l.at)) {
      take(l, WayGait::walk);
      continue;
    }
    Ladder ladder;
    if (way < 4) {
      const Vec3f dir{static_cast<float>(kSwim[way][0]), static_cast<float>(kSwim[way][1]), 0};
      if (rungs_ahead(p_.at, dir, body_.half() + kWayCell + 2, ladder)) climb(ladder);
    }
    if (breath) {
      bank(one);
      bank(mad(one, 1, one - p_.at));
    }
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
  swim_to(upright(down));
  if (breath) return;
  float up = (level + 1) * kDeep;
  if (up - p_.at.z < kDeep * 0.5f) up += kDeep;
  Vec3f over = upright(up);
  if (liquid(over + Vec3f{0, 0, body_.eyes}) == WayLiquid::none) {
    // The air is nearer than that: he comes to rest at the top.
    const float rest = top_of_water(p_.at + Vec3f{0, 0, body_.waist}, over.z + body_.eyes);
    over.z = std::max(p_.at.z, std::min(over.z, rest));
  }
  swim_to(over);
}

}  // namespace ge::shooterbots
