// A map's bits for the other family's rules (rule_bits.hpp).
//
// ge:summary Rewrites a map's brush, leaf, side and texture bits for the other family's rules
// ge:keywords contents-bits surface-flags rule_bits window ladder sky noimpact
// ge:skill brush
// ge:test tests/brush_rule_bits_test.cpp
#include "brush/rule_bits.hpp"

#include <cstdint>

namespace ge::brush {

namespace {

// What both families mean by the same contents bit: solid, lava, slime, water, mist or fog, the
// player's and the monsters' clips, detail.
constexpr uint32_t kSolid = 0x1, kWindow = 0x2;
constexpr uint32_t kPlainContents =
    kSolid | 0x8 | 0x10 | 0x20 | 0x40 | 0x10000 | 0x20000 | 0x8000000;
// The surface flags both mean the same by: slick, sky, not drawn.
constexpr uint32_t kSky = 0x4, kPlainFlags = 0x2 | kSky | 0x80;
constexpr uint32_t kNoImpact = 0x10, kNoMarks = 0x20;  // 46's: a missile gone, no mark kept

uint32_t contents_for(uint32_t bits, Family rules) {
  return (bits & kPlainContents) | (rules == Family::v46 && (bits & kWindow) != 0 ? kSolid : 0);
}

uint32_t flags_for(uint32_t bits, Family rules) {
  uint32_t out = bits & kPlainFlags;
  if (rules == Family::v46 && (bits & kSky) != 0) out |= kNoImpact | kNoMarks;
  if (rules == Family::v38 && (bits & kNoImpact) != 0) out |= kSky;
  return out;
}

template <class T>
void rewrite(T& bits, uint32_t (*as)(uint32_t, Family), Family rules) {
  bits = static_cast<T>(as(static_cast<uint32_t>(bits), rules));
}

}  // namespace

void rule_bits(Map& map, Family rules) {
  const bool classic = map.family == Family::v29 || map.family == Family::bsp2;
  if (map.family == rules || (classic && rules != Family::v46)) return;
  for (Brush& b : map.brushes) rewrite(b.contents, contents_for, rules);
  for (Leaf& l : map.leaves) rewrite(l.contents, contents_for, rules);
  for (BrushSide& s : map.brush_sides) rewrite(s.flags, flags_for, rules);
  if (classic) return;  // its textures carry no bits of either family
  for (auto& t : map.textures) {
    rewrite(t.contents, contents_for, rules);
    rewrite(t.flags, flags_for, rules);
  }
}

}  // namespace ge::brush
