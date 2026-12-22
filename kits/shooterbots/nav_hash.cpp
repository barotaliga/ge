// The nav's digest: every node and link folded into one number, so a test sees two builds agree.
//
// ge:summary The nav graph's digest over its nodes and links (`nav_hash`)
// ge:keywords nav nav_hash digest fnv graph determinism
// ge:skill shooterbots bots
// ge:test tests/shooterbots_nav_test.cpp
#include <cstdint>

#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

uint64_t nav_hash(const NavGraph& g) {
  uint64_t h = 1469598103934665603ull;
  auto mix = [&](const void* p, size_t n) {
    const auto* b = static_cast<const unsigned char*>(p);
    for (size_t i = 0; i < n; i++) {
      h ^= b[i];
      h *= 1099511628211ull;
    }
  };
  for (const NavNode& n : g.nodes) {
    mix(&n.origin.x, 4);
    mix(&n.origin.y, 4);
    mix(&n.origin.z, 4);
    mix(&n.mover, 4);
    if (n.ride >= 0) mix(&n.ride, 4);
    if (n.swim) mix(&n.swim, 1);
    mix(&n.links, 4);
  }
  for (const NavLink& l : g.links) {
    mix(&l.to, 4);
    const uint8_t k = static_cast<uint8_t>(l.kind);
    mix(&k, 1);
    mix(&l.time_s, 4);
    mix(&l.mover, 4);
    mix(&l.speed, 4);
  }
  return h;
}

}  // namespace ge::shooterbots
