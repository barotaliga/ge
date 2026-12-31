// The signs over players' heads and the carrier's mark, placed over the figures drawn
// (client/hud/signs.hpp).
//
// ge:summary Places the signs over players' heads and the mark over a flag's carrier
// ge:keywords place_signs carrier-mark player-signs overhead
// ge:skill shooter render
// ge:test tests/shooters_edge_signs_test.cpp
#include <algorithm>

#include "shooters_edge/client/hud/signs.hpp"
#include "shooters_edge/client/world/world_models.hpp"

namespace shooters_edge::client {

void place_signs(std::span<const SignedPlayer> players, std::span<const Placed> drawn, int own,
                 double now_s, std::span<const CarrierMark> carriers, const SignSwitches& on,
                 std::vector<SignDraw>& out) {
  out.clear();
  if (!on.signs && !on.carriers) return;
  for (const SignedPlayer& p : players) {
    if (p.entity == own) continue;
    const auto figure = std::find_if(drawn.begin(), drawn.end(),
                                     [&p](const Placed& d) { return d.entity == p.entity; });
    if (figure == drawn.end()) continue;
    float below = 0;
    const auto hang = [&](int picture, const sh::SignShape& shape) {
      const float up = sh::sign_lift(p.top, shape, below);
      out.push_back({.picture = picture,
                     .at = figure->origin + sh::Vec3f{0, 0, up},
                     .radius = shape.radius,
                     .alpha = figure->alpha});
      below += sh::sign_height(shape);
    };
    if (on.carriers && !p.dead)
      for (const CarrierMark& c : carriers)
        if ((p.effects & c.effect) != 0) {
          hang(c.picture, c.shape);
          break;
        }
    if (!on.signs || p.unseen) continue;
    const int sign = sh::sign_over(
        sh::kSigns,
        {.marks = sh::sign_marks(p.facts, now_s), .ally = p.ally, .dead = p.dead, .own = false});
    if (sign != sh::kNoSign) hang(sign, kSignShape);
  }
}

}  // namespace shooters_edge::client
