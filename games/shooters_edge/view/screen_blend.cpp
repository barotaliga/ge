// The screen's blend (screen_blend.hpp): the flashes as they fall, the powers from the item bits,
// and the layers mixed into one colour.
//
// ge:summary The colour the picture is mixed toward: the medium round the eye, the hurt's flash, an
// ge:summary item taken, the powers held; no GPU
// ge:keywords screen-blend screen_blend tint damage-flash bonus-flash powerup-tint take_powers
// ge:keywords fade_hurt take_hurt take_classic_hurt fade_bonus blend-shares underwater-tint
// ge:skill render shooter
// ge:test tests/shooters_edge_effects_test.cpp
#include "shooters_edge/view/screen_blend.hpp"

#include <algorithm>

namespace shooters_edge::effects {

double fade_hurt(double hurt, double dt) { return std::max(hurt - kHurtFade * dt, 0.0); }

double take_hurt(double hurt, double damage) { return std::min(hurt + 3 * damage, 150.0); }

void take_powers(Screen& s, int items) {
  s.power = (items & kItemQuad) != 0;
  s.shield = (items & kItemPent) != 0;
  s.suit = (items & kItemSuit) != 0;
  s.stealth = (items & kItemRing) != 0;
  s.powerup = s.power     ? Powerup::quad
              : s.suit    ? Powerup::suit
              : s.stealth ? Powerup::ring
              : s.shield  ? Powerup::pent
                          : Powerup::none;
}

void take_classic_hurt(double& strength, double rgb[3], double armour, double blood) {
  const double count = std::max(kHurtCountMin, 0.5 * armour + 0.5 * blood);
  strength = std::min(strength + 3 * count, kClassicHurtMost);
  const double tint[3][3] = {{200, 100, 100}, {220, 50, 50}, {255, 0, 0}};
  const int kind = armour > blood ? 0 : armour > 0 ? 1 : 2;
  for (int c = 0; c < 3; c++) rgb[c] = tint[kind][c];
}

double fade_bonus(double bonus, double dt, int64_t taken) {
  if (taken > 0) return kBonusFlash;
  return bonus > kBonusFade * dt ? bonus - kBonusFade * dt : 0;
}

void screen_blend(const Screen& s, double rgba[4], const BlendShares& k) {
  // Each layer mixed over the last: the medium, the powers, then the hurt on top.
  double c[3] = {0, 0, 0}, a = 0;
  const auto over = [&](double r, double g, double b, double share) {
    if (share <= 0) return;
    const double na = a + share * (1 - a);
    const double w = share / na;
    c[0] += (r - c[0]) * w;
    c[1] += (g - c[1]) * w;
    c[2] += (b - c[2]) * w;
    a = na;
  };
  if (s.classic) {
    // The original's four tints, colours of 255 at strengths of 255, in its order.
    const auto tint = [&](double r, double g, double b, double strength, double share) {
      over(r / 255, g / 255, b / 255, std::min(strength / 255, 1.0) * share);
    };
    switch (s.medium) {
      case Medium::water:
        tint(130, 80, 50, 128, k.content);
        break;
      case Medium::slime:
        tint(0, 25, 5, 150, k.content);
        break;
      case Medium::lava:
        tint(255, 80, 0, 150, k.content);
        break;
      case Medium::air:
        tint(s.air_rgb[0], s.air_rgb[1], s.air_rgb[2], s.air, k.content);
        break;
    }
    tint(s.hurt_rgb[0], s.hurt_rgb[1], s.hurt_rgb[2], s.hurt, k.damage);
    tint(215, 186, 69, s.bonus, 1);
    switch (s.powerup) {
      case Powerup::quad:
        tint(0, 0, 255, 30, k.quad);
        break;
      case Powerup::suit:
        tint(0, 255, 0, 20, k.suit);
        break;
      case Powerup::ring:
        tint(100, 100, 100, 100, k.ring);
        break;
      case Powerup::pent:
        tint(255, 255, 0, 30, k.pent);
        break;
      case Powerup::none:
        break;
    }
    rgba[0] = c[0], rgba[1] = c[1], rgba[2] = c[2], rgba[3] = std::min(a, 1.0);
    return;
  }
  switch (s.medium) {
    case Medium::water:
      over(0.16, 0.34, 0.38, 0.35 * k.content);
      break;
    case Medium::slime:
      over(0.22, 0.40, 0.06, 0.55 * k.content);
      break;
    case Medium::lava:
      over(0.92, 0.36, 0.04, 0.65 * k.content);
      break;
    case Medium::air:
      over(s.air_rgb[0] / 255, s.air_rgb[1] / 255, s.air_rgb[2] / 255,
           std::clamp(s.air, 0.0, 255.0) / 255 * k.content);
      break;
  }
  if (s.suit) over(0.25, 0.55, 0.20, 0.18 * k.suit);
  if (s.stealth) over(0.45, 0.45, 0.45, 0.25 * k.ring);
  if (s.shield) over(0.95, 0.80, 0.25, 0.22 * k.pent);
  if (s.power) over(0.20, 0.30, 0.95, 0.22 * k.quad);
  over(0.62, 0.42, 0.12, std::min(s.armour / 300.0, 0.3) * k.damage);
  over(0.75, 0.05, 0.02, std::min(s.hurt / 300.0, 0.45) * k.damage);
  over(215 / 255.0, 186 / 255.0, 69 / 255.0, std::clamp(s.bonus, 0.0, 255.0) / 255.0 * k.bonus);
  rgba[0] = c[0], rgba[1] = c[1], rgba[2] = c[2], rgba[3] = a;
}

}  // namespace shooters_edge::effects
