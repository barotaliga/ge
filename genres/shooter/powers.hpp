// WHAT A POWER DOES, AS THE PICTURE TELLS IT. A shooter's powers are few in kind: one makes its
// carrier hit harder, one makes him unbreakable, one hides him, one hurries him. A game names the
// kind of each of its own powers and its colour (`PowerTint`), and every game's power of one kind
// is drawn by one look (app/power_skins.hpp), on the item where it lies and on whoever carries it.
//
// ge:summary The kinds of power a shooter has, as data its games name their own powers with
// ge:keywords powerup power-kind quad invulnerability invisibility haste regeneration flight suit
// ge:keywords guard power_tint carrier aura r_powerups
// ge:skill shooter render
#pragma once

#include <cstdint>

namespace ge::shooter {

enum class PowerKind : uint8_t {
  none,
  strength,  // hits harder: matter that cannot hold what is in it
  ward,      // cannot be hurt: black fluid that stands up in needles
  veil,      // cannot be seen: light goes round it
  haste,     // moves or fires faster: the air burns on it
  mend,      // heals: a heart that beats right through it
  flight,    // weighs nothing: it has grown wings
  film,      // breathes and wades anywhere: a skin of film between it and the world
  guard,     // takes less: crystals grown out of it
  pact,      // cannot be hurt, and it was paid for: hellfire
  count
};

// A game's own power: its kind and the two colours it is told by (linear, 0..1): `rgb` what it
// glows in, `hot` its brightest heart.
struct PowerTint {
  PowerKind kind = PowerKind::none;
  float rgb[3] = {1, 1, 1};
  float hot[3] = {1, 1, 1};
};

}  // namespace ge::shooter
